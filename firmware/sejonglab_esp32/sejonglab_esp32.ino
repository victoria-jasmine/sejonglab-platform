// 세종랩 ESP32 펌웨어 (기본 ESP32-WROOM 계열 개발보드)
// 세종랩 플랫폼 '세종랩 ESP32' 확장과 시리얼 패널이 사용하는 프로토콜을
// 구현합니다. 통신: USB 시리얼 115200 baud, 명령은 줄바꿈으로 종료.
// 응답: SENSOR:<키>:<숫자> / VALUE:<키>:<문자열> / EVENT:<키>:<값> /
//       UNSUPPORTED:<명령>
//
// 센서 구성은 수업용 MicroPython 예제 기준입니다.
//   네오픽셀: GPIO14, LED 12개 (핀·개수 블록에서 변경 가능)
//   조도 센서(CDS): ADC GPIO4, 0~4095 (ATTN 11dB)
//   온습도 센서(DHT11): GPIO27
//   OLED SSD1306 128x64: I2C SDA=GPIO22, SCL=GPIO21
//   터치 센서: TTP224 4채널 모듈 OUT1~OUT4를 GPIO33/32/35/34에 연결
//     VCC는 3.3V(5V 금지: ESP32 GPIO는 5V 입력 불가), GND 공통.
//     모듈 기본 설정(AHLB·TOG 점퍼 열림)은 푸시풀 출력, 터치하면 HIGH라
//     풀업/풀다운 저항이 필요 없습니다. GPIO34/35는 입력 전용이라 내부
//     풀다운이 없어 INPUT으로, GPIO32/33은 INPUT_PULLDOWN으로 설정합니다.
//     전원 인가 후 약 0.5초 교정 시간에는 패드를 만지지 마세요.
//   컬러 센서(TCS34725): I2C SCL=GPIO16, SDA=GPIO17, gain 1x, 240ms
//   블루투스(BLE): Nordic UART 서비스 주변장치, 이름은 블록에서 지정
//   범용 핀: 모드 설정(입력/출력/풀업·풀다운 입력), 디지털 읽기/출력,
//     아날로그 읽기(0~4095), PWM 출력(0~255). GPIO34/35/36/39는 입력
//     전용이라 출력·PWM·내부 풀업/풀다운이 안 됩니다(출력 명령은
//     UNSUPPORTED 응답, 풀업/풀다운 입력은 일반 입력으로 동작).
//
// 다운로드 모드: 블록으로 만든 프로그램을 Preferences에 저장해 전원을
// 켜면 자동 실행합니다. 실행 중에도 실시간 명령을 받으며, PROG_STOP으로
// 중단하거나 새 프로그램 전송(PROG_BEGIN)으로 교체할 수 있습니다.
//
// 보드 설정: ESP32 Dev Module. 필요 라이브러리(Arduino 라이브러리 관리자):
//   Adafruit NeoPixel, DHT sensor library, Adafruit SSD1306,
//   Adafruit TCS34725 (의존 라이브러리 함께 설치)

#include <Wire.h>
#include <Preferences.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Adafruit_NeoPixel.h>
#include <DHT.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_TCS34725.h>
#include <esp_arduino_version.h>
#if ESP_ARDUINO_VERSION_MAJOR >= 4
// ESP32 코어 4.x: 통합 BLE 라이브러리(BLEStream, Nordic UART 서비스)
#include <BLE.h>
#define SEJONG_BLE_STREAM 1
#else
// ESP32 코어 3.x 이하: 기존 BLEDevice API
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#endif

void handleLine(String line);

int fieldInt(const String &line, int index) {
  int start = line.indexOf(':');
  if (start < 0) return 0;
  start++;
  for (int i = 0; i < index; i++) {
    int next = line.indexOf(':', start);
    if (next < 0) return 0;
    start = next + 1;
  }
  int end = line.indexOf(':', start);
  return (end < 0 ? line.substring(start) : line.substring(start, end)).toInt();
}

String fieldText(const String &line, int index) {
  int start = line.indexOf(':');
  if (start < 0) return "";
  start++;
  for (int i = 0; i < index; i++) {
    int next = line.indexOf(':', start);
    if (next < 0) return "";
    start = next + 1;
  }
  int end = line.indexOf(':', start);
  return end < 0 ? line.substring(start) : line.substring(start, end);
}

String fieldRest(const String &line, int index) {
  int start = line.indexOf(':');
  if (start < 0) return "";
  start++;
  for (int i = 0; i <= index; i++) {
    int next = line.indexOf(':', start);
    if (next < 0) return "";
    start = next + 1;
  }
  return line.substring(start);
}

void replySensor(const String &key, float value) {
  Serial.print(F("SENSOR:"));
  Serial.print(key);
  Serial.print(':');
  if (value == (long)value) Serial.println((long)value);
  else Serial.println(value, 1);
}


// ---- Wi-Fi / HTTP (세종랩 Wi-Fi 확장, NET_ 프로토콜) ----
// 보드가 직접 Wi-Fi에 연결하고 HTTP 요청을 보냅니다. 다운로드 모드
// 프로그램에서도 같은 명령이 실행됩니다. 계정/비밀번호와 파라미터
// 키/값은 콜론이 들어갈 수 있어 탭으로 구분합니다.
String netHttpParams;   // "키\t값\n" 목록, 요청 후 비움
String netHttpHeaders;  // "이름: 값\n" 목록, 요청 후 비움
String netHttpBody = "";
int netHttpStatus = 0;
int netLastError = 0;

String netUrlEncode(const String &text) {
  String out;
  for (unsigned int i = 0; i < text.length(); i++) {
    char c = text[i];
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
        (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' ||
        c == '~') {
      out += c;
    } else if (c == ' ') {
      out += '+';
    } else {
      char buf[4];
      snprintf(buf, sizeof(buf), "%%%02X", (uint8_t)c);
      out += buf;
    }
  }
  return out;
}

// 응답 본문을 한 줄 프로토콜에 실을 수 있게 이스케이프합니다.
String netEscapeBody(const String &text) {
  String out;
  for (unsigned int i = 0; i < text.length(); i++) {
    char c = text[i];
    if (c == '\\') out += "\\\\";
    else if (c == '\n') out += "\\n";
    else if (c == '\r') out += "\\r";
    else out += c;
  }
  return out;
}

void netReplyValue(const String &key, const String &value) {
  Serial.print(F("VALUE:"));
  Serial.print(key);
  Serial.print(':');
  Serial.println(value);
}

// "명령:앞부분\t뒷부분"에서 탭 앞뒤를 나눕니다.
bool netSplitTab(const String &line, String &head, String &tail) {
  int colon = line.indexOf(':');
  int tab = line.indexOf('\t');
  if (colon < 0 || tab < 0) return false;
  head = line.substring(colon + 1, tab);
  tail = line.substring(tab + 1);
  return true;
}

bool handleNetCommand(const String &line) {
  if (!line.startsWith("NET_")) return false;

  if (line.startsWith("NET_WIFI_CONNECT:")) {
    String ssid, pass;
    if (!netSplitTab(line, ssid, pass) || ssid.length() == 0) {
      Serial.println(F("UNSUPPORTED:NET_WIFI_CONNECT"));
      return true;
    }
    WiFi.mode((WiFi.getMode() & WIFI_AP) ? WIFI_AP_STA : WIFI_STA);
    WiFi.begin(ssid.c_str(), pass.length() ? pass.c_str() : nullptr);
    uint32_t deadline = millis() + 20000;
    while (WiFi.status() != WL_CONNECTED && millis() < deadline) {
      delay(200);
    }
    if (WiFi.status() == WL_CONNECTED) {
      netLastError = 0;
      Serial.println(F("OK:NET_WIFI_CONNECT"));
    } else {
      netLastError = (int)WiFi.status();
      Serial.println(F("UNSUPPORTED:NET_WIFI_CONNECT"));
    }
  } else if (line == "NET_WIFI_CONNECTED") {
    Serial.print(F("SENSOR:NET_WIFI_CONNECTED:"));
    Serial.println(WiFi.status() == WL_CONNECTED ? 1 : 0);
  } else if (line == "NET_WIFI_DISCONNECT") {
    WiFi.disconnect();
    Serial.println(F("OK:NET_WIFI_DISCONNECT"));
  } else if (line.startsWith("NET_WIFI_CONFIG:")) {
    String item = fieldText(line, 0);
    String value = "";
    if (item == "IP") value = WiFi.localIP().toString();
    else if (item == "SSID") value = WiFi.SSID();
    else if (item == "MAC") value = WiFi.macAddress();
    else if (item == "RSSI") value = String(WiFi.RSSI());
    else if (item == "GATEWAY") value = WiFi.gatewayIP().toString();
    netReplyValue("NET_WIFI_CONFIG_" + item, value);
  } else if (line.startsWith("NET_WIFI_AP:")) {
    String ssid, pass;
    if (!netSplitTab(line, ssid, pass) || ssid.length() == 0) {
      Serial.println(F("UNSUPPORTED:NET_WIFI_AP"));
      return true;
    }
    WiFi.mode((WiFi.getMode() & WIFI_STA) ? WIFI_AP_STA : WIFI_AP);
    // 비밀번호는 8자 이상일 때만 적용됩니다(짧으면 열린 AP).
    bool ok = WiFi.softAP(ssid.c_str(),
                          pass.length() >= 8 ? pass.c_str() : nullptr);
    Serial.println(ok ? F("OK:NET_WIFI_AP") : F("UNSUPPORTED:NET_WIFI_AP"));
  } else if (line == "NET_WIFI_AP_IP") {
    netReplyValue("NET_WIFI_AP_IP", WiFi.softAPIP().toString());
  } else if (line == "NET_WIFI_DEBUG") {
    netReplyValue("NET_WIFI_DEBUG",
                  "상태 " + String((int)WiFi.status()) + " IP " +
                  WiFi.localIP().toString() + " 신호 " +
                  String(WiFi.RSSI()) + " AP " +
                  WiFi.softAPIP().toString());
  } else if (line == "NET_WIFI_ERROR") {
    netReplyValue("NET_WIFI_ERROR", String(netLastError));
  } else if (line.startsWith("NET_HTTP_PARAM:")) {
    String key, value;
    if (netSplitTab(line, key, value) && key.length()) {
      netHttpParams += key + "\t" + value + "\n";
    }
    Serial.println(F("OK:NET_HTTP_PARAM"));
  } else if (line.startsWith("NET_HTTP_HEADER:")) {
    String header = line.substring(16);
    header.trim();
    if (header.length()) netHttpHeaders += header + "\n";
    Serial.println(F("OK:NET_HTTP_HEADER"));
  } else if (line.startsWith("NET_HTTP_REQUEST:")) {
    String method = fieldText(line, 0);
    int timeout = constrain(fieldInt(line, 1), 1000, 60000);
    String url = fieldRest(line, 1);
    url.trim();
    // 파라미터를 쿼리 문자열(GET) 또는 폼 본문(POST)으로 만듭니다.
    String query;
    int start = 0;
    while (start < (int)netHttpParams.length()) {
      int nl = netHttpParams.indexOf('\n', start);
      if (nl < 0) break;
      String pair = netHttpParams.substring(start, nl);
      int tab = pair.indexOf('\t');
      if (tab > 0) {
        if (query.length()) query += '&';
        query += netUrlEncode(pair.substring(0, tab)) + "=" +
                 netUrlEncode(pair.substring(tab + 1));
      }
      start = nl + 1;
    }
    bool post = method == "POST";
    if (!post && query.length()) {
      url += (url.indexOf('?') >= 0 ? "&" : "?") + query;
    }
    WiFiClient plainClient;
    WiFiClientSecure secureClient;
    secureClient.setInsecure();
    HTTPClient http;
    bool began = url.startsWith("https://") ?
        http.begin(secureClient, url) : http.begin(plainClient, url);
    if (!began) {
      netHttpStatus = 0;
      netLastError = -1;
      netHttpBody = "";
      netHttpParams = "";
      netHttpHeaders = "";
      Serial.println(F("UNSUPPORTED:NET_HTTP_REQUEST"));
      return true;
    }
    http.setTimeout(timeout);
    http.setConnectTimeout(min(timeout, 10000));
    bool hasContentType = false;
    start = 0;
    while (start < (int)netHttpHeaders.length()) {
      int nl = netHttpHeaders.indexOf('\n', start);
      if (nl < 0) break;
      String header = netHttpHeaders.substring(start, nl);
      int colon = header.indexOf(':');
      if (colon > 0) {
        String name = header.substring(0, colon);
        String value = header.substring(colon + 1);
        name.trim();
        value.trim();
        if (name.equalsIgnoreCase("Content-Type")) hasContentType = true;
        http.addHeader(name, value);
      }
      start = nl + 1;
    }
    if (post && !hasContentType) {
      http.addHeader("Content-Type", "application/x-www-form-urlencoded");
    }
    int code = post ? http.POST(query) : http.GET();
    netHttpStatus = code;
    netLastError = code < 0 ? code : 0;
    netHttpBody = code > 0 ? http.getString() : "";
    if (netHttpBody.length() > 4096) {
      netHttpBody = netHttpBody.substring(0, 4096);
    }
    http.end();
    netHttpParams = "";
    netHttpHeaders = "";
    Serial.print(F("SENSOR:NET_HTTP_STATUS:"));
    Serial.println(netHttpStatus);
    Serial.println(F("OK:NET_HTTP_REQUEST"));
  } else if (line == "NET_HTTP_STATUS") {
    Serial.print(F("SENSOR:NET_HTTP_STATUS:"));
    Serial.println(netHttpStatus);
  } else if (line.startsWith("NET_HTTP_READ:")) {
    String mode = fieldText(line, 0);
    String text = netHttpBody;
    if (mode != "ALL") {
      int nl = text.indexOf('\n');
      if (nl >= 0) text = text.substring(0, nl);
      text.trim();
    }
    netReplyValue("NET_HTTP_READ_" + mode, netEscapeBody(text));
  } else {
    int colon = line.indexOf(':');
    Serial.print(F("UNSUPPORTED:"));
    Serial.println(colon < 0 ? line : line.substring(0, colon));
  }
  return true;
}

// ---- 네오픽셀 ----
Adafruit_NeoPixel *neo = nullptr;
int neoPin = -1;
int neoCount = 0;

void neoInit(int pin, int count) {
  if (neo && pin == neoPin && count == neoCount) return;
  delete neo;
  neoPin = pin;
  neoCount = count;
  neo = new Adafruit_NeoPixel(count, pin, NEO_GRB + NEO_KHZ800);
  neo->begin();
  neo->clear();
  neo->show();
}

uint32_t parseColor(const String &text) {
  String hex = text;
  if (hex.startsWith("#")) hex = hex.substring(1);
  long value = strtol(hex.c_str(), nullptr, 16);
  return neo ? neo->Color((value >> 16) & 0xFF, (value >> 8) & 0xFF, value & 0xFF) : 0;
}

// ---- 온습도(DHT11) ----
DHT *dht = nullptr;
int dhtPin = -1;
float dhtTempCache = 0;
float dhtHumiCache = 0;
unsigned long dhtLastRead = 0;

void dhtMeasure(int pin) {
  if (!dht || pin != dhtPin) {
    delete dht;
    dhtPin = pin;
    dht = new DHT(pin, DHT11);
    dht->begin();
    dhtLastRead = 0;
  }
  // DHT11은 1초 간격으로만 읽을 수 있어 최근 값을 재사용합니다.
  if (dhtLastRead && millis() - dhtLastRead < 1000) return;
  dhtLastRead = millis();
  float temp = dht->readTemperature();
  float humi = dht->readHumidity();
  if (!isnan(temp)) dhtTempCache = temp;
  if (!isnan(humi)) dhtHumiCache = humi;
}

// ---- OLED(SSD1306) ----
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
bool oledReady = false;

bool oledInit(int sda, int scl) {
  Wire.begin(sda, scl);
  oledReady = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  if (oledReady) {
    oled.clearDisplay();
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.display();
  }
  return oledReady;
}

// OLED 이미지: 128x64 흑백 비트맵 1024바이트를 base64 청크로 받습니다.
//   E32_OLED_IMG_BEGIN:128:64:1024
//   E32_OLED_IMG_DATA:<오프셋>:<base64>  (청크마다 OK 응답)
//   E32_OLED_IMG_END                     (표시 후 OK:E32_OLED_IMG)
uint8_t oledImgBuffer[1024];
int oledImgReceived = 0;
bool oledImgActive = false;
bool oledImgShown = false;

int base64Value(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

int base64Decode(const String &text, uint8_t *out, int outMax) {
  int written = 0;
  int accumulator = 0;
  int bits = 0;
  for (size_t i = 0; i < text.length(); i++) {
    int value = base64Value(text[i]);
    if (value < 0) continue; // '=' 패딩 포함
    accumulator = (accumulator << 6) | value;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      if (written < outMax) out[written++] = (accumulator >> bits) & 0xFF;
    }
  }
  return written;
}

// ---- 컬러 센서(TCS34725) ----
Adafruit_TCS34725 tcs(TCS34725_INTEGRATIONTIME_240MS, TCS34725_GAIN_1X);
bool tcsReady = false;
int tcsRgb[3] = {0, 0, 0};
unsigned long tcsLastRead = 0;

bool colorInit(int scl, int sda) {
  Wire1.begin(sda, scl);
  tcsReady = tcs.begin(0x29, &Wire1);
  tcsLastRead = 0;
  return tcsReady;
}

void colorMeasure() {
  if (!tcsReady) return;
  if (tcsLastRead && millis() - tcsLastRead < 250) return;
  tcsLastRead = millis();
  uint16_t r, g, b, c;
  tcs.getRawData(&r, &g, &b, &c);
  if (c == 0) return;
  // 예제의 read('rgb')처럼 밝기(clear)로 나눠 0~255로 맞춥니다.
  tcsRgb[0] = min(255, (int)(r * 255L / c));
  tcsRgb[1] = min(255, (int)(g * 255L / c));
  tcsRgb[2] = min(255, (int)(b * 255L / c));
}

String colorDominant() {
  colorMeasure();
  if (tcsRgb[0] >= tcsRgb[1] && tcsRgb[0] >= tcsRgb[2]) return "빨강";
  if (tcsRgb[1] >= tcsRgb[2]) return "초록";
  return "파랑";
}

// ---- 터치 센서(TTP224) ----
// OUT1=GPIO33, OUT2=GPIO32, OUT3=GPIO35, OUT4=GPIO34 (수업 예제 기준)
const int TOUCH_PINS[4] = {33, 32, 35, 34};
bool touchLast[4] = {false, false, false, false};
bool touchCandidate[4] = {false, false, false, false};
uint8_t touchStableCount[4] = {0, 0, 0, 0};

void touchPinMode(int pin) {
  // GPIO34~39는 입력 전용이라 내부 풀업/풀다운이 없습니다.
  // TTP224 기본 출력은 푸시풀이라 외부 저항 없이 읽을 수 있습니다.
  pinMode(pin, (pin >= 34 && pin <= 39) ? INPUT : INPUT_PULLDOWN);
}

bool touchPressedRead(int pin) {
  touchPinMode(pin);
  return digitalRead(pin) == HIGH;
}

// TTP224 outputs are already conditioned, so a light debounce is
// enough: two consecutive equal reads 5ms apart. A heavier filter
// (3 reads at 10ms) swallowed short taps entirely.
void touchPoll() {
  static uint32_t lastPoll = 0;
  if (millis() - lastPoll < 5) return;
  lastPoll = millis();
  for (int i = 0; i < 4; i++) {
    bool pressed = digitalRead(TOUCH_PINS[i]) == HIGH;
    if (pressed == touchCandidate[i]) {
      if (touchStableCount[i] < 2) touchStableCount[i]++;
    } else {
      touchCandidate[i] = pressed;
      touchStableCount[i] = 1;
    }
    if (touchStableCount[i] >= 2 && touchCandidate[i] != touchLast[i]) {
      touchLast[i] = touchCandidate[i];
      Serial.print(F("EVENT:E32_TOUCH_"));
      Serial.print(TOUCH_PINS[i]);
      Serial.print(':');
      Serial.println(touchLast[i] ? 1 : 0);
    }
  }
}

// ---- 블루투스(BLE Nordic UART) ----
bool bleReady = false;

void bleReceived(String value) {
  value.trim();
  if (value.length() == 0) return;
  Serial.print(F("BT:"));
  Serial.println(value);
  Serial.print(F("EVENT:E32_BLE:"));
  Serial.println(value);
}

#ifdef SEJONG_BLE_STREAM
BLEStream bleSerial;
String bleBuffer = "";
unsigned long bleLastByte = 0;

void bleInit(const String &name) {
  if (bleReady) return; // 이름 변경은 보드 재시작 후 다시 시작해야 합니다.
  bleReady = (bool)bleSerial.begin(name.c_str());
}

void bleSend(const String &text) {
  if (bleReady) bleSerial.print(text);
}

// 수신 바이트를 모았다가 줄바꿈이나 100ms 무입력 시 한 값으로 전달합니다.
void blePoll() {
  if (!bleReady) return;
  while (bleSerial.available()) {
    int c = bleSerial.read();
    if (c < 0) break;
    bleLastByte = millis();
    if (c == '\n' || c == '\r') {
      bleReceived(bleBuffer);
      bleBuffer = "";
    } else {
      bleBuffer += (char)c;
    }
  }
  if (bleBuffer.length() && millis() - bleLastByte > 100) {
    bleReceived(bleBuffer);
    bleBuffer = "";
  }
}
#else
BLECharacteristic *bleTx = nullptr;

class BleServerCallbacks : public BLEServerCallbacks {
  void onDisconnect(BLEServer *server) override {
    server->startAdvertising();
  }
};

class BleRxCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *characteristic) override {
    bleReceived(characteristic->getValue().c_str());
  }
};

void bleInit(const String &name) {
  if (bleReady) return; // 이름 변경은 보드 재시작 후 다시 시작해야 합니다.
  BLEDevice::init(name.c_str());
  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new BleServerCallbacks());
  BLEService *service = server->createService("6E400001-B5A3-F393-E0A9-E50E24DCCA9E");
  bleTx = service->createCharacteristic(
      "6E400003-B5A3-F393-E0A9-E50E24DCCA9E",
      BLECharacteristic::PROPERTY_NOTIFY);
  bleTx->addDescriptor(new BLE2902());
  BLECharacteristic *rx = service->createCharacteristic(
      "6E400002-B5A3-F393-E0A9-E50E24DCCA9E",
      BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  rx->setCallbacks(new BleRxCallbacks());
  service->start();
  BLEAdvertising *advertising = BLEDevice::getAdvertising();
  advertising->addServiceUUID(service->getUUID());
  advertising->setScanResponse(true);
  BLEDevice::startAdvertising();
  bleReady = true;
}

void bleSend(const String &text) {
  if (bleReady && bleTx) {
    bleTx->setValue(text.c_str());
    bleTx->notify();
  }
}

void blePoll() {}
#endif

// ---- 저장 프로그램(다운로드 모드) ----
// 전송 프로토콜:
//   PROG_BEGIN:<줄수>:<바이트수> / PROG_LINE:<번호>:<명령> / PROG_END
//   -> 저장 후 SENSOR:PROG_SAVED:<바이트수> 응답, 바로 실행 시작
//   PROG_RUN 실행, PROG_STOP 중단, PROG_CLEAR 저장 삭제,
//   PROG_INFO -> SENSOR:PROG_LINES:<줄수>
// 프로그램 명령: CMD:<장치명령>, WAIT:<ms>, REPEAT:<n>..END, FOREVER..END,
//   BREAK, IF:<센서식>:<비교>:<값>..[ELSE..]END, UNTIL:<센서식>:<비교>:<값>
Preferences progPrefs;
const int PROG_MAX_BYTES = 4096;
const int PROG_MAX_LINES = 128;
String progText = "";
uint16_t progOffsets[128];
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
  progPrefs.begin("sejonglab", false);
  progPrefs.putString("program", progText);
  progPrefs.end();
}

void progLoad() {
  progPrefs.begin("sejonglab", true);
  progText = progPrefs.getString("program", "");
  progPrefs.end();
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
  if (expr.startsWith("E32_DREAD:")) {
    return digitalRead(expr.substring(10).toInt()) == HIGH ? 1 : 0;
  }
  if (expr.startsWith("E32_AREAD:")) {
    int pin = expr.substring(10).toInt();
    analogSetPinAttenuation(pin, ADC_11db);
    return analogRead(pin);
  }
  if (expr.startsWith("E32_CDS:")) {
    int pin = expr.substring(8).toInt();
    analogSetPinAttenuation(pin, ADC_11db);
    return analogRead(pin);
  }
  if (expr.startsWith("E32_DHT_TEMP:")) {
    dhtMeasure(expr.substring(13).toInt());
    return dhtTempCache;
  }
  if (expr.startsWith("E32_DHT_HUMI:")) {
    dhtMeasure(expr.substring(13).toInt());
    return dhtHumiCache;
  }
  if (expr.startsWith("E32_TOUCH:")) {
    return touchPressedRead(expr.substring(10).toInt()) ? 1 : 0;
  }
  if (expr.startsWith("E32_COLOR:")) {
    colorMeasure();
    String channel = expr.substring(10);
    if (channel == "R") return tcsRgb[0];
    if (channel == "G") return tcsRgb[1];
    if (channel == "B") return tcsRgb[2];
    return 0;
  }
  if (expr == "NET_WIFI_CONNECTED") {
    return WiFi.status() == WL_CONNECTED ? 1 : 0;
  }
  if (expr == "NET_HTTP_STATUS") return netHttpStatus;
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
    progText = ""; // 수신 버퍼로 재사용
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

bool pinInputOnly(int pin) {
  return pin >= 34 && pin <= 39;
}

void handleLine(String line) {
  line.trim();
  if (line.length() == 0) return;
  if (handleProgramCommand(line)) return;
  if (handleNetCommand(line)) return;

  if (line.startsWith("E32_PIN_MODE:")) {
    int pin = fieldInt(line, 0);
    String mode = fieldText(line, 1);
    if (mode == "OUTPUT" && pinInputOnly(pin)) {
      Serial.println(F("UNSUPPORTED:E32_PIN_MODE"));
    } else if (mode == "OUTPUT") {
      pinMode(pin, OUTPUT);
      Serial.println(F("OK:E32_PIN_MODE"));
    } else if (mode == "INPUT_PULLUP" && !pinInputOnly(pin)) {
      pinMode(pin, INPUT_PULLUP);
      Serial.println(F("OK:E32_PIN_MODE"));
    } else if (mode == "INPUT_PULLDOWN" && !pinInputOnly(pin)) {
      pinMode(pin, INPUT_PULLDOWN);
      Serial.println(F("OK:E32_PIN_MODE"));
    } else {
      // 입력 전용 핀의 풀업/풀다운 요청은 일반 입력으로 동작합니다.
      pinMode(pin, INPUT);
      Serial.println(F("OK:E32_PIN_MODE"));
    }
  } else if (line.startsWith("E32_DREAD:")) {
    int pin = fieldInt(line, 0);
    replySensor("E32_DREAD_" + String(pin), digitalRead(pin) == HIGH ? 1 : 0);
  } else if (line.startsWith("E32_DWRITE:")) {
    int pin = fieldInt(line, 0);
    if (pinInputOnly(pin)) {
      Serial.println(F("UNSUPPORTED:E32_DWRITE"));
    } else {
      pinMode(pin, OUTPUT);
      digitalWrite(pin, fieldInt(line, 1) ? HIGH : LOW);
      Serial.println(F("OK:E32_DWRITE"));
    }
  } else if (line.startsWith("E32_AREAD:")) {
    int pin = fieldInt(line, 0);
    analogSetPinAttenuation(pin, ADC_11db);
    replySensor("E32_AREAD_" + String(pin), analogRead(pin));
  } else if (line.startsWith("E32_PWM:")) {
    int pin = fieldInt(line, 0);
    if (pinInputOnly(pin)) {
      Serial.println(F("UNSUPPORTED:E32_PWM"));
    } else {
      analogWrite(pin, constrain(fieldInt(line, 1), 0, 255));
      Serial.println(F("OK:E32_PWM"));
    }
  } else if (line.startsWith("E32_NEO_INIT:")) {
    neoInit(fieldInt(line, 0), constrain(fieldInt(line, 1), 1, 300));
    Serial.println(F("OK:E32_NEO_INIT"));
  } else if (line.startsWith("E32_NEO_SET_RGB:")) {
    if (!neo) neoInit(14, 12);
    neo->setPixelColor(fieldInt(line, 0),
                       neo->Color(fieldInt(line, 1), fieldInt(line, 2), fieldInt(line, 3)));
    neo->show();
    Serial.println(F("OK:E32_NEO_SET_RGB"));
  } else if (line.startsWith("E32_NEO_SET:")) {
    if (!neo) neoInit(14, 12);
    neo->setPixelColor(fieldInt(line, 0), parseColor(fieldText(line, 1)));
    neo->show();
    Serial.println(F("OK:E32_NEO_SET"));
  } else if (line.startsWith("E32_NEO_ALL:")) {
    if (!neo) neoInit(14, 12);
    neo->fill(parseColor(fieldText(line, 0)));
    neo->show();
    Serial.println(F("OK:E32_NEO_ALL"));
  } else if (line == "E32_NEO_OFF") {
    if (!neo) neoInit(14, 12);
    neo->clear();
    neo->show();
    Serial.println(F("OK:E32_NEO_OFF"));
  } else if (line.startsWith("E32_NEO_BRIGHT:")) {
    if (!neo) neoInit(14, 12);
    neo->setBrightness(constrain(fieldInt(line, 0), 0, 255));
    neo->show();
    Serial.println(F("OK:E32_NEO_BRIGHT"));
  } else if (line.startsWith("E32_CDS:")) {
    int pin = fieldInt(line, 0);
    analogSetPinAttenuation(pin, ADC_11db);
    replySensor("E32_CDS_" + String(pin), analogRead(pin));
  } else if (line.startsWith("E32_DHT_TEMP:")) {
    int pin = fieldInt(line, 0);
    dhtMeasure(pin);
    replySensor("E32_DHT_TEMP_" + String(pin), dhtTempCache);
  } else if (line.startsWith("E32_DHT_HUMI:")) {
    int pin = fieldInt(line, 0);
    dhtMeasure(pin);
    replySensor("E32_DHT_HUMI_" + String(pin), dhtHumiCache);
  } else if (line.startsWith("E32_OLED_INIT:")) {
    if (oledInit(fieldInt(line, 0), fieldInt(line, 1))) {
      Serial.println(F("OK:E32_OLED_INIT"));
    } else {
      Serial.println(F("UNSUPPORTED:E32_OLED_INIT"));
    }
  } else if (line.startsWith("E32_OLED_TEXT:")) {
    if (!oledReady) oledInit(22, 21);
    if (oledReady) {
      oled.setCursor(fieldInt(line, 0), fieldInt(line, 1));
      oled.print(fieldRest(line, 1));
      oled.display();
      Serial.println(F("OK:E32_OLED_TEXT"));
    } else {
      Serial.println(F("UNSUPPORTED:E32_OLED_TEXT"));
    }
  } else if (line == "E32_OLED_CLEAR") {
    if (!oledReady) oledInit(22, 21);
    if (oledReady) {
      oled.clearDisplay();
      oled.display();
      Serial.println(F("OK:E32_OLED_CLEAR"));
    } else {
      Serial.println(F("UNSUPPORTED:E32_OLED_CLEAR"));
    }
  } else if (line.startsWith("E32_OLED_IMG_BEGIN:")) {
    if (!oledReady) oledInit(22, 21);
    oledImgActive = oledReady && fieldInt(line, 2) == 1024;
    oledImgShown = false;
    oledImgReceived = 0;
    memset(oledImgBuffer, 0, sizeof(oledImgBuffer));
    Serial.println(oledImgActive ? F("OK:E32_OLED_IMG_BEGIN") :
                                    F("UNSUPPORTED:E32_OLED_IMG_BEGIN"));
  } else if (line.startsWith("E32_OLED_IMG_DATA:")) {
    int offset = fieldInt(line, 0);
    if (oledImgActive && offset >= 0 && offset < 1024) {
      int written = base64Decode(fieldRest(line, 0),
                                  oledImgBuffer + offset, 1024 - offset);
      if (offset + written > oledImgReceived) {
        oledImgReceived = offset + written;
      }
      Serial.print(F("OK:E32_OLED_IMG_DATA:"));
      Serial.println(offset);
    } else {
      Serial.println(F("UNSUPPORTED:E32_OLED_IMG_DATA"));
    }
  } else if (line == "E32_OLED_IMG_END") {
    // Idempotent: a retried END (lost ACK) redisplays the same image.
    if ((oledImgActive || oledImgShown) && oledReady) {
      oled.clearDisplay();
      oled.drawBitmap(0, 0, oledImgBuffer, 128, 64, SSD1306_WHITE);
      oled.display();
      oledImgActive = false;
      oledImgShown = true;
      Serial.println(F("OK:E32_OLED_IMG"));
    } else {
      Serial.println(F("UNSUPPORTED:E32_OLED_IMG"));
    }
  } else if (line.startsWith("E32_TOUCH:")) {
    int pin = fieldInt(line, 0);
    replySensor("E32_TOUCH_" + String(pin), touchPressedRead(pin) ? 1 : 0);
  } else if (line.startsWith("E32_COLOR_INIT:")) {
    if (colorInit(fieldInt(line, 0), fieldInt(line, 1))) {
      Serial.println(F("OK:E32_COLOR_INIT"));
    } else {
      Serial.println(F("UNSUPPORTED:E32_COLOR_INIT"));
    }
  } else if (line.startsWith("E32_COLOR:")) {
    if (!tcsReady) colorInit(16, 17);
    colorMeasure();
    String channel = fieldText(line, 0);
    int value = channel == "R" ? tcsRgb[0] : (channel == "G" ? tcsRgb[1] : tcsRgb[2]);
    replySensor("E32_COLOR_" + channel, value);
  } else if (line == "E32_COLOR_DOM") {
    if (!tcsReady) colorInit(16, 17);
    Serial.print(F("VALUE:E32_COLOR_DOM:"));
    Serial.println(colorDominant());
  } else if (line.startsWith("E32_BLE_INIT:")) {
    bleInit(line.length() > 13 ? line.substring(13) : "SEJONGLAB");
    Serial.println(F("OK:E32_BLE_INIT"));
  } else if (line.startsWith("E32_BLE_SEND:")) {
    bleSend(line.substring(13));
    Serial.println(F("OK:E32_BLE_SEND"));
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
  } else if (line == "PY_END") {
    Serial.println(F("OK:PY_END"));
  } else {
    int colon = line.indexOf(':');
    Serial.print(F("UNSUPPORTED:"));
    Serial.println(colon < 0 ? line : line.substring(0, colon));
  }
}

void setup() {
  // Larger RX buffer: OLED image chunks must not be dropped while a
  // slow command (color measure, OLED redraw) blocks the loop.
  Serial.setRxBufferSize(1024);
  Serial.begin(115200);
  for (int i = 0; i < 4; i++) {
    touchPinMode(TOUCH_PINS[i]);
    touchLast[i] = digitalRead(TOUCH_PINS[i]) == HIGH;
    touchCandidate[i] = touchLast[i];
  }
  delay(500);
  Serial.println(F("READY"));
  progLoad();
  progStart();
}

void loop() {
  touchPoll();
  progTick();
  blePoll();
  if (Serial.available()) {
    handleLine(Serial.readStringUntil('\n'));
    // A slow command may have blocked polling; sample again right
    // away so a press that is still held is reported immediately.
    touchPoll();
  }
}
