// 세종랩 ESP32-S3 펌웨어 (일반 ESP32-S3-WROOM-1 개발보드 / UNIHIKER K10 /
// ESP32-S3 카메라 보드 / XIAO ESP32S3 Sense)
// 보드별 빌드는 firmware/ 아래 각 스케치가 SEJONG_K10, SEJONG_S3CAM,
// SEJONG_XIAO_SENSE 중 하나를 정의하고 이 파일을 포함합니다.
// K10에서는 화면·RGB LED·버튼·온습도/조도/가속도 센서·스피커 음표/음악이,
// 카메라 보드와 XIAO Sense에서는 카메라 프레임 캡처가 실제로 동작합니다.
// XIAO Sense에서는 PDM 마이크 소리 레벨과 내장 LED도 동작합니다.
// AI 인식/음성/TF카드는 UNSUPPORTED 응답.
// 세종랩 플랫폼 '세종랩 ESP32-S3' 확장과 시리얼 패널이 사용하는 프로토콜을 구현합니다.
// 통신: USB 시리얼 115200 baud, 명령은 줄바꿈으로 종료.
// 응답: SENSOR:<키>:<숫자> / VALUE:<키>:<문자열> / EVENT:<키>:<값> / UNSUPPORTED:<명령>
//
// 기본 동작(추가 하드웨어/라이브러리 없이):
//   핀 모드/디지털·아날로그 읽기/디지털·PWM 출력, 시스템 시간, MAC 주소,
//   serial1(Rx/Tx 핀 지정), 버튼 A/B(기본 GPIO0/GPIO14, INPUT_PULLUP, 누르면 1),
//   내장 LED(기본 GPIO48 네오픽셀, Adafruit_NeoPixel 설치 시 색상/밝기),
//   온도(내장 온도센서), 주변광/가속도(센서 없으면 0 응답),
//   텍스트 코딩 Python 전송(PY_BEGIN/PY:/PY_END, print() 줄 되돌려주기)
//
// 일반 보드에서 하드웨어가 없는 기능은 UNSUPPORTED:<명령> 을 응답합니다.
// UNIHIKER K10 빌드(SEJONG_K10) 필요 라이브러리:
//   Adafruit NeoPixel, Adafruit ILI9341, Adafruit GFX Library, QRCode
// K10 핀맵(DFRobot 위키/커뮤니티 하드웨어 문서 기준):
//   LCD ILI9341 240x320 SPI: SCLK=12 MOSI=21 DC=13 CS=14, 백라이트는
//   XL9535(I2C 0x20) P0.0, 버튼 B=P0.2, 버튼 A=P1.4 (눌리면 LOW)
//   RGB LED WS2812 x3: GPIO46 / I2C SDA=47 SCL=48
//   AHT20 온습도 0x38, LTR303ALS 조도 0x29, SC7A20H 가속도 0x19
//   스피커 I2S(NS4168): BCLK=0 LRCLK=38 DOUT=45 MCLK=3, 마이크 DIN=39
//   카메라 GC2145(DVP), TF카드 슬롯은 아직 미지원(UNSUPPORTED)
// XIAO ESP32S3 Sense 빌드(SEJONG_XIAO_SENSE) 핀맵(Seeed 공식 위키 기준):
//   카메라 OV2640: XCLK=10 SIOD=40 SIOC=39 VSYNC=38 HREF=47 PCLK=13
//   Y2~Y9=15,17,18,16,14,12,11,48, PWDN/RESET 없음
//   PDM 마이크: CLK=42 DATA=41 / 내장 LED GPIO21(액티브 로우, SD CS와 공유)
//   microSD: CS=21 SCK=7 MISO=8 MOSI=9 (TF 저장 아직 미지원)
// 설치: Arduino IDE > 스케치 > 라이브러리 포함하기 > 라이브러리 관리에서 검색 후 설치.
// 보드 설정: ESP32S3 Dev Module, USB CDC On Boot: Enabled.

#include <WiFi.h>
#include <Preferences.h>

#if __has_include(<Adafruit_NeoPixel.h>)
#include <Adafruit_NeoPixel.h>
#define SEJONG_HAS_NEOPIXEL 1
#endif

#if __has_include(<TFT_eSPI.h>)
#define SEJONG_HAS_SCREEN 1
#endif

#if __has_include(<esp_camera.h>)
#define SEJONG_HAS_CAMERA 1
#endif

#ifdef SEJONG_K10
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include "sejong_qrcode.h" // ESP-IDF qrcode.h와 이름 충돌 방지용 내장본(MIT)
#include <ESP_I2S.h>
#endif

const int BUTTON_A_PIN = 0;   // BOOT 버튼 (K10 버튼 A/B는 XL9535 경유)
const int BUTTON_B_PIN = 14;  // XIAO Sense에서는 카메라 Y6과 겹쳐 사용하지 않음
#ifdef SEJONG_K10
const int LED_PIN = 46;       // K10 WS2812 RGB LED x3
const int LED_COUNT = 3;
#elif defined(SEJONG_XIAO_SENSE)
const int LED_PIN = 21;       // XIAO 내장 LED(단색, 액티브 로우)
const int LED_COUNT = 1;
#else
const int LED_PIN = 48;       // 많은 S3 개발보드의 내장 RGB LED
const int LED_COUNT = 3;
#endif
int ledBrightness = 9;
uint32_t ledColors[LED_COUNT] = {};
bool lastButtonA = false, lastButtonB = false;
HardwareSerial serial1Port(1);
String serial1Buffer = "";

#if defined(SEJONG_HAS_NEOPIXEL) && !defined(SEJONG_XIAO_SENSE)
Adafruit_NeoPixel ledStrip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
#endif

void handleLine(String line);

int fieldInt(const String &line, int index) {
  int start = 0;
  for (int i = 0; i <= index; i++) {
    int colon = line.indexOf(':', start);
    if (colon < 0) return 0;
    start = colon + 1;
  }
  int end = line.indexOf(':', start);
  return (end < 0 ? line.substring(start) : line.substring(start, end)).toInt();
}

String fieldText(const String &line, int index) {
  int start = 0;
  for (int i = 0; i <= index; i++) {
    int colon = line.indexOf(':', start);
    if (colon < 0) return "";
    start = colon + 1;
  }
  int end = line.indexOf(':', start);
  return end < 0 ? line.substring(start) : line.substring(start, end);
}

String fieldRest(const String &line, int index) {
  int start = 0;
  for (int i = 0; i <= index; i++) {
    int colon = line.indexOf(':', start);
    if (colon < 0) return "";
    start = colon + 1;
  }
  return line.substring(start);
}

uint32_t parseColor(const String &text) {
  String hex = text;
  if (hex.startsWith("#")) hex = hex.substring(1);
  return (uint32_t)strtol(hex.c_str(), nullptr, 16);
}

void showLeds() {
#ifdef SEJONG_XIAO_SENSE
  // 단색 LED라 색상 값은 켜짐/꺼짐으로만 반영됩니다. 밝기 0이면 꺼집니다.
  // GPIO21은 microSD CS와 공유되므로 TF 카드 사용 중에는 LED가 함께 반응합니다.
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, (ledColors[0] != 0 && ledBrightness > 0) ? LOW : HIGH);
#elif defined(SEJONG_HAS_NEOPIXEL)
  ledStrip.setBrightness(map(ledBrightness, 0, 9, 0, 255));
  for (int i = 0; i < LED_COUNT; i++) ledStrip.setPixelColor(i, ledColors[i]);
  ledStrip.show();
#endif
}

void unsupported(const String &line) {
  int colon = line.indexOf(':');
  Serial.print(F("UNSUPPORTED:"));
  Serial.println(colon < 0 ? line : line.substring(0, colon));
}

bool isScreenCommand(const String &line) {
  return line.startsWith("ESP32_SCREEN_") || line.startsWith("ESP32_CAMERA_");
}

bool isAiAudioCommand(const String &line) {
  return line.startsWith("ESP32_AI_") || line.startsWith("ESP32_FACE_") ||
         line.startsWith("ESP32_PET_") || line.startsWith("ESP32_QR_") ||
         line.startsWith("ESP32_MOTION_") || line.startsWith("ESP32_SPEECH_") ||
         line.startsWith("ESP32_TTS") || line.startsWith("ESP32_MUSIC") ||
         line.startsWith("ESP32_NOTE") || line.startsWith("ESP32_TF_AUDIO") ||
         line.startsWith("ESP32_AUDIO_");
}


#ifdef SEJONG_K10
// ---- UNIHIKER K10 하드웨어 ----
Adafruit_ILI9341 k10Tft(14, 13, 21, 12, -1, -1); // CS, DC, MOSI, SCLK
bool k10ScreenReady = false;
uint16_t k10BgColor = 0x0000;
int k10LineWidth = 1;
I2SClass k10I2s;
bool k10AudioReady = false;
volatile bool k10MusicStop = false;
TaskHandle_t k10MusicTask = nullptr;

uint8_t k10XlRead(uint8_t reg) {
  Wire.beginTransmission(0x20);
  Wire.write(reg);
  Wire.endTransmission(false);
  Wire.requestFrom(0x20, 1);
  return Wire.available() ? Wire.read() : 0xFF;
}

void k10XlWrite(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(0x20);
  Wire.write(reg);
  Wire.write(value);
  Wire.endTransmission();
}

bool k10ButtonPressed(const String &btn) {
  // 버튼 A: XL9535 P1.4, 버튼 B: P0.2 (눌리면 LOW)
  if (btn == "B") return (k10XlRead(0x00) & 0x04) == 0;
  return (k10XlRead(0x01) & 0x10) == 0;
}

void k10InitHardware() {
  Wire.begin(47, 48);
  // XL9535: P0.0(백라이트) 출력, 나머지는 입력. P0.1(카메라 리셋)은 HIGH 유지.
  k10XlWrite(0x06, 0xFC);
  k10XlWrite(0x07, 0xFF);
  k10XlWrite(0x02, 0x03);
  // SC7A20H 가속도: 100Hz, ±2g, XYZ 활성화
  Wire.beginTransmission(0x19);
  Wire.write(0x20);
  Wire.write(0x57);
  Wire.endTransmission();
  // LTR303ALS 조도: 활성 모드
  Wire.beginTransmission(0x29);
  Wire.write(0x80);
  Wire.write(0x01);
  Wire.endTransmission();
  // AHT20 초기화
  Wire.beginTransmission(0x38);
  Wire.write(0xBE);
  Wire.write(0x08);
  Wire.write(0x00);
  Wire.endTransmission();
}

uint16_t k10Color565(uint32_t rgb) {
  return k10Tft.color565((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}

void k10EnsureScreen() {
  if (k10ScreenReady) return;
  k10Tft.begin(40000000);
  k10Tft.setRotation(2);
  k10Tft.fillScreen(k10BgColor);
  k10ScreenReady = true;
}

bool k10ReadAccel(float &x, float &y, float &z) {
  Wire.beginTransmission(0x19);
  Wire.write(0x28 | 0x80);
  if (Wire.endTransmission(false) != 0) return false;
  Wire.requestFrom(0x19, 6);
  if (Wire.available() < 6) return false;
  int16_t raw[3];
  for (int i = 0; i < 3; i++) {
    uint8_t lo = Wire.read();
    uint8_t hi = Wire.read();
    raw[i] = (int16_t)((hi << 8) | lo);
  }
  // ±2g, 12비트 왼쪽 정렬: mg = raw >> 4 (1 LSB = 1mg)
  x = raw[0] >> 4;
  y = raw[1] >> 4;
  z = raw[2] >> 4;
  return true;
}

bool k10ReadTempHumi(float &tempC, float &humi) {
  Wire.beginTransmission(0x38);
  Wire.write(0xAC);
  Wire.write(0x33);
  Wire.write(0x00);
  if (Wire.endTransmission() != 0) return false;
  delay(90);
  Wire.requestFrom(0x38, 6);
  if (Wire.available() < 6) return false;
  uint8_t data[6];
  for (int i = 0; i < 6; i++) data[i] = Wire.read();
  if (data[0] & 0x80) return false;
  uint32_t rawHumi = ((uint32_t)data[1] << 12) | ((uint32_t)data[2] << 4) | (data[3] >> 4);
  uint32_t rawTemp = ((uint32_t)(data[3] & 0x0F) << 16) | ((uint32_t)data[4] << 8) | data[5];
  humi = rawHumi * 100.0 / 1048576.0;
  tempC = rawTemp * 200.0 / 1048576.0 - 50.0;
  return true;
}

long k10ReadLight() {
  Wire.beginTransmission(0x29);
  Wire.write(0x88);
  if (Wire.endTransmission(false) != 0) return 0;
  Wire.requestFrom(0x29, 4);
  if (Wire.available() < 4) return 0;
  uint8_t ch1lo = Wire.read(), ch1hi = Wire.read();
  Wire.read(); Wire.read(); // CH0(적외선)는 버림
  return (ch1hi << 8) | ch1lo;
}

void k10EnsureAudio() {
  if (k10AudioReady) return;
  k10I2s.setPins(0, 38, 45, 39, 3); // BCLK, LRCLK, DOUT, DIN, MCLK
  k10AudioReady = k10I2s.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_16BIT,
                                 I2S_SLOT_MODE_MONO);
}

void k10PlayTone(float freq, int durationMs) {
  k10EnsureAudio();
  if (!k10AudioReady) return;
  const int sampleRate = 16000;
  int total = sampleRate * durationMs / 1000;
  int16_t buffer[256];
  for (int done = 0; done < total && !k10MusicStop;) {
    int chunk = min(256, total - done);
    for (int i = 0; i < chunk; i++) {
      float phase = 2.0 * PI * freq * (done + i) / sampleRate;
      // 끝부분 페이드로 클릭음 감소
      float fade = min(1.0f, (total - done - i) / 800.0f);
      buffer[i] = (int16_t)(sin(phase) * 6000 * fade);
    }
    k10I2s.write((const uint8_t *)buffer, chunk * sizeof(int16_t));
    done += chunk;
  }
}

float k10NoteFreq(const String &note) {
  // "낮은 C/C3" 형식에서 음이름만 추출
  int slash = note.lastIndexOf('/');
  String name = slash >= 0 ? note.substring(slash + 1) : note;
  const char *names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  int octave = name.length() ? name[name.length() - 1] - '0' : 4;
  String pitch = name.substring(0, name.length() - 1);
  for (int i = 0; i < 12; i++) {
    if (pitch == names[i]) {
      int midi = (octave + 1) * 12 + i;
      return 440.0 * pow(2.0, (midi - 69) / 12.0);
    }
  }
  return 440.0;
}

struct K10Melody {
  const char *name;
  const int8_t notes[16]; // C4 기준 반음 오프셋, -128은 쉼표/끝
};

const K10Melody k10Melodies[] = {
  {"DADADADUM", {7, 7, 9, 7, 12, 11, 9, 7, -128}},
  {"ENTERTAINER", {2, 4, 0, 4, 7, 4, 12, 7, -128}},
  {"PRELUDE", {0, 4, 7, 12, 16, 19, 24, 19, -128}},
  {"ODE", {4, 4, 5, 7, 7, 5, 4, 2, -128}},
  {"NYAN", {12, 14, 16, 12, 14, 16, 12, 14, -128}},
  {"RINGTONE", {12, 9, 12, 9, 12, 9, 7, 9, -128}},
  {"FUNK", {0, -128, 3, -128, 5, -128, 3, 0, -128}},
  {"BLUES", {0, 3, 5, 6, 7, 10, 12, 10, -128}},
  {"BIRTHDAY", {7, 7, 9, 7, 12, 11, 7, 7, -128}},
  {"WEDDING", {7, 12, 12, 12, 14, 11, 9, 12, -128}},
  {"FUNERAL", {0, 0, 0, 3, 2, 2, 2, 1, -128}},
  {"PUNCHLINE", {7, 9, 11, 12, -128, 7, 12, -128}},
  {"PYTHON", {12, 11, 9, 7, 9, 11, 12, 14, -128}},
  {"BADDY", {0, 3, 7, 3, 0, 3, 7, 10, -128}},
  {"CHASE", {0, 4, 7, 12, 7, 4, 0, 4, -128}},
  {"BA_DING", {12, 7, -128}},
  {"WAWAWAWAA", {9, 8, 7, 6, 5, 4, 3, 2, -128}},
  {"JUMP_UP", {0, 4, 7, 12, 16, 19, 24, -128}},
  {"JUMP_DOWN", {24, 19, 16, 12, 7, 4, 0, -128}},
  {"POWER_UP", {0, 7, 12, 19, 24, -128}},
  {"POWER_DOWN", {24, 19, 12, 7, 0, -128}}
};
String k10MusicName = "";

void k10MusicTaskFn(void *) {
  for (const auto &melody : k10Melodies) {
    if (k10MusicName != melody.name) continue;
    for (int i = 0; i < 16 && melody.notes[i] != -128 && !k10MusicStop; i++) {
      float freq = 261.63 * pow(2.0, melody.notes[i] / 12.0);
      k10PlayTone(freq, 280);
      delay(40);
    }
    break;
  }
  k10MusicTask = nullptr;
  vTaskDelete(nullptr);
}

bool handleK10Screen(const String &line) {
  k10EnsureScreen();
  if (line.startsWith("ESP32_SCREEN_INIT:")) {
    k10Tft.setRotation(constrain(fieldInt(line, 0), 0, 3));
    k10Tft.fillScreen(k10BgColor);
  } else if (line.startsWith("ESP32_SCREEN_BG:")) {
    k10BgColor = k10Color565(parseColor(fieldText(line, 0)));
    k10Tft.fillScreen(k10BgColor);
  } else if (line == "ESP32_SCREEN_FLUSH") {
    // 직접 그리기 방식이라 캐시 표시가 곧 완료입니다.
  } else if (line == "ESP32_SCREEN_CLEAR" || line == "ESP32_SCREEN_QR_CLEAR") {
    k10Tft.fillScreen(k10BgColor);
  } else if (line.startsWith("ESP32_SCREEN_TEXT_LINE:")) {
    int row = constrain(fieldInt(line, 0), 1, 8);
    uint16_t color = k10Color565(parseColor(fieldText(line, 1)));
    int y = (row - 1) * 24;
    k10Tft.fillRect(0, y, k10Tft.width(), 24, k10BgColor);
    k10Tft.setTextSize(2);
    k10Tft.setTextColor(color, k10BgColor);
    k10Tft.setCursor(4, y + 4);
    k10Tft.print(fieldRest(line, 1));
  } else if (line.startsWith("ESP32_SCREEN_CLEAR_LINE:")) {
    int row = constrain(fieldInt(line, 0), 1, 8);
    k10Tft.fillRect(0, (row - 1) * 24, k10Tft.width(), 24, k10BgColor);
  } else if (line.startsWith("ESP32_SCREEN_TEXT:")) {
    int x = fieldInt(line, 0), y = fieldInt(line, 1);
    String font = fieldText(line, 2);
    uint16_t color = k10Color565(parseColor(fieldText(line, 3)));
    int wrapWidth = fieldInt(line, 4);
    bool autoClear = fieldInt(line, 5) != 0;
    String text = fieldRest(line, 5);
    int size = font.startsWith("32") ? 3 : (font.startsWith("12") ? 1 : 2);
    if (autoClear) k10Tft.fillScreen(k10BgColor);
    k10Tft.setTextSize(size);
    k10Tft.setTextColor(color, k10BgColor);
    k10Tft.setTextWrap(wrapWidth > 0);
    k10Tft.setCursor(x, y);
    k10Tft.print(text);
  } else if (line.startsWith("ESP32_SCREEN_POINT:")) {
    uint16_t color = k10Color565(parseColor(fieldText(line, 2)));
    k10Tft.fillCircle(fieldInt(line, 0), fieldInt(line, 1),
                      max(1, k10LineWidth / 2), color);
  } else if (line.startsWith("ESP32_SCREEN_LINE_WIDTH:")) {
    k10LineWidth = constrain(fieldInt(line, 0), 1, 20);
  } else if (line.startsWith("ESP32_SCREEN_LINE:")) {
    uint16_t color = k10Color565(parseColor(fieldText(line, 4)));
    for (int i = 0; i < k10LineWidth; i++) {
      k10Tft.drawLine(fieldInt(line, 0), fieldInt(line, 1) + i,
                      fieldInt(line, 2), fieldInt(line, 3) + i, color);
    }
  } else if (line.startsWith("ESP32_SCREEN_CIRCLE:")) {
    int x = fieldInt(line, 0), y = fieldInt(line, 1), r = fieldInt(line, 2);
    bool fill = fieldInt(line, 3) != 0;
    uint16_t edge = k10Color565(parseColor(fieldText(line, 4)));
    uint16_t fillColor = k10Color565(parseColor(fieldText(line, 5)));
    if (fill) k10Tft.fillCircle(x, y, r, fillColor);
    k10Tft.drawCircle(x, y, r, edge);
  } else if (line.startsWith("ESP32_SCREEN_RECT:")) {
    int x = fieldInt(line, 0), y = fieldInt(line, 1);
    int w = fieldInt(line, 2), h = fieldInt(line, 3);
    bool fill = fieldInt(line, 4) != 0;
    uint16_t edge = k10Color565(parseColor(fieldText(line, 5)));
    uint16_t fillColor = k10Color565(parseColor(fieldText(line, 6)));
    if (fill) k10Tft.fillRect(x, y, w, h, fillColor);
    k10Tft.drawRect(x, y, w, h, edge);
  } else if (line.startsWith("ESP32_SCREEN_QR:")) {
    String text = fieldRest(line, 0);
    QRCode qrcode;
    uint8_t data[qrcode_getBufferSize(4)];
    if (qrcode_initText(&qrcode, data, 4, ECC_MEDIUM, text.c_str()) != 0) {
      return false;
    }
    int scale = min(k10Tft.width(), k10Tft.height()) / (qrcode.size + 2);
    int offsetX = (k10Tft.width() - qrcode.size * scale) / 2;
    int offsetY = (k10Tft.height() - qrcode.size * scale) / 2;
    k10Tft.fillScreen(0xFFFF);
    for (int y = 0; y < qrcode.size; y++) {
      for (int x = 0; x < qrcode.size; x++) {
        if (qrcode_getModule(&qrcode, x, y)) {
          k10Tft.fillRect(offsetX + x * scale, offsetY + y * scale, scale, scale, 0x0000);
        }
      }
    }
  } else {
    return false; // 카메라/이미지/TF 등 미지원
  }
  int colon = line.indexOf(':');
  Serial.print(F("OK:"));
  Serial.println(colon < 0 ? line : line.substring(0, colon));
  return true;
}

bool handleK10Audio(const String &line) {
  if (line.startsWith("ESP32_NOTE:")) {
    String note = fieldText(line, 0);
    float beats = fieldRest(line, 0).toFloat();
    k10MusicStop = false;
    k10PlayTone(k10NoteFreq(note), (int)(beats * 500));
    Serial.println(F("OK:ESP32_NOTE"));
    return true;
  }
  if (line.startsWith("ESP32_MUSIC_STOP")) {
    k10MusicStop = true;
    Serial.println(F("OK:ESP32_MUSIC_STOP"));
    return true;
  }
  if (line.startsWith("ESP32_MUSIC:")) {
    k10MusicName = fieldRest(line, 0);
    k10MusicStop = false;
    if (!k10MusicTask) {
      xTaskCreate(k10MusicTaskFn, "k10music", 4096, nullptr, 1, &k10MusicTask);
    }
    Serial.println(F("OK:ESP32_MUSIC"));
    return true;
  }
  return false;
}
#endif

#if defined(SEJONG_S3CAM) || defined(SEJONG_XIAO_SENSE)
// ---- ESP32-S3 카메라 보드 / XIAO ESP32S3 Sense ----
// 카메라 핀은 보드마다 다릅니다. 다른 보드는 아래 핀을 바꿔 다시 컴파일하세요.
//   카메라 보드(대표 핀맵 ESP32-S3-CAM/EYE 계열):
//     XCLK=15 SIOD=4 SIOC=5 VSYNC=6 HREF=7 PCLK=13
//     Y2=11 Y3=9 Y4=8 Y5=10 Y6=12 Y7=18 Y8=17 Y9=16, PWDN/RESET 없음
//   XIAO ESP32S3 Sense(Seeed 공식 위키):
//     XCLK=10 SIOD=40 SIOC=39 VSYNC=38 HREF=47 PCLK=13
//     Y2=15 Y3=17 Y4=18 Y5=16 Y6=14 Y7=12 Y8=11 Y9=48, PWDN/RESET 없음
// 카메라 화면 표시/사진 저장은 프레임 캡처 확인까지만 동작하고,
// 얼굴/QR 등 AI 인식은 UNSUPPORTED로 응답합니다.
#include <esp_camera.h>
bool s3camReady = false;

bool s3camInit() {
  if (s3camReady) return true;
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
#ifdef SEJONG_XIAO_SENSE
  config.pin_d0 = 15; config.pin_d1 = 17; config.pin_d2 = 18; config.pin_d3 = 16;
  config.pin_d4 = 14; config.pin_d5 = 12; config.pin_d6 = 11; config.pin_d7 = 48;
  config.pin_xclk = 10; config.pin_pclk = 13;
  config.pin_vsync = 38; config.pin_href = 47;
  config.pin_sccb_sda = 40; config.pin_sccb_scl = 39;
#else
  config.pin_d0 = 11; config.pin_d1 = 9; config.pin_d2 = 8; config.pin_d3 = 10;
  config.pin_d4 = 12; config.pin_d5 = 18; config.pin_d6 = 17; config.pin_d7 = 16;
  config.pin_xclk = 15; config.pin_pclk = 13;
  config.pin_vsync = 6; config.pin_href = 7;
  config.pin_sccb_sda = 4; config.pin_sccb_scl = 5;
#endif
  config.pin_pwdn = -1; config.pin_reset = -1;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = FRAMESIZE_QVGA;
  config.jpeg_quality = 12;
  config.fb_count = 1;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  s3camReady = esp_camera_init(&config) == ESP_OK;
  return s3camReady;
}

bool handleS3Cam(const String &line) {
  if (!line.startsWith("ESP32_CAMERA_")) return false;
  if (!s3camInit()) {
    Serial.println(F("SENSOR:ESP32_CAMERA:0"));
    return true;
  }
  camera_fb_t *fb = esp_camera_fb_get();
  long size = fb ? (long)fb->len : 0;
  if (fb) esp_camera_fb_return(fb);
  Serial.print(F("SENSOR:ESP32_CAMERA:"));
  Serial.println(size);
  return true;
}
#endif

#ifdef SEJONG_XIAO_SENSE
// ---- XIAO ESP32S3 Sense PDM 마이크 (CLK=GPIO42, DATA=GPIO41) ----
// 소리 레벨(0~100)만 읽습니다. 녹음/음성 인식은 아직 UNSUPPORTED입니다.
#include <ESP_I2S.h>
I2SClass xiaoMic;
bool xiaoMicReady = false;

int xiaoSoundLevel() {
  if (!xiaoMicReady) {
    xiaoMic.setPinsPdmRx(42, 41);
    xiaoMicReady = xiaoMic.begin(I2S_MODE_PDM_RX, 16000, I2S_DATA_BIT_WIDTH_16BIT,
                                  I2S_SLOT_MODE_MONO);
    if (!xiaoMicReady) return 0;
    delay(100); // PDM 마이크 안정화
  }
  int16_t samples[512];
  size_t bytes = xiaoMic.readBytes((char *)samples, sizeof(samples));
  int count = bytes / sizeof(int16_t);
  if (count <= 0) return 0;
  double sumSquares = 0;
  for (int i = 0; i < count; i++) sumSquares += (double)samples[i] * samples[i];
  double rms = sqrt(sumSquares / count);
  double db = 20.0 * log10(rms + 1.0);
  return constrain((int)((db - 30.0) * 2.0), 0, 100);
}
#endif

// ---- 허스키렌즈(HuskyLens) AI 카메라 ----
// DFRobot_HuskyLens 라이브러리는 Arduino 라이브러리 목록에 없어 학생이 설치하기
// 어렵기 때문에, 공개된 허스키렌즈 통신 규약을 펌웨어에 직접 구현했습니다.
// 프레임: 0x55 0xAA 0x11 <길이> <명령> <데이터...> <체크섬(합의 하위 바이트)>
// 연결: I2C(주소 0x32, 기본) 또는 UART 9600bps.
//   우노 UART: D2(RX, 허스키렌즈 TX 연결), D3(TX, 허스키렌즈 RX 연결)
//   ESP32-S3 UART: GPIO16(RX), GPIO17(TX)
//   I2C: 우노 A4(SDA)/A5(SCL), ESP32-S3 보드 기본 SDA/SCL 핀
// 허스키렌즈 설정에서 프로토콜 타입(I2C/UART)을 연결 방식과 같게 맞춰야 합니다.
// 블록 사용 순서: 초기화 -> 알고리즘 전환 -> 데이터 요청 -> 결과 읽기 블록들.

#include <Wire.h>

#ifdef ARDUINO_ARCH_ESP32
HardwareSerial hlSerial(2);
#else
SoftwareSerial hlSerial(2, 3);
#endif

bool hlUseI2c = true;
struct HlResult {
  uint8_t command;
  int16_t v[5];
};
HlResult hlResults[8];
int hlCount = 0;
int hlLearnedCount = 0;

void hlWriteFrame(uint8_t command, const uint8_t *data, uint8_t length) {
  uint8_t frame[40];
  frame[0] = 0x55;
  frame[1] = 0xAA;
  frame[2] = 0x11;
  frame[3] = length;
  frame[4] = command;
  uint16_t sum = 0x55 + 0xAA + 0x11 + length + command;
  for (uint8_t i = 0; i < length; i++) {
    frame[5 + i] = data[i];
    sum += data[i];
  }
  frame[5 + length] = (uint8_t)(sum & 0xFF);
  if (hlUseI2c) {
    Wire.beginTransmission(0x32);
    Wire.write(frame, 6 + length);
    Wire.endTransmission();
  } else {
    hlSerial.write(frame, 6 + length);
  }
}

// 바이트 단위 프레임 파서. 완성된 프레임이 있으면 true.
struct HlParser {
  uint8_t state = 0;
  uint8_t length = 0;
  uint8_t command = 0;
  uint8_t data[32];
  uint8_t index = 0;
  uint16_t sum = 0;
  bool feed(uint8_t b) {
    switch (state) {
      case 0: if (b == 0x55) { state = 1; sum = b; } return false;
      case 1: state = (b == 0xAA) ? 2 : 0; sum += b; return false;
      case 2: state = 3; sum += b; return false; // 주소
      case 3: length = b; sum += b; state = 4; return false;
      case 4: command = b; sum += b; index = 0; state = length ? 5 : 6; return false;
      case 5:
        if (index < sizeof(data)) data[index] = b;
        index++;
        sum += b;
        if (index >= length) state = 6;
        return false;
      default:
        state = 0;
        return b == (uint8_t)(sum & 0xFF);
    }
  }
};
HlParser hlParser;

bool hlReadFrame(uint8_t &command, uint8_t *data, uint8_t &length, unsigned long timeoutMs) {
  unsigned long deadline = millis() + timeoutMs;
  while (millis() < deadline) {
    int available = 0;
    if (hlUseI2c) {
      if (!Wire.available()) Wire.requestFrom(0x32, 16);
      available = Wire.available();
    } else {
      available = hlSerial.available();
    }
    while (available-- > 0) {
      int b = hlUseI2c ? Wire.read() : hlSerial.read();
      if (b < 0) break;
      if (hlParser.feed((uint8_t)b)) {
        command = hlParser.command;
        length = min(hlParser.length, (uint8_t)32);
        memcpy(data, hlParser.data, length);
        return true;
      }
    }
    delay(2);
  }
  return false;
}

bool hlWaitOk() {
  uint8_t command, data[32], length;
  unsigned long deadline = millis() + 800;
  while (millis() < deadline) {
    if (hlReadFrame(command, data, length, 200) && command == 0x2E) return true;
  }
  return false;
}

bool hlRequest(uint8_t command, int id = -1) {
  if (id >= 0) {
    uint8_t data[2] = {(uint8_t)(id & 0xFF), (uint8_t)(id >> 8)};
    hlWriteFrame(command, data, 2);
  } else {
    hlWriteFrame(command, nullptr, 0);
  }
  uint8_t cmd, data[32], length;
  if (!hlReadFrame(cmd, data, length, 800) || cmd != 0x29 || length < 6) return false;
  int total = data[0] | (data[1] << 8);
  hlLearnedCount = data[2] | (data[3] << 8);
  hlCount = 0;
  for (int i = 0; i < total; i++) {
    if (!hlReadFrame(cmd, data, length, 800)) return false;
    if ((cmd == 0x2A || cmd == 0x2B) && length >= 10 && hlCount < 8) {
      hlResults[hlCount].command = cmd;
      for (int k = 0; k < 5; k++) {
        hlResults[hlCount].v[k] = (int16_t)(data[k * 2] | (data[k * 2 + 1] << 8));
      }
      hlCount++;
    }
  }
  return true;
}

int hlAttr(int index, const String &attr) {
  if (attr == "X") return hlResults[index].v[0];
  if (attr == "Y") return hlResults[index].v[1];
  if (attr == "W") return hlResults[index].v[2];
  if (attr == "H") return hlResults[index].v[3];
  return hlResults[index].v[4]; // ID
}

uint8_t hlTypeCommand(const String &type) {
  return type == "arrow" ? 0x2B : 0x2A;
}

void hlReply(const String &key, long value) {
  Serial.print(F("SENSOR:")); Serial.print(key); Serial.print(F(":"));
  Serial.println(value);
}

void handleHuskyLens(const String &line) {
  if (line.startsWith("HL_INIT:")) {
    hlUseI2c = fieldText(line, 0) != "UART";
    if (hlUseI2c) {
#ifdef SEJONG_K10
      Wire.begin(47, 48);
#else
      Wire.begin();
#endif
    } else {
#ifdef ARDUINO_ARCH_ESP32
      hlSerial.begin(9600, SERIAL_8N1, 16, 17);
#else
      hlSerial.begin(9600);
      hlSerial.listen();
#endif
    }
    delay(100);
    hlWriteFrame(0x2C, nullptr, 0); // 노크
    hlReply("HL_INIT", hlWaitOk() ? 1 : 0);
  } else if (line.startsWith("HL_ALGORITHM:")) {
    int algo = constrain(fieldInt(line, 0), 0, 6);
    uint8_t data[2] = {(uint8_t)algo, 0};
    hlWriteFrame(0x2D, data, 2);
    Serial.print(F("OK:HL_ALGORITHM:")); Serial.println(hlWaitOk() ? 1 : 0);
  } else if (line == "HL_REQUEST") {
    bool ok = hlRequest(0x20);
    hlReply("HL_REQUEST", ok ? hlCount : 0);
  } else if (line == "HL_LEARNED_COUNT") {
    hlRequest(0x20);
    hlReply("HL_LEARNED_COUNT", hlLearnedCount);
  } else if (line.startsWith("HL_ON_SCREEN:")) {
    uint8_t type = hlTypeCommand(fieldText(line, 0));
    int found = 0;
    for (int i = 0; i < hlCount; i++) if (hlResults[i].command == type) found = 1;
    hlReply("HL_ON_SCREEN_" + fieldText(line, 0), found);
  } else if (line.startsWith("HL_CLOSEST:")) {
    uint8_t type = hlTypeCommand(fieldText(line, 0));
    String attr = fieldText(line, 1);
    long bestDist = -1;
    int value = 0;
    for (int i = 0; i < hlCount; i++) {
      if (hlResults[i].command != type) continue;
      long dx = hlResults[i].v[0] - 160;
      long dy = hlResults[i].v[1] - 120;
      long dist = dx * dx + dy * dy;
      if (bestDist < 0 || dist < bestDist) {
        bestDist = dist;
        value = hlAttr(i, attr);
      }
    }
    hlReply("HL_CLOSEST_" + fieldText(line, 0) + "_" + attr, value);
  } else if (line.startsWith("HL_ID_LEARNED:")) {
    int id = fieldInt(line, 0);
    bool learned = false;
    if (hlRequest(0x23)) { // 학습된 결과만 요청
      for (int i = 0; i < hlCount; i++) if (hlResults[i].v[4] == id) learned = true;
      if (!learned && hlLearnedCount >= id && id > 0) learned = true;
    }
    hlRequest(0x20); // 결과 캐시 복원
    hlReply("HL_ID_LEARNED_" + String(id), learned ? 1 : 0);
  } else if (line.startsWith("HL_ID_ON_SCREEN:")) {
    int id = fieldInt(line, 0);
    uint8_t type = hlTypeCommand(fieldText(line, 1));
    int found = 0;
    for (int i = 0; i < hlCount; i++) {
      if (hlResults[i].command == type && hlResults[i].v[4] == id) found = 1;
    }
    hlReply("HL_ID_ON_SCREEN_" + String(id) + "_" + fieldText(line, 1), found);
  } else if (line.startsWith("HL_ID_ATTR:")) {
    int id = fieldInt(line, 0);
    uint8_t type = hlTypeCommand(fieldText(line, 1));
    String attr = fieldText(line, 2);
    int value = 0;
    for (int i = 0; i < hlCount; i++) {
      if (hlResults[i].command == type && hlResults[i].v[4] == id) {
        value = hlAttr(i, attr);
        break;
      }
    }
    hlReply("HL_ID_ATTR_" + String(id) + "_" + fieldText(line, 1) + "_" + attr, value);
  } else if (line.startsWith("HL_TOTAL:")) {
    uint8_t type = hlTypeCommand(fieldText(line, 0));
    int count = 0;
    for (int i = 0; i < hlCount; i++) if (hlResults[i].command == type) count++;
    hlReply("HL_TOTAL_" + fieldText(line, 0), count);
  } else if (line.startsWith("HL_ID_TOTAL:")) {
    int id = fieldInt(line, 0);
    uint8_t type = hlTypeCommand(fieldText(line, 1));
    int count = 0;
    for (int i = 0; i < hlCount; i++) {
      if (hlResults[i].command == type && hlResults[i].v[4] == id) count++;
    }
    hlReply("HL_ID_TOTAL_" + String(id) + "_" + fieldText(line, 1), count);
  } else if (line.startsWith("HL_NTH:")) {
    int n = fieldInt(line, 0);
    uint8_t type = hlTypeCommand(fieldText(line, 1));
    String attr = fieldText(line, 2);
    int seen = 0, value = 0;
    for (int i = 0; i < hlCount; i++) {
      if (hlResults[i].command != type) continue;
      if (++seen == n) { value = hlAttr(i, attr); break; }
    }
    hlReply("HL_NTH_" + String(n) + "_" + fieldText(line, 1) + "_" + attr, value);
  } else if (line.startsWith("HL_ID_NTH:")) {
    int id = fieldInt(line, 0);
    int n = fieldInt(line, 1);
    uint8_t type = hlTypeCommand(fieldText(line, 2));
    String attr = fieldText(line, 3);
    int seen = 0, value = 0;
    for (int i = 0; i < hlCount; i++) {
      if (hlResults[i].command != type || hlResults[i].v[4] != id) continue;
      if (++seen == n) { value = hlAttr(i, attr); break; }
    }
    hlReply("HL_ID_NTH_" + String(id) + "_" + String(n) + "_" +
            fieldText(line, 2) + "_" + attr, value);
  } else if (line.startsWith("HL_LEARN:")) {
    int id = constrain(fieldInt(line, 0), 1, 255);
    uint8_t data[2] = {(uint8_t)id, 0};
    hlWriteFrame(0x36, data, 2);
    Serial.print(F("OK:HL_LEARN:")); Serial.println(hlWaitOk() ? 1 : 0);
  } else if (line == "HL_FORGET") {
    hlWriteFrame(0x37, nullptr, 0);
    Serial.print(F("OK:HL_FORGET:")); Serial.println(hlWaitOk() ? 1 : 0);
  } else if (line.startsWith("HL_NAME:")) {
    int id = constrain(fieldInt(line, 0), 1, 255);
    String name = fieldRest(line, 0);
    if (name.length() > 20) name = name.substring(0, 20);
    uint8_t data[24];
    data[0] = (uint8_t)name.length();
    data[1] = (uint8_t)id;
    memcpy(data + 2, name.c_str(), name.length());
    hlWriteFrame(0x2F, data, 2 + name.length());
    Serial.print(F("OK:HL_NAME:")); Serial.println(hlWaitOk() ? 1 : 0);
  } else if (line.startsWith("HL_TEXT_CLEAR")) {
    hlWriteFrame(0x35, nullptr, 0);
    Serial.print(F("OK:HL_TEXT_CLEAR:")); Serial.println(hlWaitOk() ? 1 : 0);
  } else if (line.startsWith("HL_TEXT:")) {
    int x = constrain(fieldInt(line, 0), 0, 320);
    int y = constrain(fieldInt(line, 1), 0, 240);
    String text = fieldRest(line, 1);
    if (text.length() > 20) text = text.substring(0, 20);
    uint8_t data[24];
    data[0] = (uint8_t)(x & 0xFF);
    data[1] = (uint8_t)(x >> 8);
    data[2] = (uint8_t)y;
    data[3] = (uint8_t)text.length();
    memcpy(data + 4, text.c_str(), text.length());
    hlWriteFrame(0x34, data, 4 + text.length());
    Serial.print(F("OK:HL_TEXT:")); Serial.println(hlWaitOk() ? 1 : 0);
  } else if (line.startsWith("HL_PHOTO:")) {
    hlWriteFrame(fieldText(line, 0) == "screenshot" ? 0x39 : 0x30, nullptr, 0);
    Serial.print(F("OK:HL_PHOTO:")); Serial.println(hlWaitOk() ? 1 : 0);
  } else if (line.startsWith("HL_MODEL:")) {
    bool load = fieldText(line, 0) == "load";
    uint8_t data[1] = {(uint8_t)constrain(fieldInt(line, 1), 0, 4)};
    hlWriteFrame(load ? 0x33 : 0x32, data, 1);
    Serial.print(F("OK:HL_MODEL:")); Serial.println(hlWaitOk() ? 1 : 0);
  } else {
    Serial.print(F("UNKNOWN:")); Serial.println(line);
  }
}


// ---- 저장 프로그램 실행기 (다운로드 모드) ----
// 플랫폼 업로드 모드에서 블록 프로그램을 명령 목록으로 변환해 전송하면
// 비휘발성 메모리(우노 EEPROM / ESP32 Preferences)에 저장하고, 전원을 켜면
// 자동으로 실행합니다. 실행 중에도 실시간 명령을 받으며, PROG_STOP으로
// 중단하거나 새 프로그램 전송(PROG_BEGIN)으로 교체할 수 있습니다.
//
// 전송 프로토콜:
//   PROG_BEGIN:<줄수>:<바이트수> / PROG_LINE:<번호>:<명령> / PROG_END
//   -> 저장 후 SENSOR:PROG_SAVED:<바이트수> 응답, 바로 실행 시작
//   PROG_RUN 실행, PROG_STOP 중단, PROG_CLEAR 저장 삭제,
//   PROG_INFO -> SENSOR:PROG_LINES:<줄수>
// 프로그램 명령: CMD:<장치명령>, WAIT:<ms>, REPEAT:<n>..END, FOREVER..END,
//   BREAK, IF:<센서식>:<비교>:<값>..[ELSE..]END, UNTIL:<센서식>:<비교>:<값>

#ifdef ARDUINO_ARCH_ESP32
#include <Preferences.h>
Preferences progPrefs;
const int PROG_MAX_BYTES = 4096;
const int PROG_MAX_LINES = 128;
#else
#include <EEPROM.h>
const int PROG_MAX_BYTES = 400;
const int PROG_MAX_LINES = 64;
#endif

String progText = "";
#ifdef ARDUINO_ARCH_ESP32
uint16_t progOffsets[128];
#else
uint16_t progOffsets[64];
#endif
int progLineCount = 0;
bool progRunning = false;
int progPc = 0;
unsigned long progWaitUntil = 0;
struct ProgLoop {
  int startPc;
  long remaining; // -1이면 무한반복
};
ProgLoop progLoops[8];
int progLoopDepth = 0;
bool progReceiving = false;
String progIncoming = "";
int progIncomingLines = 0;

void progIndex() {
  progLineCount = 0;
  if (progText.length() == 0) return;
  progOffsets[progLineCount++] = 0;
  for (unsigned int i = 0; i < progText.length() && progLineCount < PROG_MAX_LINES; i++) {
    if (progText[i] == '\n') progOffsets[progLineCount++] = i + 1;
  }
}

String progLine(int index) {
  if (index < 0 || index >= progLineCount) return "";
  int start = progOffsets[index];
  int end = progText.indexOf('\n', start);
  return end < 0 ? progText.substring(start) : progText.substring(start, end);
}

void progSave() {
#ifdef ARDUINO_ARCH_ESP32
  progPrefs.begin("sejonglab", false);
  progPrefs.putString("program", progText);
  progPrefs.end();
#else
  // EEPROM 앞부분: 길이 2바이트(리틀엔디언) + 프로그램 텍스트
  int length = min((int)progText.length(), PROG_MAX_BYTES);
  EEPROM.write(0, length & 0xFF);
  EEPROM.write(1, (length >> 8) & 0xFF);
  for (int i = 0; i < length; i++) EEPROM.write(2 + i, progText[i]);
#endif
}

void progLoad() {
#ifdef ARDUINO_ARCH_ESP32
  progPrefs.begin("sejonglab", true);
  progText = progPrefs.getString("program", "");
  progPrefs.end();
#else
  int length = EEPROM.read(0) | (EEPROM.read(1) << 8);
  if (length < 0 || length > PROG_MAX_BYTES) length = 0;
  progText = "";
  for (int i = 0; i < length; i++) progText += (char)EEPROM.read(2 + i);
#endif
  progIndex();
}

void progStart() {
  if (progLineCount == 0) return;
  progPc = 0;
  progLoopDepth = 0;
  progWaitUntil = 0;
  progRunning = true;
}

void progStop() {
  progRunning = false;
}

// 센서식 평가. 플랫폼 block-program.js의 sensorExpr와 짝을 이룹니다.
float progEvalSensor(const String &expr) {
  if (expr.startsWith("AREAD:")) {
#ifdef ARDUINO_ARCH_ESP32
    return analogRead(constrain(expr.substring(6).toInt(), 0, 21));
#else
    return analogRead(A0 + constrain(expr.substring(6).toInt(), 0, 5));
#endif
  }
  if (expr.startsWith("BUTTON:")) {
    int pin = expr.substring(7).toInt();
    pinMode(pin, INPUT_PULLUP);
    return digitalRead(pin) == LOW ? 1 : 0;
  }
  if (expr == "ULTRA") {
#ifdef ARDUINO_ARCH_ESP32
    return -1;
#else
    digitalWrite(ultraTrig, LOW); delayMicroseconds(2);
    digitalWrite(ultraTrig, HIGH); delayMicroseconds(10);
    digitalWrite(ultraTrig, LOW);
    long duration = pulseIn(ultraEcho, HIGH, 30000);
    return duration == 0 ? -1 : duration / 58;
#endif
  }
#ifdef SEJONG_HAS_DHT
  if (expr.startsWith("DHT_TEMP:") || expr.startsWith("DHT_HUMI:")) {
    DHT dht(expr.substring(9).toInt(), DHT_TYPE);
    dht.begin();
    float value = expr.startsWith("DHT_TEMP:") ? dht.readTemperature() : dht.readHumidity();
    return isnan(value) ? 0 : value;
  }
#endif
  if (expr.startsWith("ESP32_AREAD:")) return analogRead(expr.substring(12).toInt());
  if (expr.startsWith("ESP32_DREAD:")) {
    return digitalRead(expr.substring(12).toInt()) == HIGH ? 1 : 0;
  }
  if (expr.startsWith("ESP32_BUTTON:")) {
#ifdef ARDUINO_ARCH_ESP32
#ifdef SEJONG_K10
    return k10ButtonPressed(expr.substring(13)) ? 1 : 0;
#elif defined(SEJONG_XIAO_SENSE)
    if (expr.substring(13) == "B") return 0; // 버튼 B 없음
    pinMode(BUTTON_A_PIN, INPUT_PULLUP);
    return digitalRead(BUTTON_A_PIN) == LOW ? 1 : 0;
#else
    int pin = expr.substring(13) == "B" ? BUTTON_B_PIN : BUTTON_A_PIN;
    pinMode(pin, INPUT_PULLUP);
    return digitalRead(pin) == LOW ? 1 : 0;
#endif
#else
    return 0;
#endif
  }
  if (expr == "ESP32_TEMP") {
#ifdef SEJONG_K10
    float tempC, humi;
    return k10ReadTempHumi(tempC, humi) ? tempC : temperatureRead();
#elif defined(ARDUINO_ARCH_ESP32)
    return temperatureRead();
#else
    return 0;
#endif
  }
#ifdef SEJONG_K10
  if (expr == "ESP32_LIGHT") return k10ReadLight();
  if (expr.startsWith("ESP32_ACCEL:")) {
    float ax, ay, az;
    if (!k10ReadAccel(ax, ay, az)) return 0;
    String axis = expr.substring(12);
    return axis == "Y" ? ay : (axis == "Z" ? az : ax);
  }
#else
  if (expr == "ESP32_LIGHT" || expr.startsWith("ESP32_ACCEL:")) return 0;
#endif
  if (expr == "ESP32_SOUND_LEVEL") {
#ifdef SEJONG_XIAO_SENSE
    return xiaoSoundLevel();
#else
    return 0;
#endif
  }
  if (expr == "ESP32_MILLIS") return millis();
  if (expr == "ESP32_LED_BRIGHT") {
#ifdef ARDUINO_ARCH_ESP32
    return ledBrightness;
#else
    return 0;
#endif
  }
  if (expr.startsWith("HL_")) {
    // 허스키렌즈 결과는 새로 요청한 뒤 캐시에서 계산합니다.
    if (!hlRequest(0x20)) return 0;
    if (expr == "HL_LEARNED_COUNT") return hlLearnedCount;
    if (expr.startsWith("HL_TOTAL:")) {
      uint8_t type = hlTypeCommand(expr.substring(9));
      int count = 0;
      for (int i = 0; i < hlCount; i++) if (hlResults[i].command == type) count++;
      return count;
    }
    if (expr.startsWith("HL_ON_SCREEN:")) {
      uint8_t type = hlTypeCommand(expr.substring(13));
      for (int i = 0; i < hlCount; i++) if (hlResults[i].command == type) return 1;
      return 0;
    }
    if (expr.startsWith("HL_ID_ON_SCREEN:") || expr.startsWith("HL_ID_TOTAL:")) {
      int colon = expr.indexOf(':', 16);
      int id = expr.substring(16, colon).toInt();
      uint8_t type = hlTypeCommand(expr.substring(colon + 1));
      int count = 0;
      for (int i = 0; i < hlCount; i++) {
        if (hlResults[i].command == type && hlResults[i].v[4] == id) count++;
      }
      return expr.startsWith("HL_ID_TOTAL:") ? count : (count > 0 ? 1 : 0);
    }
    return 0;
  }
  return 0;
}

bool progEvalCondition(const String &cond) {
  // 형식: <센서식>:<비교연산자>:<값> (센서식에 콜론이 있을 수 있어 뒤에서 분리)
  int lastColon = cond.lastIndexOf(':');
  int opColon = cond.lastIndexOf(':', lastColon - 1);
  if (lastColon < 0 || opColon < 0) return false;
  String expr = cond.substring(0, opColon);
  String op = cond.substring(opColon + 1, lastColon);
  float value = cond.substring(lastColon + 1).toFloat();
  float actual = progEvalSensor(expr);
  if (op == ">") return actual > value;
  if (op == "<") return actual < value;
  if (op == ">=") return actual >= value;
  if (op == "<=") return actual <= value;
  if (op == "!=") return actual != value;
  return actual == value;
}

// 현재 위치의 IF/반복 블록 끝(ELSE 또는 END)을 찾아 그 위치를 돌려줍니다.
int progFindBlockEnd(int fromPc, bool stopAtElse) {
  int depth = 0;
  for (int pc = fromPc + 1; pc < progLineCount; pc++) {
    String line = progLine(pc);
    if (line.startsWith("REPEAT:") || line == "FOREVER" || line.startsWith("IF:")) {
      depth++;
    } else if (line == "END") {
      if (depth == 0) return pc;
      depth--;
    } else if (line == "ELSE" && depth == 0 && stopAtElse) {
      return pc;
    }
  }
  return progLineCount;
}

void progTick() {
  if (!progRunning) return;
  if (millis() < progWaitUntil) return;
  // 한 번에 최대 50개 명령까지 실행해 시리얼 수신을 막지 않습니다.
  for (int step = 0; step < 50 && progRunning; step++) {
    if (progPc >= progLineCount) {
      progRunning = false;
      Serial.println(F("OK:PROG_DONE"));
      return;
    }
    String line = progLine(progPc);
    if (line.startsWith("CMD:")) {
      String command = line.substring(4);
      if (!command.startsWith("PROG_")) handleLine(command);
      progPc++;
    } else if (line.startsWith("WAIT:")) {
      progWaitUntil = millis() + line.substring(5).toInt();
      progPc++;
      return;
    } else if (line.startsWith("REPEAT:") || line == "FOREVER") {
      long times = line == "FOREVER" ? -1 : line.substring(7).toInt();
      if (times == 0) {
        progPc = progFindBlockEnd(progPc, false) + 1;
      } else if (progLoopDepth < 8) {
        progLoops[progLoopDepth++] = {progPc, times};
        progPc++;
      } else {
        progPc++;
      }
    } else if (line == "END") {
      if (progLoopDepth > 0) {
        ProgLoop &loop = progLoops[progLoopDepth - 1];
        if (loop.remaining < 0) {
          progPc = loop.startPc + 1;
        } else if (--loop.remaining > 0) {
          progPc = loop.startPc + 1;
        } else {
          progLoopDepth--;
          progPc++;
        }
      } else {
        progPc++;
      }
    } else if (line == "BREAK") {
      int end = progFindBlockEnd(progPc, false);
      if (progLoopDepth > 0) progLoopDepth--;
      progPc = end + 1;
    } else if (line.startsWith("IF:")) {
      if (progEvalCondition(line.substring(3))) {
        progPc++;
      } else {
        progPc = progFindBlockEnd(progPc, true) + 1;
      }
    } else if (line == "ELSE") {
      progPc = progFindBlockEnd(progPc, false) + 1;
    } else if (line.startsWith("UNTIL:")) {
      if (progEvalCondition(line.substring(6))) {
        progPc++;
      } else {
        progWaitUntil = millis() + 50;
        return;
      }
    } else {
      progPc++;
    }
  }
}

bool handleProgramCommand(const String &line) {
  if (line.startsWith("PROG_BEGIN:")) {
    progStop();
    progReceiving = true;
    progIncoming = "";
    progText = ""; // 수신 버퍼로 재사용 (우노 메모리 절약)
    progIncomingLines = fieldInt(line, 0);
    Serial.println(F("OK:PROG_BEGIN"));
    return true;
  }
  if (line.startsWith("PROG_LINE:")) {
    if (progReceiving) {
      String text = fieldRest(line, 0);
      if (progIncoming.length() > 0) progIncoming += "\n";
      progIncoming += text;
    }
    return true;
  }
  if (line == "PROG_END") {
    progReceiving = false;
    progText = progIncoming;
    if ((int)progText.length() > PROG_MAX_BYTES) {
      progText = progText.substring(0, PROG_MAX_BYTES);
    }
    progIncoming = "";
    progIndex();
    progSave();
    Serial.print(F("SENSOR:PROG_SAVED:"));
    Serial.println((int)progText.length());
    progStart();
    return true;
  }
  if (line == "PROG_RUN") {
    progStart();
    Serial.println(F("OK:PROG_RUN"));
    return true;
  }
  if (line == "PROG_STOP") {
    progStop();
    Serial.println(F("OK:PROG_STOP"));
    return true;
  }
  if (line == "PROG_CLEAR") {
    progStop();
    progText = "";
    progIndex();
    progSave();
    Serial.println(F("OK:PROG_CLEAR"));
    return true;
  }
  if (line == "PROG_INFO") {
    Serial.print(F("SENSOR:PROG_LINES:"));
    Serial.println(progLineCount);
    return true;
  }
  return false;
}

void handleLine(String line) {
  line.trim();
  if (line.length() == 0) return;
  if (handleProgramCommand(line)) return;

  if (line.startsWith("ESP32_SERIAL_WRITE:")) {
    String port = fieldText(line, 0);
    int newline = fieldInt(line, 2);
    String text = fieldRest(line, 2);
    if (port == "serial1") {
      if (newline) serial1Port.println(text); else serial1Port.print(text);
    } else {
      if (newline) Serial.println(text); else Serial.print(text);
    }
  } else if (line.startsWith("ESP32_SERIAL_AVAIL:")) {
    String port = fieldText(line, 0);
    int avail = port == "serial1" ? serial1Port.available() : 0;
    Serial.print(F("SENSOR:ESP32_SERIAL_AVAIL_")); Serial.print(port);
    Serial.print(F(":")); Serial.println(avail > 0 ? 1 : 0);
  } else if (line.startsWith("ESP32_SERIAL_READ_INT:")) {
    String port = fieldText(line, 0);
    long value = 0;
    if (port == "serial1" && serial1Port.available()) value = serial1Port.parseInt();
    Serial.print(F("SENSOR:ESP32_SERIAL_INT_")); Serial.print(port);
    Serial.print(F(":")); Serial.println(value);
  } else if (line.startsWith("ESP32_SERIAL_READ:")) {
    String port = fieldText(line, 0);
    String data = "";
    if (port == "serial1") {
      while (serial1Port.available()) data += (char)serial1Port.read();
      data.trim();
    }
    Serial.print(F("VALUE:ESP32_SERIAL_DATA_")); Serial.print(port);
    Serial.print(F(":")); Serial.println(data);
  } else if (line.startsWith("ESP32_SERIAL0_BAUD:")) {
    // USB CDC에서는 보드레이트가 사실상 무시됩니다. 확인 응답만 보냅니다.
    Serial.println(F("OK:ESP32_SERIAL0_BAUD"));
  } else if (line.startsWith("ESP32_SERIAL1:")) {
    serial1Port.begin(fieldInt(line, 2), SERIAL_8N1, fieldInt(line, 0), fieldInt(line, 1));
    Serial.println(F("OK:ESP32_SERIAL1"));
  } else if (line.startsWith("ESP32_PIN_MODE:")) {
    int pin = constrain(fieldInt(line, 0), 0, 21);
    String mode = fieldText(line, 1);
    if (mode == "OUTPUT") pinMode(pin, OUTPUT);
    else if (mode == "INPUT_PULLUP") pinMode(pin, INPUT_PULLUP);
    else if (mode == "INPUT_PULLDOWN") pinMode(pin, INPUT_PULLDOWN);
    else pinMode(pin, INPUT);
    Serial.println(F("OK:ESP32_PIN_MODE"));
  } else if (line.startsWith("ESP32_DREAD:")) {
    int pin = constrain(fieldInt(line, 0), 0, 21);
    Serial.print(F("SENSOR:ESP32_DREAD_")); Serial.print(pin);
    Serial.print(F(":")); Serial.println(digitalRead(pin) == HIGH ? 1 : 0);
  } else if (line.startsWith("ESP32_AREAD:")) {
    int pin = constrain(fieldInt(line, 0), 0, 21);
    Serial.print(F("SENSOR:ESP32_AREAD_")); Serial.print(pin);
    Serial.print(F(":")); Serial.println(analogRead(pin));
  } else if (line.startsWith("ESP32_DWRITE:")) {
    int pin = constrain(fieldInt(line, 0), 0, 21);
    pinMode(pin, OUTPUT);
    digitalWrite(pin, fieldInt(line, 1) ? HIGH : LOW);
    Serial.println(F("OK:ESP32_DWRITE"));
  } else if (line.startsWith("ESP32_PWM:")) {
    int pin = constrain(fieldInt(line, 0), 0, 21);
    int value = constrain(fieldInt(line, 1), 0, 1023);
    ledcAttach(pin, 5000, 10);
    ledcWrite(pin, value);
    Serial.println(F("OK:ESP32_PWM"));
  } else if (line == "ESP32_MILLIS") {
    Serial.print(F("SENSOR:ESP32_MILLIS:")); Serial.println(millis());
  } else if (line == "ESP32_MAC") {
    Serial.print(F("VALUE:ESP32_MAC:")); Serial.println(WiFi.macAddress());
  } else if (line.startsWith("ESP32_BUTTON:")) {
    String btn = fieldText(line, 0);
#ifdef SEJONG_K10
    bool pressed = k10ButtonPressed(btn);
#elif defined(SEJONG_XIAO_SENSE)
    pinMode(BUTTON_A_PIN, INPUT_PULLUP);
    bool pressed = btn != "B" && digitalRead(BUTTON_A_PIN) == LOW;
#else
    int pin = btn == "B" ? BUTTON_B_PIN : BUTTON_A_PIN;
    pinMode(pin, INPUT_PULLUP);
    bool pressed = digitalRead(pin) == LOW;
#endif
    Serial.print(F("SENSOR:ESP32_BUTTON_")); Serial.print(btn);
    Serial.print(F(":")); Serial.println(pressed ? 1 : 0);
  } else if (line.startsWith("ESP32_TEMP:")) {
#ifdef SEJONG_K10
    float tempC, humi;
    if (!k10ReadTempHumi(tempC, humi)) tempC = temperatureRead();
#else
    float tempC = temperatureRead();
#endif
    float value = fieldText(line, 0) == "F" ? tempC * 9.0 / 5.0 + 32.0 : tempC;
    Serial.print(F("SENSOR:ESP32_TEMP_")); Serial.print(fieldText(line, 0));
    Serial.print(F(":")); Serial.println(value);
  } else if (line == "ESP32_LIGHT") {
#ifdef SEJONG_K10
    Serial.print(F("SENSOR:ESP32_LIGHT:")); Serial.println(k10ReadLight());
#else
    // 주변광 센서가 없는 일반 보드에서는 0을 응답합니다.
    Serial.println(F("SENSOR:ESP32_LIGHT:0"));
#endif
  } else if (line == "ESP32_SOUND_LEVEL") {
#ifdef SEJONG_XIAO_SENSE
    Serial.print(F("SENSOR:ESP32_SOUND_LEVEL:")); Serial.println(xiaoSoundLevel());
#else
    // 마이크가 없는 보드에서는 0을 응답합니다.
    Serial.println(F("SENSOR:ESP32_SOUND_LEVEL:0"));
#endif
  } else if (line.startsWith("ESP32_ACCEL:")) {
    String axis = fieldText(line, 0);
    float value = 0;
#ifdef SEJONG_K10
    float ax, ay, az;
    if (k10ReadAccel(ax, ay, az)) value = axis == "Y" ? ay : (axis == "Z" ? az : ax);
#endif
    Serial.print(F("SENSOR:ESP32_ACCEL_")); Serial.print(axis);
    Serial.print(F(":")); Serial.println((long)value);
  } else if (line.startsWith("ESP32_GESTURE:")) {
    String pose = fieldText(line, 0);
    int matched = 0;
#ifdef SEJONG_K10
    float ax, ay, az;
    if (k10ReadAccel(ax, ay, az)) {
      float magnitude = sqrt(ax * ax + ay * ay + az * az);
      if (pose == "앞으로 기울임") matched = ay < -400;
      else if (pose == "뒤로 기울임") matched = ay > 400;
      else if (pose == "왼쪽 기울임") matched = ax < -400;
      else if (pose == "오른쪽 기울임") matched = ax > 400;
      else if (pose == "흔들림") matched = magnitude > 1600;
      else if (pose == "자유낙하") matched = magnitude < 300;
    }
#endif
    Serial.print(F("SENSOR:ESP32_GESTURE_")); Serial.print(pose);
    Serial.print(F(":")); Serial.println(matched);
  } else if (line.startsWith("ESP32_LED_ON:")) {
    String index = fieldText(line, 0);
    uint32_t c = parseColor(fieldText(line, 1));
    if (index == "전체") {
      for (int i = 0; i < LED_COUNT; i++) ledColors[i] = c;
    } else {
      ledColors[constrain(index.toInt(), 0, LED_COUNT - 1)] = c;
    }
    showLeds();
    Serial.println(F("OK:ESP32_LED_ON"));
  } else if (line.startsWith("ESP32_LED_OFF:")) {
    String index = fieldText(line, 0);
    if (index == "전체") {
      for (int i = 0; i < LED_COUNT; i++) ledColors[i] = 0;
    } else {
      ledColors[constrain(index.toInt(), 0, LED_COUNT - 1)] = 0;
    }
    showLeds();
    Serial.println(F("OK:ESP32_LED_OFF"));
  } else if (line.startsWith("ESP32_LED_BRIGHT:")) {
    ledBrightness = constrain(fieldInt(line, 0), 0, 9);
    showLeds();
    Serial.println(F("OK:ESP32_LED_BRIGHT"));
  } else if (line == "ESP32_LED_BRIGHT_READ") {
    Serial.print(F("SENSOR:ESP32_LED_BRIGHT:")); Serial.println(ledBrightness);
  } else if (line.startsWith("HL_")) {
    handleHuskyLens(line);
  } else if (line == "PY_BEGIN") {
    Serial.println(F("OK:PY_BEGIN"));
  } else if (line.startsWith("PY:")) {
    // MicroPython이 아닌 펌웨어에서는 print("...") 줄만 되돌려 전송 확인
    String code = fieldRest(line, 0);
    code.trim();
    if (code.startsWith("print(")) {
      int first = code.indexOf('"');
      int last = code.lastIndexOf('"');
      if (first >= 0 && last > first) Serial.println(code.substring(first + 1, last));
    }
    Serial.println(F("OK:PY"));
  } else if (line == "PY_END") {
    Serial.println(F("OK:PY_END"));
  } else if (isScreenCommand(line)) {
#ifdef SEJONG_K10
    if (!handleK10Screen(line)) unsupported(line);
#elif defined(SEJONG_S3CAM) || defined(SEJONG_XIAO_SENSE)
    if (!handleS3Cam(line)) unsupported(line);
#else
    unsupported(line);
#endif
  } else if (isAiAudioCommand(line)) {
#ifdef SEJONG_K10
    if (handleK10Audio(line)) return;
#endif
    // 카메라/AI/오디오/음성은 보드별 하드웨어와 라이브러리가 필요합니다.
    // 센서형 요청은 0/빈 값으로 응답해 블록이 멈추지 않게 합니다.
    if (line.startsWith("ESP32_AI_DETECTED:")) {
      Serial.print(F("SENSOR:ESP32_AI_DETECTED_")); Serial.print(fieldText(line, 0));
      Serial.println(F(":0"));
    } else if (line.startsWith("ESP32_FACE_ATTR:")) {
      Serial.print(F("SENSOR:ESP32_FACE_ATTR_")); Serial.print(fieldText(line, 0));
      Serial.println(F(":0"));
    } else if (line.startsWith("ESP32_PET_ATTR:")) {
      Serial.print(F("SENSOR:ESP32_PET_ATTR_")); Serial.print(fieldText(line, 0));
      Serial.println(F(":0"));
    } else if (line == "ESP32_FACE_DONE") {
      Serial.println(F("SENSOR:ESP32_FACE_DONE:0"));
    } else if (line == "ESP32_FACE_ID") {
      Serial.println(F("SENSOR:ESP32_FACE_ID:-1"));
    } else if (line == "ESP32_QR_READ") {
      Serial.println(F("VALUE:ESP32_QR:"));
    } else if (line.startsWith("ESP32_SPEECH_DETECTED:")) {
      Serial.print(F("SENSOR:ESP32_SPEECH_DETECTED_")); Serial.print(fieldInt(line, 0));
      Serial.println(F(":0"));
    } else if (line == "ESP32_SPEECH_AWAKE") {
      Serial.println(F("SENSOR:ESP32_SPEECH_AWAKE:0"));
    } else {
      unsupported(line);
    }
  } else {
    Serial.print(F("UNKNOWN:")); Serial.println(line);
  }
}

void setup() {
  Serial.begin(115200);
#ifdef SEJONG_K10
  k10InitHardware();
  k10EnsureScreen();
  k10Tft.setTextSize(2);
  k10Tft.setTextColor(0xFFFF, k10BgColor);
  k10Tft.setCursor(10, 10);
  k10Tft.print("SEJONGLAB K10");
#else
  pinMode(BUTTON_A_PIN, INPUT_PULLUP);
#ifndef SEJONG_XIAO_SENSE
  pinMode(BUTTON_B_PIN, INPUT_PULLUP);
#endif
#endif
#ifdef SEJONG_XIAO_SENSE
  showLeds(); // 내장 LED 끈 상태로 시작
#elif defined(SEJONG_HAS_NEOPIXEL)
  ledStrip.begin();
  showLeds();
#endif
  delay(500);
  Serial.println(F("READY"));
  progLoad();
  progStart();
}

void loop() {
  progTick();
  if (Serial.available()) {
    handleLine(Serial.readStringUntil('\n'));
  }
#ifdef SEJONG_K10
  bool a = k10ButtonPressed("A");
  bool b = k10ButtonPressed("B");
#else
  bool a = digitalRead(BUTTON_A_PIN) == LOW;
#ifdef SEJONG_XIAO_SENSE
  bool b = false; // 버튼 B 없음(GPIO14는 카메라 Y6)
#else
  bool b = digitalRead(BUTTON_B_PIN) == LOW;
#endif
#endif
  if (a != lastButtonA) {
    lastButtonA = a;
    Serial.print(F("EVENT:BUTTON_A:")); Serial.println(a ? 1 : 0);
  }
  if (b != lastButtonB) {
    lastButtonB = b;
    Serial.print(F("EVENT:BUTTON_B:")); Serial.println(b ? 1 : 0);
  }
}
