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
4. Cortex-M33 SYSRESETREQ 리셋으로 부팅 (구버전 J-Link 소프트웨어의 RT700 리셋은 ROM 에 멈출 수 있어 사용 안 함)

J-Link 소프트웨어와 프로브는 자동으로 찾는다 (버전·시리얼 고정 없음).

- 소프트웨어: `JLINK_EXE` 가 있으면 그것, 없으면 SEGGER 레지스트리 `InstallPath`(현재 설치본), 없으면 `C:\Program Files\SEGGER\JLink_V*` 중 최신 폴더
- 프로브: 하나만 꽂혀 있으면 시리얼과 관계없이 그것을 사용. 여러 개면 `set JLINK_SN=<시리얼>` 로 선택

프로브별 주의사항(호환품 V13 의 전압 점퍼 등)은 [docs/debug_probe.md](../docs/debug_probe.md).
부팅 로그는 COM30 115200.
