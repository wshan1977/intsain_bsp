# cmake
툴체인 파일, SDK 경로 import, 공통 컴파일 옵션.

## BSP 버전 (`bsp_version.cmake`, `bsp_build_info.cmake`)

버전 `X.Y.Z` — 소스 트리 전체에 하나, 모든 앱 공용.

- `X` : `common/bsp_version.h`의 `BSP_VERSION_MAJOR`. 사용자가 올리고 커밋한다.
- `Y` : `#define BSP_VERSION_MAJOR` 줄이 마지막으로 바뀐 커밋 이후의 커밋 수 (폴더 무관). X를 올려 커밋하면 0부터.
- `Z` : 해당 앱의 현재 커밋 빌드 횟수. 커밋이 바뀌면 1부터 (앱 빌드 폴더에 저장).

앱 CMakeLists.txt에서:

```
include(${BSP_ROOT}/cmake/bsp_version.cmake)
bsp_add_build_info(${MCUX_SDK_PROJECT_NAME})
```

빌드마다 `<빌드폴더>/generated/bsp_build_info.h`가 생성되고, 코드에서는 `#include "bsp_version.h"`로
`BSP_VERSION_MAJOR`, `BSP_VERSION_COMMIT`, `BSP_BUILD_NUMBER`, `BSP_COMMIT_ID`, `BSP_BUILD_TIME`을 쓴다.

커밋 메시지 제목에는 그 커밋의 BSP 버전 `vX.Y`를 붙인다 (예: `v0.3: bsp_test_app: add test_rtc`).
