# 디버그 프로브 (J-Link) 사용 가이드

RT798 cm33_core0 의 플래시·디버그는 J-Link 로 한다. EVK 온보드 MCU-Link(LinkServer)는 사용하지 않는다.

## 확인된 프로브

| 프로브 | S/N | 플래시 | 디버그 | 비고 |
|---|---|---|---|---|
| J-Link BASE V10.10 (정품) | 50103662 | OK | OK | J-Link 소프트웨어 V10.12 이상 필요 (V8.66 에서는 디버그 시 코어가 ROM 에 멈춤) |
| J-Link "V13" (알리익스프레스 호환품) | 602001097 | OK | OK | 내부 점퍼를 타깃 I/O 전압에 맞춰야 함 (EVK: 1.8 V) |

- J-Link 소프트웨어: 정품 SEGGER V10.12 로 두 프로브 모두 확인. 호환품 판매자가 주는 수정 소프트웨어(DLL)나 펌웨어 업데이트는 필요 없다.
- `scripts/flash.bat` 는 J-Link 소프트웨어 경로와 프로브 시리얼을 고정하지 않는다. 꽂혀 있는 프로브를 그대로 쓴다 ([scripts/README.md](../scripts/README.md)).

## 타깃 I/O 전압 (VTref)

MIMXRT700-EVK 디버그 커넥터의 I/O 전압은 **1.8 V** 이다 (V10 측정 1.779 V).

| | 정품 J-Link (V10, 정품 V13 등) | V13 호환품 |
|---|---|---|
| 전압 맞춤 | VTref(20핀 1번)로 타깃 전압을 재서 자동 추종 (약 1.2~5 V) | 케이스 내부 점퍼로 고정 선택 (출고 시 3.3 V) |
| 사용자 설정 | 없음 (케이스가 열리지 않음) | 보드에 맞춰 점퍼 이동 |
| 표시되는 VTref | 타깃의 실제 전압 | 점퍼 전압일 가능성이 큼 |

호환품 점퍼가 3.3 V 일 때 EVK(1.8 V)에서의 증상:

- VTref 가 3.3 V 로 표시됨
- `SWDReadDP 0` 이 속도와 관계없이 ERROR
- RT798 연결 시 `ROM entered ISP command handling loop. Re-enable the debug access.` 후 `Could not connect to the target device.`

점퍼를 1.8 V 로 옮기면 VTref 1.81 V, SW-DP ID `0x6BA02477` 로 정상 연결된다.

호환품 사용 시 주의:

1. 보드를 바꾸면 그 보드의 디버그 I/O 전압을 먼저 확인한다 (회로도, 또는 정품 V10 의 VTref 측정).
2. 점퍼를 그 전압에 맞춘 뒤 연결한다. 1.8 V 타깃에 3.3 V 로 연결하면 통신이 안 되고 칩에도 무리가 갈 수 있다.
3. L-100 보드는 회로도 확정 후 디버그 I/O 전압을 확인해 이 표에 추가한다.

## 커넥터 핀 (정품·호환품 공통 20핀 → EVK 10핀)

| J-Link 20핀 | EVK 10핀 (1.27 mm) | 신호 |
|---|---|---|
| 1 | 1 | VTref |
| 7 | 2 | SWDIO |
| 9 | 4 | SWCLK |
| 13 | 6 | SWO |
| 15 | 10 | nRESET |
| 4 (짝수 핀) | 3, 5, 9 | GND |

호환품 구성품은 20핀 케이블뿐이라 20핀→10핀 어댑터는 따로 필요하다.

## VS Code 디버그 (MCUXpresso 확장)

- `apps/<app>/.vscode/launch.json` 에는 프로브 시리얼(`probeSerialNumber`)을 넣지 않는다.
- 확장은 프로브를 고를 때마다 그 시리얼을 launch.json 에 자동으로 써 넣는다. 다른 프로브로 바꿔 꽂으면 없는 프로브를 찾다가 에러가 난다.
  - 해결: launch.json 끝의 `"probeSerialNumber": ...` 줄을 지우거나, MCUXpresso 패널 DEBUG PROBES 에서 지금 꽂힌 프로브를 선택한다.
  - 자동으로 들어간 시리얼은 커밋하지 않는다.
- 디버그 세션이 끝난 뒤 남은 JLinkGDBServer 가 코어를 잡고 있으면 flash.bat 부팅이 안 된다. flash.bat 가 먼저 종료시킨다.

## 프로브 연결 점검 순서

연결이 안 될 때 J-Link Commander(`JLink.exe`)로 아래 순서로 확인한다.

1. 프로브만: `JLink.exe -AutoConnect 0` → `f` : 펌웨어, S/N, VTref 확인. VTref 가 보드 전압과 다르면 여기서 멈춘다.
2. SWD 선로: `si 1`, `speed 100`, `SWDSelect`, `SWDReadDP 0` → `0x6BA02477` 이면 배선·전압 정상.
3. 코어: `JLink.exe -Device MIMXRT798S_M33_0 -If SWD -Speed 4000 -AutoConnect 1` → `mem32 0x28000000 4` 가 `42464346 ...` (FCB) 이면 정상.
