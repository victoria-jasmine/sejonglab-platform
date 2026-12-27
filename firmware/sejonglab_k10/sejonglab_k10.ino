// 세종랩 UNIHIKER K10 펌웨어
// 일반 ESP32-S3 펌웨어와 같은 프로토콜을 쓰며, K10 하드웨어(화면/RGB LED/
// 버튼/온습도·조도·가속도 센서/스피커)를 실제로 동작시킵니다.
// 필요 라이브러리: Adafruit NeoPixel, Adafruit ILI9341, Adafruit GFX Library, QRCode
// 보드 설정: ESP32S3 Dev Module, USB CDC On Boot: Enabled, Flash Size: 16MB
#define SEJONG_K10 1
#include "../sejonglab_esp32s3/sejonglab_esp32s3.ino"
