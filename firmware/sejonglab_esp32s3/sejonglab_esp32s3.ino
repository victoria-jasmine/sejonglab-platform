// 세종랩 ESP32-S3 펌웨어 (일반 ESP32-S3-WROOM-1 개발보드 기준)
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
// 보드별 하드웨어가 필요한 기능은 __has_include 조건부로만 활성화되고,
// 없으면 UNSUPPORTED:<명령> 을 응답합니다. UNIHIKER K10 같은 일체형 보드에서
// 아래 라이브러리와 핀 설정을 보드에 맞게 채워 넣어야 합니다.
//   화면(TFT): TFT_eSPI 또는 Arduino_GFX (보드별 드라이버/핀 설정 필요)
//   카메라/AI(얼굴·QR·동작): esp32-camera + 보드 카메라 핀맵, AI 모델 라이브러리
//   오디오/음성 인식/합성: I2S 마이크·스피커 + 음성 라이브러리
//   TF 카드: SD/SD_MMC + 카드 슬롯 핀 설정
//   가속도/자세: IMU 센서(예: MPU6050) 라이브러리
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

const int BUTTON_A_PIN = 0;   // BOOT 버튼
const int BUTTON_B_PIN = 14;
const int LED_PIN = 48;       // 많은 S3 개발보드의 내장 RGB LED
const int LED_COUNT = 3;
int ledBrightness = 9;
uint32_t ledColors[LED_COUNT] = {0, 0, 0};
bool lastButtonA = false, lastButtonB = false;
HardwareSerial serial1Port(1);
String serial1Buffer = "";

#ifdef SEJONG_HAS_NEOPIXEL
Adafruit_NeoPixel ledStrip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
#endif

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
#ifdef SEJONG_HAS_NEOPIXEL
  ledStrip.setBrightness(map(ledBrightness, 0, 9, 0, 255));
  for (int i = 0; i < LED_COUNT; i++) ledStrip.setPixelColor(i, ledColors[i]);
  ledStrip.show();
#endif
}

void unsupported(const String &line) {
  int colon = line.indexOf(':');
  Serial.print("UNSUPPORTED:");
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

void handleLine(String line) {
  line.trim();
  if (line.length() == 0) return;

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
    Serial.print("SENSOR:ESP32_SERIAL_AVAIL_"); Serial.print(port);
    Serial.print(":"); Serial.println(avail > 0 ? 1 : 0);
  } else if (line.startsWith("ESP32_SERIAL_READ_INT:")) {
    String port = fieldText(line, 0);
    long value = 0;
    if (port == "serial1" && serial1Port.available()) value = serial1Port.parseInt();
    Serial.print("SENSOR:ESP32_SERIAL_INT_"); Serial.print(port);
    Serial.print(":"); Serial.println(value);
  } else if (line.startsWith("ESP32_SERIAL_READ:")) {
    String port = fieldText(line, 0);
    String data = "";
    if (port == "serial1") {
      while (serial1Port.available()) data += (char)serial1Port.read();
      data.trim();
    }
    Serial.print("VALUE:ESP32_SERIAL_DATA_"); Serial.print(port);
    Serial.print(":"); Serial.println(data);
  } else if (line.startsWith("ESP32_SERIAL0_BAUD:")) {
    // USB CDC에서는 보드레이트가 사실상 무시됩니다. 확인 응답만 보냅니다.
    Serial.println("OK:ESP32_SERIAL0_BAUD");
  } else if (line.startsWith("ESP32_SERIAL1:")) {
    serial1Port.begin(fieldInt(line, 2), SERIAL_8N1, fieldInt(line, 0), fieldInt(line, 1));
    Serial.println("OK:ESP32_SERIAL1");
  } else if (line.startsWith("ESP32_PIN_MODE:")) {
    int pin = constrain(fieldInt(line, 0), 0, 21);
    String mode = fieldText(line, 1);
    if (mode == "OUTPUT") pinMode(pin, OUTPUT);
    else if (mode == "INPUT_PULLUP") pinMode(pin, INPUT_PULLUP);
    else if (mode == "INPUT_PULLDOWN") pinMode(pin, INPUT_PULLDOWN);
    else pinMode(pin, INPUT);
    Serial.println("OK:ESP32_PIN_MODE");
  } else if (line.startsWith("ESP32_DREAD:")) {
    int pin = constrain(fieldInt(line, 0), 0, 21);
    Serial.print("SENSOR:ESP32_DREAD_"); Serial.print(pin);
    Serial.print(":"); Serial.println(digitalRead(pin) == HIGH ? 1 : 0);
  } else if (line.startsWith("ESP32_AREAD:")) {
    int pin = constrain(fieldInt(line, 0), 0, 21);
    Serial.print("SENSOR:ESP32_AREAD_"); Serial.print(pin);
    Serial.print(":"); Serial.println(analogRead(pin));
  } else if (line.startsWith("ESP32_DWRITE:")) {
    int pin = constrain(fieldInt(line, 0), 0, 21);
    pinMode(pin, OUTPUT);
    digitalWrite(pin, fieldInt(line, 1) ? HIGH : LOW);
    Serial.println("OK:ESP32_DWRITE");
  } else if (line.startsWith("ESP32_PWM:")) {
    int pin = constrain(fieldInt(line, 0), 0, 21);
    int value = constrain(fieldInt(line, 1), 0, 1023);
    ledcAttach(pin, 5000, 10);
    ledcWrite(pin, value);
    Serial.println("OK:ESP32_PWM");
  } else if (line == "ESP32_MILLIS") {
    Serial.print("SENSOR:ESP32_MILLIS:"); Serial.println(millis());
  } else if (line == "ESP32_MAC") {
    Serial.print("VALUE:ESP32_MAC:"); Serial.println(WiFi.macAddress());
  } else if (line.startsWith("ESP32_BUTTON:")) {
    String btn = fieldText(line, 0);
    int pin = btn == "B" ? BUTTON_B_PIN : BUTTON_A_PIN;
    pinMode(pin, INPUT_PULLUP);
    Serial.print("SENSOR:ESP32_BUTTON_"); Serial.print(btn);
    Serial.print(":"); Serial.println(digitalRead(pin) == LOW ? 1 : 0);
  } else if (line.startsWith("ESP32_TEMP:")) {
    float tempC = temperatureRead();
    float value = fieldText(line, 0) == "F" ? tempC * 9.0 / 5.0 + 32.0 : tempC;
    Serial.print("SENSOR:ESP32_TEMP_"); Serial.print(fieldText(line, 0));
    Serial.print(":"); Serial.println(value);
  } else if (line == "ESP32_LIGHT") {
    // 주변광 센서가 없는 일반 보드에서는 0을 응답합니다.
    Serial.println("SENSOR:ESP32_LIGHT:0");
  } else if (line.startsWith("ESP32_ACCEL:")) {
    // IMU가 없는 일반 보드에서는 0을 응답합니다.
    Serial.print("SENSOR:ESP32_ACCEL_"); Serial.print(fieldText(line, 0));
    Serial.println(":0");
  } else if (line.startsWith("ESP32_GESTURE:")) {
    Serial.print("SENSOR:ESP32_GESTURE_"); Serial.print(fieldText(line, 0));
    Serial.println(":0");
  } else if (line.startsWith("ESP32_LED_ON:")) {
    String index = fieldText(line, 0);
    uint32_t c = parseColor(fieldText(line, 1));
    if (index == "전체") {
      for (int i = 0; i < LED_COUNT; i++) ledColors[i] = c;
    } else {
      ledColors[constrain(index.toInt(), 0, LED_COUNT - 1)] = c;
    }
    showLeds();
    Serial.println("OK:ESP32_LED_ON");
  } else if (line.startsWith("ESP32_LED_OFF:")) {
    String index = fieldText(line, 0);
    if (index == "전체") {
      for (int i = 0; i < LED_COUNT; i++) ledColors[i] = 0;
    } else {
      ledColors[constrain(index.toInt(), 0, LED_COUNT - 1)] = 0;
    }
    showLeds();
    Serial.println("OK:ESP32_LED_OFF");
  } else if (line.startsWith("ESP32_LED_BRIGHT:")) {
    ledBrightness = constrain(fieldInt(line, 0), 0, 9);
    showLeds();
    Serial.println("OK:ESP32_LED_BRIGHT");
  } else if (line == "ESP32_LED_BRIGHT_READ") {
    Serial.print("SENSOR:ESP32_LED_BRIGHT:"); Serial.println(ledBrightness);
  } else if (line == "PY_BEGIN") {
    Serial.println("OK:PY_BEGIN");
  } else if (line.startsWith("PY:")) {
    // MicroPython이 아닌 펌웨어에서는 print("...") 줄만 되돌려 전송 확인
    String code = fieldRest(line, 0);
    code.trim();
    if (code.startsWith("print(")) {
      int first = code.indexOf('"');
      int last = code.lastIndexOf('"');
      if (first >= 0 && last > first) Serial.println(code.substring(first + 1, last));
    }
    Serial.println("OK:PY");
  } else if (line == "PY_END") {
    Serial.println("OK:PY_END");
  } else if (isScreenCommand(line)) {
#ifdef SEJONG_HAS_SCREEN
    // TFT_eSPI 등 보드별 설정이 필요합니다. 라이브러리만으로는 그릴 수 없어
    // 보드에 맞게 이 분기를 채워 넣으세요.
    unsupported(line);
#else
    unsupported(line);
#endif
  } else if (isAiAudioCommand(line)) {
    // 카메라/AI/오디오/음성은 보드별 하드웨어와 라이브러리가 필요합니다.
    // 센서형 요청은 0/빈 값으로 응답해 블록이 멈추지 않게 합니다.
    if (line.startsWith("ESP32_AI_DETECTED:")) {
      Serial.print("SENSOR:ESP32_AI_DETECTED_"); Serial.print(fieldText(line, 0));
      Serial.println(":0");
    } else if (line.startsWith("ESP32_FACE_ATTR:")) {
      Serial.print("SENSOR:ESP32_FACE_ATTR_"); Serial.print(fieldText(line, 0));
      Serial.println(":0");
    } else if (line.startsWith("ESP32_PET_ATTR:")) {
      Serial.print("SENSOR:ESP32_PET_ATTR_"); Serial.print(fieldText(line, 0));
      Serial.println(":0");
    } else if (line == "ESP32_FACE_DONE") {
      Serial.println("SENSOR:ESP32_FACE_DONE:0");
    } else if (line == "ESP32_FACE_ID") {
      Serial.println("SENSOR:ESP32_FACE_ID:-1");
    } else if (line == "ESP32_QR_READ") {
      Serial.println("VALUE:ESP32_QR:");
    } else if (line.startsWith("ESP32_SPEECH_DETECTED:")) {
      Serial.print("SENSOR:ESP32_SPEECH_DETECTED_"); Serial.print(fieldInt(line, 0));
      Serial.println(":0");
    } else if (line == "ESP32_SPEECH_AWAKE") {
      Serial.println("SENSOR:ESP32_SPEECH_AWAKE:0");
    } else {
      unsupported(line);
    }
  } else {
    Serial.print("UNKNOWN:"); Serial.println(line);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_A_PIN, INPUT_PULLUP);
  pinMode(BUTTON_B_PIN, INPUT_PULLUP);
#ifdef SEJONG_HAS_NEOPIXEL
  ledStrip.begin();
  showLeds();
#endif
  delay(500);
  Serial.println("READY");
}

void loop() {
  if (Serial.available()) {
    handleLine(Serial.readStringUntil('\n'));
  }
  bool a = digitalRead(BUTTON_A_PIN) == LOW;
  bool b = digitalRead(BUTTON_B_PIN) == LOW;
  if (a != lastButtonA) {
    lastButtonA = a;
    Serial.print("EVENT:BUTTON_A:"); Serial.println(a ? 1 : 0);
  }
  if (b != lastButtonB) {
    lastButtonB = b;
    Serial.print("EVENT:BUTTON_B:"); Serial.println(b ? 1 : 0);
  }
}
