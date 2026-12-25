# Third-party notices / 제3자 저작물

이 저장소의 코드는 MIT 라이선스(`LICENSE`, © 2026 deskmake)로 배포됩니다.
다만 아래 제3자 저작물은 각자의 라이선스를 따르며, 해당 라이선스 문서가 저장소에 함께 있습니다.

## 저장소에 포함된 제3자 저작물

| 대상 | 라이선스 | 표기 위치 |
| --- | --- | --- |
| `zero-power/` — `CardputerZero/Template` 파생 (앱 스캐폴드·공통 코드) | MIT, © 2026 M5Stack CardputerZero Community | `zero-power/LICENSE` (원문 유지) |
| `zero-power/assets/fonts/*` — Kenney Input Prompts (CC0 1.0), Phosphor Icons (MIT) | 각 라이선스 | `zero-power/assets/fonts/LICENSE.txt` |
| `multilingual-ime/src/zh_dict.h` — ibus-table `pinyin_table` 변환 데이터 | LGPL 2.1+ (데이터 원본) | 파일 헤더 주석 |
| `multilingual-ime/src/zh_dict.h` 생성기 `tools/gen_zh_dict.py` | (자체 작성, MIT) | — |

## 참고만 한 자료 (코드 미포함)

| 자료 | 라이선스 | 비고 |
| --- | --- | --- |
| `terebyte/hangul-ime` (https://github.com/terebyte/hangul-ime) | MIT | 셰임 프로토콜·드롭인 방식 참고, 코드/테이블 미사용 (독립 구현) |
| 기기 내 벤더 바이너리(APPLaunch, AppStore, ZClaw) | — | 관찰·역분석만 (기능 호환 목적) |
| M5Stack CardputerZero 공식 문서 | — | 사양·사용법 참고 |

전체 참고 목록은 [`docs/REFERENCES.md`](docs/REFERENCES.md) 참조.

## 링크·의존 라이브러리 (저장소에 코드 미포함)

- **LVGL 9** (MIT) — zero-power 앱이 링크
- **libinput / xkbcommon / libpng** — OS 라이브러리
- **Pillow / Noto Sans CJK / 기타 폰트** — 기기·호스트 설치분 (배포물에 미포함)
