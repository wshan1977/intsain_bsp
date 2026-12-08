# bsp_test

L-100 BSP 검수 펌웨어 (cm33_core0, FreeRTOS).
디버그 콘솔(115200 bps)의 쉘에서 검수표(`L100_BSP_Checklist.xlsx` 통합 검수표) 항목을 실행한다.

## 쉘 명령

- `help` : 검수 항목 목록 (미구현 항목 표시)
- `all` : 전체 실행 후 PASS/FAIL/N/A 요약
- `test_xxx` : 해당 항목만 실행 → `[PASS] test_xxx` / `[FAIL] test_xxx`

## 구현 현황

| No | 명령 | 내용 |
|---|---|---|
| 1 | `test_boot` | SystemCoreClock = BOARD_BOOTCLOCKRUN_CORE_CLOCK(250 MHz) 확인 |
| 5 | `test_rtos` | 태스크 2개 1초 실행, 둘 다 카운트 증가 확인 |
| 그 외 | — | 테이블에 등록만 됨 (N/A) |

새 항목 추가: `tests/test_xxx.c` 작성 → `test_shell.h`에 선언 → `test_shell.c` 테이블의 NULL을 함수로 교체 → `CMakeLists.txt` SOURCES에 추가.

## 빌드 / 다운로드

```
cmake --preset debug
cmake --build debug
JLink.exe -device MIMXRT798S_M33_0 -if SWD -speed 4000 -autoconnect 1 -NoGui 1 -CommandFile script.jlink
```

다운로드 후 보드 RESET 버튼을 눌러야 새 이미지로 부팅한다.
