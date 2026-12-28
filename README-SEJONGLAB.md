# 세종랩 플랫폼 (SejongLab Platform)

오픈소스 스크래치 편집기(scratch-editor)를 포크해 만든 세종랩의 블록코딩 플랫폼입니다.
수강생이 기존 아두이노·ESP32 보드를 Web Serial로 연결해 제어하는 것을 목표로 합니다.
배포 주소: https://sejonglab-platform.pages.dev

> 이 프로젝트는 Scratch Foundation과 제휴·보증 관계가 없습니다.
> Scratch 이름·로고·고양이 캐릭터는 Scratch Foundation의 상표이며 이 플랫폼에서 사용하지 않습니다.

## 현재 상태

- 공식 scratch-editor 소스(16.1.0) 포크, 세종랩 브랜딩, 기본 스프라이트(세종 로봇), 기본 언어 한국어
- 스크래치 고양이 스프라이트/모양을 라이브러리에서 제거, 공식 사이트 링크 제거
- 정보 메뉴에 비제휴·라이선스 고지 추가
- **세종랩 아두이노** 확장 블록 (`packages/scratch-vm/src/extensions/sejonglab_arduino`)
  - 연결/해제/연결됨?, 핀 켜기·끄기(기본 6), 서보(기본 8), 센서값(기본 A0)
  - 1602 I2C LCD, 온습도(DHT), 초음파(HC-SR04), HC-06 블루투스, 수동부저, RGB LED,
    LED, 토양수분, 조도, 버튼, 네오픽셀, MP3(DFPlayer),
    서보모터 1~4, 모터 M1/M2(L298N), 도트매트릭스(MAX7219)
  - 모든 세트 블록에서 핀 번호를 메뉴로 선택할 수 있습니다.
- **세종랩 ESP32** 확장 블록 34개 (`packages/scratch-vm/src/extensions/sejonglab_esp32`)
  - 범용 핀: 모드 설정(입력/출력/풀업·풀다운 입력), 디지털 읽기/출력,
    아날로그 읽기(0~4095), PWM 출력(0~255). GPIO34/35/36/39는 입력
    전용이라 메뉴에 표시되며 출력·PWM·내부 풀업/풀다운이 안 됩니다.
  - 기본 ESP32 보드 수업 예제 기준: 네오픽셀(GPIO14, 12개), 조도 CDS(ADC GPIO4),
    온습도 DHT11(GPIO27), OLED SSD1306(SDA22/SCL21), 터치(GPIO33/32/35/34),
    컬러 TCS34725(SCL16/SDA17), 블루투스 BLE. 핀은 예제 기본값 + 메뉴 선택 가능.
  - 터치 모듈(TTP224 4채널): VCC=3.3V(5V 금지), GND 공통,
    OUT1=GPIO33, OUT2=GPIO32, OUT3=GPIO35, OUT4=GPIO34.
    모듈 기본 설정(AHLB·TOG 점퍼 열림)은 푸시풀 출력·터치 시 HIGH라
    풀업/풀다운 저항이 필요 없습니다. GPIO34/35는 입력 전용이라 내부
    풀다운이 없어 펌웨어가 INPUT으로, GPIO32/33은 INPUT_PULLDOWN으로
    설정합니다. 전원 인가 후 약 0.5초 교정 시간에는 패드를 만지지 마세요.
  - OLED 이미지 표시: 'OLED 화면에 이미지 파일 표시하기' 블록으로 이미지
    파일을 고르면 브라우저에서 128x64 흑백 비트맵으로 변환해
    `E32_OLED_IMG_BEGIN/DATA/END` 청크(48바이트, base64, 실패 시 재시도)로 전송하고,
    진행률이 시리얼 수신 패널에 표시됩니다.
- **세종랩 ESP32-S3** 확장 블록 (`packages/scratch-vm/src/extensions/sejonglab_esp32s3`)
  - UNIHIKER K10식 블록 세트: 시리얼, 핀(P0~P21), 시스템, 화면, 센서, LED, 오디오, AI
- **세종랩 마이크로비트 V2** 확장 블록 52개 (`packages/scratch-vm/src/extensions/sejonglab_microbit`)
  - Mind+식 블록 세트를 모두 한국어로: 이벤트(버튼/포트 연결/자세/로고 터치/소리 감지),
    핀, 시리얼, 시스템, LED 매트릭스, 음악(내장 스피커), 온보드 센서, 무선 통신(라디오)
  - 스크래치 기본 micro:bit 확장(BLE/Scratch Link, V1 기준)과 달리
    마이크로비트 V2를 USB 웹시리얼 실시간 방식으로 지원합니다.
- **세종랩 허스키렌즈** 확장 블록 20개 (`packages/scratch-vm/src/extensions/sejonglab_huskylens`)
  - 허스키렌즈 AI 카메라를 아두이노/ESP32 보드(I2C 또는 UART)를 거쳐 제어
- **세종랩 JSON** 확장 블록 5개 (`packages/scratch-vm/src/extensions/sejonglab_json`)
  - JSON 텍스트에서 경로(`user.name`, `list[0]`)로 문자열/숫자/참거짓/길이 읽기 (순수 JS)
- **세종랩 API** 확장 블록 7개 (`packages/scratch-vm/src/extensions/sejonglab_api`)
  - 외부 API 데이터를 브라우저에서 가져오기 (순수 JS, 보드 없이 동작)
  - 날씨 블록은 API 키가 필요 없는 Open-Meteo 사용 (도시명→좌표 변환 포함)
- **세종랩 Wi-Fi** 확장 블록 12개 (`packages/scratch-vm/src/extensions/sejonglab_wifi`)
  - ESP32 계열 보드(기본 ESP32/ESP32-S3/K10/XIAO)가 직접 Wi-Fi에 연결하고
    HTTP GET/POST 요청을 보냅니다. 다운로드 모드 프로그램에서도 동작합니다.
- 장치 확장은 블록 팔레트 왼쪽 메뉴에 **하위 카테고리**로 나뉘어 표시됩니다.
  확장 메타데이터의 `subcategories` 라벨이 '---' 구분 그룹과 짝을 이루며,
  VM 런타임(`getBlocksXML`)이 그룹마다 별도 툴박스 카테고리를 만듭니다.
  첫 그룹은 확장 이름, 나머지는 "아두이노·LCD", "ESP32-S3·화면",
  "마이크로비트·매트릭스", "허스키렌즈·결과"처럼 표시되고, 클릭하면
  팔레트가 해당 그룹으로 스크롤됩니다. 확장을 추가했을 때만 나타납니다.
- 루킷플랫폼식 UI: 상단 메뉴바 **장치 추가** 버튼(연결 상태 표시),
  무대 아래 **시리얼 송신/수신** 패널. 확장 블록과 같은 연결을 공유합니다.
- **실시간 모드 / 업로드 모드** 토글: 시작 블록은 모든 보드에서 통일됩니다.
  실시간 모드는 스크래치 기본 **깃발을 클릭했을 때** 블록 아래 장치 블록이
  바로 실행되고, 업로드(다운로드) 모드는 보드별 **시작 시 (업로드 모드)**
  블록이 진입점입니다(기존 프로젝트 호환을 위해 시작 시 블록도 깃발 클릭에
  반응합니다). 업로드 모드에서는 블록 실시간 전송이 막히고,
  블록을 Arduino C++ 스케치로 변환해 `.ino` 다운로드/복사를 제공합니다
  (미지원 블록은 주석 표시, Arduino IDE에서 업로드).
- **텍스트 코딩** 패널: Python(실시간 전송, MicroPython REPL 직접 전송 옵션)과
  C++(스케치 편집 + `.ino` 다운로드/복사, 브라우저 컴파일 불가 안내)만 제공합니다.
- 실제 아두이노 우노 R3에서 LED·서보 동작 검증 완료 (2026-12-27)

## 아두이노 펌웨어

`firmware/sejonglab_arduino/sejonglab_arduino.ino`를 Arduino IDE에서 우노에 업로드하세요.

- 기본 블록(LED/서보/아날로그 센서/초음파/버튼/부저/RGB LED/모터/블루투스)은
  추가 라이브러리 없이 동작합니다.
- 아래 라이브러리가 설치돼 있으면 해당 블록이 자동으로 활성화됩니다.
  설치: Arduino IDE > 스케치 > 라이브러리 포함하기 > 라이브러리 관리에서 검색 후 설치.
  - `LiquidCrystal_I2C` — 1602 I2C LCD 블록
  - `DHT sensor library`(Adafruit) — 온습도센서 블록 (DHT11 기준)
  - `Adafruit NeoPixel` — 네오픽셀 블록
  - `DFRobotDFPlayerMini` — MP3 모듈 블록
  - `LedControl` — 도트매트릭스 블록

### 핀 기본값 (블록 메뉴에서 변경 가능)

| 기능 | 기본 핀 |
| --- | --- |
| LED / 서보 | D6 / D8 |
| RGB LED | R=D9, G=D10, B=D11 |
| 네오픽셀 | D6 |
| 서보모터 | 서보1=D8, 서보2=D9, 서보3=D10, 서보4=D11 |
| 모터 M1 (L298N) | ENA=D5, IN1=D7, IN2=D8 |
| 모터 M2 (L298N) | ENB=D6, IN3=D12, IN4=D13 |
| MP3 (DFPlayer) | D10(RX, 모듈 TX 연결), D11(TX, 모듈 RX에 1k 저항 거쳐 연결) |
| 버튼 / 조도 / 토양수분 | D4(풀업, 누르면 1) / A0 / A1 |

D0, D1은 USB 시리얼 통신용이라 사용하지 마세요.

## 프로토콜

줄바꿈으로 끝나는 텍스트 명령, 115200 baud. 센서 응답은 `SENSOR:<키>:<값>`,
블루투스 수신은 `BT:<값>` 형식입니다.

| 명령 | 의미 |
| --- | --- |
| `DWRITE:<핀>:<0\|1>` | 디지털 출력 |
| `SERVO:<핀>:<각도>` / `SERVO_USE:<n>[:<핀>]` / `SERVO_N:<n>:<각도>` | 서보 |
| `AREAD:<0~5>` | 아날로그 값 요청 (0=A0) → `SENSOR:<n>:<값>` |
| `BUTTON:<핀>` | 버튼 값 요청 → `SENSOR:BUTTON_<핀>:<0\|1>` |
| `LCD_INIT:<주소>` `LCD_CURSOR:<행>:<열>` `LCD_TEXT:<문자>` `LCD_NUM:<숫자>` `LCD_CLEAR` | LCD |
| `DHT_TEMP:<핀>` / `DHT_HUMI:<핀>` | 온습도 요청 → `SENSOR:DHT_TEMP_<핀>:<값>` 등 |
| `ULTRA_SETUP:<Trig>:<Echo>` / `ULTRA_DIST` | 초음파 → `SENSOR:ULTRA:<cm>` |
| `BT_SETUP:<Rx>:<Tx>:<속도>` `BT_NAME:<이름>` `BT_SEND:<값>` | HC-06 블루투스 |
| `BUZZER:<핀>:<주파수>:<박자>` | 수동부저 (1박자=500ms) |
| `RGB:<r>:<g>:<b>[:<R핀>:<G핀>:<B핀>]` | RGB LED |
| `NEO_INIT:<개수>[:<핀>]` `NEO_SET:<번호>:<r>:<g>:<b>` `NEO_ALL:<개수>:<r>:<g>:<b>` `NEO_OFF` | 네오픽셀 |
| `MP3_INIT[:<Rx>:<Tx>]` `MP3_VOL:<0~30>` `MP3_PLAY:<번호>` `MP3_STOP` | MP3 모듈 |
| `MOTOR:<1\|2>:<방향 1=시계/0=반시계>:<속도 0~255>[:<EN>:<IN1>:<IN2>]` | DC 모터 |
| `PY_BEGIN` `PY:<한 줄>` `PY_END` | 텍스트 코딩 Python 전송 (수신 확인, print 줄 되돌려주기) |
| `MATRIX_INIT:<Din>:<CS>:<CLK>` `MATRIX_BRIGHT:<0~15>` `MATRIX_SHOW:<8행 패턴>` `MATRIX_OFF` | 도트매트릭스 |

도트매트릭스 표시 블록은 8x8 그리드를 클릭해 그립니다. 보드로 보내는 패턴은 행마다 8자리 0/1 문자열을 쉼표로 이은 형식이며, 기존 프로젝트의 쉼표 패턴 문자열도 그대로 동작합니다.
예) 하트: `01100110,11111111,11111111,11111111,01111110,00111100,00011000,00000000`

## ESP32-S3 펌웨어

`firmware/sejonglab_esp32s3/sejonglab_esp32s3.ino`를 Arduino IDE에서 업로드하세요.
보드 설정: **ESP32S3 Dev Module**, **USB CDC On Boot: Enabled**.

- 일반 ESP32-S3-WROOM-1 보드에서 바로 되는 것: 핀 모드/디지털·아날로그 읽기/
  디지털·PWM 출력(P0~P21), 시스템 실행 시간, MAC 주소, serial1(Rx/Tx 지정),
  버튼 A(GPIO0)/B(GPIO14, 풀업, 누르면 1, 상태 변화 시 `EVENT:BUTTON_A:<0|1>`),
  온도(내장 센서), LED 색상/밝기(WS2812 RMT 구동, 기본 GPIO48).
- 보드별 하드웨어가 필요한 것(없으면 `UNSUPPORTED:<명령>` 응답,
  센서형 요청은 0/빈 값 응답): 화면(TFT), 카메라, 얼굴/QR/동작 AI,
  오디오·음성 인식/합성, TF 카드, 가속도/자세(IMU), 주변광.
- **UNIHIKER K10 전용 펌웨어** `firmware/sejonglab_k10/sejonglab_k10.ino`:
  DFRobot 공식 BSP(`UNIHIKER:esp32` 0.0.5, 추가 보드 URL
  https://downloadcd.dfrobot.com.cn/UNIHIKER/package_unihiker_index.json)에
  포함된 공식 라이브러리 `unihiker_k10`/`AIRecognition`/`asr`
  (MIT License, Copyright DFRobot)로 하드웨어를 제어합니다. 라이브러리는
  저장소에 복사하지 않고 BSP 설치본을 사용하며, 컴파일 결과물만
  플랫폼에 내장(embed)합니다. 블록 확장은 '세종랩 ESP32-S3' 하나로
  공용하고 펌웨어만 보드별로 고릅니다.
  공식 API로 동작하는 것: 화면(방향/배경색/캔버스 텍스트 줄·좌표(한국어
  24x24 글꼴 포함)/점/선/원/사각형/QR 표시·지우기), 카메라 배경 표시,
  RGB LED x3(색상/밝기), 버튼 A/B, 온도(AHT20)/주변광/가속도/자세,
  소리 레벨, 내장 음악/음표, TF 카드 사진 저장·이미지 표시·오디오
  재생·녹음 저장, AI 얼굴 감지/인식/학습/삭제·고양이/강아지 얼굴·
  QR 코드 내용 읽기·동작 감지(민감도 반영), 음성 인식(중국어/영어
  명령어, 깨우기 감지), 음성 합성(중국어).
  미지원(`UNSUPPORTED`)과 사유: 색상 감지(공식 AI 모드에 없음),
  한국어 음성 인식(공식 ASR은 중국어/영어만 지원), 내장 음악 PYTHON
  (공식 Melodies에 없어 NYAN으로 대체 재생).
  음성 인식/합성 모델 파티션(0x510000/0x985000)은 공장 펌웨어의 것을
  그대로 사용합니다. 브라우저 펌웨어 업로드는 이 영역을 건드리지
  않으므로, 모델이 지워진 보드에서는 음성 기능이 동작하지 않습니다.
  컴파일(저장소 루트에서):
  `arduino-cli compile --fqbn UNIHIKER:esp32:k10:CDCOnBoot=cdc,PSRAM=opi
  --build-property "compiler.cpp.extra_flags=-I$PWD/firmware"
  --output-dir /tmp/fw-k10 firmware/sejonglab_k10`
  내장(embed): `node firmware/embed-firmware.js --k10-dir /tmp/fw-k10
  --boot-app0 <UNIHIKER BSP>/tools/partitions/boot_app0.bin`
### UNIHIKER K10 회로도 대조표 (DFR0992 Rev V1.0, 2026-12-28 점검, 참고 자료)

| 부품 | 회로도 연결 | 기존 코드 | 수정 |
| --- | --- | --- | --- |
| RGB LED WS2812 x3 | 신호 GPIO46, 전원 3V3 | GPIO46, 비트뱅 구동 | 핀 동일, RMT 하드웨어 구동으로 교체(비트뱅 펄스 오차 제거) |
| 스피커 NS4168 | BCLK=GPIO0, LRCLK=GPIO38, SDATA=GPIO45, CTRL=3V3 고정(오른쪽 채널), 인에이블 핀 없음 | 핀 동일, XL9535 P1.7을 앰프 게인으로 오인 | 앰프 게인 로직 제거, 스테레오 복제 유지, 부팅 시 오디오 초기화 |
| 마이크 ES7243E | MCLK=GPIO3, SDOUT=GPIO39, I2C 0x11(AD0=3V3/AD1=GND/AD2 풀다운), 좌우 MEMS 마이크 | 레지스터 초기화 없음(소리 레벨/녹음 무동작) | esp_codec_dev 시퀀스로 코덱 초기화 추가, 좌우 채널 중 큰 값 사용 |
| 카메라 GC2145 | D2=8 D3=10 D4=11 D5=9 D6=18 D7=16 D8=15 D9=6, XCLK=7 PCLK=17 VSYNC=4 HREF=5, 리셋=XL9535 P0.1, PWDN=GND, 전원 상시 ON | D6/D7/D8 순서 회전(16/15/18), 리셋 펄스 없음 | pin_d4=18 d5=16 d6=15로 정정, 초기화 전 리셋 펄스 추가 |
| LCD ILI9341 | SCLK=12 MOSI=21 DC=13 CS=14, MISO 미연결, 리셋 RC 회로, 백라이트=XL9535 P0.0 | 동일 | 변경 없음 |
| XL9535 (0x20) | P0.0 백라이트, P0.1 카메라 리셋, P0.2 버튼 B(P11), P1.4 버튼 A(P5), P1.7 녹색 사용자 LED, 나머지 확장핀 P2~P15 | P1.7을 앰프 게인으로 표기, 확장핀 미매핑 | 주석 정정, 출력값 먼저 쓰는 순서로 변경, 확장핀 매핑 구현 |
| 온습도 AHT20 | I2C 0x38 | 동일 | 변경 없음 |
| 조도 LTR-303ALS | I2C 0x29 | 동일 | 변경 없음 |
| 가속도 SC7A20H | I2C 0x19, INT 미연결 | CTRL1만 설정 | CTRL4(BDU) 먼저 설정 + 100ms 대기 추가 |
| TF 카드 | SPI3 SCLK=44 MOSI=42 MISO=41 CS=40, 폰트칩 CS는 CS3 반전 | 동일 | 변경 없음(카드 선택 시 폰트칩 자동 해제 확인) |
| 확장 포트 | P0=GPIO1, P1=GPIO2, P19=SCL(48), P20=SDA(47), P2~P15 XL9535 경유, P7/P16~P18/P21 미연결 | 핀 번호를 GPIO 번호로 그대로 사용 | P0~P21 매핑 구현(디지털 입출력), 아날로그/PWM은 직접 핀만 |
| 전원 | USB/배터리 → 3V3, 소프트웨어 인에이블 핀 없음 | - | 해당 없음 확인 |
| 버튼 폴링 | 버튼 A/B는 XL9535 경유, 카메라 SCCB와 I2C 버스 공유 | 매 루프 폴링으로 버스 점유 | 20ms 간격으로 제한 |
- **ESP32-S3 카메라 보드 펌웨어** `firmware/sejonglab_esp32s3cam/`:
  대표 핀맵(ESP32-S3-CAM/EYE 계열: XCLK15 SIOD4 SIOC5 VSYNC6 HREF7 PCLK13
  Y2~Y9=11,9,8,10,12,18,17,16)으로 카메라 프레임 캡처 확인까지 동작합니다.
  카메라 핀은 보드마다 달라 다른 보드는 핀을 바꿔 다시 컴파일해야 하며,
  얼굴/QR 등 AI 인식은 아직 `UNSUPPORTED`입니다.
- **XIAO ESP32S3 Sense 펌웨어** `firmware/sejonglab_xiao_sense/`:
  Seeed 공식 핀맵(카메라 OV2640: XCLK10 SIOD40 SIOC39 VSYNC38 HREF47 PCLK13
  Y2~Y9=15,17,18,16,14,12,11,48)으로 카메라 프레임 캡처가 동작하고,
  PDM 마이크(CLK42/DATA41) 소리 레벨 블록과 내장 LED(GPIO21, 액티브 로우,
  단색이라 켜짐/꺼짐만 반영, microSD CS와 공유)도 동작합니다.
  버튼 B는 없고(GPIO14가 카메라 Y6), 얼굴/QR 등 AI 인식·녹음·TF 카드 저장은
  아직 `UNSUPPORTED`입니다. 보드 설정: XIAO_ESP32S3, USB CDC On Boot: Enabled,
  PSRAM: OPI PSRAM, Flash Size: 8MB. 일반 ESP32-S3 선택지는 그대로 유지됩니다.
- 팔레트 보드 필터: 메뉴바의 ESP32-S3 보드 선택(전체/일반 ESP32-S3/
  UNIHIKER K10/XIAO ESP32S3 Sense/ESP32-S3 카메라 보드)에서 고른 보드가
  지원하는 블록만 팔레트에 표시됩니다. 화면·AI·음성 등은 K10 전용,
  소리 레벨은 K10/XIAO 전용이며, 선택은 브라우저에 저장됩니다.
  작업공간에 이미 있는 블록은 삭제되지 않습니다.
- 프로토콜: `ESP32_` 접두 텍스트 명령, 응답은 `SENSOR:<키>:<숫자>` /
  `VALUE:<키>:<문자열>` / `EVENT:<키>:<값>` 형식입니다.
  예) `ESP32_DWRITE:<핀>:<0|1>`, `ESP32_AREAD:<핀>` → `SENSOR:ESP32_AREAD_<핀>:<값>`,
  `ESP32_MAC` → `VALUE:ESP32_MAC:<주소>`, `ESP32_SCREEN_TEXT:...`, `ESP32_AI_MODE:<모드>`.

Web Serial은 PC Chrome·Edge에서만 동작하며, 포트 선택은 사용자 클릭이 필요합니다.

## 펌웨어 원클릭 업로드

상단 메뉴바의 **펌웨어 업로드** 버튼으로 학생이 Arduino IDE 없이 플랫폼에서
바로 보드에 세종랩 펌웨어를 올릴 수 있습니다.

1. 보드 선택(아두이노 우노 / 기본 ESP32 / ESP32-S3 / UNIHIKER K10 /
   ESP32-S3 카메라 보드 / XIAO ESP32S3 Sense (카메라) / 마이크로비트) → 보드를 USB로 연결
2. "펌웨어 업로드 시작" → 포트 선택창에서 보드 포트 선택
3. 진행률이 100%가 되면 "장치 추가"로 연결

- 우노: STK500 프로토콜로 브라우저에서 직접 플래싱
  (`packages/scratch-gui/src/components/sejong-serial/stk500.js`,
  페이지 기록 후 읽어 검증). 펌웨어는 Intel HEX 텍스트로 내장.
- ESP32-S3: Espressif 공식 `esptool-js`로 플래싱
  (`.../sejong-serial/esp32-flash.js`). bootloader(0x0)·partitions(0x8000)·
  boot_app0(0xe000)·app(0x10000) 바이너리를 base64 텍스트로 내장.
- 기본 ESP32: 같은 `esptool-js`로 플래싱하되 bootloader 주소는 0x1000.
  펌웨어는 `firmware/sejonglab_esp32/`(보드 설정 ESP32 Dev Module,
  라이브러리 Adafruit NeoPixel·DHT sensor library·Adafruit SSD1306·
  Adafruit TCS34725), 블록 확장은 '세종랩 ESP32'를 사용합니다.
- 내장 펌웨어 모듈은 `.../sejong-serial/firmware/`에 있으며 동적 import로
  필요할 때만 내려받습니다. 펌웨어를 수정하면 arduino-cli로 다시 컴파일한 뒤
  `node firmware/embed-firmware.js`로 다시 내장하세요(사용법은 파일 상단 주석).
- 주의: PC Chrome·Edge 전용. 포트가 안 보이면 USB 드라이버(CH340/CP210x)
  설치가 필요할 수 있고, ESP32-S3는 보드에 따라 BOOT 버튼을 누른 채
  업로드를 시작해야 합니다. 업로드 중 기존 보드 연결은 자동으로 끊어집니다.

## 마이크로비트 V2 펌웨어

`firmware/sejonglab_microbit/sejonglab_microbit.py` (MicroPython)를 마이크로비트에 올리세요.

학생 사용 순서:

1. 플랫폼 상단 **펌웨어 업로드** → **마이크로비트** 선택 → `sejonglab-microbit.hex` 파일 내려받기
2. 마이크로비트 V2를 USB로 연결하면 나타나는 **MICROBIT 드라이브**에 `.hex` 파일 복사.
   노란 불이 깜빡이다 멈추면 설치 완료. (MICROBIT 드라이브는 `.hex`만 받으며,
   `main.py`를 그대로 복사하면 아무 일도 일어나지 않습니다. 플랫폼이 공식
   MicroPython V2 hex에 펌웨어를 넣어 `.hex`로 만들어 줍니다.)
3. **장치 추가**로 마이크로비트 포트 선택해 연결. 시리얼 수신에 `READY`가
   보이면 실시간 펌웨어가 동작 중입니다.
4. 확장 추가에서 **세종랩 마이크로비트 V2** 카드 선택

- **업로드 모드 프로그램(`sejonglab-program.hex`)을 복사하면 실시간 펌웨어가
  그 프로그램으로 교체됩니다.** 그 상태에서는 실시간 블록·이벤트가 동작하지
  않습니다. 실시간 모드를 다시 쓰려면 `sejonglab-microbit.hex`를 MICROBIT
  드라이브에 다시 복사한 뒤 연결하세요. 연결 시 응답이 없으면 플랫폼이
  시리얼 수신 패널에 이 안내를 표시합니다.

- 프로토콜: `MB_` 접두 텍스트 명령, 115200 baud.
  응답은 `SENSOR:<키>:<숫자>` / `VALUE:<키>:<문자열>` / `EVENT:<키>:<값>`.
  버튼·포트 접촉·자세·라디오 수신은 상태가 바뀔 때 `EVENT:`로 알려 hat 블록이 동작합니다.
- 무선 통신은 마이크로비트 라디오(같은 채널끼리 주고받음)입니다.
  먼저 "오프라인 채널 설정"과 "열기 오프라인 통신" 블록을 실행하세요.
- 내장 스피커, 마이크(소리 레벨/크게·조용하게 감지), 로고 터치 센서는
  마이크로비트 V2 전용 기능입니다. 이 펌웨어는 V2 보드용입니다.
- LED 매트릭스 문자 표시는 영문/숫자만 표시됩니다(한글 글꼴 없음).
- 시리얼 패널에서 보낸 일반 텍스트는 "시리얼포트 데이터 읽기" 블록으로 읽을 수 있습니다.

## 허스키렌즈 AI 카메라

허스키렌즈는 아두이노 우노 또는 ESP32-S3 보드에 연결하고, 플랫폼은 보드를 거쳐
`HL_` 접두 명령으로 제어합니다. 별도 라이브러리 설치는 필요 없습니다.
`DFRobot_HuskyLens` 라이브러리가 Arduino 라이브러리 목록에 없어 학생이 설치하기
어렵기 때문에, 공개된 허스키렌즈 통신 규약을 두 보드 펌웨어에 직접 구현했습니다.

연결 방법:

| 방식 | 우노 | ESP32-S3 | 비고 |
| --- | --- | --- | --- |
| I2C (기본) | A4(SDA), A5(SCL) | 보드 기본 SDA/SCL 핀 | 허스키렌즈 설정에서 프로토콜 타입을 I2C로 |
| UART 9600bps | D2(RX), D3(TX) | GPIO16(RX), GPIO17(TX) | 허스키렌즈 TX→보드 RX, RX→보드 TX 교차 연결, 프로토콜 타입을 UART로 |

- 전원은 5V와 GND를 연결하세요. I2C 주소는 0x32입니다.
- 블록 사용 순서: **초기화** → **알고리즘 전환** → **데이터 한 번 요청해 결과에 저장**
  → 결과 읽기 블록들(개수/화면에 있습니까/X 중심 등). 읽기 블록은 마지막으로
  요청한 결과를 사용하므로, 값이 바뀌면 데이터 요청 블록을 다시 실행하세요.
- 알고리즘: 얼굴 인식, 물체 추적, 물체 인식, 선 추적, 색상 인식, 태그 인식, 물체 분류.
- 사진/모델 저장은 허스키렌즈에 SD 카드가 있어야 동작합니다.
- 우노에서 UART 방식을 쓰면 블루투스/MP3 소프트웨어 시리얼과 동시에 쓸 수 없습니다.
  I2C 방식을 권장합니다.

## JSON 확장

보드 없이 브라우저에서 동작합니다. 경로는 `user.name`처럼 점으로 구분하고,
배열은 `list[0]` 또는 `list.0`으로 접근합니다. 잘못된 JSON이면 빈 값/0/거짓을 돌려줍니다.

## API 확장 (외부 데이터)

보드 없이 브라우저에서 동작합니다. 블록은 전부 한국어이고 하위 카테고리는
데이터 가져오기/날씨/상태로 나뉩니다.

- `[URL]에서 데이터 가져오기`: 주소로 GET 요청을 보내 응답 텍스트를 돌려줍니다.
  세종랩 JSON 블록의 입력에 그대로 넣으면 원하는 값만 읽을 수 있습니다.
- `[도시] 날씨 데이터 가져오기`: Open-Meteo(https://open-meteo.com)에서 도시
  이름으로 좌표를 찾아 현재 날씨 JSON을 돌려줍니다. API 키가 필요 없습니다.
- `[도시] 현재 기온(°C)` / `[도시] 현재 날씨` / `[도시] 현재 습도(%)`:
  같은 데이터를 바로 읽는 블록입니다. 날씨 상태는 맑음/비/눈처럼 한국어로
  표시됩니다. 같은 도시 요청은 5분간 캐시해 반복 호출을 줄입니다.
- 요청이 실패하면 빈 값/0을 돌려주고, `마지막 API 요청 성공했습니까?`와
  `마지막 API 오류` 블록으로 이유를 확인할 수 있습니다. 요청 제한 시간은
  10초입니다.

**CORS 주의:** 브라우저 보안 정책상, 서버가 브라우저 접근(CORS)을 허용하지
않는 API는 가져올 수 없습니다. Open-Meteo처럼 CORS를 허용하는 API를 쓰거나,
허용 여부를 먼저 확인하세요. 막힌 경우 오류 블록에 안내가 표시됩니다.

### 조합 예시: 날씨를 OLED에 표시하기

1. 세종랩 API, 세종랩 JSON, 세종랩 ESP32 확장을 추가합니다.
2. 변수 `날씨`에 `[인천] 날씨 데이터 가져오기`를 저장합니다.
3. JSON 블록으로 `current.temperature_2m` 숫자 읽기와
   `current.weather_code` 숫자 읽기를 꺼냅니다. (또는 기온/날씨 블록을
   바로 써도 됩니다.)
4. ESP32 OLED 텍스트 표시 블록에 기온과 날씨를 이어 붙여 표시합니다.

같은 방식으로 환율·미세먼지 등 CORS를 허용하는 다른 API도
`[URL]에서 데이터 가져오기` + JSON 블록 조합으로 사용할 수 있습니다.

## Wi-Fi / HTTP 확장 (보드에서 직접)

세종랩 API 확장이 브라우저에서 가져오는 것과 달리, 이 확장은 연결된
ESP32 계열 보드(기본 ESP32, ESP32-S3, UNIHIKER K10, XIAO ESP32S3 Sense)가
직접 Wi-Fi에 연결하고 HTTP 요청을 보냅니다. CORS 제한이 없고 다운로드
모드로 저장한 프로그램도 브라우저 없이 동작합니다. 블록은 전부 한국어이고
하위 카테고리는 Wi-Fi/HTTP로 나뉩니다. 프로토콜은 두 ESP32 펌웨어가
공통으로 구현하는 `NET_` 명령입니다(계정/비밀번호와 파라미터 키/값은
탭으로 구분).

- Wi-Fi: 핫스팟 계정/비밀번호 연결(최대 20초 대기), 연결 성공했습니까?,
  연결 끊기, 설정 가져오기(IP 주소/SSID/MAC 주소/신호 세기/게이트웨이),
  소프트 AP 모드(비밀번호 8자 이상일 때만 적용, 짧으면 열린 AP),
  소프트 AP IP 가져오기, 디버그 정보/오류 코드 가져오기
- HTTP: 파라미터 키/값 추가, 요청 헤더 추가, GET/POST URL 타임아웃(ms)
  요청, 응답 상태 코드, 응답 한 줄/전체 읽기. 파라미터와 헤더는 요청
  한 번에 쓰이고 비워집니다. GET 파라미터는 쿼리 문자열로, POST
  파라미터는 폼 본문(`application/x-www-form-urlencoded`)으로 보냅니다.
  응답 본문은 최대 4096바이트까지 보관하고, 전체 읽기는 줄바꿈을
  복원해 JSON 블록에 바로 넣을 수 있습니다. HTTPS는 인증서 검증을
  하지 않습니다(수업용). 단, UNIHIKER K10은 공식 AI/음성 라이브러리로
  앱 공간이 거의 차 있어 TLS를 넣지 못했습니다. K10에서는 `http://`
  주소만 요청할 수 있고 `https://`는 실패합니다. 기본 ESP32 펌웨어는
  Wi-Fi/HTTP/TLS 때문에 파티션을 `huge_app`으로 바꿔 컴파일합니다
  (펌웨어 업로드가 파티션까지 함께 쓰므로 학생은 그대로 올리면 됩니다).

## 다운로드 모드 (저장 프로그램)

컴파일 서버 없이, 블록 프로그램을 명령 목록으로 변환해 보드에 저장하는 방식입니다.
아두이노/ESP32 펌웨어에 작은 실행기(인터프리터)가 들어 있습니다.

사용 순서:

1. 상단에서 **업로드 모드**로 전환하고, 보드 **시작 시 (업로드 모드)** 블록 아래에 장치 블록을 배치 (깃발 블록 스택도 변환되지만 보드 시작 블록이 우선합니다)
2. **장치 추가**로 보드 연결 (최신 펌웨어가 올라가 있어야 합니다)
3. 업로드 패널에서 **장치에 다운로드** 클릭 → 진행률 표시 후 저장 완료
4. 보드 전원을 껐다 켜면 저장된 프로그램이 자동으로 실행됩니다
5. 실행 중에도 실시간 명령을 받을 수 있고, **프로그램 중단** / **저장 프로그램 삭제**
   버튼이나 새 다운로드로 교체할 수 있습니다

- 저장 위치: 우노 EEPROM(약 400바이트, 64줄), ESP32-S3 Preferences(약 4KB, 128줄).
  우노는 저장 공간이 작으니 짧은 프로그램 위주로 사용하세요.
- 지원 블록: 기다리기, 반복/무한반복, 조건/조건-아니면, ~까지 기다리기,
  ~까지 반복하기, 아두이노/ESP32 장치 블록 주요 항목, 허스키렌즈 블록.
  조건식은 센서값 비교(아날로그/버튼/초음파/온습도, ESP32 핀/버튼/온도 등,
  허스키렌즈 개수/화면 여부)를 지원합니다.
- 미지원 블록(움직임, 변수 등)은 다운로드 시 제외되고 패널에 안내됩니다.
- 전송 프로토콜: `PROG_BEGIN:<줄수>:<바이트수>`, `PROG_LINE:<번호>:<명령>`,
  `PROG_END` → `SENSOR:PROG_SAVED:<바이트수>` 응답 후 바로 실행.
  `PROG_RUN`/`PROG_STOP`/`PROG_CLEAR`/`PROG_INFO`도 사용할 수 있습니다.
- 프로그램 명령: `CMD:<장치명령>`, `WAIT:<ms>`, `REPEAT:<n>`..`END`,
  `FOREVER`..`END`, `BREAK`, `IF:<센서식>:<비교>:<값>`..[`ELSE`..]`END`,
  `UNTIL:<센서식>:<비교>:<값>`.
- 기존 .ino 변환/다운로드도 업로드 패널에 그대로 있습니다.
- 마이크로비트 V2 다운로드 모드: 업로드 패널의 **장치에 다운로드**를 누르면
  블록이 MicroPython 코드로 변환되어 MicroPython hex에 담긴
  `sejonglab-program.hex`로 내려받아집니다.
  MICROBIT 드라이브에 복사하면 노란 불이 깜빡인 뒤 자동 실행됩니다.
  (WebUSB(DAPLink) 직접 플래싱은 하지 않고 파일 복사 방식을 씁니다.)
  이벤트 hat 블록(버튼 A/B/A+B, 로고 터치, 자세, 소리 감지, 라디오 수신)은
  폴링 루프로 변환되어 메인 프로그램과 함께 실행됩니다.

장치별 모드 정리:

| 장치 | 실시간 모드 | 다운로드 모드 |
| --- | --- | --- |
| 아두이노 우노 | Web Serial 실시간 명령 | 프로그램 저장 방식(EEPROM, 전원 켜면 자동 실행) |
| 기본 ESP32 | Web Serial 실시간 명령 | 프로그램 저장 방식(Preferences, 전원 켜면 자동 실행) |
| ESP32-S3 | Web Serial 실시간 명령 | 프로그램 저장 방식(Preferences, 전원 켜면 자동 실행) |
| 마이크로비트 V2 | USB Web Serial `MB_` 명령 실시간 제어 | 블록→MicroPython 변환 후 `.hex`로 만들어 MICROBIT 드라이브에 복사 |
| 허스키렌즈 | 보드(우노/ESP32)를 거쳐 `HL_` 명령 | 보드 저장 프로그램 안에서 `HL_` 명령 실행 |

## 빌드와 실행

```sh
npm ci            # 의존성 설치 (최초 1회)
npm run build     # 전체 패키지 프로덕션 빌드
npm start         # 개발 서버 (scratch-gui)
```

GUI 정적 파일은 `packages/scratch-gui/build/` 입니다.
Cloudflare Pages 배포 시 빌드 명령 끝에서 소스맵(`*.map`)을 삭제해야
파일당 25MiB 제한에 걸리지 않습니다.

## 라이선스 의무

- 이 저장소의 대부분은 **AGPL-3.0-only**, `packages/scratch-blocks`는 **Apache-2.0**입니다.
- 수정본을 네트워크로 서비스하면 대응 소스 코드를 같은 라이선스로 제공해야 합니다.
  즉 깃허브 공개 저장소 등으로 소스를 공개하는 것이 전제입니다.
- 라이선스·저작권 고지는 제거하지 마세요. 패키지별 `LICENSE`/`TRADEMARK` 파일을 유지하세요.
- Scratch 상표(이름·로고·고양이)를 제품명·브랜드로 사용할 수 없고,
  공식 제품인 것처럼 보이게 하면 안 됩니다.
- 수익 모델은 코드 독점이 아니라 커리큘럼·수업·호스팅·지원 서비스에서 설계해야 합니다.
  세종랩 상표와 자체 콘텐츠(교안, 예제, 확장 블록의 브랜드)는 별도로 보호할 수 있습니다.

## 다음 단계

- [ ] 실제 기본 ESP32 보드에서 네오픽셀/조도/온습도/OLED/터치/컬러/블루투스 확인
- [ ] 실제 UNIHIKER K10에서 화면/LED/센서/스피커 실기기 확인
- [ ] 실제 ESP32-S3 카메라 보드 캡처 확인
- [ ] 실제 XIAO ESP32S3 Sense에서 카메라 캡처/마이크 소리 레벨/내장 LED 확인
- [ ] AI 확장 블록: 웹캠/마이크 브라우저 처리, Teachable Machine 추론
- [ ] 업로드 모드 변환 범위 확대 (조건식, 변수, 센서 리포터)
- [ ] 백엔드: 강사 계정, 학급 코드, 작품 저장, 결제 구조 결정
- [ ] 도메인 연결
