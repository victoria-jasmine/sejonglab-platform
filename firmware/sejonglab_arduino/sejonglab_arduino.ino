// 세종랩 아두이노 펌웨어 (Uno 기준, Nano도 사용 가능)
// 세종랩 플랫폼 '세종랩 아두이노' 확장과 시리얼 패널이 사용하는 프로토콜을 구현합니다.
// 통신: USB 시리얼 115200 baud, 명령은 줄바꿈으로 종료, 응답은 SENSOR:키:값 / BT:값 형식.
//
// 기본 블록(LED/서보/아날로그 센서/초음파/버튼/부저/RGB LED/모터/블루투스)은
// 추가 라이브러리 없이 동작합니다.
// 아래 라이브러리가 설치돼 있으면 해당 블록이 자동으로 활성화됩니다(없으면 무시/0 응답).
//   LiquidCrystal_I2C  : 1602 I2C LCD 블록
//   DHT (Adafruit)     : 온습도센서 블록 (DHT11 기준, DHT22면 아래 DHT_TYPE 변경)
//   Adafruit_NeoPixel  : 네오픽셀 블록 (기본 핀 D6, 블록에서 선택 가능)
//   DFRobotDFPlayerMini: MP3 모듈 블록 (기본 소프트웨어 시리얼 D10=RX, D11=TX, 블록에서 선택 가능)
//   LedControl         : 도트매트릭스 블록
// 설치: Arduino IDE > 스케치 > 라이브러리 포함하기 > 라이브러리 관리에서 이름 검색 후 설치.
//
// 핀 기본값 (모든 세트 블록에서 핀 번호를 선택할 수 있습니다)
//   LED 기본 D6, 서보 기본 D8
//   RGB LED: R=D9, G=D10, B=D11
//   네오픽셀: D6
//   서보모터: 서보1=D8, 서보2=D9, 서보3=D10, 서보4=D11 (서보 사용 블록에서 핀 지정)
//   모터 M1(L298N): ENA=D5, IN1=D7, IN2=D8 / M2: ENB=D6, IN3=D12, IN4=D13
//   MP3(DFPlayer): D10(RX, 모듈 TX 연결), D11(TX, 모듈 RX에 1k 저항 거쳐 연결)
// 텍스트 코딩 Python 전송(PY_BEGIN/PY:/PY_END)은 수신 확인만 합니다.
// 아두이노에서는 Python을 실행할 수 없으므로 print() 줄만 시리얼로 되돌려줍니다.
// 주의: D0, D1은 USB 시리얼 통신용이라 사용하지 마세요.

#include <Servo.h>
#include <SoftwareSerial.h>

#if __has_include(<LiquidCrystal_I2C.h>)
#include <LiquidCrystal_I2C.h>
#define SEJONG_HAS_LCD 1
#endif

#if __has_include(<DHT.h>)
#include <DHT.h>
#define SEJONG_HAS_DHT 1
#define DHT_TYPE DHT11
#endif

#if __has_include(<Adafruit_NeoPixel.h>)
#include <Adafruit_NeoPixel.h>
#define SEJONG_HAS_NEOPIXEL 1
#endif

#if __has_include(<DFRobotDFPlayerMini.h>)
#include <DFRobotDFPlayerMini.h>
#define SEJONG_HAS_MP3 1
#endif

#if __has_include(<LedControl.h>)
#include <LedControl.h>
#define SEJONG_HAS_MATRIX 1
#endif

int rgbPins[3] = {9, 10, 11};
int neoPin = 6;
int servoPins[4] = {8, 9, 10, 11};
int motorPins[2][3] = {{5, 7, 8}, {6, 12, 13}}; // {EN, IN1, IN2}
int mp3Rx = 10, mp3Tx = 11;

Servo servos[14];
bool servoAttached[14] = {false};
int ultraTrig = 13, ultraEcho = 12;
SoftwareSerial *btSerial = nullptr;
String btBuffer = "";
unsigned long btLastChar = 0;

#ifdef SEJONG_HAS_LCD
LiquidCrystal_I2C *lcd = nullptr;
#endif
#ifdef SEJONG_HAS_NEOPIXEL
Adafruit_NeoPixel *neo = nullptr;
#endif
#ifdef SEJONG_HAS_MP3
SoftwareSerial *mp3Serial = nullptr;
DFRobotDFPlayerMini mp3;
bool mp3Ready = false;
#endif
#ifdef SEJONG_HAS_MATRIX
LedControl *matrix = nullptr;
#endif

int fieldInt(const String &line, int index) {
  // index번째 콜론 뒤 필드를 정수로 (0부터)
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

int fieldCount(const String &line) {
  int count = 0;
  for (unsigned int i = 0; i < line.length(); i++) {
    if (line[i] == ':') count++;
  }
  return count;
}

void attachServo(int pin) {
  if (pin < 2 || pin >= 14 || servoAttached[pin]) return;
  servos[pin].attach(pin);
  servoAttached[pin] = true;
}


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
      Wire.begin();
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
    int pin = expr.substring(13) == "B" ? BUTTON_B_PIN : BUTTON_A_PIN;
    pinMode(pin, INPUT_PULLUP);
    return digitalRead(pin) == LOW ? 1 : 0;
#else
    return 0;
#endif
  }
  if (expr == "ESP32_TEMP") {
#ifdef ARDUINO_ARCH_ESP32
    return temperatureRead();
#else
    return 0;
#endif
  }
  if (expr == "ESP32_LIGHT" || expr.startsWith("ESP32_ACCEL:")) return 0;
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

  if (line.startsWith("DWRITE:")) {
    int pin = fieldInt(line, 0), state = fieldInt(line, 1);
    if (pin < 2 || pin >= 14) return;
    pinMode(pin, OUTPUT);
    digitalWrite(pin, state ? HIGH : LOW);
    Serial.print(F("OK:DWRITE:")); Serial.print(pin); Serial.print(F(":")); Serial.println(state ? 1 : 0);
  } else if (line.startsWith("SERVO_N:")) {
    int n = constrain(fieldInt(line, 0), 1, 4);
    int angle = constrain(fieldInt(line, 1), 0, 180);
    attachServo(servoPins[n - 1]);
    servos[servoPins[n - 1]].write(angle);
    Serial.print(F("OK:SERVO_N:")); Serial.print(n); Serial.print(F(":")); Serial.println(angle);
  } else if (line.startsWith("SERVO_USE:")) {
    int n = constrain(fieldInt(line, 0), 1, 4);
    if (fieldCount(line) >= 2) servoPins[n - 1] = constrain(fieldInt(line, 1), 2, 13);
    attachServo(servoPins[n - 1]);
    Serial.print(F("OK:SERVO_USE:")); Serial.println(n);
  } else if (line.startsWith("SERVO:")) {
    int pin = fieldInt(line, 0);
    int angle = constrain(fieldInt(line, 1), 0, 180);
    if (pin < 2 || pin >= 14) return;
    attachServo(pin);
    servos[pin].write(angle);
    Serial.print(F("OK:SERVO:")); Serial.print(pin); Serial.print(F(":")); Serial.println(angle);
  } else if (line.startsWith("AREAD:")) {
    int num = constrain(fieldInt(line, 0), 0, 5);
    Serial.print(F("SENSOR:")); Serial.print(num); Serial.print(F(":"));
    Serial.println(analogRead(A0 + num));
  } else if (line.startsWith("BUTTON:")) {
    int pin = fieldInt(line, 0);
    pinMode(pin, INPUT_PULLUP);
    Serial.print(F("SENSOR:BUTTON_")); Serial.print(pin); Serial.print(F(":"));
    Serial.println(digitalRead(pin) == LOW ? 1 : 0);
  } else if (line.startsWith("ULTRA_SETUP:")) {
    ultraTrig = fieldInt(line, 0);
    ultraEcho = fieldInt(line, 1);
    pinMode(ultraTrig, OUTPUT);
    pinMode(ultraEcho, INPUT);
    Serial.println(F("OK:ULTRA_SETUP"));
  } else if (line == "ULTRA_DIST") {
    digitalWrite(ultraTrig, LOW); delayMicroseconds(2);
    digitalWrite(ultraTrig, HIGH); delayMicroseconds(10);
    digitalWrite(ultraTrig, LOW);
    long duration = pulseIn(ultraEcho, HIGH, 30000);
    Serial.print(F("SENSOR:ULTRA:"));
    Serial.println(duration == 0 ? -1 : duration / 58);
  } else if (line.startsWith("BUZZER:")) {
    int pin = fieldInt(line, 0), freq = fieldInt(line, 1);
    float beats = fieldText(line, 2).toFloat();
    tone(pin, freq, (unsigned long)(beats * 500));
    Serial.println(F("OK:BUZZER"));
  } else if (line.startsWith("RGB:")) {
    if (fieldCount(line) >= 6) {
      rgbPins[0] = constrain(fieldInt(line, 3), 2, 13);
      rgbPins[1] = constrain(fieldInt(line, 4), 2, 13);
      rgbPins[2] = constrain(fieldInt(line, 5), 2, 13);
    }
    for (int i = 0; i < 3; i++) {
      pinMode(rgbPins[i], OUTPUT);
      analogWrite(rgbPins[i], constrain(fieldInt(line, i), 0, 255));
    }
    Serial.println(F("OK:RGB"));
  } else if (line.startsWith("MOTOR:")) {
    int m = constrain(fieldInt(line, 0), 1, 2) - 1;
    int dir = fieldInt(line, 1), speed = constrain(fieldInt(line, 2), 0, 255);
    if (fieldCount(line) >= 6) {
      motorPins[m][0] = constrain(fieldInt(line, 3), 2, 13);
      motorPins[m][1] = constrain(fieldInt(line, 4), 2, 13);
      motorPins[m][2] = constrain(fieldInt(line, 5), 2, 13);
    }
    pinMode(motorPins[m][0], OUTPUT);
    pinMode(motorPins[m][1], OUTPUT);
    pinMode(motorPins[m][2], OUTPUT);
    digitalWrite(motorPins[m][1], dir ? HIGH : LOW);
    digitalWrite(motorPins[m][2], dir ? LOW : HIGH);
    analogWrite(motorPins[m][0], speed);
    Serial.println(F("OK:MOTOR"));
  } else if (line.startsWith("BT_SETUP:")) {
    int rx = fieldInt(line, 0), tx = fieldInt(line, 1);
    long baud = fieldText(line, 2).toInt();
    if (btSerial) delete btSerial;
    btSerial = new SoftwareSerial(rx, tx);
    btSerial->begin(baud > 0 ? baud : 9600);
    Serial.println(F("OK:BT_SETUP"));
  } else if (line.startsWith("BT_NAME:")) {
    if (btSerial) {
      btSerial->print("AT+NAME");
      btSerial->print(fieldRest(line, 0));
      delay(200);
    }
    Serial.println(F("OK:BT_NAME"));
  } else if (line.startsWith("BT_SEND:")) {
    if (btSerial) btSerial->println(fieldRest(line, 0));
    Serial.println(F("OK:BT_SEND"));
  }
#ifdef SEJONG_HAS_LCD
  else if (line.startsWith("LCD_INIT:")) {
    int addr = (int)strtol(fieldText(line, 0).c_str(), nullptr, 0);
    if (lcd) delete lcd;
    lcd = new LiquidCrystal_I2C(addr, 16, 2);
    lcd->init();
    lcd->backlight();
    Serial.println(F("OK:LCD_INIT"));
  } else if (line.startsWith("LCD_CURSOR:")) {
    if (lcd) lcd->setCursor(constrain(fieldInt(line, 1), 0, 15), constrain(fieldInt(line, 0), 0, 1));
  } else if (line.startsWith("LCD_TEXT:")) {
    if (lcd) lcd->print(fieldRest(line, 0));
  } else if (line.startsWith("LCD_NUM:")) {
    if (lcd) lcd->print(fieldRest(line, 0));
  } else if (line == "LCD_CLEAR") {
    if (lcd) lcd->clear();
  }
#endif
#ifdef SEJONG_HAS_DHT
  else if (line.startsWith("DHT_TEMP:") || line.startsWith("DHT_HUMI:")) {
    bool isTemp = line.startsWith("DHT_TEMP:");
    int pin = fieldInt(line, 0);
    DHT dht(pin, DHT_TYPE);
    dht.begin();
    float value = isTemp ? dht.readTemperature() : dht.readHumidity();
    Serial.print(F("SENSOR:DHT_")); Serial.print(isTemp ? "TEMP_" : "HUMI_");
    Serial.print(pin); Serial.print(F(":"));
    Serial.println(isnan(value) ? 0 : value);
  }
#endif
#ifdef SEJONG_HAS_NEOPIXEL
  else if (line.startsWith("NEO_INIT:")) {
    int count = constrain(fieldInt(line, 0), 1, 300);
    if (fieldCount(line) >= 2) neoPin = constrain(fieldInt(line, 1), 2, 13);
    if (neo) delete neo;
    neo = new Adafruit_NeoPixel(count, neoPin, NEO_GRB + NEO_KHZ800);
    neo->begin();
    neo->show();
    Serial.println(F("OK:NEO_INIT"));
  } else if (line.startsWith("NEO_SET:")) {
    if (neo) {
      neo->setPixelColor(fieldInt(line, 0),
        neo->Color(fieldInt(line, 1), fieldInt(line, 2), fieldInt(line, 3)));
      neo->show();
    }
  } else if (line.startsWith("NEO_ALL:")) {
    if (neo) {
      int count = min(fieldInt(line, 0), (int)neo->numPixels());
      for (int i = 0; i < count; i++) {
        neo->setPixelColor(i, neo->Color(fieldInt(line, 1), fieldInt(line, 2), fieldInt(line, 3)));
      }
      neo->show();
    }
  } else if (line == "NEO_OFF") {
    if (neo) { neo->clear(); neo->show(); }
  }
#endif
#ifdef SEJONG_HAS_MP3
  else if (line.startsWith("MP3_INIT")) {
    if (fieldCount(line) >= 2) {
      mp3Rx = constrain(fieldInt(line, 0), 2, 13);
      mp3Tx = constrain(fieldInt(line, 1), 2, 13);
    }
    if (mp3Serial) delete mp3Serial;
    mp3Serial = new SoftwareSerial(mp3Rx, mp3Tx);
    mp3Serial->begin(9600);
    mp3Ready = mp3.begin(*mp3Serial);
    Serial.print(F("OK:MP3_INIT:")); Serial.println(mp3Ready ? 1 : 0);
  } else if (line.startsWith("MP3_VOL:")) {
    if (mp3Ready) mp3.volume(constrain(fieldInt(line, 0), 0, 30));
  } else if (line.startsWith("MP3_PLAY:")) {
    if (mp3Ready) mp3.play(fieldInt(line, 0));
  } else if (line == "MP3_STOP") {
    if (mp3Ready) mp3.stop();
  }
#endif
#ifdef SEJONG_HAS_MATRIX
  else if (line.startsWith("MATRIX_INIT:")) {
    if (matrix) delete matrix;
    matrix = new LedControl(fieldInt(line, 0), fieldInt(line, 2), fieldInt(line, 1), 1);
    matrix->shutdown(0, false);
    matrix->setIntensity(0, 8);
    matrix->clearDisplay(0);
    Serial.println(F("OK:MATRIX_INIT"));
  } else if (line.startsWith("MATRIX_BRIGHT:")) {
    if (matrix) matrix->setIntensity(0, constrain(fieldInt(line, 0), 0, 15));
  } else if (line.startsWith("MATRIX_SHOW:")) {
    if (matrix) {
      String pattern = fieldRest(line, 0);
      int start = 0;
      for (int row = 0; row < 8; row++) {
        int comma = pattern.indexOf(',', start);
        String bits = comma < 0 ? pattern.substring(start) : pattern.substring(start, comma);
        byte value = 0;
        for (int col = 0; col < 8 && col < (int)bits.length(); col++) {
          if (bits[col] == '1') value |= (1 << (7 - col));
        }
        matrix->setRow(0, row, value);
        if (comma < 0) break;
        start = comma + 1;
      }
    }
  } else if (line == "MATRIX_OFF") {
    if (matrix) matrix->clearDisplay(0);
  }
#endif
  else if (line == "PY_BEGIN") {
    Serial.println(F("OK:PY_BEGIN"));
  } else if (line.startsWith("PY:")) {
    // 아두이노는 Python 실행 불가: print("...") 줄만 되돌려 전송 확인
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
  } else {
    Serial.print(F("UNKNOWN:")); Serial.println(line);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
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
  if (btSerial && btSerial->available()) {
    char c = btSerial->read();
    btLastChar = millis();
    if (c == '\n' || c == '\r') {
      if (btBuffer.length() > 0) {
        Serial.print(F("BT:")); Serial.println(btBuffer);
        btBuffer = "";
      }
    } else {
      btBuffer += c;
    }
  }
  // 줄바꿈 없이 보낸 블루투스 값도 잠시 뒤 전달
  if (btBuffer.length() > 0 && millis() - btLastChar > 300) {
    Serial.print(F("BT:")); Serial.println(btBuffer);
    btBuffer = "";
  }
}
