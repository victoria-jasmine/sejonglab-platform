// 세종랩 UNIHIKER K10 펌웨어 (공식 라이브러리 기반)
// DFRobot 공식 BSP(UNIHIKER:esp32)의 unihiker_k10/AIRecognition/asr
// 라이브러리(MIT License, Copyright DFRobot)로 하드웨어를 제어합니다.
// 컴파일(저장소 루트에서):
//   arduino-cli compile --fqbn UNIHIKER:esp32:k10:CDCOnBoot=cdc,PSRAM=opi \
//     --build-property "compiler.cpp.extra_flags=-I$PWD/firmware" \
//     --output-dir /tmp/fw-k10 firmware/sejonglab_k10
// 음성 인식/합성 모델 파티션(0x510000/0x985000)은 공장 펌웨어의 것을
// 그대로 사용합니다. 모델이 없는 보드에서는 음성 기능이 동작하지 않습니다.
#define SEJONG_K10 1
#include "sejonglab_esp32s3/sejonglab_esp32s3.ino"
