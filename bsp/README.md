# bsp
보드 독립 BSP 라이브러리 (납품 핵심). 고객 앱은 bsp/include 공개 API + FreeRTOS (+ LVGL 옵션)만 사용한다.
SDK 미들웨어(wifi_nxp, sdmmc, USB, lwIP, mbedTLS, littlefs)와 fsl_* 드라이버는 BSP 내부 구현으로 숨긴다.
계층: 고객 앱 -> bsp/include -> (SDK 미들웨어) -> boards/<보드> -> SDK fsl_* 드라이버
규칙: docs/bsp_api_rules.md

빌드: 앱 CMakeLists.txt에서 board_files.cmake 다음에 `include(${BSP_ROOT}/bsp/bsp.cmake)`.
- include/ : 공개 헤더 (고객이 include하는 유일한 헤더)
- internal/ : bsp/ · boards/ 내부용 (bsp_board.h 보드 표 인터페이스, bsp_log.h)
- 설정값: config/bsp_config.h

구현 현황: core(bsp_init, 리셋 원인, 버전, 로그 훅, wdt, rtc), io/gpio

BSP가 쓰는 SDK 드라이버는 bsp/prj.conf에 둔다 (앱 CMakeLists.txt의 CONF_FILE 목록에 추가).
