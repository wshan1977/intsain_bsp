# mimxrt700evk

MIMXRT700-EVK Rev B2 + EVK-MAYA-W2(W266) 보드 파일. 모든 앱이 공용으로 사용한다.

| 파일 | 내용 |
|---|---|
| `board_files.cmake` | 앱 CMakeLists.txt에서 include. 아래 파일을 빌드에 추가 |
| `board.c/h` | 디버그 콘솔, MPU, XSPI/PSRAM 등 보드 공용 함수 (SDK 원본) |
| `FreeRTOSConfigBoard.h` | FreeRTOS 보드 설정 (SDK 템플릿 FreeRTOSConfig.h가 include) |
| `sdmmc_config.c/h` | uSDHC1 SDIO/SD 보드 설정 (SDK 원본). sdmmc 미들웨어를 쓰는 앱에서만 빌드 |
| `*_support.h`, `wifi_bt_config.h` | 디스플레이·PMIC·Wi-Fi 보드 설정 헤더 (구현은 추후) |
| `cm33_core0/clock_config.c/h` | BOARD_BootClockRUN (코어 250 MHz) |
| `cm33_core0/pin_mux.c/h` | 핀 설정 (현재 디버그 UART만) |
| `cm33_core0/hardware_init.c` | BOARD_InitHardware: MPU → 핀 → 클럭 → 디버그 콘솔 |
| `cm33_core0/prj.conf` | SDK 보드 파일 대신 이 폴더 파일을 쓰도록 하는 Kconfig 설정 |
| `cm33_core0/Kconfig.board` | 코어/디바이스 공통 Kconfig select |
| `flash_config/`, `linker/` | FCB, 링커 스크립트 (현재는 SDK 기본값 사용, 커스텀 시 추가) |

앱에서 사용:

```cmake
cmake_path(SET BSP_ROOT NORMALIZE ${CMAKE_CURRENT_LIST_DIR}/../..)
set(CONF_FILE ${BSP_ROOT}/boards/${board}/${core_id}/prj.conf ${CONF_FILE})
...
include(${BSP_ROOT}/boards/${board}/board_files.cmake)
```
