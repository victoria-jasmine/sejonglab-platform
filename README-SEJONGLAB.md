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
- **세종랩 ESP32-S3** 확장 블록 (`packages/scratch-vm/src/extensions/sejonglab_esp32s3`)
  - UNIHIKER K10식 블록 세트: 시리얼, 핀(P0~P21), 시스템, 화면, 센서, LED, 오디오, AI
- 루킷플랫폼식 UI: 상단 메뉴바 **장치 추가** 버튼(연결 상태 표시),
  무대 아래 **시리얼 송신/수신** 패널. 확장 블록과 같은 연결을 공유합니다.
- **실시간 모드 / 업로드 모드** 토글: 업로드 모드에서는 블록 실시간 전송이 막히고,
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

도트매트릭스 패턴은 행마다 8자리 0/1 문자열을 쉼표로 이은 형식입니다.
예) 하트: `01100110,11111111,11111111,11111111,01111110,00111100,00011000,00000000`

## ESP32-S3 펌웨어

`firmware/sejonglab_esp32s3/sejonglab_esp32s3.ino`를 Arduino IDE에서 업로드하세요.
보드 설정: **ESP32S3 Dev Module**, **USB CDC On Boot: Enabled**.

- 일반 ESP32-S3-WROOM-1 보드에서 바로 되는 것: 핀 모드/디지털·아날로그 읽기/
  디지털·PWM 출력(P0~P21), 시스템 실행 시간, MAC 주소, serial1(Rx/Tx 지정),
  버튼 A(GPIO0)/B(GPIO14, 풀업, 누르면 1, 상태 변화 시 `EVENT:BUTTON_A:<0|1>`),
  온도(내장 센서), LED 색상/밝기(`Adafruit NeoPixel` 설치 시, 기본 GPIO48).
- 보드별 하드웨어가 필요한 것(없으면 `UNSUPPORTED:<명령>` 응답,
  센서형 요청은 0/빈 값 응답): 화면(TFT), 카메라, 얼굴/QR/동작 AI,
  오디오·음성 인식/합성, TF 카드, 가속도/자세(IMU), 주변광.
  UNIHIKER K10 같은 일체형 보드에서는 TFT_eSPI/Arduino_GFX, esp32-camera,
  I2S 오디오, SD/SD_MMC 등 보드 라이브러리와 핀맵을 펌웨어에 채워 넣어야 합니다.
- 프로토콜: `ESP32_` 접두 텍스트 명령, 응답은 `SENSOR:<키>:<숫자>` /
  `VALUE:<키>:<문자열>` / `EVENT:<키>:<값>` 형식입니다.
  예) `ESP32_DWRITE:<핀>:<0|1>`, `ESP32_AREAD:<핀>` → `SENSOR:ESP32_AREAD_<핀>:<값>`,
  `ESP32_MAC` → `VALUE:ESP32_MAC:<주소>`, `ESP32_SCREEN_TEXT:...`, `ESP32_AI_MODE:<모드>`.

Web Serial은 PC Chrome·Edge에서만 동작하며, 포트 선택은 사용자 클릭이 필요합니다.

## 펌웨어 원클릭 업로드

상단 메뉴바의 **펌웨어 업로드** 버튼으로 학생이 Arduino IDE 없이 플랫폼에서
바로 보드에 세종랩 펌웨어를 올릴 수 있습니다.

1. 보드 선택(아두이노 우노 / ESP32-S3) → 보드를 USB로 연결
2. "펌웨어 업로드 시작" → 포트 선택창에서 보드 포트 선택
3. 진행률이 100%가 되면 "장치 추가"로 연결

- 우노: STK500 프로토콜로 브라우저에서 직접 플래싱
  (`packages/scratch-gui/src/components/sejong-serial/stk500.js`,
  페이지 기록 후 읽어 검증). 펌웨어는 Intel HEX 텍스트로 내장.
- ESP32-S3: Espressif 공식 `esptool-js`로 플래싱
  (`.../sejong-serial/esp32-flash.js`). bootloader(0x0)·partitions(0x8000)·
  boot_app0(0xe000)·app(0x10000) 바이너리를 base64 텍스트로 내장.
- 내장 펌웨어 모듈은 `.../sejong-serial/firmware/`에 있으며 동적 import로
  필요할 때만 내려받습니다. 펌웨어를 수정하면 arduino-cli로 다시 컴파일한 뒤
  `node firmware/embed-firmware.js`로 다시 내장하세요(사용법은 파일 상단 주석).
- 주의: PC Chrome·Edge 전용. 포트가 안 보이면 USB 드라이버(CH340/CP210x)
  설치가 필요할 수 있고, ESP32-S3는 보드에 따라 BOOT 버튼을 누른 채
  업로드를 시작해야 합니다. 업로드 중 기존 보드 연결은 자동으로 끊어집니다.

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

- [ ] 실제 ESP32-S3 보드 연결 테스트 (화면/AI/오디오는 보드별 하드웨어 연동 필요)
- [ ] AI 확장 블록: 웹캠/마이크 브라우저 처리, Teachable Machine 추론
- [ ] 업로드 모드 변환 범위 확대 (조건식, 변수, 센서 리포터)
- [ ] 백엔드: 강사 계정, 학급 코드, 작품 저장, 결제 구조 결정
- [ ] 도메인 연결
