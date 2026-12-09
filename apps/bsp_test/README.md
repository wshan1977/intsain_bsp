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
| 4 | `test_dualcore` | apps/bsp_test_core1 이미지(빌드 시 자동 빌드·내장)를 0x20600000에 복사해 Core1 기동 → 500 ms 내 메일박스(0x203FFF00) 응답·VTOR 확인, Core0 FreeRTOS 동작 중 Core1 heartbeat 증가, 두 코어 동시 계산(xorshift 200만 회) 결과 일치 |
| 5 | `test_rtos` | 태스크 2개(10 ms 주기) 1초 실행, 두 카운트 모두 100 ± 10% 확인 (Tick 정확도 포함) |
| 6 | `test_nor_boot` | 부트 ROM 결과(SYSCON0 ELS_BOOT_STATE0) 부팅 소스 = XSPI0 NOR·부팅 핀 표시, FCB "FCFB"(0x28000000)·이미지 헤더(0x28004000, 로드 주소 0x80000) 확인, RAM 실행 코드 = NOR 이미지 워드 단위 일치. 부팅 배너에도 boot source 표시 |
| 7 | `test_nor` | XSPI0 Octal NOR(MX25UW51345G): OPI DDR Flash ID 제조사 0xC2, 마지막 4 KB 섹터 erase → 0xFF, 4 KB program(매 실행 다른 패턴) → AHB 읽기 일치, 정리 erase, 앞 64 KB 부트 영역 체크섬 불변 |
| 8 | `test_psram` | XSPI2 HyperRAM(W958D6NB x16, 32 MB @0x60000000, 500 MHz): CK#/가변 latency 설정 확인, 32 MB 전 영역 (주소^seed) 및 반전 패턴 쓰기→캐시 flush→읽기 일치(속도 표시), 바이트/하프워드 1 KB, IP 명령 1 KB 쓰기/읽기 일치 |
| 14 | `test_uart` | **미검증** (EVK에서 확인 안 함, 실제 L-100 보드에서 UART/핀 맞춰 확인 예정). EVK용 코드: LPUART4 TX P0_4 → RX P0_3 루프백(JP47/JP49 열고 JP47-1↔JP49-1), 115200/460800/921600 bps 256 B 에코 일치 |
| 16 | `test_i2c` | LPI2C2(코덱 버스, 100 kHz): 버스 복구·주소 스캔, WM8962(0x1A) ACK + R15 칩 ID 0x6243 확인 / LPI2C15(PMIC 전용 패드): PCA9422(0x61) ACK + DEV_INFO 읽기 |
| 17 | `test_gpio` | LED_BLUE(P0_17)/LED_GREEN(P0_18) 출력 high/low 3회 + 패드 읽기 일치(LED 깜빡임), SW5(P0_9) 해제 시 high → 10 s 안에 누르면 하강 엣지 인터럽트·low 확인 (작업자 입력 필요) |
| 18 | `test_pwm` | CTIMER2(FRO0): 1 s 카운트 = 클럭 주파수 ±2 %, 1 ms 매치 인터럽트 1000 ±2 %회, P0_17(LED_BLUE) 1 kHz PWM duty 10/50/90 %: 주기 매치 500 ±2 %회/0.5 s, 펄스 매치 = 주기 수, MR 레지스터 duty ±1 %, LED 밝기 변화는 육안 (CTIMER 기능 핀은 GPIO로 레벨을 읽을 수 없음) |
| 19 | `test_rtc` | OSC32K 동작, 시각 설정/읽기, 2026-12-31 23:59:58 → 3 s 후 2027-01-01 00:00:01 (연/월/일 넘김), 2 s 후 알람 발생 |
| 21 | `test_usb` | USB0(EHCI0 + HS PHY)를 HID 마우스 장치로 기동 → PC에 연결 후 15 s 내 버스 리셋·디스크립터 읽기·SET_CONFIGURATION(인식 완료) 확인, HS/FS 속도 표시. 리포트 미전송(커서 안 움직임), 재실행 시 detach/attach로 재인식 |
| 24 | `test_wifi_sdio` | EVK M.2 슬롯 + EVK-MAYA-W2(IW612, M.2 어댑터 플랫 케이블 J2·J3 모두 연결), EVK J45 외부 전원·J2 1-2·SW4 ON: M2_PWREN/WL_RST로 모듈 전원 → uSDHC1 SDIO 카드 init(CMD5/3/7, CIS) → 4-bit·DDR50 50 MHz, CCCR 0x07 = 4-bit, 제조사 ID NXP(0x0471), CIS 64 B를 CMD53(4 B 단위) vs CMD52 비교 일치. Wi-Fi 펌웨어 불필요, 종료 시 모듈 전원 off |
| 25 | `test_wifi_basic` | EVK-MAYA-W2(MAYA-W276, IW612), NXP Wi-Fi 드라이버 + lwIP + WPL: 첫 실행 시 Wi-Fi 펌웨어(sd_w61x.bin.se 720 KB, NOR 0x28200000에서 XIP로 읽음) 다운로드·드라이버 시작, 스캔 AP 1개 이상, 콘솔에서 SSID/비밀번호 입력(Enter = 지난 값) → 접속 + DHCP IPv4 획득 후 접속 해제. `all`에서는 접속 생략. 실행 후에는 드라이버가 uSDHC1을 계속 사용(24는 리셋 후 실행) |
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

부팅 시 콘솔 첫 줄에 출력된다. 버전은 BSP 전체에 하나이며 모든 앱이 같은 값을 쓴다
(규칙은 `common/bsp_version.h` 참조).

```
==== L100 bsp-test-app | BSP 0.3.1 (a1b2c3d, 2026-12-08 15:10:00) ====
```
