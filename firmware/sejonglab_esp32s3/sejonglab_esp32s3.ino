// 세종랩 ESP32-S3 펌웨어 (일반 ESP32-S3-WROOM-1 개발보드 / UNIHIKER K10 /
// ESP32-S3 카메라 보드 / XIAO ESP32S3 Sense)
// 보드별 빌드는 firmware/ 아래 각 스케치가 SEJONG_K10, SEJONG_S3CAM,
// SEJONG_XIAO_SENSE 중 하나를 정의하고 이 파일을 포함합니다.
// K10 빌드는 DFRobot 공식 BSP(UNIHIKER:esp32)의 unihiker_k10/AIRecognition/
// asr 라이브러리(MIT)로 화면·카메라·RGB LED·버튼·센서·오디오·AI 얼굴/QR/
// 동작 감지·음성 인식/합성을 제어합니다. 음성 인식은 중국어/영어, 음성
// 합성은 중국어 모델에서만 동작하며 모델 파티션이 보드에 있어야 합니다.
// 카메라 보드와 XIAO Sense에서는 카메라 프레임 캡처가 실제로 동작합니다.
// XIAO Sense에서는 PDM 마이크 소리 레벨과 내장 LED도 동작합니다.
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
// UNIHIKER K10 빌드(SEJONG_K10)는 공식 BSP로 컴파일합니다:
//   arduino-cli core install UNIHIKER:esp32 (추가 보드 URL:
//   https://downloadcd.dfrobot.com.cn/UNIHIKER/package_unihiker_index.json)
//   arduino-cli compile --fqbn UNIHIKER:esp32:k10:CDCOnBoot=cdc,PSRAM=opi
// 공식 라이브러리 출처/라이선스: DFRobot, MIT License (BSP에 포함).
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
#include <HTTPClient.h>
#ifndef SEJONG_K10
// K10은 공식 AI/음성 라이브러리로 앱 파티션이 거의 차 있어 TLS를 넣을
// 공간이 없습니다. K10에서는 http:// 주소만 요청할 수 있습니다.
#include <WiFiClientSecure.h>
#endif
#include <Preferences.h>
#ifndef SEJONG_K10
#include <driver/gpio.h>
#include <driver/rmt_tx.h>
#endif

#if __has_include(<TFT_eSPI.h>)
#define SEJONG_HAS_SCREEN 1
#endif

#if __has_include(<esp_camera.h>)
#define SEJONG_HAS_CAMERA 1
#endif

#ifdef SEJONG_K10
#include <Wire.h>
#include "unihiker_k10.h"
#include "AIRecognition.h"
#include "asr.h"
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
#ifdef SEJONG_K10
class UNIHIKER_K10;
extern UNIHIKER_K10 k10;
#endif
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
#ifndef SEJONG_K10
    WiFiClientSecure secureClient;
#endif
    HTTPClient http;
    bool began;
    if (url.startsWith("https://")) {
#ifdef SEJONG_K10
      began = false;
#else
      secureClient.setInsecure();
      began = http.begin(secureClient, url);
#endif
    } else {
      began = http.begin(plainClient, url);
    }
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

void showLeds() {
#ifdef SEJONG_K10
  // 공식 RGB API로 내장 WS2812 x3을 제어합니다.
  k10.rgb->brightness(ledBrightness);
  for (int i = 0; i < LED_COUNT; i++) k10.rgb->write(i, ledColors[i]);
#elif defined(SEJONG_XIAO_SENSE)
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
// ---- UNIHIKER K10 하드웨어 (공식 라이브러리 기반) ----
// DFRobot 공식 BSP(UNIHIKER:esp32, package_unihiker_index.json)에 포함된
// unihiker_k10 / AIRecognition / asr 라이브러리(MIT, DFRobot)를 사용합니다.
// 화면·카메라·RGB LED·버튼·센서·오디오·AI·음성은 공식 API로 제어하고,
// 세종랩 시리얼 프로토콜과 저장 프로그램 실행기는 공통 코드를 그대로 씁니다.
UNIHIKER_K10 k10;
Music k10Music;
AIRecognition k10Ai;
ASR k10Asr;
AHT20 k10Aht;
uint32_t k10BgColor = 0x000000;
int k10ScreenDir = 2;
bool k10SdReady = false;
bool k10AsrReady = false;

String k10SdPath(String path) {
  path.trim();
  while (path.startsWith("/")) path = path.substring(1);
  return "S:/" + path;
}

void k10EnsureSd() {
  if (k10SdReady) return;
  k10.initSDFile();
  k10SdReady = true;
}

// 확장 포트 핀(P0~P21): 공식 variant의 P0~P16 상수를 사용합니다.
// P0/P1은 아날로그 입력 가능, 나머지는 디지털 전용입니다.
int k10PinGpio(int pin) {
  static const int map[22] = {1, 2, 3, 14, 13, 12, 11, -1, 8, 9, 10, 2,
                              3, 4, 5, 6, 7, -1, -1, 48, 47, -1};
  if (pin < 0 || pin > 21) return -1;
  return map[pin];
}

void k10PinMode(int pin, const String &mode) {
  int gpio = k10PinGpio(pin);
  if (gpio < 0) return;
  if (mode == "OUTPUT") pinMode(gpio, OUTPUT);
  else if (mode == "INPUT_PULLUP") pinMode(gpio, INPUT_PULLUP);
  else if (mode == "INPUT_PULLDOWN") pinMode(gpio, INPUT_PULLDOWN);
  else pinMode(gpio, INPUT);
}

int k10PinRead(int pin) {
  int gpio = k10PinGpio(pin);
  return gpio >= 0 && digitalRead(gpio) == HIGH ? 1 : 0;
}

void k10PinWrite(int pin, int value) {
  int gpio = k10PinGpio(pin);
  if (gpio < 0) return;
  pinMode(gpio, OUTPUT);
  digitalWrite(gpio, value ? HIGH : LOW);
}

bool k10ButtonPressed(const String &btn) {
  if (btn == "B") return k10.buttonB && k10.buttonB->isPressed();
  return k10.buttonA && k10.buttonA->isPressed();
}

void k10InitHardware() {
  // 공식 사용자 프로그램과 같은 초기화 순서입니다.
  k10.begin();
  k10.initScreen(k10ScreenDir);
  k10Ai.initAi();
  k10.initBgCamerImage();
  k10.setBgCamerImage(false);
  k10.creatCanvas();
  k10Ai.switchAiMode(k10Ai.NoMode);
  k10.setScreenBackground(k10BgColor);
  k10.rgb->brightness(ledBrightness);
  k10.rgb->write(-1, 0x000000);
  k10.canvas->canvasText("SEJONGLAB K10", 1, 0xFFFFFF);
  k10.canvas->updateCanvas();
}

bool k10ReadAccel(float &x, float &y, float &z) {
  x = k10.getAccelerometerX();
  y = k10.getAccelerometerY();
  z = k10.getAccelerometerZ();
  return true;
}

bool k10ReadTempHumi(float &tempC, float &humi) {
  tempC = k10Aht.getData(AHT20::eAHT20TempC);
  humi = k10Aht.getData(AHT20::eAHT20HumiRH);
  return tempC >= -40.0f && tempC <= 85.0f;
}

long k10ReadLight() {
  return k10.readALS();
}

// 마이크 소리 레벨 0~100 (공식 readMICData 기반)
int k10SoundLevel() {
  uint64_t data = k10.readMICData();
  if (data == 0) return 0;
  double db = 20.0 * log10((double)data + 1.0);
  return constrain((int)((db - 30.0) * 2.0), 0, 100);
}

float k10NoteFreq(const String &note) {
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

bool handleK10Screen(const String &line) {
  if (line.startsWith("ESP32_SCREEN_INIT:")) {
    int dir = constrain(fieldInt(line, 0), 0, 3);
    if (dir != k10ScreenDir) {
      k10ScreenDir = dir;
      k10.initScreen(dir);
      k10.creatCanvas();
      k10.setScreenBackground(k10BgColor);
    }
  } else if (line.startsWith("ESP32_SCREEN_BG:")) {
    k10BgColor = parseColor(fieldText(line, 0));
    k10.setScreenBackground(k10BgColor);
    k10.canvas->canvasClear();
    k10.canvas->updateCanvas();
  } else if (line == "ESP32_SCREEN_FLUSH") {
    k10.canvas->updateCanvas();
  } else if (line == "ESP32_SCREEN_CLEAR") {
    k10.setScreenBackground(k10BgColor);
    k10.canvas->canvasClear();
    k10.canvas->updateCanvas();
  } else if (line == "ESP32_SCREEN_QR_CLEAR") {
    k10.clearCode();
    k10.canvas->updateCanvas();
  } else if (line.startsWith("ESP32_SCREEN_TEXT_LINE:")) {
    int row = constrain(fieldInt(line, 0), 1, 8);
    k10.canvas->canvasText(fieldRest(line, 1), (uint8_t)row,
                           parseColor(fieldText(line, 1)));
    k10.canvas->updateCanvas();
  } else if (line.startsWith("ESP32_SCREEN_CLEAR_LINE:")) {
    k10.canvas->canvasClear((uint8_t)constrain(fieldInt(line, 0), 1, 8));
    k10.canvas->updateCanvas();
  } else if (line.startsWith("ESP32_SCREEN_TEXT:")) {
    String font = fieldText(line, 2);
    // 공식 캔버스에는 한국어 24x24 글꼴이 있어 한글 텍스트도 표시됩니다.
    Canvas::eFontSize_t fontSize = font.startsWith("16") || font.startsWith("12")
        ? Canvas::eCNAndENFont16 : Canvas::eKoreanFont24x24;
    int wrapWidth = fieldInt(line, 4);
    int count = wrapWidth > 0 ? max(1, wrapWidth / 12) : 50;
    k10.canvas->canvasText(fieldRest(line, 5), fieldInt(line, 0), fieldInt(line, 1),
                           parseColor(fieldText(line, 3)), fontSize, count,
                           fieldInt(line, 5) != 0);
    k10.canvas->updateCanvas();
  } else if (line.startsWith("ESP32_SCREEN_POINT:")) {
    k10.canvas->canvasPoint(fieldInt(line, 0), fieldInt(line, 1),
                            parseColor(fieldText(line, 2)));
    k10.canvas->updateCanvas();
  } else if (line.startsWith("ESP32_SCREEN_LINE_WIDTH:")) {
    k10.canvas->canvasSetLineWidth(constrain(fieldInt(line, 0), 1, 20));
  } else if (line.startsWith("ESP32_SCREEN_LINE:")) {
    k10.canvas->canvasLine(fieldInt(line, 0), fieldInt(line, 1),
                           fieldInt(line, 2), fieldInt(line, 3),
                           parseColor(fieldText(line, 4)));
    k10.canvas->updateCanvas();
  } else if (line.startsWith("ESP32_SCREEN_CIRCLE:")) {
    k10.canvas->canvasCircle(fieldInt(line, 0), fieldInt(line, 1), fieldInt(line, 2),
                             parseColor(fieldText(line, 4)),
                             parseColor(fieldText(line, 5)),
                             fieldInt(line, 3) != 0);
    k10.canvas->updateCanvas();
  } else if (line.startsWith("ESP32_SCREEN_RECT:")) {
    k10.canvas->canvasRectangle(fieldInt(line, 0), fieldInt(line, 1),
                                fieldInt(line, 2), fieldInt(line, 3),
                                parseColor(fieldText(line, 5)),
                                parseColor(fieldText(line, 6)),
                                fieldInt(line, 4) != 0);
    k10.canvas->updateCanvas();
  } else if (line.startsWith("ESP32_SCREEN_QR:")) {
    k10.canvasDrawCode(fieldRest(line, 0));
    k10.canvas->updateCanvas();
  } else if (line.startsWith("ESP32_CAMERA_SHOW:")) {
    k10.setBgCamerImage(fieldInt(line, 0) != 0);
    k10.canvas->updateCanvas();
  } else if (line.startsWith("ESP32_CAMERA_SAVE:")) {
    k10EnsureSd();
    k10.photoSaveToTFCard(k10SdPath(fieldRest(line, 0)));
  } else if (line.startsWith("ESP32_SCREEN_TF_IMAGE:")) {
    k10EnsureSd();
    k10.canvas->canvasDrawImage(fieldInt(line, 1), fieldInt(line, 2),
                                k10SdPath(fieldText(line, 0)));
    k10.canvas->updateCanvas();
  } else if (line.startsWith("ESP32_SCREEN_LOCAL_IMAGE:")) {
    k10EnsureSd();
    k10.canvas->canvasDrawImage(fieldInt(line, 0), fieldInt(line, 1),
                                String("S:/local.bmp"));
    k10.canvas->updateCanvas();
  } else {
    return false;
  }
  int colon = line.indexOf(':');
  Serial.print(F("OK:"));
  Serial.println(colon < 0 ? line : line.substring(0, colon));
  return true;
}

bool handleK10Audio(const String &line) {
  if (line.startsWith("ESP32_NOTE:")) {
    float beats = fieldRest(line, 0).toFloat();
    // 공식 playTone: beat 8000이 한 박자입니다.
    k10Music.playTone((int)k10NoteFreq(fieldText(line, 0)), (int)(beats * 8000));
    Serial.println(F("OK:ESP32_NOTE"));
    return true;
  }
  if (line.startsWith("ESP32_MUSIC_STOP")) {
    k10Music.stopPlayTone();
    k10Music.stopPlayAudio();
    Serial.println(F("OK:ESP32_MUSIC_STOP"));
    return true;
  }
  if (line.startsWith("ESP32_MUSIC:")) {
    String name = fieldRest(line, 0);
    static const char *names[] = {"DADADADUM", "ENTERTAINER", "PRELUDE", "ODE",
        "NYAN", "RINGTONE", "FUNK", "BLUES", "BIRTHDAY", "WEDDING", "FUNERAL",
        "PUNCHLINE", "PYTHON", "BADDY", "CHASE", "BA_DING", "WAWAWAWAA",
        "JUMP_UP", "JUMP_DOWN", "POWER_UP", "POWER_DOWN"};
    // 공식 Melodies 열거형에는 PYTHON이 없어 NYAN으로 대체합니다.
    static const Melodies melodies[] = {DADADADUM, ENTERTAINER, PRELUDE, ODE,
        NYAN, RINGTONE, FUNK, BLUES, BIRTHDAY, WEDDING, FUNERAL, PUNCHLINE,
        NYAN, BADDY, CHASE, BA_DING, WAWAWAWAA, JUMP_UP, JUMP_DOWN,
        POWER_UP, POWER_DOWN};
    for (int i = 0; i < 21; i++) {
      if (name == names[i]) {
        k10Music.playMusic(melodies[i], OnceInBackground);
        Serial.println(F("OK:ESP32_MUSIC"));
        return true;
      }
    }
    return false;
  }
  if (line.startsWith("ESP32_TF_AUDIO_STOP")) {
    k10Music.stopPlayAudio();
    Serial.println(F("OK:ESP32_TF_AUDIO_STOP"));
    return true;
  }
  if (line.startsWith("ESP32_TF_AUDIO:")) {
    k10EnsureSd();
    k10Music.playTFCardAudio(k10SdPath(fieldRest(line, 0)));
    Serial.println(F("OK:ESP32_TF_AUDIO"));
    return true;
  }
  if (line.startsWith("ESP32_AUDIO_RECORD:")) {
    k10EnsureSd();
    k10Music.recordSaveToTFCard(k10SdPath(fieldRest(line, 0)),
                                (uint8_t)constrain(fieldInt(line, 0), 1, 255));
    Serial.println(F("OK:ESP32_AUDIO_RECORD"));
    return true;
  }
  if (line.startsWith("ESP32_MOTION_SENS:")) {
    // 블록 민감도 0(둔감)~100(민감)을 공식 임계값 200~10으로 바꿉니다.
    int level = constrain(fieldInt(line, 0), 0, 100);
    k10Ai.setMotinoThreshold((uint8_t)(200 - level * 190 / 100));
    Serial.println(F("OK:ESP32_MOTION_SENS"));
    return true;
  }
  return false;
}

// 공식 AIRecognition/ASR 기반 AI·음성 명령 처리
bool handleK10AiSpeech(const String &line) {
  if (line.startsWith("ESP32_AI_MODE:")) {
    String mode = fieldRest(line, 0);
    if (mode == "얼굴 감지" || mode == "얼굴 인식") {
      k10.setBgCamerImage(true);
      k10Ai.switchAiMode(k10Ai.Face);
    } else if (mode == "고양이/강아지 얼굴 감지") {
      k10.setBgCamerImage(true);
      k10Ai.switchAiMode(k10Ai.Cat);
    } else if (mode == "QR 코드") {
      k10.setBgCamerImage(true);
      k10Ai.switchAiMode(k10Ai.Code);
    } else if (mode == "동작 감지") {
      k10.setBgCamerImage(true);
      k10Ai.switchAiMode(k10Ai.Move);
    } else {
      return false; // 색상 감지는 공식 AI 모드에 없습니다.
    }
    Serial.println(F("OK:ESP32_AI_MODE"));
    return true;
  }
  if (line.startsWith("ESP32_AI_DETECTED:")) {
    String target = fieldText(line, 0);
    bool detected = false;
    if (target == "얼굴") detected = k10Ai.isDetectContent(k10Ai.Face);
    else if (target == "고양이/강아지 얼굴") detected = k10Ai.isDetectContent(k10Ai.Cat);
    else if (target == "QR 코드") detected = k10Ai.isDetectContent(k10Ai.Code);
    else if (target == "동작") detected = k10Ai.isDetectContent(k10Ai.Move);
    else return false;
    Serial.print(F("SENSOR:ESP32_AI_DETECTED_"));
    Serial.print(target);
    Serial.print(F(":"));
    Serial.println(detected ? 1 : 0);
    return true;
  }
  if (line.startsWith("ESP32_FACE_ATTR:") || line.startsWith("ESP32_PET_ATTR:")) {
    bool pet = line.startsWith("ESP32_PET_ATTR:");
    String attr = fieldText(line, 0);
    AIRecognition::eFaceOrCatData_t type = AIRecognition::Length;
    if (attr == "너비") type = AIRecognition::Width;
    else if (attr == "X") type = AIRecognition::CenterX;
    else if (attr == "Y") type = AIRecognition::CenterY;
    int value = pet ? k10Ai.getCatData(type) : k10Ai.getFaceData(type);
    Serial.print(pet ? F("SENSOR:ESP32_PET_ATTR_") : F("SENSOR:ESP32_FACE_ATTR_"));
    Serial.print(attr);
    Serial.print(F(":"));
    Serial.println(value);
    return true;
  }
  if (line == "ESP32_FACE_LEARN") {
    k10Ai.sendFaceCmd(ENROLL);
    Serial.println(F("OK:ESP32_FACE_LEARN"));
    return true;
  }
  if (line == "ESP32_FACE_RECOGNIZE") {
    k10Ai.sendFaceCmd(RECOGNIZE);
    Serial.println(F("OK:ESP32_FACE_RECOGNIZE"));
    return true;
  }
  if (line == "ESP32_FACE_DONE") {
    Serial.print(F("SENSOR:ESP32_FACE_DONE:"));
    Serial.println(k10Ai.isRecognized() ? 1 : 0);
    return true;
  }
  if (line == "ESP32_FACE_ID") {
    Serial.print(F("SENSOR:ESP32_FACE_ID:"));
    Serial.println(k10Ai.getRecognitionID());
    return true;
  }
  if (line.startsWith("ESP32_FACE_DELETE:")) {
    k10Ai.sendFaceCmd(DELETE, fieldInt(line, 0));
    Serial.println(F("OK:ESP32_FACE_DELETE"));
    return true;
  }
  if (line == "ESP32_FACE_DELETE_ALL") {
    k10Ai.sendFaceCmd(DELETEALL);
    Serial.println(F("OK:ESP32_FACE_DELETE_ALL"));
    return true;
  }
  if (line == "ESP32_QR_READ") {
    Serial.print(F("VALUE:ESP32_QR:"));
    Serial.println(k10Ai.getQrCodeContent());
    return true;
  }
  if (line.startsWith("ESP32_SPEECH_SETUP:")) {
    String mode = fieldText(line, 0);
    String lang = fieldText(line, 2);
    if (lang == "한국어") return false; // 공식 ASR은 중국어/영어만 지원합니다.
    k10Asr.asrInit(mode == "한 번" ? ONCE : CONTINUOUS,
                   lang == "영어" ? EN_MODE : CN_MODE,
                   (uint16_t)constrain(fieldInt(line, 1), 0, 60000));
    unsigned long startedAt = millis();
    while (k10Asr._asrState == 0 && millis() - startedAt < 8000) delay(100);
    k10AsrReady = k10Asr._asrState != 0;
    if (!k10AsrReady) return false;
    Serial.println(F("OK:ESP32_SPEECH_SETUP"));
    return true;
  }
  if (line.startsWith("ESP32_SPEECH_CMD:")) {
    if (!k10AsrReady) return false;
    k10Asr.addASRCommand((uint8_t)fieldInt(line, 0), fieldRest(line, 0));
    Serial.println(F("OK:ESP32_SPEECH_CMD"));
    return true;
  }
  if (line.startsWith("ESP32_SPEECH_DETECTED:")) {
    Serial.print(F("SENSOR:ESP32_SPEECH_DETECTED_"));
    Serial.print(fieldInt(line, 0));
    Serial.print(F(":"));
    Serial.println(k10AsrReady && k10Asr.isDetectCmdID((uint8_t)fieldInt(line, 0)) ? 1 : 0);
    return true;
  }
  if (line == "ESP32_SPEECH_AWAKE") {
    Serial.print(F("SENSOR:ESP32_SPEECH_AWAKE:"));
    Serial.println(k10AsrReady && k10Asr.isWakeUp() ? 1 : 0);
    return true;
  }
  if (line.startsWith("ESP32_TTS_SPEED:")) {
    k10Asr.setAsrSpeed((uint8_t)constrain(fieldInt(line, 0), 0, 5));
    Serial.println(F("OK:ESP32_TTS_SPEED"));
    return true;
  }
  if (line.startsWith("ESP32_TTS:")) {
    // 음성 합성은 중국어 모델에서만 동작합니다(공식 문서).
    k10Asr.speak(fieldRest(line, 0));
    Serial.println(F("OK:ESP32_TTS"));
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
#elif defined(SEJONG_K10)
    return k10SoundLevel();
#else
    return 0;
#endif
  }
  if (expr == "NET_WIFI_CONNECTED") {
    return WiFi.status() == WL_CONNECTED ? 1 : 0;
  }
  if (expr == "NET_HTTP_STATUS") return netHttpStatus;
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
  if (handleNetCommand(line)) return;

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
    if (gpio >= 0) analogWrite(gpio, map(value, 0, 1023, 0, 255));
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
    if (handleK10AiSpeech(line)) return;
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
  // 버튼 상태 폴링은 20ms 간격으로 제한합니다.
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
