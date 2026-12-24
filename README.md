# cardputerzero

M5CardputerZero (Raspberry Pi CM0) 핸드헬드용 자작 도구 모음입니다.

## 구성

| 폴더 | 설명 |
| --- | --- |
| [`multilingual-ime/`](multilingual-ime/) | **libczime** — 독립 다국어 입력기 (LD_PRELOAD 셰임). 한국어 2벌식·일본어 가나·중국어 병음 조성 + 기기용 설정 앱 |
| [`zero-power/`](zero-power/) | **ZeroPowerApp** — 전원 관리 앱 (AC/BAT/MIN/AUTO 프로필, 상태 팝업, 자동 밝기 감소/화면 꺼짐 설정) + `scripts/zero-power` CLI |

각 폴더의 `README.md`에 빌드·배포·키 매핑이 정리되어 있습니다.

## 빌드 환경

- 크로스 컴파일러: `aarch64-linux-gnu-gcc` (toolchains.bootlin.com) — `source ~/opt/env.sh` 후 빌드
- zero-power 앱: `cmake --workflow --preset cp0-cross-package` (CMake preset)
- libczime: `bash build.sh`

## 기타

- 작성자: Sun-Myeong Kim
- 라이선스: 각 폴더의 원본 조건을 따릅니다 (zero-power는 `CardputerZero/Template` 기반, MIT).
