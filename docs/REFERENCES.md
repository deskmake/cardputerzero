# 참고 자료 · 근거 (References)

이 저장소의 두 프로젝트(`multilingual-ime`, `zero-power`)가 참고하거나 근거로 삼은 자료 목록입니다.
"직접 확인" 항목은 기기에서 관찰/실측한 사실입니다.

---

## 공식 문서 · 업스트림

| 자료 | 용도 |
| --- | --- |
| M5Stack CardputerZero 공식 문서 — https://docs.m5stack.com/en/CardputerZero , https://docs.m5stack.com/en/compute/cardputerzero/usage | 하드웨어 사양(CM0, 320x170 패널, 46키 TCA8418, BQ27220 등)·사용법(키보드) 근거. 실기기에서 교차 확인 |
| **CardputerZero 개발자 문서** — https://cardputer.cc/#/documents | 1. [키 사양](https://cardputer.cc/#/documents/cp0-keys): Fn 조합(F/Z/X/C=방향, H=도움말, J=PrintScreen, K/L/M=Home/PgUp/PgDn, U/I=밝기, A/S/D=볼륨 등), 4~8 키 하단 아이콘 배치(x=49/105/161/217/273, y=153, 22x22), "비문자 상태에서 F/Z/X/C 직접 방향키 허용" 권장 → IME `skip` 근거. 2. [앱 개발 규정](https://cardputer.cc/#/documents/cp0-dev): 메타데이터, 아이콘(128~512, 권장 256, 라운드·테두리 없음), 스크린샷 320x170, 카테고리 enum, 권한 7항목, SPDX, share_code 4자리, root 금지, 폰트 권장, 설정 `$HOME/.config/<App>/`. 3. [제출 가이드](https://cardputer.cc/#/documents/cp0-submit): czdev(AppBuilder)·dev.cardputer.cc → `CardputerZero/packages` PR + 실기 데모 영상. 4. [외부주변기기 가이드](https://cardputer.cc/#/documents/cp0-peripheral): 전원(BQ27220 sysfs), GPIO/DT, WiFi/BT, IOE1, 이더넷, USB, SD, RTC, IMU, LCD, IR, HAT, 키보드, 오디오, 카메라 |
| `CardputerZero/Template` — https://github.com/CardputerZero/Template | **zero-power 기반 저장소** (LVGL 9 fbdev 스캐폴딩, reactive subject/binding, ScreenManager, 위젯, CMake preset·cm0-package, 데스크톱 시뮬레이터) |
| `terebyte/hangul-ime` — https://github.com/terebyte/hangul-ime (MIT) | 기기 벤더 hangul-ime 의 **원본 소스 저장소**: `libhangul-ime.so` (libinput/xkbcommon 래핑, `LD_PRELOAD` 드롭인), 설정 앱(`app/app.py`, 프레임버퍼+evdev, practice box). libczime 은 셰임 프로토콜(VKey 대체, 드롭인) 호환을 참고하되 코드·테이블은 재사용하지 않고 독립 작성 |
| M5CardputerZero-UserDemo SDK(BSP) — https://github.com/CardputerZero/M5CardputerZero-UserDemo (`cmake/toolchains/cp0-aarch64-linux-gnu.cmake`, CP0 SDK v0.0.4) | zero-power 크로스 툴체인/SDK 설정 |
| `app-builder.json` 스키마 (Template 저장소의 `docs/APP_BUILDER_JSON.md`) | 앱스토어 메타데이터 필드 |
| LVGL 9 (lv_subject, lv_snapshot_take, lv_linux_fbdev, lv_font_free_type 등) | UI·subject 바인딩·스크린샷 합성 |
| libinput / xkbcommon / Linux evdev uapi | 키 이벤트·키심·키코드 |
| ibus-table `pinyin_table.txt.bz2` (LGPL 2.1+) | `src/zh_dict.h` 병음 사전 데이터 원본 (`tools/gen_zh_dict.py`) |
| Noto Sans CJK, DejaVu, Phosphor-Fill 아이콘 폰트 (기기 설치본) | UI 폰트·아이콘 |
| Pillow (PIL) | 설정 앱·미리보기 렌더 (호스트/기기) |

---

## 기기 내 벤더 산출물 (관찰·역분석 — 코드 재사용 없음)

| 대상 | 참고한 부분 |
| --- | --- |
| 벤더 hangul-ime `LD_PRELOAD` 셰임 | 후크 대상(libinput/xkbcommon)과 **VKey 대체 프로토콜**의 형태(코드 0 합성키, delete-then-retype 목록)를 참고. 구현은 독립(테이블·규칙 자체 작성, dlopen 재사용 없음) |
| 벤더 설정 앱 `/usr/share/APPLaunch/apps/hangul-ime/app.py` | UI 구성(설정 행 목록 + 입력 연습 칸), Pillow+Noto CJK 로 fb0 직접 그리기, ctypes 로 엔진 호출하는 접근 |
| `M5CardputerZero-APPLaunch` 바이너리 | 도움말 문자열 `F / X / Z / C: move`, `Fn + Z / C` — 문자키 내비게이션 사실 (→ `skip` 목록 근거) |
| `M5CardputerZero-AppStore` 바이너리 | `cp0_keyboard_navigation_alias`: `KEY_F→KEY_UP`, `KEY_X→KEY_DOWN`, `KEY_Z→KEY_LEFT`, `KEY_C→KEY_RIGHT` (→ `skip` 목록 근거) |
| `ZClaw` 바이너리 `process_key` | `xkb_state_key_get_syms()` 를 먼저 호출해 0 심이면 키를 버리는 흐름 → `get_syms`/`get_utf32` 후크 필요 근거 |
| `/usr/share/keymaps/tca8418_keypad_m5stack_keymap.map` | TCA8418 shift 레벨 기호 매핑 |
| `/dev/input/*` 능력 목록 (`tca8418c` 등) | 키보드 evdev 키코드 집합 |
| `/usr/local/bin/zero-power*` 백업, `/etc/zero-power-*` | 프로필(mode/last) 파일 컨벤션, auto 모드 타이머 동작 |
| `bq27220-0` sysfs (`voltage_now/current_now/temp/cycle_count/charge_full*`) | 배터리 상세 표시의 값·단위 |

> 벤더 산출물은 **호환/관찰 목적의 참고**이며 코드를 복사하지 않았습니다.
> 예외: `zh_dict.h` 는 ibus-table 데이터(LGPL 2.1+)를 변환한 것으로 파일 헤더에 명시.

---

## 직접 측정 · 실기기 검증

- **폰트 계측**: 상태 팝업·설정 화면 줄 폭/행높이를 PIL(`NotoSansCJK-Medium.ttc`)로 실측해
  320x170 화면(팝업 300x166, 8줄 11pt)에 맞춤.
- **화면 상태 판정**: 이 기기에서 `vcgencmd display_power` 가 화면이 꺼져도 `1` 을 반환함을
  실측 → backlight 밝기(0=꺼짐) 기준으로 변경.
- **입력 검증**: Python `evdev.UInput` 가상 키보드로 실제 앱에 키 주입 →
  밝기 순환, idle 감소(30→0), 복귀, 설정 순환·저장, 상태 팝업 표시, 스크린샷 확인.
- **자동 프로필 검증**: 가짜 `PS_DIR`(`capacity=10`, `Discharging`)로 `auto-apply` 를 실행해
  저전압→`min` 전환과 2회 연속 판정 히스테리시스, 원복(real 소스→`ac`)까지 확인.
- **IME 조성 검증**: 호스트 단위 테스트(KO 11/11, JA, ZH), 설정 앱 호스트 스모크 테스트,
  기기에서 `~/.cache/czime/czime.log` 로드/스킵 로그 및 ZClaw·AppStore 실기기 확인.

---

## 관련 문서

- [multilingual-ime.md](multilingual-ime.md) — libczime 상세 문서 (참고 항목: 벤더 셰임·설정 앱·앱 바이너리)
- [zero-power.md](zero-power.md) — ZeroPowerApp 상세 문서 (참고 항목: Template·LVGL·sysfs)
