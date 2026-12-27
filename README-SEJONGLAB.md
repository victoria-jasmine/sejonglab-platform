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
  - 연결/해제/연결됨?, 핀 켜기·끄기(기본 13), 서보(기본 6), 센서값(기본 A0)
  - 1602 I2C LCD, 온습도(DHT), 초음파(HC-SR04), HC-06 블루투스, 수동부저, RGB LED,
    LED(D6), 토양수분(A1), 조도(A0), 버튼(D4), 네오픽셀, MP3(DFPlayer),
    서보모터 1~4, 모터 M1/M2(L298N), 도트매트릭스(MAX7219)
- 루킷플랫폼식 UI: 상단 메뉴바 **장치 추가** 버튼(연결 상태 표시),
  무대 아래 **시리얼 송신/수신** 패널. 확장 블록과 같은 연결을 공유합니다.
- 실제 아두이노 우노 R3에서 LED 13번·서보 6번 동작 검증 완료 (2026-12-27)
- ESP32 블록은 추후 별도 확장으로 추가 예정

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

### 고정 핀 기본값 (블록에서 바꿀 수 없는 것들)

| 기능 | 핀 |
| --- | --- |
| RGB LED | R=D9, G=D10, B=D11 |
| 네오픽셀 | D6 |
| 서보모터 | 서보1=D6, 서보2=D9, 서보3=D10, 서보4=D11 |
| 모터 M1 (L298N) | ENA=D5, IN1=D7, IN2=D8 |
| 모터 M2 (L298N) | ENB=D6, IN3=D12, IN4=D13 |
| MP3 (DFPlayer) | D10(RX, 모듈 TX 연결), D11(TX, 모듈 RX에 1k 저항 거쳐 연결) |
| LED / 버튼 / 조도 / 토양수분 | D6 / D4(풀업, 누르면 1) / A0 / A1 |

D0, D1은 USB 시리얼 통신용이라 사용하지 마세요.

## 프로토콜

줄바꿈으로 끝나는 텍스트 명령, 115200 baud. 센서 응답은 `SENSOR:<키>:<값>`,
블루투스 수신은 `BT:<값>` 형식입니다.

| 명령 | 의미 |
| --- | --- |
| `DWRITE:<핀>:<0\|1>` | 디지털 출력 |
| `SERVO:<핀>:<각도>` / `SERVO_USE:<n>` / `SERVO_N:<n>:<각도>` | 서보 |
| `AREAD:<0~5>` | 아날로그 값 요청 (0=A0) → `SENSOR:<n>:<값>` |
| `BUTTON:<핀>` | 버튼 값 요청 → `SENSOR:BUTTON_<핀>:<0\|1>` |
| `LCD_INIT:<주소>` `LCD_CURSOR:<행>:<열>` `LCD_TEXT:<문자>` `LCD_NUM:<숫자>` `LCD_CLEAR` | LCD |
| `DHT_TEMP:<핀>` / `DHT_HUMI:<핀>` | 온습도 요청 → `SENSOR:DHT_TEMP_<핀>:<값>` 등 |
| `ULTRA_SETUP:<Trig>:<Echo>` / `ULTRA_DIST` | 초음파 → `SENSOR:ULTRA:<cm>` |
| `BT_SETUP:<Rx>:<Tx>:<속도>` `BT_NAME:<이름>` `BT_SEND:<값>` | HC-06 블루투스 |
| `BUZZER:<핀>:<주파수>:<박자>` | 수동부저 (1박자=500ms) |
| `RGB:<r>:<g>:<b>` | RGB LED (D9/D10/D11) |
| `NEO_INIT:<개수>` `NEO_SET:<번호>:<r>:<g>:<b>` `NEO_ALL:<개수>:<r>:<g>:<b>` `NEO_OFF` | 네오픽셀 (D6) |
| `MP3_INIT` `MP3_VOL:<0~30>` `MP3_PLAY:<번호>` `MP3_STOP` | MP3 모듈 |
| `MOTOR:<1\|2>:<방향 1=시계/0=반시계>:<속도 0~255>` | DC 모터 |
| `MATRIX_INIT:<Din>:<CS>:<CLK>` `MATRIX_BRIGHT:<0~15>` `MATRIX_SHOW:<8행 패턴>` `MATRIX_OFF` | 도트매트릭스 |

도트매트릭스 패턴은 행마다 8자리 0/1 문자열을 쉼표로 이은 형식입니다.
예) 하트: `01100110,11111111,11111111,11111111,01111110,00111100,00011000,00000000`

Web Serial은 PC Chrome·Edge에서만 동작하며, 포트 선택은 사용자 클릭이 필요합니다.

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

- [ ] ESP32 확장 블록 (사용자 지정 목록 대기 중)
- [ ] 실제 ESP32-S3 보드 연결 테스트
- [ ] AI 확장 블록: 웹캠/마이크 브라우저 처리, Teachable Machine 추론
- [ ] 텍스트 코딩 탭: Python/C++/JavaScript 통합 방식 결정
- [ ] 백엔드: 강사 계정, 학급 코드, 작품 저장, 결제 구조 결정
- [ ] 도메인 연결
