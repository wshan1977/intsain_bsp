# bsp_test_app/core1
test_dualcore()용 cm33_core1 이미지 (bare metal, 출력 없음).

- bsp_test_app 빌드 시 자동으로 configure/build 되고, `core1_image.bin` 이 bsp_test_app 펌웨어에 내장됨
  (apps/bsp_test_app/tests/core1_image.S). 따로 빌드할 필요 없음.
- test_dualcore 가 0x20600000 에 복사 후 기동 (코드 0x00600000, 데이터 0x205C0000).
- Core0 와는 메일박스(0x203FFF00, apps/bsp_test_app/tests/dualcore_mailbox.h)로만 통신.
- 시작 시 `kCLOCK_SenseAccessRamArbiter0` 를 켜야 compute 도메인 SRAM(메일박스)에 쓸 수 있음.
- 클럭 설정을 하지 않으므로 기본 32 MHz 로 동작.
