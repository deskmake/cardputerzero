# cardputerzero

M5CardputerZero (Raspberry Pi CM0) 핸드헬드용 자작 도구 모음입니다.

## 구성

| 폴더 | 설명 | 상세 문서 |
| --- | --- | --- |
| [`multilingual-ime/`](multilingual-ime/) | **libczime** — 독립 다국어 입력기 (LD_PRELOAD 셰임). 한국어 2벌식·일본어 가나·중국어 병음 조성 + 기기용 설정 앱 | [docs/multilingual-ime.md](docs/multilingual-ime.md) |
| [`zero-power/`](zero-power/) | **ZeroPowerApp** — 전원 관리 앱 (AC/BAT/MIN/AUTO 프로필, 상태 팝업, 자동 밝기 감소/화면 꺼짐 설정) + `scripts/zero-power` CLI | [docs/zero-power.md](docs/zero-power.md) |

각 폴더의 `README.md`에는 빠른 시작(빌드·배포·키 매핑)이,
`docs/`의 문서에는 아키텍처·인터페이스(API)·설정 스키마·내부 동작이 정리되어 있습니다.

## 문서

- [`docs/multilingual-ime.md`](docs/multilingual-ime.md) — libczime 상세 문서
  - 처리 파이프라인(후크 9개와 VKey 프로토콜), `engine.h` / `hangul.h` / `ja.h` / `zh.h` API,
    언어별 조성 규칙, 설정 스키마, skip 목록, 로그, 빌드·테스트, 배포, 설정 앱
- [`docs/zero-power.md`](docs/zero-power.md) — ZeroPowerApp 상세 문서
  - 실행 흐름, `platform::` 인터페이스(power_service / device_status / linux_input /
    screenshot_service), viewmodel subjects, 화면·위젯, 키 라우팅·단축키, 설정 스키마,
    idle 상태 머신, 배터리 경고, CLI 명령, 빌드·배포
- [`docs/REFERENCES.md`](docs/REFERENCES.md) — 두 프로젝트가 참고한 자료·근거 목록
  (공식 문서, CardputerZero/Template, LVGL, 기기 내 벤더 산출물 역분석 결과, 실측 검증 방법)

## 빌드 환경

- 크로스 컴파일러: `aarch64-linux-gnu-gcc` (toolchains.bootlin.com) — `source ~/opt/env.sh` 후 빌드
- zero-power 앱: `cmake --workflow --preset cp0-cross-package` (CMake preset)
- libczime: `bash build.sh`

## 개발 (AI 지원)

- 사람: **deskmake** — 요구사항·설계 방향·검증(실기기 확인)
- AI 어시스턴트: **Hermes Agent** (Nous Research) — 코드 작성·디버깅·문서화
  - 모델: `deepseek/deepseek-v4.1-flash-1214` (OpenRouter),
    `Qwen4-35B-A3B-Basalt` (로컬 엔드포인트, DGX Spark)

## 라이선스

- 이 저장소의 자체 작성 코드: **MIT** — [`LICENSE`](LICENSE) (© 2026 deskmake)
- `zero-power/`: `CardputerZero/Template` 파생 — [`zero-power/LICENSE`](zero-power/LICENSE)
  (MIT, © 2026 M5Stack CardputerZero Community) 유지
- 제3자 저작물·참고 자료(폰트, `zh_dict.h` 의 ibus-table 데이터 LGPL 2.1+ 등):
  [`THIRD_PARTY.md`](THIRD_PARTY.md) 참조
