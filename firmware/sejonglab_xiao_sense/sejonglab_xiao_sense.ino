// 세종랩 XIAO ESP32S3 Sense 펌웨어 (Seeed Studio)
// 블록 확장은 '세종랩 ESP32-S3' 하나로 공용하고, 펌웨어만 보드별로 고릅니다.
// OV2640 카메라 프레임 캡처, PDM 마이크 소리 레벨, 내장 LED(GPIO21,
// 액티브 로우)가 실제로 동작합니다. 얼굴/QR 등 AI 인식과 TF 카드 저장은
// 아직 UNSUPPORTED입니다.
// 보드 설정: XIAO_ESP32S3, USB CDC On Boot: Enabled, PSRAM: OPI PSRAM,
// Flash Size: 8MB
#define SEJONG_XIAO_SENSE 1
#include "../sejonglab_esp32s3/sejonglab_esp32s3.ino"
