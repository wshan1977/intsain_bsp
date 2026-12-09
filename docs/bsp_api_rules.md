# L-100 BSP API 규칙 (초안 v0.1)

> 상태: **초안**. 1~4번 결정 확정(2026-12-09), 5·6번은 제안 상태로 고객 확인 필요. 예시 헤더: [bsp/include/bsp.h](../bsp/include/bsp.h),
> [bsp_common.h](../bsp/include/bsp_common.h), [bsp_gpio.h](../bsp/include/bsp_gpio.h) (모듈 헤더 형식 예시).

## 0. 목적과 전제

- **고객 응용 SW가 쓰는 것은 세 가지뿐이다** (2026-12-09 결정): ① `bsp/include`의 BSP 공개 API,
  ② FreeRTOS API, ③ LVGL API(GUI를 쓸 때, 옵션). `apps/bsp_test_app`도 같다.
- FreeRTOS와 LVGL은 감싸지 않고 **"BSP에 포함된 표준 구성요소"**로 정의한다. FreeRTOS는 고객이 태스크를 짜는 데 전체 API가
  필요하고(감싸면 오히려 새로 배워야 함, SAFERTOS 전환에도 원형이 유리), LVGL은 API가 수백 개인 GUI 프레임워크라서다.
  BSP는 LVGL에 화면과 입력을 연결하는 포트만 제공한다.
- 그 밖의 SDK 미들웨어(NXP Wi-Fi 드라이버, sdmmc, USB 스택, lwIP, mbedTLS, littlefs)와 SDK `fsl_*` 드라이버,
  `board.h`, `pin_mux.h`는 **BSP 내부 구현**이다. 공개 헤더에 나오지 않고 고객 문서에도 쓰지 않는다. 고객이 필요한 기능은
  BSP 공개 API로 감싸서 준다: 네트워크 `bsp_net`(소켓), `bsp_tls`(TLS), 파일 `bsp_fs`, USB `bsp_usb`, Wi-Fi `bsp_wifi`,
  BT `bsp_ble_hci`.
- 감싸는 이유: 고객에게 보이는 API를 줄여 혼란과 검증 범위를 줄인다. 특히 네트워크는 Wi-Fi 3단계 복구 중에 소켓이
  모두 끊기므로, BSP를 거쳐야 복구 상태를 일관되게(`BSP_ERR_STATE`) 알려줄 수 있다.
- 공개 헤더는 내부 구현의 헤더(`lwip/*.h`, `wlan.h`, `fsl_*.h` 등)를 include하지 않는다. 내부 타입이 공개 API에 새어
  나오지 않게 한다(필요하면 BSP 자체 타입으로 정의).
- 보드가 EVK에서 L-100으로 바뀌어도 응용 코드와 bsp/ 코드는 그대로 두고, `boards/<보드>`만 바꾼다.
- 제품은 인퓨전 펌프다(개발 사양서). 따라서 이 규칙은 아래 세 가지를 최우선으로 한다.
  1. **예측 가능성**: 모든 대기에는 상한이 있고, 실패는 반드시 코드로 돌아온다.
  2. **격리**: 무선(Wi-Fi/BT) 고장이나 복구 동작이 주입 제어 태스크를 막지 않는다.
  3. **검증 가능성**: 공개 함수는 모두 bsp_test_app 항목으로 검증된다.

```
고객 응용 / apps/bsp_test_app
        │ FreeRTOS API · LVGL           │ bsp.h 공개 API
┌───────▼───────────── OS ─────────┐   │
│ FreeRTOS  ·  LVGL (옵션)          │   │
└───────────────┬──────────────────┘   │
┌───────────────▼─────────────── L-100 BSP (납품 범위) ─▼────────────────────────┐
│ 공개: bsp/include (bsp_*.h)                                                     │
│ ─ ─ ─ ─ ─ ─ ─ ─ ─ 내부 구현 (고객에게 보이지 않음) ─ ─ ─ ─ ─ ─ ─ ─ ─            │
│ bsp/<그룹>/bsp_<모듈>.c ──┬─ 직접 ─────────────────────┐                        │
│                           └─→ SDK 미들웨어 (wifi_nxp · sdmmc · USB · lwIP ·    │
│                                mbedTLS · littlefs) ──보드 콜백──┐               │
│ boards/<보드>/bsp_board_*.c  ← 핀 · 클럭 표, 보드 고유 순서, SDK용 보드 콜백      │
│ SDK fsl_* 드라이버                                                              │
└────────────────────────────────────────────────────────────────────────────────┘
```

그림: [sw_architecture.png](sw_architecture.png)

## 1. 이름 규칙

| 대상 | 형식 | 예 |
|---|---|---|
| 함수 | `bsp_<모듈>_<동작>()` | `bsp_gpio_write()`, `bsp_wifi_connect()` |
| 타입 | `bsp_<모듈>_<이름>_t` | `bsp_gpio_id_t`, `bsp_wifi_event_t` |
| 열거값, 매크로 | `BSP_<모듈>_<이름>` | `BSP_GPIO_LED_STATUS`, `BSP_WAIT_FOREVER` |
| 공개 헤더 | `bsp/include/bsp_<모듈>.h` | `bsp_gpio.h` |
| 구현 | `bsp/<그룹>/bsp_<모듈>.c` | `bsp/io/bsp_gpio.c` |
| 보드 구현 | `boards/<보드>/bsp_board_<모듈>.c` | `boards/mimxrt700evk/bsp_board_gpio.c` |

- 모듈 이름은 [bsp/README.md](../bsp/README.md)와 같다: core(init, clock, wdt, rtc, power), storage(nor, psram, fs),
  display(lcd, backlight, dsi), hmi(keypad, door_sw, buzzer), comm(uart, spi_link, i2c, usb, irda),
  io(gpio, pwm, motor_en), wireless(wifi, ble_hci), network(net, tls).
- 파일 안의 static 함수, 변수에는 접두어를 붙이지 않아도 된다(`s_` 접두어는 static 변수).

## 2. 반환값과 에러 코드

- 실패할 수 있는 함수는 모두 `bsp_status_t`를 돌려준다. 결과값은 포인터 인자로 내보낸다.
- 성공은 `BSP_OK`(0), 실패는 음수. 응용은 `if (st != BSP_OK)`로만 판단하고, 세부 코드는 로그와 대응 분기에 쓴다.
- SDK `status_t`, 미들웨어 에러 코드는 **밖으로 내보내지 않는다**. 모듈 안에서 아래 코드로 바꾸고,
  원래 코드는 진단 함수(`bsp_<모듈>_get_last_error()`, 선택)로 볼 수 있게 한다.

| 코드 | 뜻 | 예 |
|---|---|---|
| `BSP_OK` | 성공 | |
| `BSP_ERR_PARAM` | 인자 오류 (NULL, 범위 밖, 없는 ID) | `bsp_gpio_write(999, 1)` |
| `BSP_ERR_STATE` | 지금 상태에서 할 수 없음 (init 전, 이미 연결 중) | init 없이 호출 |
| `BSP_ERR_TIMEOUT` | 정해진 시간 안에 끝나지 않음 | 플래시 busy 계속 |
| `BSP_ERR_BUSY` | 다른 사용자가 점유 중 (비블로킹 호출) | |
| `BSP_ERR_NO_DEVICE` | 장치 응답 없음, ID 불일치 | I2C NACK, Wi-Fi 카드 init 실패 |
| `BSP_ERR_IO` | 전송 중 하드웨어 오류 | UART framing, SDIO CRC |
| `BSP_ERR_DATA` | 데이터 검증 실패 | 읽기 비교 불일치, CRC |
| `BSP_ERR_NO_RESOURCE` | 내부 자원 부족 (버퍼, 큐) | |
| `BSP_ERR_NOT_SUPPORTED` | 이 보드에 없는 기능 | EVK에 없는 모터 EN |

- `void` 함수는 실패할 수 없는 것만 허용한다(예: `bsp_get_version()`).

## 3. 초기화 모델

- **`bsp_init()`**: `main()`에서 스케줄러 시작 **전에** 한 번. MPU, 클럭, 핀 기본값, 캐시, 디버그 콘솔(설정 시),
  그리고 RTOS가 필요 없는 core 모듈(clock, wdt 준비, rtc)을 초기화한다.
- **모듈 init**: `bsp_<모듈>_init()`을 응용이 필요한 것만 명시적으로 부른다. 자동으로 다 켜지 않는다.
  쓰지 않는 하드웨어에는 전원, 클럭을 넣지 않기 위해서다.
- init은 **재호출해도 안전**하다(이미 되어 있으면 `BSP_OK`). init 전에 다른 함수를 부르면 `BSP_ERR_STATE`.
- 하드웨어를 끄거나 다시 잡을 필요가 있는 모듈만 `bsp_<모듈>_deinit()`을 제공한다(wifi, usb, lcd).
- 함수 설명에는 호출 시점을 표시한다.
  - `[pre-RTOS]` 스케줄러 시작 전에도 호출 가능
  - `[task]` 태스크에서만 (RTOS 객체, 대기 사용). Wi-Fi, USB, 대부분의 통신 모듈
  - `[ISR]` 인터럽트에서 호출 가능. 이름이 `_from_isr`로 끝난다

```c
int main(void)
{
    (void)bsp_init();                    /* [pre-RTOS] 클럭, 핀, core */
    xTaskCreate(app_main_task, ...);
    vTaskStartScheduler();
}

static void app_main_task(void *p)
{
    (void)bsp_gpio_init();
    if (bsp_wifi_init(&wifi_cfg) != BSP_OK) { /* 무선 없이 계속 동작 */ }
    ...
}
```

## 4. 동시성 (FreeRTOS)

- 공개 함수는 **기본적으로 thread-safe**다. 모듈 안의 mutex로 보호하며, 아닌 함수는 헤더에 명시한다.
- ISR에서는 `_from_isr` 함수만 부른다. 그 함수는 블로킹하지 않고 mutex를 쓰지 않는다.
- 콜백(이벤트 통지)은 **어느 문맥에서 불리는지** 헤더에 적는다(ISR 또는 BSP 내부 태스크).
  콜백 안에서는 짧게 처리하고(큐, 이벤트 그룹에 넣기), BSP 함수를 다시 부르지 않는다.
- BSP 내부 태스크(예: Wi-Fi 감시, 복구)는 우선순위와 스택을 `config/bsp_config.h`에서 정한다.
  **기본값은 응용의 제어 태스크보다 낮게** 둔다. 무선 복구가 주입 제어를 선점하지 않게 하기 위해서다.

FreeRTOS 기준 세부 규칙 (BSP는 FreeRTOS 전용이다. 다른 RTOS 추상화 계층은 두지 않는다):

- **인터럽트 우선순위**: FreeRTOS API(`...FromISR`)를 부르는 ISR은 우선순위 값이
  `configMAX_SYSCALL_INTERRUPT_PRIORITY` 이상(덜 긴급)이어야 한다. BSP가 쓰는 IRQ의 우선순위는 보드 계층이
  한 표로 정하고(`bsp_board_irq.h`), 응용이 쓸 수 있는 범위를 문서에 적는다. 이 값보다 긴급한 IRQ는 FreeRTOS를
  부를 수 없다(모터 제어처럼 지연이 허용되지 않는 인터럽트용).
- **ISR → 태스크 전달**: ISR에서는 `xSemaphoreGiveFromISR`, `xQueueSendFromISR`, 태스크 알림만 쓰고,
  끝에서 `portYIELD_FROM_ISR(woken)`을 부른다.
- **객체 생성**: 정적 생성(`...Static`)만 사용(결정 4). 태스크, mutex, 큐의 이름을 붙여 디버거에서 보이게 한다.
- **mutex**: 우선순위 상속이 있는 mutex(`xSemaphoreCreateMutexStatic`)를 쓴다. 바이너리 세마포어로 자원 보호 금지.
  mutex를 잡은 채 다른 모듈 API를 부르지 않는다(교착 방지).
- **스케줄러 정지**: `vTaskSuspendAll()`, 긴 임계 구역(`taskENTER_CRITICAL`)은 수 µs 이내 레지스터 갱신에만 쓴다.
- **시간**: 내부 지연은 `pdMS_TO_TICKS()`로 변환. tick 주기에 의존하는 정밀 타이밍은 하드웨어 타이머를 쓴다.
- **검사 기능**: 개발 빌드는 `configASSERT`, `configCHECK_FOR_STACK_OVERFLOW=2`를 켠다. 납품 설정 값은
  `config/FreeRTOSConfig.h`에 둔다.
- **heap**: heap_4를 쓴다(현재 128 KB). BSP 자체는 쓰지 않고, SDK 미들웨어(Wi-Fi, lwIP) 사용량만 문서에 적는다.

## 5. 블로킹과 타임아웃

- 기다릴 수 있는 함수는 `timeout_ms` 인자를 받는다. `0`은 즉시 반환, `BSP_WAIT_FOREVER`는 무한 대기(응용이
  명시적으로 고를 때만).
- BSP 내부의 하드웨어 대기(플래그 폴링, busy 비트)는 **모두 상한**이 있다. 끝없는 `while`은 금지.
  넘으면 `BSP_ERR_TIMEOUT`.
- 스케줄러가 도는 중의 대기는 `vTaskDelay()`, 세마포어로 CPU를 양보한다(바쁜 대기 금지, 수 µs 이하 예외).
- 오래 걸리는 동작(Wi-Fi 접속, 펌웨어 다운로드, 플래시 erase)은 시작과 완료 통지를 나누는 비동기 API를
  우선 검토한다. 동기 API를 두면 타임아웃 인자를 반드시 둔다.

## 6. 메모리

- BSP는 **init 이후 동적 할당을 하지 않는다.** FreeRTOS 객체는 정적 생성(`xSemaphoreCreateMutexStatic` 등,
  `configSUPPORT_STATIC_ALLOCATION=1`). SDK 미들웨어(Wi-Fi, lwIP)의 내부 할당은 예외이며, 사용량을
  문서에 적는다.
- 데이터 버퍼는 호출자가 제공한다. DMA, 캐시 정렬이 필요하면 BSP가 내부 정렬 버퍼로 복사하거나,
  필요한 정렬(예: 32 B)을 헤더에 명시한다. **캐시 관리(clean, invalidate)는 BSP가 한다.**
- 링커 영역(NOR XIP 데이터, 비캐시 영역, PSRAM)은 보드의 링커 스크립트가 정하고, 공개 헤더에는 주소를
  노출하지 않는다.

## 7. 보드 계층 (boards/<보드>)

- 공개 API는 **논리 이름**만 쓴다. 핀 번호, 인스턴스 번호는 공개 헤더에 나오지 않는다.

```c
/* bsp/include/bsp_gpio.h (공개) */
typedef enum { BSP_GPIO_LED_STATUS, BSP_GPIO_DOOR_SW, BSP_GPIO_MOTOR_EN, ..., BSP_GPIO_COUNT } bsp_gpio_id_t;

/* boards/mimxrt700evk/bsp_board_gpio.c (보드) */
const bsp_board_gpio_t g_bsp_board_gpio[BSP_GPIO_COUNT] = {
    [BSP_GPIO_LED_STATUS] = { GPIO0, 17U, BSP_BOARD_OUT, ... },   /* EVK LED_BLUE P0_17 */
    [BSP_GPIO_DOOR_SW]    = { GPIO0,  9U, BSP_BOARD_IN,  ... },   /* EVK SW5 대용 */
    [BSP_GPIO_MOTOR_EN]   = { NULL },                            /* EVK에 없음 → NOT_SUPPORTED */
};
```

- `bsp/`의 모듈은 `boards/<보드>/bsp_board.h`(내부 인터페이스)만 보고, 보드 표나 보드 함수를 통해
  하드웨어에 접근한다. 보드에 없는 항목은 `BSP_ERR_NOT_SUPPORTED`를 돌려준다.
- 보드 고유 순서(Wi-Fi 모듈 전원, 리셋 타이밍, LCD 전원 순서)는 `bsp_board_*()` 함수로 보드 쪽에 둔다.
  이미 있는 `boards/mimxrt700evk/wifi_bt_config.c`가 이 형태다.
- 보드 선택은 CMake 프리셋의 `board` 값으로 한다(지금 구조 그대로).

## 8. 설정 (config/)

- 고객이 조정할 수 있는 값은 `config/bsp_config.h` 한 곳에 모은다. 기본값은 `#ifndef`로 감싸 응용이 덮어쓸 수 있게 한다.
  - BSP 내부 태스크 우선순위, 스택
  - 모듈별 기본 타임아웃
  - Wi-Fi 복구 단계별 시간, 횟수 (개발 사양서: 1단계 드라이버 재초기화 → 2단계 WL_REG_ON/PDn Low→High
    → 3단계 부하 스위치 전원 재투입)
  - 로그 레벨
- 기능 on/off(모듈 포함 여부)는 CMake, Kconfig 쪽(`prj.conf`)에서 하고, 헤더 매크로로 흩어 놓지 않는다.

## 9. 로그와 진단

- BSP는 `PRINTF`를 직접 부르지 않는다. 디버그 콘솔은 응용의 자원이다.
- `BSP_LOG_E/W/I/D()` 매크로를 쓰고, `bsp_config.h`의 레벨과 응용이 등록한 출력 함수
  (`bsp_set_log_hook()`)로 내보낸다. 기본은 에러만, 출력 함수 없으면 버린다.
- 고장 대응이 필요한 모듈은 상태, 통계 조회를 둔다(예: `bsp_wifi_get_stats()`: 복구 횟수, 마지막 실패 단계).

## 10. 고장과 복구

- 모듈은 고장을 **감지하고 보고**한다. 무엇을 할지(알람, 재시도 정책)는 응용이 정한다.
- 예외: Wi-Fi는 개발 사양서에 따라 3단계 복구를 BSP가 수행하고, 단계 진입과 결과를 이벤트 콜백으로
  알린다. 복구 중 Wi-Fi API는 `BSP_ERR_STATE` 또는 `BSP_ERR_BUSY`로 즉시 반환해 호출자를 막지 않는다.
  응용과의 인터페이스(이벤트 종류, 수동 복구 요청 여부)는 고객과 협의해 확정한다.
- WDT: BSP는 WDT를 켜고 먹이는 API만 주고, 언제 먹일지는 응용이 정한다(감시 대상 태스크를 응용이 안다).

## 11. 코딩 규칙

- C99, `stdint.h` 고정 폭 타입, `stdbool.h`. 공개 헤더는 `extern "C"` 가드와 `BSP_<모듈>_H_` include 가드.
- MISRA C:2012를 지향한다(재귀 금지, 모든 `switch`에 `default`, 명시적 형변환, 반환값 무시 시 `(void)`).
  적합성 수준과 정적 분석 도구는 고객 요구(IEC 62304 등급)를 확인한 뒤 정한다.
- 공개 함수는 헤더에 Doxygen 주석을 단다: `@brief`, `@param`, `@return`(가능한 에러 코드 전부),
  호출 문맥(`[pre-RTOS]`, `[task]`, `[ISR]`), thread-safe 여부, 블로킹 여부.

## 12. 버전

- `bsp_get_version()`이 `BSP_VERSION_MAJOR.BSP_VERSION_COMMIT.BSP_BUILD_NUMBER`와 커밋 ID를 돌려준다
  ([common/bsp_version.h](../common/bsp_version.h)).
- 공개 API가 호환되지 않게 바뀌면 MAJOR를 올린다.

## 13. 검증 (apps/bsp_test_app)

- tests는 **공개 API만으로** 검증한다. 공개 함수마다 적어도 하나의 test 항목이 호출한다.
- API 아래의 하드웨어 상태를 직접 확인해야 하는 항목은 예외로 하고, 파일 맨 위 주석에 이유를 적는다.
  - 6 `test_nor_boot`: Boot ROM 상태 레지스터, NOR 이미지 비교
  - 24 `test_wifi_sdio`: SDIO CMD52/CMD53 직접 비교 (전원은 BSP API로)
  - 27 `test_wifi_antcfg`: 실패 시 raw 진단 명령
- 기존 tests를 BSP API로 바꾼 뒤 EVK에서 같은 PASS 조건을 다시 통과해야 이전이 끝난 것으로 본다.

## 14. 적용 범위

- 이 규칙은 RT798 cm33_core0 BSP(`bsp/`)에 적용한다.
- cm33_core1은 현재 BSP를 쓰지 않는다(듀얼코어 검수용 bare metal 이미지).
- STM32G474 감시 MCU(`supervisor_g474/`)는 **베어메탈**(메인 루프 + 타이머 인터럽트, RTOS 없음)로 한다
  (2026-12-09 결정). 이유: 역할이 작고 고정됨, 최악 응답 시간 분석과 검증이 쉬움, 메인 MCU(FreeRTOS)와 다른
  소프트웨어라 공통 원인 고장을 줄여 독립 안전장치로 인정받기 유리함, SOUP가 STM32 HAL 정도로 줄어듦.
  - 따르는 규칙: 이름(1절), 에러 코드(2절), 타임아웃(5절), 메모리(6절, 동적 할당 금지), 로그(9절), 코딩(11절).
  - 해당 없음: 초기화의 RTOS 문맥 표시, 4절 동시성(FreeRTOS), BSP 내부 태스크. 대신 ISR과 메인 루프가 공유하는
    데이터는 `volatile` + 인터럽트 잠금 구간으로 보호하고, 메인 루프 한 바퀴 최대 시간을 측정해 문서에 적는다.

## 결정 사항

| # | 항목 | 상태 | 내용 |
|---|---|---|---|
| 1 | 에러 코드 | 확정 | 음수 열거형 하나(`bsp_status_t`)로 통일. 원래 코드는 진단 함수로만 제공 |
| 2 | 초기화 | 확정 | `bsp_init()`은 core만, 나머지 모듈은 명시적 init |
| 3 | 논리 ID | 확정 | L-100 기능 이름을 공개 헤더에 고정. 목록은 회로도 확정 후 보완 |
| 4 | 정적 할당 | 확정 | `configSUPPORT_STATIC_ALLOCATION=1` 필수. SDK 미들웨어 내부 할당만 예외 |
| 4a | 고객 사용 범위 | 확정 | 고객 응용은 BSP 공개 API + FreeRTOS + LVGL(옵션)만 사용. lwIP, mbedTLS, littlefs 등은 `bsp_net`, `bsp_tls`, `bsp_fs`로 감싸 내부로 숨김 (0절) |
| 5 | 소프트웨어 안전 | 제안, 고객 확인 필요 | 15절 |
| 6 | Wi-Fi 복구 인터페이스 | 제안, 고객 협의 필요 | 16절 |

## 15. 소프트웨어 안전 대응 (제안)

배경:
- **IEC 62304**는 의료기기 소프트웨어 개발 표준이다. 소프트웨어가 고장 났을 때 생길 수 있는 피해로 등급을
  나눈다: A(부상 없음), B(경미한 부상), C(사망, 중상 가능). 등급이 높을수록 요구 문서와 검증이 많다.
  인퓨전 펌프의 주입 경로는 보통 **C 등급**이다. 등급은 제조사(고객)가 위험 분석으로 정한다. 독립 감시 MCU 같은
  하드웨어 안전장치가 있으면 일부 소프트웨어 항목의 등급을 낮출 수 있다.
- **MISRA C:2012**는 안전 분야용 C 코딩 규칙 모음이다. 의료, 자동차 분야에서 IEC 62304 대응 근거로 흔히 쓴다.

제안:
1. **BSP는 C 등급 기준으로 만든다.** 고객 등급이 더 낮게 정해져도 낭비가 적고, 나중에 높이는 것보다 쉽다.
2. **MISRA C:2012 적용 범위는 `bsp/`, `boards/`, `common/`, `supervisor_g474/bsp`로 한다.** SDK, FreeRTOS,
   lwIP, Wi-Fi 드라이버 등 제3자 코드는 제외한다.
   - 정적 분석은 cppcheck + MISRA 애드온(무료)으로 시작한다.
   - 지킬 수 없는 규칙은 이유를 적은 **이탈(deviation) 목록**으로 관리한다(예: 레지스터 접근의 정수-포인터 변환).
   - 고객이 특정 도구(PC-lint, Polyspace 등)를 요구하면 그것으로 바꾼다.
3. **납품 문서에 다음을 포함한다** (IEC 62304가 요구하는 것 중 BSP 범위):
   - **SOUP 목록**: 출처가 외부인 소프트웨어(MCUXpresso SDK 26.09, FreeRTOS, lwIP, mbedTLS, littlefs, LVGL(옵션), NXP Wi-Fi 드라이버,
     Wi-Fi/BT 펌웨어)의 이름, 버전, 용도, 알려진 문제
   - **추적표**: 검수표 항목 ↔ 공개 API ↔ bsp_test_app 항목 ↔ 결과
   - **검수 결과서**: bsp_test_app 로그(EVK, L-100)
   - **API 가이드, 포팅 가이드** (`docs/`)
4. **RTOS**: 메인 MCU는 FreeRTOS를 SOUP로 문서화해 쓴다(FreeRTOS는 의료 인증 제품이 아님). 고객이 인증된
   RTOS를 요구하면 SAFERTOS(FreeRTOS와 API가 거의 같은 상용 IEC 62304 대응판, 유료)로 바꾸는 것을 검토한다.
   감시 MCU는 베어메탈이라 해당 없음(14절).
5. 고객에게 확인할 것: 소프트웨어 안전 등급, 지정 정적 분석 도구, 요구하는 납품 문서 형식,
   인증 RTOS(SAFERTOS) 필요 여부.

## 16. Wi-Fi 복구 인터페이스 (제안)

배경: 폐루프 주입은 생체신호를 병원망 Wi-Fi로 받는다. 개발 사양서는 Wi-Fi 고장 시 3단계 복구를 BSP에 두고,
응용과의 인터페이스는 협의하도록 정했다. 아래가 그 인터페이스 제안이다.

**두 종류의 고장을 나눈다.**

| 구분 | 예 | BSP 동작 |
|---|---|---|
| 링크 끊김 | AP 꺼짐, 신호 약함, 인증 거절 | 같은 AP에 재접속 시도(간격, 횟수 설정). 하드웨어 복구는 하지 않음 |
| 모듈 고장 | 명령 응답 없음, SDIO 오류 반복, 펌웨어 멈춤, 상태 확인 실패 | 3단계 복구 자동 수행 |

**모듈 고장 감지**: 드라이버 명령 타임아웃, 연속 SDIO 오류, 주기 상태 확인(기본 10 s마다 펌웨어에 가벼운 명령)
실패 중 하나라도 해당되면 복구를 시작한다.

**3단계 복구 (기본값, `config/bsp_config.h`에서 조정)**

| 단계 | 동작 | 기본 시도 | 단계당 최대 시간 |
|---|---|---|---|
| 1 | 드라이버 재초기화 + 펌웨어 재다운로드 | 2회 | 15 s (EVK 측정 다운로드 약 7 s) |
| 2 | PDn(WL_RST) Low 100 ms → High 후 1단계 | 2회 | 15 s |
| 3 | 부하 스위치로 모듈 전원 차단 500 ms → 재투입 후 1단계 | 1회 | 20 s |
| 실패 | `FAILED` 상태. 이후 기본 60 s마다 3단계부터 재시도(0이면 재시도 안 함) | | |

**응용 인터페이스**

```c
typedef enum {
    BSP_WIFI_EVT_LINK_UP,          /* 접속 + IP 획득 */
    BSP_WIFI_EVT_LINK_DOWN,        /* 링크 끊김 (재접속 시도 중) */
    BSP_WIFI_EVT_RECOVERY_START,   /* 모듈 고장 감지, 복구 시작 (stage = 1..3) */
    BSP_WIFI_EVT_RECOVERY_DONE,    /* 복구 성공 (어느 단계에서 성공했는지 stage) */
    BSP_WIFI_EVT_RECOVERY_FAILED,  /* 모든 단계 실패 */
} bsp_wifi_event_id_t;

typedef void (*bsp_wifi_event_cb_t)(bsp_wifi_event_id_t evt, uint32_t stage, void *arg); /* BSP Wi-Fi 태스크 문맥 */

bsp_status_t bsp_wifi_request_recovery(uint32_t stage);   /* 응용이 수동 복구 요청 (1..3) */
bsp_status_t bsp_wifi_get_stats(bsp_wifi_stats_t *stats); /* 복구 횟수, 단계별 성공, 마지막 고장 원인 */
```

원칙:
- 복구는 BSP의 Wi-Fi 태스크(낮은 우선순위)에서만 진행한다. 복구 중 Wi-Fi API는 즉시
  `BSP_ERR_STATE`를 돌려주고 호출자를 기다리게 하지 않는다.
- 복구 결과에 따라 무엇을 할지(알람, 폐루프 중단, 수동 모드 전환)는 응용이 정한다.
- 검증: bsp_test_app에 복구 항목을 추가한다. 고장은 강제로 주입한다(PDn을 Low로 내리기, 전원 차단).
  EVK는 M2_PWREN이 부하 스위치 역할을 하므로 3단계까지 EVK에서 시험할 수 있다.
- 고객과 협의할 것: 이벤트 종류, 기본 시간과 횟수, 수동 복구 요청 필요 여부, `FAILED` 이후 재시도 정책.
- L-100 회로도에서 확인할 것: 모듈 전원 부하 스위치와 PDn이 각각 별도 GPIO로 제어되는지.
