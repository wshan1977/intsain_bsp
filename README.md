# L-100 BSP

L-100 메인보드(MIMXRT798S + STM32G474 + MAYA-W266)용 FreeRTOS BSP.
개발 단계에서는 MIMXRT700-EVK + EVK-MAYA-W2로 검증한다.

## 폴더 구조

```
source/
├─ cmake/             툴체인, SDK import, 공통 옵션
├─ boards/            보드 의존부 (mimxrt700evk, l100)
├─ bsp/               보드 독립 BSP 라이브러리 (include, core, storage, display, hmi, comm, io, wireless)
├─ config/            FreeRTOS / lwIP / mbedTLS / Wi-Fi 설정
├─ apps/              시험·예제 앱 (hello_world, bsp_test, bsp_test_core1, app_template)
├─ supervisor_g474/   STM32G474 독립 감시 MCU BSP
├─ common/            두 MCU 공용 정의 (MCU간 프레임, CRC)
├─ scripts/           빌드/플래시 스크립트
├─ docs/              API·포팅 가이드, 검수 결과서
├─ mcuxsdk_26.09.00/  MCUXpresso SDK (git 제외)
└─ tools/             ARM GNU 툴체인 등 (git 제외)
```

계층: 고객 앱 → `bsp/include` → `boards/<보드>` → SDK `fsl_*` 드라이버

검수 기준: `L100_BSP_Checklist.xlsx` 통합 검수표 — `apps/bsp_test/tests`(1~27), `supervisor_g474/tests`(28~38)
