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

Servo servos[20];
bool servoAttached[20] = {false};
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
  if (pin < 2 || pin >= 20 || servoAttached[pin]) return;
  servos[pin].attach(pin);
  servoAttached[pin] = true;
}

void handleLine(String line) {
  line.trim();
  if (line.length() == 0) return;

  if (line.startsWith("DWRITE:")) {
    int pin = fieldInt(line, 0), state = fieldInt(line, 1);
    if (pin < 2 || pin >= 20) return;
    pinMode(pin, OUTPUT);
    digitalWrite(pin, state ? HIGH : LOW);
    Serial.print("OK:DWRITE:"); Serial.print(pin); Serial.print(":"); Serial.println(state ? 1 : 0);
  } else if (line.startsWith("SERVO_N:")) {
    int n = constrain(fieldInt(line, 0), 1, 4);
    int angle = constrain(fieldInt(line, 1), 0, 180);
    attachServo(servoPins[n - 1]);
    servos[servoPins[n - 1]].write(angle);
    Serial.print("OK:SERVO_N:"); Serial.print(n); Serial.print(":"); Serial.println(angle);
  } else if (line.startsWith("SERVO_USE:")) {
    int n = constrain(fieldInt(line, 0), 1, 4);
    if (fieldCount(line) >= 2) servoPins[n - 1] = constrain(fieldInt(line, 1), 2, 13);
    attachServo(servoPins[n - 1]);
    Serial.print("OK:SERVO_USE:"); Serial.println(n);
  } else if (line.startsWith("SERVO:")) {
    int pin = fieldInt(line, 0);
    int angle = constrain(fieldInt(line, 1), 0, 180);
    if (pin < 2 || pin >= 20) return;
    attachServo(pin);
    servos[pin].write(angle);
    Serial.print("OK:SERVO:"); Serial.print(pin); Serial.print(":"); Serial.println(angle);
  } else if (line.startsWith("AREAD:")) {
    int num = constrain(fieldInt(line, 0), 0, 5);
    Serial.print("SENSOR:"); Serial.print(num); Serial.print(":");
    Serial.println(analogRead(A0 + num));
  } else if (line.startsWith("BUTTON:")) {
    int pin = fieldInt(line, 0);
    pinMode(pin, INPUT_PULLUP);
    Serial.print("SENSOR:BUTTON_"); Serial.print(pin); Serial.print(":");
    Serial.println(digitalRead(pin) == LOW ? 1 : 0);
  } else if (line.startsWith("ULTRA_SETUP:")) {
    ultraTrig = fieldInt(line, 0);
    ultraEcho = fieldInt(line, 1);
    pinMode(ultraTrig, OUTPUT);
    pinMode(ultraEcho, INPUT);
    Serial.println("OK:ULTRA_SETUP");
  } else if (line == "ULTRA_DIST") {
    digitalWrite(ultraTrig, LOW); delayMicroseconds(2);
    digitalWrite(ultraTrig, HIGH); delayMicroseconds(10);
    digitalWrite(ultraTrig, LOW);
    long duration = pulseIn(ultraEcho, HIGH, 30000);
    Serial.print("SENSOR:ULTRA:");
    Serial.println(duration == 0 ? -1 : duration / 58);
  } else if (line.startsWith("BUZZER:")) {
    int pin = fieldInt(line, 0), freq = fieldInt(line, 1);
    float beats = fieldText(line, 2).toFloat();
    tone(pin, freq, (unsigned long)(beats * 500));
    Serial.println("OK:BUZZER");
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
    Serial.println("OK:RGB");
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
    Serial.println("OK:MOTOR");
  } else if (line.startsWith("BT_SETUP:")) {
    int rx = fieldInt(line, 0), tx = fieldInt(line, 1);
    long baud = fieldText(line, 2).toInt();
    if (btSerial) delete btSerial;
    btSerial = new SoftwareSerial(rx, tx);
    btSerial->begin(baud > 0 ? baud : 9600);
    Serial.println("OK:BT_SETUP");
  } else if (line.startsWith("BT_NAME:")) {
    if (btSerial) {
      btSerial->print("AT+NAME");
      btSerial->print(fieldText(line, 0));
      delay(200);
    }
    Serial.println("OK:BT_NAME");
  } else if (line.startsWith("BT_SEND:")) {
    if (btSerial) btSerial->println(fieldText(line, 0));
    Serial.println("OK:BT_SEND");
  }
#ifdef SEJONG_HAS_LCD
  else if (line.startsWith("LCD_INIT:")) {
    int addr = (int)strtol(fieldText(line, 0).c_str(), nullptr, 0);
    if (lcd) delete lcd;
    lcd = new LiquidCrystal_I2C(addr, 16, 2);
    lcd->init();
    lcd->backlight();
    Serial.println("OK:LCD_INIT");
  } else if (line.startsWith("LCD_CURSOR:")) {
    if (lcd) lcd->setCursor(constrain(fieldInt(line, 1), 0, 15), constrain(fieldInt(line, 0), 0, 1));
  } else if (line.startsWith("LCD_TEXT:")) {
    if (lcd) lcd->print(fieldText(line, 0));
  } else if (line.startsWith("LCD_NUM:")) {
    if (lcd) lcd->print(fieldText(line, 0));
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
    Serial.print("SENSOR:DHT_"); Serial.print(isTemp ? "TEMP_" : "HUMI_");
    Serial.print(pin); Serial.print(":");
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
    Serial.println("OK:NEO_INIT");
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
    Serial.print("OK:MP3_INIT:"); Serial.println(mp3Ready ? 1 : 0);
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
    Serial.println("OK:MATRIX_INIT");
  } else if (line.startsWith("MATRIX_BRIGHT:")) {
    if (matrix) matrix->setIntensity(0, constrain(fieldInt(line, 0), 0, 15));
  } else if (line.startsWith("MATRIX_SHOW:")) {
    if (matrix) {
      String pattern = fieldText(line, 0);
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
    Serial.println("OK:PY_BEGIN");
  } else if (line.startsWith("PY:")) {
    // 아두이노는 Python 실행 불가: print("...") 줄만 되돌려 전송 확인
    String code = fieldText(line, 0);
    code.trim();
    if (code.startsWith("print(")) {
      int first = code.indexOf('"');
      int last = code.lastIndexOf('"');
      if (first >= 0 && last > first) Serial.println(code.substring(first + 1, last));
    }
    Serial.println("OK:PY");
  } else if (line == "PY_END") {
    Serial.println("OK:PY_END");
  } else {
    Serial.print("UNKNOWN:"); Serial.println(line);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  delay(500);
  Serial.println("READY");
}

void loop() {
  if (Serial.available()) {
    handleLine(Serial.readStringUntil('\n'));
  }
  if (btSerial && btSerial->available()) {
    char c = btSerial->read();
    btLastChar = millis();
    if (c == '\n' || c == '\r') {
      if (btBuffer.length() > 0) {
        Serial.print("BT:"); Serial.println(btBuffer);
        btBuffer = "";
      }
    } else {
      btBuffer += c;
    }
  }
  // 줄바꿈 없이 보낸 블루투스 값도 잠시 뒤 전달
  if (btBuffer.length() > 0 && millis() - btLastChar > 300) {
    Serial.print("BT:"); Serial.println(btBuffer);
    btBuffer = "";
  }
}
