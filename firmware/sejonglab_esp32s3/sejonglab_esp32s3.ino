// 세종랩 ESP32-S3 펌웨어 (일반 ESP32-S3-WROOM-1 개발보드 / UNIHIKER K10 /
// ESP32-S3 카메라 보드 / XIAO ESP32S3 Sense)
// 보드별 빌드는 firmware/ 아래 각 스케치가 SEJONG_K10, SEJONG_S3CAM,
// SEJONG_XIAO_SENSE 중 하나를 정의하고 이 파일을 포함합니다.
// K10에서는 화면·RGB LED·버튼·온습도/조도/가속도 센서·스피커 음표/음악이,
// 카메라 보드와 XIAO Sense에서는 카메라 프레임 캡처가 실제로 동작합니다.
// XIAO Sense에서는 PDM 마이크 소리 레벨과 내장 LED도 동작합니다.
// K10에서는 카메라 표시/사진 저장, TF 카드(BMP/JPEG/WAV), 동작 감지도 동작합니다.
// 얼굴/QR AI·음성 인식/합성은 모델/디코더가 없어 UNSUPPORTED 응답.
// 세종랩 플랫폼 '세종랩 ESP32-S3' 확장과 시리얼 패널이 사용하는 프로토콜을 구현합니다.
// 통신: USB 시리얼 115200 baud, 명령은 줄바꿈으로 종료.
// 응답: SENSOR:<키>:<숫자> / VALUE:<키>:<문자열> / EVENT:<키>:<값> / UNSUPPORTED:<명령>
//
// 기본 동작(추가 하드웨어/라이브러리 없이):
//   핀 모드/디지털·아날로그 읽기/디지털·PWM 출력, 시스템 시간, MAC 주소,
//   serial1(Rx/Tx 핀 지정), 버튼 A/B(기본 GPIO0/GPIO14, INPUT_PULLUP, 누르면 1),
//   내장 LED(기본 GPIO48 WS2812, 색상/밝기),
//   온도(내장 온도센서), 주변광/가속도(센서 없으면 0 응답),
//   텍스트 코딩 Python 전송(PY_BEGIN/PY:/PY_END, print() 줄 되돌려주기)
//
// 일반 보드에서 하드웨어가 없는 기능은 UNSUPPORTED:<명령> 을 응답합니다.
// UNIHIKER K10 빌드(SEJONG_K10) 필요 라이브러리:
//   Adafruit ILI9341, Adafruit GFX Library, QRCode
// K10 핀맵(공식 회로도 DFR0992 Rev V1.0 대조 완료, 2026-12-28):
//   LCD ILI9341 240x320 SPI: SCLK=12 MOSI=21 DC=13 CS=14 (MISO 미연결,
//   리셋은 RC 회로). 백라이트는 XL9535(I2C 0x20) P0.0이 트랜지스터 구동.
//   XL9535: P0.0=백라이트, P0.1=카메라 리셋, P0.2=버튼 B(P11), P1.4=버튼 A(P5),
//   P1.7=녹색 사용자 LED. 확장핀 P2~P15도 XL9535 경유(아래 매핑표 참조).
//   RGB LED WS2812 x3: GPIO46, 전원 3V3 / I2C SDA=47 SCL=48
//   AHT20 온습도 0x38, LTR-303ALS 조도 0x29, SC7A20H 가속도 0x19,
//   ES7243E 마이크 ADC 0x11 (AD0=3V3, AD1=GND, AD2=풀다운)
//   스피커 NS4168 I2S: BCLK=0 LRCLK=38 SDATA(DOUT)=45. CTRL 핀이 3V3에
//   고정돼 오른쪽 채널만 재생(앰프 인에이블/게인 핀 없음).
//   마이크 ES7243E: MCLK=3, SDOUT(DIN)=39, BCLK/LRCLK는 스피커와 공유.
//   카메라 GC2145 DVP: D2=8 D3=10 D4=11 D5=9 D6=18 D7=16 D8=15 D9=6,
//   XCLK=7 PCLK=17 VSYNC=4 HREF=5, 리셋=XL9535 P0.1, PWDN=GND 고정,
//   전원 2.8V/1.8V 레귤레이터 상시 ON(인에이블 핀 없음).
//   TF카드 SPI3: SCLK=44 MOSI=42 MISO=41 CS=40 (폰트칩과 버스 공유,
//   폰트칩 CS는 CS3 반전 신호라 카드 선택 시 자동 해제됨).
//   확장 포트: P0=GPIO1, P1=GPIO2, P19=SCL(48), P20=SDA(47) 직접 연결,
//   P2~P15는 XL9535 경유. 전원 인에이블 핀은 회로도상 없음.
// XIAO ESP32S3 Sense 빌드(SEJONG_XIAO_SENSE) 핀맵(Seeed 공식 위키 기준):
//   카메라 OV2640: XCLK=10 SIOD=40 SIOC=39 VSYNC=38 HREF=47 PCLK=13
//   Y2~Y9=15,17,18,16,14,12,11,48, PWDN/RESET 없음
//   PDM 마이크: CLK=42 DATA=41 / 내장 LED GPIO21(액티브 로우, SD CS와 공유)
//   microSD: CS=21 SCK=7 MISO=8 MOSI=9 (TF 저장 아직 미지원)
// 설치: Arduino IDE > 스케치 > 라이브러리 포함하기 > 라이브러리 관리에서 검색 후 설치.
// 보드 설정: ESP32S3 Dev Module, USB CDC On Boot: Enabled.

#include <WiFi.h>
#include <Preferences.h>
#include <driver/gpio.h>
#include <driver/rmt_tx.h>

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
#else
  // WS2812 신호는 RMT 하드웨어로 만듭니다. 비트뱅 방식은 함수 호출
  // 오버헤드만큼 펄스가 길어져 타이밍 규격을 벗어날 수 있었습니다.
  // GRB 순서, 10MHz RMT 클록(1틱=0.1us): 1비트=높음 0.8/낮음 0.45us,
  // 0비트=높음 0.4/낮음 0.85us (WS2812B 규격 중앙값).
  static rmt_channel_handle_t rmtChan = nullptr;
  static rmt_encoder_handle_t rmtEncoder = nullptr;
  if (!rmtChan) {
    rmt_tx_channel_config_t chanCfg = {};
    chanCfg.gpio_num = (gpio_num_t)LED_PIN;
    chanCfg.clk_src = RMT_CLK_SRC_DEFAULT;
    chanCfg.resolution_hz = 10000000;
    chanCfg.mem_block_symbols = 64;
    chanCfg.trans_queue_depth = 4;
    if (rmt_new_tx_channel(&chanCfg, &rmtChan) != ESP_OK) return;
    rmt_bytes_encoder_config_t encCfg = {};
    encCfg.bit0.level0 = 1; encCfg.bit0.duration0 = 4;
    encCfg.bit0.level1 = 0; encCfg.bit0.duration1 = 9;
    encCfg.bit1.level0 = 1; encCfg.bit1.duration0 = 8;
    encCfg.bit1.level1 = 0; encCfg.bit1.duration1 = 5;
    encCfg.flags.msb_first = 1;
    if (rmt_new_bytes_encoder(&encCfg, &rmtEncoder) != ESP_OK) return;
    if (rmt_enable(rmtChan) != ESP_OK) return;
  }
  const uint32_t scale = map(ledBrightness, 0, 9, 0, 255);
  uint8_t bytes[LED_COUNT * 3];
  for (int i = 0; i < LED_COUNT; i++) {
    bytes[i * 3 + 0] = (uint8_t)(((ledColors[i] >> 8) & 0xFF) * scale / 255);  // G
    bytes[i * 3 + 1] = (uint8_t)(((ledColors[i] >> 16) & 0xFF) * scale / 255); // R
    bytes[i * 3 + 2] = (uint8_t)((ledColors[i] & 0xFF) * scale / 255);         // B
  }
  rmt_transmit_config_t txCfg = {};
  txCfg.loop_count = 0;
  if (rmt_transmit(rmtChan, rmtEncoder, bytes, sizeof(bytes), &txCfg) == ESP_OK) {
    rmt_tx_wait_all_done(rmtChan, 100);
  }
  delayMicroseconds(300); // 래치(리셋) 구간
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

// 확장 포트 핀(P0~P21) 매핑 (회로도 micro:bit 엣지 커넥터 기준).
// P0=GPIO1, P1=GPIO2, P19=SCL(GPIO48), P20=SDA(GPIO47)은 직접 연결이고,
// P2~P15는 XL9535를 거칩니다. P7/P16~P18/P21은 연결이 없습니다.
// 반환값: 직접 GPIO면 그 번호, XL9535 경유면 -1, 미연결이면 -2.
int k10PinGpio(int pin) {
  if (pin == 0) return 1;
  if (pin == 1) return 2;
  if (pin == 19) return 48;
  if (pin == 20) return 47;
  return (pin >= 2 && pin <= 15) ? -1 : -2;
}

// XL9535 포트/비트: {포트(0/1), 비트} (P2=P0.7, P3=P1.6, P4=P1.5,
// P5=P1.4, P6=P1.3, P8=P1.0, P9=P1.1, P10=P1.2, P11=P0.2, P12=P0.3,
// P13=P0.4, P14=P0.5, P15=P0.6, P7 없음)
bool k10PinXl(int pin, uint8_t &port, uint8_t &bit) {
  static const int8_t map[16][2] = {
    {-1, -1}, {-1, -1}, {0, 7}, {1, 6}, {1, 5}, {1, 4}, {1, 3}, {-1, -1},
    {1, 0}, {1, 1}, {1, 2}, {0, 2}, {0, 3}, {0, 4}, {0, 5}, {0, 6}};
  if (pin < 2 || pin > 15 || map[pin][0] < 0) return false;
  port = map[pin][0];
  bit = map[pin][1];
  return true;
}

void k10PinMode(int pin, const String &mode) {
  int gpio = k10PinGpio(pin);
  if (gpio >= 0) {
    if (mode == "OUTPUT") pinMode(gpio, OUTPUT);
    else if (mode == "INPUT_PULLUP") pinMode(gpio, INPUT_PULLUP);
    else if (mode == "INPUT_PULLDOWN") pinMode(gpio, INPUT_PULLDOWN);
    else pinMode(gpio, INPUT);
    return;
  }
  uint8_t port, bit;
  if (!k10PinXl(pin, port, bit)) return;
  uint8_t cfg = k10XlRead(0x06 + port);
  if (mode == "OUTPUT") cfg &= ~(1 << bit);
  else cfg |= (1 << bit); // XL9535는 내부 풀업/풀다운 없음
  k10XlWrite(0x06 + port, cfg);
}

int k10PinRead(int pin) {
  int gpio = k10PinGpio(pin);
  if (gpio >= 0) return digitalRead(gpio) == HIGH ? 1 : 0;
  uint8_t port, bit;
  if (!k10PinXl(pin, port, bit)) return 0;
  return (k10XlRead(0x00 + port) >> bit) & 1;
}

void k10PinWrite(int pin, int value) {
  int gpio = k10PinGpio(pin);
  if (gpio >= 0) {
    pinMode(gpio, OUTPUT);
    digitalWrite(gpio, value ? HIGH : LOW);
    return;
  }
  uint8_t port, bit;
  if (!k10PinXl(pin, port, bit)) return;
  k10PinMode(pin, "OUTPUT");
  uint8_t out = k10XlRead(0x02 + port);
  if (value) out |= (1 << bit); else out &= ~(1 << bit);
  k10XlWrite(0x02 + port, out);
}

bool k10ButtonPressed(const String &btn) {
  // 버튼 A: XL9535 P1.4, 버튼 B: P0.2 (눌리면 LOW)
  if (btn == "B") return (k10XlRead(0x00) & 0x04) == 0;
  return (k10XlRead(0x01) & 0x10) == 0;
}

void k10InitHardware() {
  Wire.begin(47, 48); // SDA=47, SCL=48 (회로도 P20/P19)
  // XL9535 초기화. 설정 레지스터는 1=입력, 0=출력입니다.
  // 회로도 할당: P0.0=백라이트, P0.1=카메라 리셋, P0.2=버튼 B(P11),
  // P1.4=버튼 A(P5), P1.7=녹색 사용자 LED. 나머지 비트는 확장핀 P2~P15.
  // (P1.7은 앰프 게인이 아닙니다. NS4168 CTRL은 3V3 고정입니다.)
  // 글리치 방지를 위해 출력값을 먼저 쓰고 방향을 설정합니다.
  k10XlWrite(0x02, 0x03); // 백라이트 켜기, 카메라 리셋 해제
  k10XlWrite(0x03, 0x80); // 녹색 사용자 LED 켜기
  k10XlWrite(0x06, 0xFC); // 포트0: P0.0/P0.1만 출력
  k10XlWrite(0x07, 0x7F); // 포트1: P1.7만 출력
  // SC7A20H 가속도: BDU(CTRL4)를 먼저 켜고 100Hz, ±2g, XYZ 활성화
  Wire.beginTransmission(0x19);
  Wire.write(0x23);
  Wire.write(0x88);
  Wire.endTransmission();
  delay(100);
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

// ES7243E 마이크 ADC(I2C 0x11) 초기화. 이 칩은 레지스터 설정 없이는
// I2S 데이터를 내보내지 않습니다. 시퀀스는 Espressif esp_codec_dev
// (Apache-2.0)의 ES7243E 드라이버 open+enable 순서를 따릅니다.
// MCLK(GPIO3)이 먼저 나가야 하므로 I2S 시작 뒤에 호출합니다.
void k10InitMicCodec() {
  static const uint8_t seq[][2] = {
    {0x01, 0x3A}, {0x00, 0x80}, {0xF9, 0x00}, {0x04, 0x02}, {0x04, 0x01},
    {0xF9, 0x01}, {0x00, 0x1E}, {0x01, 0x00}, {0x02, 0x00}, {0x03, 0x20},
    {0x04, 0x01}, {0x0D, 0x00}, {0x05, 0x00}, {0x06, 0x03}, {0x07, 0x00},
    {0x08, 0xFF}, {0x09, 0xCA}, {0x0A, 0x85}, {0x0B, 0x00}, {0x0E, 0xBF},
    {0x0F, 0x80}, {0x14, 0x0C}, {0x15, 0x0C}, {0x17, 0x02}, {0x18, 0x26},
    {0x19, 0x77}, {0x1A, 0xF4}, {0x1B, 0x66}, {0x1C, 0x44}, {0x1E, 0x00},
    {0x1F, 0x0C}, {0x20, 0x1A}, {0x21, 0x1A}, // PGA 게인 +30dB
    {0x00, 0x80}, {0x01, 0x3A}, {0x16, 0x3F}, {0x16, 0x00},
    // enable(슬레이브 모드)
    {0xF9, 0x00}, {0x04, 0x01}, {0x17, 0x01}, {0x20, 0x1A}, {0x21, 0x1A},
    {0x00, 0x80}, {0x01, 0x3A}, {0x16, 0x3F}, {0x16, 0x00}};
  for (const auto &reg : seq) {
    Wire.beginTransmission(0x11);
    Wire.write(reg[0]);
    Wire.write(reg[1]);
    Wire.endTransmission();
  }
}

void k10EnsureAudio() {
  if (k10AudioReady) return;
  // 회로도: NS4168 BCLK=GPIO0, LRCLK=GPIO38, SDATA=GPIO45, CTRL=3V3 고정
  // (오른쪽 채널 재생, 인에이블 핀 없음). ES7243E MCLK=GPIO3, SDOUT=GPIO39.
  k10I2s.setPins(0, 38, 45, 39, 3); // BCLK, LRCLK, DOUT, DIN, MCLK
  // NS4168은 CTRL 전압으로 정해진 한 채널만 재생합니다. 모노 모드는
  // 왼쪽 슬롯만 나가므로, 좌우 같은 샘플을 보내는 스테레오로 엽니다.
  k10AudioReady = k10I2s.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_16BIT,
                                 I2S_SLOT_MODE_STEREO);
  if (!k10AudioReady) {
    Serial.println(F("ERROR:AUDIO_INIT"));
    return;
  }
  k10InitMicCodec(); // MCLK가 나가는 상태에서 코덱 초기화
}

// 모노 샘플을 좌우 채널로 복제해 I2S로 보냅니다.
void k10WriteMono(const int16_t *samples, int count) {
  int16_t stereo[256];
  for (int done = 0; done < count;) {
    int chunk = min(128, count - done);
    for (int i = 0; i < chunk; i++) {
      stereo[i * 2] = samples[done + i];
      stereo[i * 2 + 1] = samples[done + i];
    }
    k10I2s.write((const uint8_t *)stereo, chunk * 2 * sizeof(int16_t));
    done += chunk;
  }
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
      buffer[i] = (int16_t)(sin(phase) * 12000 * fade);
    }
    k10WriteMono(buffer, chunk);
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

// ---- UNIHIKER K10 카메라(GC2145) / TF 카드 / 동작 감지 ----
// 카메라 핀(공식 회로도 DFR0992 V1.0): 센서 D2~D9가 esp_camera의
// pin_d0~pin_d7에 대응합니다.
//   D2=8 D3=10 D4=11 D5=9 D6=18 D7=16 D8=15 D9=6
//   XCLK=7 PCLK=17 VSYNC=4 HREF=5, SCCB SDA=47 SCL=48 (센서 I2C와 공유)
//   리셋=XL9535 P0.1, PWDN=GND 고정, 전원은 상시 ON
// TF 카드 SPI(공식 회로도 V1.0의 SPI3 신호에서 해독):
//   SCLK=GPIO44 MOSI=GPIO42 MISO=GPIO41 CS=GPIO40
#include <esp_camera.h>
#include <img_converters.h>
#include <SD.h>

bool k10CamReady = false;
bool k10SdReady = false;
SPIClass k10SdSpi(HSPI);
volatile bool k10CamShow = false;
TaskHandle_t k10CamTask = nullptr;
int k10MotionSens = 50;
uint8_t *k10MotionPrev = nullptr; // 80x60 그레이스케일 이전 프레임

bool k10CameraInit() {
  if (k10CamReady) return true;
  // XL9535 P0.1로 카메라 리셋 펄스(LOW 10ms -> HIGH)를 줍니다.
  uint8_t out0 = k10XlRead(0x02);
  k10XlWrite(0x02, out0 & ~0x02);
  delay(10);
  k10XlWrite(0x02, out0 | 0x02);
  delay(10);
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  // pin_d0~d7 = 센서 D2~D9 (회로도: D2=8 D3=10 D4=11 D5=9 D6=18 D7=16
  // D8=15 D9=6). 기존 코드는 D6/D7/D8 순서가 회전돼 있었습니다.
  config.pin_d0 = 8; config.pin_d1 = 10; config.pin_d2 = 11; config.pin_d3 = 9;
  config.pin_d4 = 18; config.pin_d5 = 16; config.pin_d6 = 15; config.pin_d7 = 6;
  config.pin_xclk = 7; config.pin_pclk = 17;
  config.pin_vsync = 4; config.pin_href = 5;
  config.pin_sccb_sda = 47; config.pin_sccb_scl = 48;
  config.pin_pwdn = -1; config.pin_reset = -1;
  config.xclk_freq_hz = 20000000;
  // GC2145는 하드웨어 JPEG를 지원하지 않으므로 RGB565로 캡처합니다.
  config.pixel_format = PIXFORMAT_RGB565;
  config.frame_size = FRAMESIZE_QVGA;
  config.fb_count = 2;
  config.fb_location = psramFound() ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  config.grab_mode = CAMERA_GRAB_LATEST;
  k10CamReady = esp_camera_init(&config) == ESP_OK;
  if (k10CamReady) {
    sensor_t *s = esp_camera_sensor_get();
    if (s) s->set_vflip(s, 1);
  }
  return k10CamReady;
}

bool k10SdInit() {
  if (k10SdReady) return true;
  k10SdSpi.begin(44, 41, 42, 40);
  k10SdReady = SD.begin(40, k10SdSpi, 10000000);
  return k10SdReady;
}

String k10SdPath(String path) {
  path.trim();
  if (!path.startsWith("/")) path = "/" + path;
  return path;
}

// JPEG SOF 마커에서 가로/세로 추출
bool k10JpegSize(const uint8_t *data, size_t len, int &w, int &h) {
  size_t i = 2;
  while (i + 9 < len) {
    if (data[i] != 0xFF) { i++; continue; }
    uint8_t marker = data[i + 1];
    if (marker >= 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8 && marker != 0xCC) {
      h = (data[i + 5] << 8) | data[i + 6];
      w = (data[i + 7] << 8) | data[i + 8];
      return w > 0 && h > 0;
    }
    size_t segLen = (data[i + 2] << 8) | data[i + 3];
    if (segLen < 2) return false;
    i += 2 + segLen;
  }
  return false;
}

void k10DrawRgb565(const uint16_t *pixels, int w, int h, int x0, int y0) {
  int drawW = min((int)w, (int)k10Tft.width() - x0);
  int drawH = min(h, (int)k10Tft.height() - y0);
  if (drawW <= 0 || drawH <= 0) return;
  for (int y = 0; y < drawH; y++) {
    k10Tft.drawRGBBitmap(x0, y0 + y, pixels + y * w, drawW, 1);
  }
}

bool k10DrawJpeg(const uint8_t *data, size_t len, int x0, int y0) {
  int w = 0, h = 0;
  if (!k10JpegSize(data, len, w, h)) return false;
  uint8_t *rgb = (uint8_t *)ps_malloc(w * h * 2);
  if (!rgb) rgb = (uint8_t *)malloc(w * h * 2);
  if (!rgb) return false;
  bool ok = jpg2rgb565_bounded(data, len, rgb, w * h * 2, JPG_SCALE_NONE);
  if (ok) k10DrawRgb565((const uint16_t *)rgb, w, h, x0, y0);
  free(rgb);
  return ok;
}

bool k10DrawBmpFile(File &file, int x0, int y0) {
  uint8_t header[54];
  if (file.read(header, 54) != 54 || header[0] != 'B' || header[1] != 'M') return false;
  uint32_t dataOffset = header[10] | (header[11] << 8) | (header[12] << 16) | (header[13] << 24);
  int32_t w = header[18] | (header[19] << 8) | (header[20] << 16) | (header[21] << 24);
  int32_t h = header[22] | (header[23] << 8) | (header[24] << 16) | (header[25] << 24);
  uint16_t bpp = header[28] | (header[29] << 8);
  if (w <= 0 || w > 640 || h == 0 || abs(h) > 640 || (bpp != 24 && bpp != 32)) return false;
  bool bottomUp = h > 0;
  int rows = abs(h);
  int rowBytes = ((w * bpp + 31) / 32) * 4;
  uint8_t *row = (uint8_t *)malloc(rowBytes);
  uint16_t *line = (uint16_t *)malloc(min((int)w, (int)k10Tft.width()) * 2);
  if (!row || !line) { free(row); free(line); return false; }
  for (int y = 0; y < rows; y++) {
    int srcY = bottomUp ? (rows - 1 - y) : y;
    if (y0 + y >= k10Tft.height()) break;
    file.seek(dataOffset + (uint32_t)srcY * rowBytes);
    if (file.read(row, rowBytes) != rowBytes) break;
    int drawW = min((int)w, (int)k10Tft.width() - x0);
    for (int x = 0; x < drawW; x++) {
      uint8_t *p = row + x * (bpp / 8);
      line[x] = k10Tft.color565(p[2], p[1], p[0]);
    }
    k10Tft.drawRGBBitmap(x0, y0 + y, line, drawW, 1);
  }
  free(row);
  free(line);
  return true;
}

bool k10DrawImageFile(const String &path, int x0, int y0) {
  if (!k10SdInit()) return false;
  File file = SD.open(k10SdPath(path), FILE_READ);
  if (!file) return false;
  String lower = path;
  lower.toLowerCase();
  bool ok = false;
  if (lower.endsWith(".bmp")) {
    ok = k10DrawBmpFile(file, x0, y0);
  } else if (lower.endsWith(".jpg") || lower.endsWith(".jpeg")) {
    size_t len = file.size();
    uint8_t *data = (uint8_t *)ps_malloc(len);
    if (!data) data = (uint8_t *)malloc(len);
    if (data) {
      ok = file.read(data, len) == (int)len && k10DrawJpeg(data, len, x0, y0);
      free(data);
    }
  }
  // PNG는 디코더가 없어 미지원(UNSUPPORTED). BMP/JPEG 사용 안내.
  file.close();
  return ok;
}

void k10CamTaskFn(void *) {
  uint16_t *line = (uint16_t *)malloc(320 * sizeof(uint16_t));
  while (k10CamShow) {
    if (!k10CameraInit()) break;
    camera_fb_t *fb = esp_camera_fb_get();
    if (fb && line && fb->format == PIXFORMAT_RGB565) {
      // 카메라 RGB565는 빅엔디언 바이트 순서라 TFT용으로 스왑합니다.
      int drawW = min((int)fb->width, (int)k10Tft.width());
      int drawH = min((int)fb->height, (int)k10Tft.height() - 40);
      const uint16_t *pixels = (const uint16_t *)fb->buf;
      for (int y = 0; y < drawH; y++) {
        for (int x = 0; x < drawW; x++) {
          uint16_t c = pixels[y * fb->width + x];
          line[x] = (c << 8) | (c >> 8);
        }
        k10Tft.drawRGBBitmap(0, 40 + y, line, drawW, 1);
      }
    }
    if (fb) esp_camera_fb_return(fb);
    delay(30);
  }
  free(line);
  k10CamTask = nullptr;
  vTaskDelete(nullptr);
}

// 동작 감지: 이전 프레임과 그레이스케일 차이 비율이 민감도 기준을 넘으면 1
int k10MotionDetected() {
  if (!k10CameraInit()) return 0;
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) return 0;
  if (fb->format != PIXFORMAT_RGB565) {
    esp_camera_fb_return(fb);
    return 0;
  }
  int w = fb->width, h = fb->height;
  uint8_t *rgb = fb->buf; // RGB565 프레임 그대로 사용(빅엔디언)
  const int gw = 80, gh = 60;
  if (!k10MotionPrev) k10MotionPrev = (uint8_t *)malloc(gw * gh);
  if (!k10MotionPrev) { esp_camera_fb_return(fb); return 0; }
  long changed = 0;
  bool first = k10MotionPrev[0] == 0 && k10MotionPrev[gw * gh - 1] == 0;
  for (int y = 0; y < gh; y++) {
    for (int x = 0; x < gw; x++) {
      uint16_t raw = ((const uint16_t *)rgb)[(y * h / gh) * w + (x * w / gw)];
      uint16_t c = (raw << 8) | (raw >> 8);
      uint8_t gray = (uint8_t)((((c >> 11) & 0x1F) * 8 + ((c >> 5) & 0x3F) * 4 + (c & 0x1F) * 8) / 3);
      int idx = y * gw + x;
      if (!first && abs(gray - k10MotionPrev[idx]) > 30) changed++;
      k10MotionPrev[idx] = gray;
    }
  }
  esp_camera_fb_return(fb);
  if (first) return 0;
  // 민감도 0(둔감)~100(민감): 바뀐 픽셀 비율 기준 10%~0.5%
  float threshold = 0.10f - (k10MotionSens / 100.0f) * 0.095f;
  return (changed / (float)(gw * gh)) > threshold ? 1 : 0;
}

// 마이크(ES7243E, I2S DIN=GPIO39) 소리 레벨 0~100
int k10SoundLevel() {
  k10EnsureAudio();
  if (!k10AudioReady) return 0;
  int16_t samples[512];
  size_t bytes = k10I2s.readBytes((char *)samples, sizeof(samples));
  int count = bytes / (2 * sizeof(int16_t)); // 스테레오 프레임 수
  if (count <= 0) return 0;
  double sumSquares = 0;
  for (int i = 0; i < count; i++) {
    // 좌우 마이크 중 큰 쪽을 씁니다(한쪽만 연결된 개체 대비).
    double v = max(abs(samples[i * 2]), abs(samples[i * 2 + 1]));
    sumSquares += v * v;
  }
  double rms = sqrt(sumSquares / count);
  double db = 20.0 * log10(rms + 1.0);
  return constrain((int)((db - 30.0) * 2.0), 0, 100);
}

volatile bool k10TfAudioStop = false;
String k10TfAudioPath = "";
TaskHandle_t k10TfAudioTask = nullptr;

void k10TfAudioTaskFn(void *) {
  if (k10SdInit()) {
    File file = SD.open(k10SdPath(k10TfAudioPath), FILE_READ);
    if (file) {
      // WAV(PCM16)만 재생. MP3는 디코더가 없어 미지원.
      uint8_t header[44];
      if (file.read(header, 44) == 44 && memcmp(header, "RIFF", 4) == 0) {
        uint16_t channels = header[22] | (header[23] << 8);
        uint32_t sampleRate = header[24] | (header[25] << 8) | (header[26] << 16) | (header[27] << 24);
        if (channels == 0) channels = 1;
        if (sampleRate == 0) sampleRate = 16000;
        k10EnsureAudio();
        int16_t in[512];
        int16_t out[512];
        while (!k10TfAudioStop && file.available()) {
          int read = file.read((uint8_t *)in, sizeof(in)) / sizeof(int16_t);
          if (read <= 0) break;
          int frames = read / channels;
          int outCount = 0;
          for (int i = 0; i < frames && outCount < 512; i++) {
            // 16kHz 출력으로 단순 리샘플링
            if ((int)((long)i * 16000 / (long)sampleRate) !=
                (int)((long)(i + 1) * 16000 / (long)sampleRate) || sampleRate == 16000) {
              out[outCount++] = in[i * channels];
            }
          }
          if (outCount > 0 && k10AudioReady) {
            k10WriteMono(out, outCount);
          }
        }
      }
      file.close();
    }
  }
  k10TfAudioTask = nullptr;
  vTaskDelete(nullptr);
}

bool k10RecordToTf(const String &path, int seconds) {
  if (!k10SdInit()) return false;
  k10EnsureAudio();
  if (!k10AudioReady) return false;
  seconds = constrain(seconds, 1, 30);
  File file = SD.open(k10SdPath(path), FILE_WRITE);
  if (!file) return false;
  const int sampleRate = 16000;
  uint32_t dataBytes = (uint32_t)sampleRate * seconds * 2;
  uint8_t header[44] = {};
  memcpy(header, "RIFF", 4);
  uint32_t riffSize = 36 + dataBytes;
  memcpy(header + 4, &riffSize, 4);
  memcpy(header + 8, "WAVEfmt ", 8);
  uint32_t fmtSize = 16;
  memcpy(header + 16, &fmtSize, 4);
  uint16_t audioFormat = 1, channels = 1, bits = 16;
  memcpy(header + 20, &audioFormat, 2);
  memcpy(header + 22, &channels, 2);
  memcpy(header + 24, &sampleRate, 4);
  uint32_t byteRate = sampleRate * 2;
  memcpy(header + 28, &byteRate, 4);
  uint16_t blockAlign = 2;
  memcpy(header + 32, &blockAlign, 2);
  memcpy(header + 34, &bits, 2);
  memcpy(header + 36, "data", 4);
  memcpy(header + 40, &dataBytes, 4);
  file.write(header, 44);
  int16_t samples[512];
  int16_t mono[256];
  uint32_t written = 0;
  while (written < dataBytes) {
    size_t bytes = k10I2s.readBytes((char *)samples, sizeof(samples));
    if (bytes == 0) break;
    int frames = bytes / (2 * sizeof(int16_t));
    for (int i = 0; i < frames; i++) mono[i] = samples[i * 2];
    uint32_t chunk = min((uint32_t)(frames * sizeof(int16_t)), dataBytes - written);
    file.write((const uint8_t *)mono, chunk);
    written += chunk;
  }
  file.close();
  return written > 0;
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
  } else if (line.startsWith("ESP32_CAMERA_SHOW:")) {
    k10CamShow = fieldInt(line, 0) != 0;
    if (k10CamShow && !k10CamTask) {
      if (!k10CameraInit()) return false;
      xTaskCreate(k10CamTaskFn, "k10cam", 8192, nullptr, 1, &k10CamTask);
    }
    if (!k10CamShow) k10Tft.fillScreen(k10BgColor);
  } else if (line.startsWith("ESP32_CAMERA_SAVE:")) {
    if (!k10CameraInit() || !k10SdInit()) return false;
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) return false;
    String path = fieldRest(line, 0);
    String lower = path;
    lower.toLowerCase();
    // GC2145는 JPEG 하드웨어 인코딩이 없어 소프트웨어로 변환합니다.
    uint8_t *encoded = nullptr;
    size_t encodedLen = 0;
    bool encodedOk;
    if (lower.endsWith(".bmp")) {
      encodedOk = frame2bmp(fb, &encoded, &encodedLen);
    } else {
      encodedOk = fmt2jpg(fb->buf, fb->len, fb->width, fb->height,
                           fb->format, 80, &encoded, &encodedLen);
      if (!encodedOk) encodedOk = frame2bmp(fb, &encoded, &encodedLen);
    }
    esp_camera_fb_return(fb);
    if (!encodedOk || !encoded) { free(encoded); return false; }
    File file = SD.open(k10SdPath(path), FILE_WRITE);
    bool ok = file && file.write(encoded, encodedLen) == encodedLen;
    if (file) file.close();
    free(encoded);
    if (!ok) return false;
  } else if (line.startsWith("ESP32_SCREEN_TF_IMAGE:")) {
    if (!k10DrawImageFile(fieldText(line, 0), fieldInt(line, 1), fieldInt(line, 2))) {
      return false;
    }
  } else if (line.startsWith("ESP32_SCREEN_LOCAL_IMAGE:")) {
    // 로컬 이미지는 TF 카드의 local.bmp/image.bmp(또는 .jpg)를 표시합니다.
    if (!k10DrawImageFile("local.bmp", fieldInt(line, 0), fieldInt(line, 1)) &&
        !k10DrawImageFile("image.bmp", fieldInt(line, 0), fieldInt(line, 1)) &&
        !k10DrawImageFile("local.jpg", fieldInt(line, 0), fieldInt(line, 1))) {
      return false;
    }
  } else {
    return false; // 그 밖의 화면 명령 미지원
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
      xTaskCreate(k10MusicTaskFn, "k10music", 8192, nullptr, 1, &k10MusicTask);
    }
    Serial.println(F("OK:ESP32_MUSIC"));
    return true;
  }
  if (line.startsWith("ESP32_TF_AUDIO_STOP")) {
    k10TfAudioStop = true;
    Serial.println(F("OK:ESP32_TF_AUDIO_STOP"));
    return true;
  }
  if (line.startsWith("ESP32_TF_AUDIO:")) {
    String path = fieldRest(line, 0);
    String lower = path;
    lower.toLowerCase();
    if (!lower.endsWith(".wav")) return false; // MP3 등 디코더 없음
    k10TfAudioPath = path;
    k10TfAudioStop = false;
    if (!k10TfAudioTask) {
      xTaskCreate(k10TfAudioTaskFn, "k10tfaudio", 8192, nullptr, 1, &k10TfAudioTask);
    }
    Serial.println(F("OK:ESP32_TF_AUDIO"));
    return true;
  }
  if (line.startsWith("ESP32_AUDIO_RECORD:")) {
    if (!k10RecordToTf(fieldRest(line, 0), fieldInt(line, 0))) return false;
    Serial.println(F("OK:ESP32_AUDIO_RECORD"));
    return true;
  }
  if (line.startsWith("ESP32_MOTION_SENS:")) {
    k10MotionSens = constrain(fieldInt(line, 0), 0, 100);
    Serial.println(F("OK:ESP32_MOTION_SENS"));
    return true;
  }
  if (line.startsWith("ESP32_AI_MODE:")) {
    String mode = fieldRest(line, 0);
    if (mode == "동작 감지") {
      if (!k10CameraInit()) return false;
      Serial.println(F("OK:ESP32_AI_MODE"));
      return true;
    }
    return false; // 얼굴/QR/색상 AI 모델은 Arduino 코어에 없음
  }
  if (line.startsWith("ESP32_AI_DETECTED:")) {
    if (fieldText(line, 0) == "동작") {
      Serial.print(F("SENSOR:ESP32_AI_DETECTED_동작:"));
      Serial.println(k10MotionDetected());
      return true;
    }
    return false;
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
#elif defined(SEJONG_K10)
    return k10SoundLevel();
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
#ifdef SEJONG_K10
    k10PinMode(pin, mode); // P0~P21 확장 포트 매핑(XL9535 경유 포함)
#else
    if (mode == "OUTPUT") pinMode(pin, OUTPUT);
    else if (mode == "INPUT_PULLUP") pinMode(pin, INPUT_PULLUP);
    else if (mode == "INPUT_PULLDOWN") pinMode(pin, INPUT_PULLDOWN);
    else pinMode(pin, INPUT);
#endif
    Serial.println(F("OK:ESP32_PIN_MODE"));
  } else if (line.startsWith("ESP32_DREAD:")) {
    int pin = constrain(fieldInt(line, 0), 0, 21);
    Serial.print(F("SENSOR:ESP32_DREAD_")); Serial.print(pin);
#ifdef SEJONG_K10
    Serial.print(F(":")); Serial.println(k10PinRead(pin));
#else
    Serial.print(F(":")); Serial.println(digitalRead(pin) == HIGH ? 1 : 0);
#endif
  } else if (line.startsWith("ESP32_AREAD:")) {
    int pin = constrain(fieldInt(line, 0), 0, 21);
    Serial.print(F("SENSOR:ESP32_AREAD_")); Serial.print(pin);
#ifdef SEJONG_K10
    // 아날로그는 직접 연결 핀(P0/P1)만 가능합니다.
    int gpio = k10PinGpio(pin);
    Serial.print(F(":")); Serial.println(gpio >= 0 ? analogRead(gpio) : 0);
#else
    Serial.print(F(":")); Serial.println(analogRead(pin));
#endif
  } else if (line.startsWith("ESP32_DWRITE:")) {
    int pin = constrain(fieldInt(line, 0), 0, 21);
#ifdef SEJONG_K10
    k10PinWrite(pin, fieldInt(line, 1));
#else
    pinMode(pin, OUTPUT);
    digitalWrite(pin, fieldInt(line, 1) ? HIGH : LOW);
#endif
    Serial.println(F("OK:ESP32_DWRITE"));
  } else if (line.startsWith("ESP32_PWM:")) {
    int pin = constrain(fieldInt(line, 0), 0, 21);
    int value = constrain(fieldInt(line, 1), 0, 1023);
#ifdef SEJONG_K10
    int gpio = k10PinGpio(pin);
    if (gpio >= 0) { // PWM은 직접 연결 핀만 가능
      ledcAttach(gpio, 5000, 10);
      ledcWrite(gpio, value);
    }
#else
    ledcAttach(pin, 5000, 10);
    ledcWrite(pin, value);
#endif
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
#elif defined(SEJONG_K10)
    Serial.print(F("SENSOR:ESP32_SOUND_LEVEL:")); Serial.println(k10SoundLevel());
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
  k10EnsureAudio(); // 부팅 시 I2S+마이크 코덱 초기화(공식 SDK begin과 동일)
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
#else
  showLeds();
#ifdef SEJONG_K10
  // 부팅 자가 테스트: 내장 RGB LED를 초록으로 잠깐 켜서 동작을 눈으로 확인.
  for (int i = 0; i < LED_COUNT; i++) ledColors[i] = 0x00FF00;
  showLeds();
  delay(400);
  for (int i = 0; i < LED_COUNT; i++) ledColors[i] = 0;
  showLeds();
#endif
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
  // XL9535 I2C 폴링은 20ms 간격으로 제한합니다. 매 루프 폴링하면
  // 카메라 SCCB/센서와 같은 I2C 버스를 점유해 서로 방해합니다.
  static uint32_t lastPoll = 0;
  if (millis() - lastPoll < 20) return;
  lastPoll = millis();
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
