// 세종랩 ESP32-S3 카메라 보드 펌웨어 (대표 핀맵: ESP32-S3-CAM/EYE 계열)
// 블록 확장은 '세종랩 ESP32-S3' 하나로 공용하고, 펌웨어만 보드별로 고릅니다.
// 카메라 핀은 보드마다 다릅니다. 다른 보드는 sejonglab_esp32s3.ino의
// SEJONG_S3CAM 핀 설정을 바꿔 다시 컴파일하세요.
// 보드 설정: ESP32S3 Dev Module, USB CDC On Boot: Enabled, PSRAM: OPI PSRAM
#define SEJONG_S3CAM 1
#include "../sejonglab_esp32s3/sejonglab_esp32s3.ino"
