# scripts
빌드/플래시 스크립트 (J-Link, G474 다운로드 등).

## flash.bat — 빌드 + 플래시 + 부팅 (RT798 cm33_core0, J-Link)

```
scripts\flash.bat [app] [preset] [nobuild]
scripts\flash.bat                          # bsp_test_app, debug
scripts\flash.bat bsp_test_app release   # release 프리셋
scripts\flash.bat bsp_test_app debug nobuild   # 빌드 없이 기존 .bin 만
```

1. 남아 있는 JLinkGDBServerCL 종료 (디버그 세션이 코어를 잡고 있으면 부팅 안 됨)
2. `cmake --build apps\<app>\<preset>` (VS Code에서 해당 preset 으로 한 번 configure 필요)
3. .bin 을 flash 0x28000000 에 load + verify
4. Cortex-M33 SYSRESETREQ 리셋으로 부팅 (J-Link V10 의 RT700 리셋은 ROM 에 멈추므로 사용 안 함)

J-Link 경로는 기본 `C:\Program Files\SEGGER\JLink_V866\JLink.exe`, 바꾸려면 `set JLINK_EXE=...`.
부팅 로그는 COM30 115200.
