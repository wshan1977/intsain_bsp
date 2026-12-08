# bsp_test

L-100 BSP 검수 펌웨어 (cm33_core0, FreeRTOS).
디버그 콘솔(115200 bps)의 쉘에서 검수표(`L100_BSP_Checklist.xlsx` 통합 검수표) 항목을 실행한다.

## 쉘 명령

- `help` : 검수 항목 목록 (미구현 항목 표시)
- `all` : 전체 실행 후 PASS/FAIL/N/A 요약
- `test_xxx` : 해당 항목만 실행 → `[PASS] test_xxx` / `[FAIL] test_xxx`
- `<번호>` : 검수표 번호로 실행 (예: `1` = `test_boot`)

## 구현 현황

| No | 명령 | 내용 |
|---|---|---|
| 1 | `test_boot` | SystemCoreClock = BOARD_BOOTCLOCKRUN_CORE_CLOCK(250 MHz) 확인 |
| 3 | `test_wdt` | WWDT0: 카운트다운, 100 ms 피드로 2 s 유지, 1.5 s 무피드 시 타임아웃 검출 → 단독 실행 시 실제 WWDT 리셋 후 부팅 로그에서 `[PASS]` (`all`에서는 리셋 단계 생략) |
| 5 | `test_rtos` | 태스크 2개(10 ms 주기) 1초 실행, 두 카운트 모두 100 ± 10% 확인 (Tick 정확도 포함) |
| 그 외 | — | 테이블에 등록만 됨 (N/A) |

새 항목 추가: `tests/test_xxx.c` 작성 → `test_shell.h`에 선언 → `test_shell.c` 테이블의 NULL을 함수로 교체 → `CMakeLists.txt` SOURCES에 추가.

## 빌드 / 다운로드

```
cmake --preset debug
cmake --build debug
JLink.exe -device MIMXRT798S_M33_0 -if SWD -speed 4000 -autoconnect 1 -NoGui 1 -CommandFile script.jlink
```

다운로드 후 보드 RESET 버튼을 눌러야 새 이미지로 부팅한다.

## 펌웨어 버전

부팅 시 콘솔 첫 줄에 출력된다.

```
==== L100 bsp-test-app 0.1 (build #12, 2026-12-08 14:13:43) ====
```

- `0.1` : `fw_version.h`의 `FW_VERSION_MAJOR` / `FW_VERSION_MINOR` (릴리스 때 수동 변경)
- `build #N`, 시각 : 빌드할 때마다 자동 갱신 (`cmake/fw_build_info.cmake` → `debug/generated/fw_build_info.h`).
  빌드 번호는 빌드 폴더에 저장되므로 빌드 폴더를 지우면 1부터 다시 시작한다.
  콘솔의 시각이 방금 빌드한 시각과 같으면 새 이미지가 올라간 것이다.
