# boards
보드 의존부(핀/클럭/FCB/링커). 보드 전환 시 이 폴더만 교체한다.
- l100: L-100 메인보드 (회로 확정 후). 납품 대상 보드
- mimxrt700evk: MIMXRT700-EVK + EVK-MAYA-W2. **내부 검증 전용** (L-100 보드 전까지 BSP API 시험용, 납품물·고객 문서에서 제외)

보드 파일: clock_config, pin_mux, hardware_init, board.c, bsp_board_*.c(논리 ID → 핀 표), wifi_bt_config.c, sdmmc_config.c, linker, flash_config, FreeRTOSConfigBoard.h, board_files.cmake
