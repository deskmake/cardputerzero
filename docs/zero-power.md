# ZeroPowerApp (zero-power) — 상세 문서

CardputerZero(M5CardputerZero, Raspberry Pi CM0 / aarch64)용 **전원 관리 앱**(LVGL 9, fbdev)과
그 제어용 CLI 스크립트(`/usr/bin/zero-power`)입니다.

- 전원 프로필(AC / BAT / MIN / AUTO), 화면 밝기·자동 감소·자동 꺼짐, 상태 팝업(배터리 상세·온도),
  배터리 잔량 경고, 스크린샷.
- 320x170 패널, `/dev/fb0` 직접 렌더, 키 입력은 evdev + LVGL indev 라우터(단축키 = 전역 키 리스너).
- 원본: `CardputerZero/Template`(zero-power 템플릿, MIT) 기반 개조.

---

## 1. 디렉토리 구조

```
zero-power/
├── CMakeLists.txt, CMakePresets.json   # cp0-cross* 프리셋 (aarch64 cross) 
├── cmake/                              # 툴체인·패키징 (cm0-package.cmake, templates/{app.desktop,conffiles,postinst,prerm}.in)
├── config/                             # 기본 설정 파일 (desktop 모드용)
├── assets/                             # 폰트·이미지 등 (install → /usr/share/zero_power_app)
├── screenshot/                         # 스토어용 스크린샷 (store-*.png, 320x170)
├── scripts/zero-power                  # 전원 CLI 스크립트 (deb → /usr/bin/zero-power)
├── packaging/systemd/                  # zero-power.service, zero-power-auto.{service,timer}
├── tools/gen_icon.py                   # 아이콘 생성 (런처 100/80px, 스토어 256px 평면)
├── deploy.sh                           # 빌드 → scp 배포 보조 스크립트
├── app-builder.json                    # 앱스토어 메타데이터
└── src/
    ├── main.cpp                        # app::Application::run() 진입점
    ├── app/                            # app.cpp(Application, ShortcutController), screen_manager,
    │                                   # application_config, asset_manager, battery_warning,
    │                                   # desktop_simulator_frame / desktop_virtual_keypad (호스트 시뮬레이터)
    ├── platform/                       # power_service, device_status, linux_input, screenshot_service
    ├── model/                          # base_model (AppPage, dark_mode, current_page)
    ├── viewmodel/                      # base_viewmodel (subject들 + 상태 갱신 + 동작 메서드)
    ├── reactive/                       # subjects.h(Int/Bool/String/Float/Pointer/Color/Group), bindings.h
    ├── view/                           # theme, ui_const, screens/*, widgets/*
    ├── logger/                         # logger.h (LOG_INFO/WARN/ERROR)
    └── config/                         # lv_conf*.h (CM0 / desktop / 기본)
```

---

## 2. 실행 흐름 (`Application::run`, `src/app/app.cpp`)

1. `logger::Logger::init()`, 태그 `zero-power`
2. `lv_init()` + `lv_delay_set_cb(...sleep_for)` (LVGL 9.5 busy-wait 방지)
3. `AssetManager` 생성, `BaseViewModel` 생성
4. **설정 로드**: 쓰기 가능한 사용자 설정 파일이 있으면 그걸, 없으면 `APP_CONFIG_FILE`
   (device: `/etc/zero-power-app.conf`)을 읽어 `dark_mode / dim_after / dim_brightness /
   screen_off_after / keep_on_charging` 적용
5. 디스플레이: device = `lv_linux_fbdev_create()` + `APP_FRAMEBUFFER_DEVICE`(`/dev/fb0`)
   (또는 `APP_USE_DRM`), desktop = `DesktopSimulatorFrame`
   → `platform::init_key_input(display)` 로 evdev 키패드 indev 등록
6. 테마 적용(`view::apply_lvgl_theme(display, dark_mode, font)`)
7. `ScreenManager` (현재 페이지 관찰 → 비동기 화면 전환), `ShortcutController`(전역 단축키·idle 타이머)
8. `view_model.refresh_power()` 1회 + **2초 주기** `power_refresh_timer` → `refresh_light()`
9. 설정 영속화: 5개 subject(dark_mode, dim_after, dim_brightness, screen_off_after,
   keep_on_charging)에 observer → 변경 시 `ApplicationConfig` 전체를 저장
   (observer 는 add 시점에 1회 콜백이 와서 같은 값으로 저장이 한 번 일어남 — 무해)
10. quit observer → `running=false` → 종료
11. 루프: `lv_timer_handler()` 와 `lv_tick_elaps` 기반 sleep(1~5ms 클램프)

`ScreenManager`: `current_page_subject` 관찰 → `lv_async_call` 로 화면 교체
(`PowerScreen`, `DetailScreen`, `SettingsScreen`).

---

## 3. 플랫폼 계층 인터페이스

### 3.1 `platform/power_service.h`

```cpp
enum class PowerMode : int { Ac = 0, Bat = 1, Min = 2, Auto = 3 };
enum class PowerSource : int { Unknown = 0, Ac = 1, Battery = 2 };

struct PowerStatus {
    PowerMode mode{PowerMode::Ac};
    char governor[20]{};         // scaling_governor (cpu0)
    int32_t cpu_freq_khz{-1};    // scaling_cur_freq
    int wifi_ps{-1};             // -1 unknown, 0 off, 1 on
    PowerSource source{PowerSource::Unknown};
    bool screen_on{true};
    bool ok{false};
    char applied[8]{};           // /etc/zero-power-last (적용된 프로필: ac/bat/min)
};
```

| 함수 | 설명 |
| --- | --- |
| `PowerStatus read_power_status()` | sysfs 전용(값싼) 읽기: `/etc/zero-power-mode`(+last), governor, freq, 전원 소스 |
| `void read_wifi_ps(PowerStatus&)` | `iw dev <if> get power_save` (popen) |
| `void read_screen_state(PowerStatus&)` | `screen_on = backlight brightness > 0` (이 기기에서 `vcgencmd display_power`는 항상 1이라 사용 안 함; 실패 시에만 vcgencmd 폴백) |
| `bool apply_power_mode(PowerMode)` | `zero-power ac\|bat\|min\|auto` 실행 |
| `bool set_wifi_power_save(bool)` | `zero-power wifips on\|off` |
| `bool set_screen_power(bool)` | `zero-power screen on\|off` |
| `int  read_brightness()` | `/sys/class/backlight/backlight/brightness` |
| `bool set_brightness(int)` | `zero-power bri <0-100>` (0~100 클램프) |
| `const char* power_mode_name(PowerMode)` | `"AC"/"BAT"/"MIN"/"AUTO"` |

`USE_DESKTOP` 빌드에서는 위 함수들이 stub(고정값)으로 대체됩니다.

### 3.2 `platform/device_status.h`

```cpp
struct DeviceStatus {
    bool wifi_present, wifi_connected; int32_t wifi_strength_percent;
    bool ethernet_present, ethernet_connected;
    bool battery_present, battery_charging; int32_t battery_percent;
    int32_t battery_voltage_mv;   // voltage_now / 1000
    int32_t battery_current_ma;   // current_now / 1000
    int32_t battery_temp_c;       // temp / 10
    int32_t battery_cycle_count;  // cycle_count
    int32_t battery_health_percent; // charge_full * 100 / charge_full_design
    int32_t cpu_temp_c;           // /sys/class/thermal/thermal_zone0/temp / 1000
};
DeviceStatus read_device_status();
```

- 배터리 항목은 `/sys/class/power_supply/*/type == "Battery"` 인 디렉터리에서 읽음(이 기기: `bq27220-0`).
- 값이 없으면 `-1` 유지.
- 네트워크: `/sys/class/net/*` (`wireless` 존재 → WiFi, `type==1` → 이더넷) + `/proc/net/wireless` 강도.

### 3.3 `platform/linux_input.h`

- 상수: `kNavKeyCount = 5`, `kKeyPrintScreen = 0x200000|18`, `kKeyHelp = 0x200000|19`
- 함수: `init_key_input(display)`, `attach_key_router(indev)`, `set_nav_shortcut_mode(bool)`,
  `register_nav_button(index, obj)` / `unregister_nav_button(index, obj)`,
  `set_/clear_key_release_listener(cb, ud)`, `set_/clear_global_key_listener(cb, ud)`, `describe_key(key)`

**evdev → LVGL 키 매핑 (`map_evdev_key`)**

| evdev | LVGL key |
| --- | --- |
| `KEY_ESC` | `LV_KEY_ESC` |
| `KEY_LEFT` / `KEY_RIGHT` | `LV_KEY_LEFT` / `LV_KEY_RIGHT` |
| `KEY_Z` / `KEY_C` | `'z'` / `'c'` |
| `KEY_4`…`KEY_9` | `'4'`…`'9'` |
| `KEY_0` / `KEY_1` | `'0'` / `'1'` |
| `KEY_SYSRQ` | `kKeyPrintScreen` |
| `KEY_HELP` | `kKeyHelp` |

**라우팅 (`route_key_state`)**: 새 키 누름 → `global_key_listener(key, name, long_pressed=false)`
호출. 리스너가 `true` 를 반환하면 소비(네비게이션 버튼 실행 안 함),
`false` 면 `dispatch_nav_key(key)` 로 등록된 네비 버튼에 `LV_EVENT_CLICKED` 전달.
700ms(`kLongPressMs`) 이상 누르고 있으면 `global_key_listener(..., long_pressed=true)` 1회 호출.
키를 떼면 `key_release_listener` 호출.

**네비 인덱스 (`nav_key_to_index`, 일반 모드)**: `'4'`→0, `'5'`→1, `'6'`→2, `'7'`→3, `'8'`→4,
`ESC`→0. `nav_shortcut_mode` 가 켜지면 `ESC`→4, `z/←`→1, `c/→`→3 로 바뀜(zero-power 에서는
미사용; `set_nav_shortcut_mode` 로만 켜짐).

### 3.4 `platform/screenshot_service.h`

```cpp
struct CaptureResult { bool success{false}; std::string path; std::string error; };
CaptureResult capture_active_screen();
```
- `lv_snapshot_take(lv_screen_active())` (ARGB8888) + `lv_layer_top()` 스냅샷을 알파 합성
  (상태/도움말 팝업, 토스트 포함) → PNG 로 `~/Pictures/Screenshots/zero_power_YYYYMMDD_HHMMSS_mmm.png` 저장.

---

## 4. 모델 · 뷰모델

### 4.1 `model::BaseModel`
- `app_title()` = `"전원 관리"`
- `dark_mode_` (get/set/toggle), `AppPage current_page_` (`Power=0, Detail=1, Settings=2`),
  `toggle_page()` = Power→Detail→Settings→Power 순환

### 4.2 `viewmodel::BaseViewModel` — subjects

| subject (타입) | 내용 |
| --- | --- |
| `title_subject` (String) | 앱 제목 |
| `dark_mode_subject` (Bool) | 다크 모드 |
| `current_page_subject` (Int) | 현재 페이지 (AppPage 값) |
| `quit_requested_subject` (Bool) | 종료 요청 |
| `power_mode_subject` (Int) | 현재 PowerMode |
| `mode_name_subject` (String) | `AC/BAT/MIN/AUTO` |
| `applied_subject` (String) | `/etc/zero-power-last` 의 적용 프로필 |
| `profile_line_subject` (String) | `프로필: AUTO (적용 ac)` (팝업용 1줄) |
| `status_line_subject` (String) | `<governor> · <MHz> MHz` |
| `source_line_subject` (String) | `전원: AC 연결` / `배터리 구동` / `확인 불가` |
| `source_battery_line_subject` (String) | `AC 연결 · 배터리: 100% · 충전 중` |
| `battery_line_subject` (String) | `배터리: 100% · 충전 중` |
| `battery_percent_subject` (Int) | 배터리 % (0~100, **바 bar 바인딩용**) |
| `battery_detail_subject` (String) | `전압 4.18V · 전류 0mA` |
| `battery_health_subject` (String) | `배터리 34°C · 사이클 8 · 건강 96%` |
| `thermal_line_subject` (String) | `CPU 48°C` |
| `wifi_line_subject` (String) | `WiFi 절전: 켜짐/꺼짐/모름` |
| `screen_line_subject` (String) | `화면: 켜짐/꺼짐` |
| `screen_on_subject` (Bool) | 화면 상태 (backlight>0) |
| `dim_after_subject` (Int) | 밝기 감소 지연(초) |
| `dim_brightness_subject` (Int) | 감소 시 밝기(%) |
| `screen_off_after_subject` (Int) | 화면 꺼짐 지연(초) |
| `dim_line_subject` (String) | `밝기 감소: 10초 후 → 20%` / `밝기 감소: 꺼짐` |
| `screen_off_line_subject` (String) | `화면 꺼짐: 30초 후` / `화면 꺼짐: 꺼짐` |
| `keep_on_charging_subject` (Bool) | 충전 중 유지 |
| `keep_on_line_subject` (String) | `충전 중 유지: 켜짐/꺼짐` |

### 4.3 `BaseViewModel` 메서드

| 메서드 | 동작 |
| --- | --- |
| `is_dark_mode()/set_dark_mode()/toggle_dark_mode()` | 모델 변경 + `publish_all()` |
| `current_page()/show_power_page()/show_detail_page()/toggle_page()` | 페이지 변경 + publish |
| `request_quit()` | quit subject true |
| `refresh_power()` | 전체 갱신: power status + wifi(iw) + screen state + device status → publish |
| `refresh_light()` | sysfs 전용(2초 타이머): power + screen state + device status → publish |
| `set_power_mode(mode)` | `apply_power_mode` 후 `refresh_power()` |
| `toggle_wifi_ps()` | 현재(캐시) 반대값으로 `set_wifi_power_save` 후 refresh |
| `toggle_screen()` | `set_screen_power(!screen_on)` 후 refresh |
| `dim_after_sec()/dim_brightness()/screen_off_sec()` | 설정값 getter |
| `set_idle_settings(a,b,c)` | 값 설정 + `publish_settings()` |
| `cycle_dim_after()/cycle_dim_brightness()/cycle_screen_off_after()` | 프리셋 순환 + publish |
| `battery_charging()` | 마지막 device 상태의 충전 여부 |
| `keep_on_charging()/set_keep_on_charging()/toggle_keep_on_charging()` | 충전 중 유지 설정 |

**순환 프리셋** (`base_viewmodel.cpp`)
- `dim_after`: `0, 5, 10, 20, 30, 60, 120` 초
- `dim_brightness`: `10, 20, 30, 40, 50` %
- `screen_off_after`: `0, 15, 30, 60, 120, 300` 초
- 목록에 없는 현재값이면 "현재보다 큰 첫 값", 없으면 첫 값.

---

## 5. 화면·위젯

| 파일 | 내용 |
| --- | --- |
| `view/screens/base_screen.*` | 공통 레이아웃: TitleBar + content + NavBar (`init()`, `build_content()` 훅) |
| `view/screens/power_screen.*` | 프로필명(20pt) / governor·MHz / 전원 상태 |
| `view/screens/detail_screen.*` | LVGL 버전 / 배터리 줄 / WiFi 줄 / 화면 줄 |
| `view/screens/settings_screen.*` | 밝기 감소 줄 / 화면 꺼짐 줄 / 충전 중 유지 줄 + 하단 힌트 |
| `view/widgets/titlebar.*` | 상단 타이틀·상태 아이콘(WiFi/이더넷/배터리)·시각(1초 tick). 다크모드 테마 바인딩 |
| `view/widgets/navbar.*` | 하단 5버튼(아이콘/텍스트). 페이지별 아이콘 세트 3종 + 선택 표시(▶) |
| `view/widgets/icon_button.*` | 아이콘/텍스트 버튼 (indicator, enabled, 테마 적용) |
| `view/widgets/status_popup.*` | 상태 팝업(키 9): 300x166 패널, 8줄(11pt) + 우상단 배터리 바 + 제목. 배경 클릭/ESC/9로 닫힘 |
| `view/widgets/help_popup.*` | 도움말(FN+H): 페이지별 5행 표 + 페이지 배지(전원/상세/설정) |
| `view/widgets/toast.*` | 토스트: `show`, `show_highlighted`, `show_persistent(_highlighted)`, tone(Default/Success/Warning/Error) |
| `view/theme.*` | `palette(dark_mode)` (body/card/action/button/border/text.../primary/info/success/warning/error), `apply_lvgl_theme()` |
| `view/ui_const.h` | 색 상수 (light/dark: kPrimary 등) |

**NavBar 페이지별 버튼 (nav index 0..4 = 키 4..8)**

| 페이지 | 4 | 5 | 6 | 7 | 8 |
| --- | --- | --- | --- | --- | --- |
| Power | AC | BAT | MIN | AUTO | 화살표(다음 페이지) |
| Detail | WiFi | 테마 | 화면 | 화살표(다음) | 종료 |
| Settings | 감소(시간) | 밝기(감소값) | 꺼짐(시간) | 화살표(다음) | 종료 |

- 선택 중인 프로필은 라벨 앞에 `▶` 가 붙음.
- 버튼 콜백은 `lv_event_get_user_data` 로 `BaseViewModel*` 를 받아 viewmodel 메서드를 호출.

---

## 6. 키 · 단축키 (ShortcutController)

`global_key_listener` 는 전역으로 먼저 호출됩니다. **처리 순서**(`handle_key`):

1. `last_activity_ms_ = lv_tick_get()` (모든 키가 활동으로 간주)
2. 화면이 꺼져 있으면(`screen_on_subject == 0`): `toggle_screen()`(켜기) + `restore_brightness()`
   후 **키 소비**. (꺼진 상태에서 누른 키는 아무 동작도 하지 않음)
3. dim 상태였으면 밝기 복원(`restore_brightness`)
4. `kKeyPrintScreen`(SYSRQ): 스크린샷 저장 → 성공/실패 토스트. 소비.
5. `kKeyHelp`(HELP): 도움말 표시/숨김 토글. 소비.
6. 상태 팝업이 떠 있으면: `ESC`/`9`(짧게)로 닫기. 그 외 키는 소비.
7. 도움말 팝업이 떠 있으면: `ESC`(짧게)로 닫기. 그 외 키는 소비.
8. `'9'` → `refresh_power()` 후 상태 팝업 표시. 소비.
9. `'0'` → `cycle_brightness()`. 소비.
10. `'1'` → 설정 페이지일 때만 `toggle_keep_on_charging()`. 소비.
11. `ESC`: 짧게 누르면 "ESC 길게 눌러 종료" 영구 토스트 표시(`exit_armed_=true`).
    길게 누르면(700ms, 같은 키 유지 + armed) → `request_quit()`.
    키를 떼면 토스트 숨김·armed 해제(`key_release_listener`).
12. 그 외 → `false` 반환(네비게이션 버튼 처리로 넘어감).

**밝기 프리셋 (`kBrightnessPresets`)**: `{100, 70, 50, 30}` — `'0'` 을 누르면 현재보다 작은 첫 값,
없으면 100.

---

## 7. 설정 (`application_config.*`)

```cpp
struct ApplicationConfig {
    bool dark_mode = false;
    int  dim_after_sec = 10;      // 0 = 끄기
    int  dim_brightness = 20;     // %
    int  screen_off_sec = 30;     // 0 = 끄기
    bool keep_on_charging = false;
};
```

- 로드: `load_application_config(path, cfg, error)` — `[application]` 섹션의
  `dark_mode`, `dim_after`, `dim_brightness`, `screen_off_after`, `keep_on_charging`.
  - `dark_mode`/`keep_on_charging`: yes|no|true|false|1|0
  - 정수는 `strtol` 검증 후 클램프: `dim_after` 0~600, `dim_brightness` 5~100,
    `screen_off_after` 0~3600. 잘못된 값은 error 반환(전체 로드 실패 → 기본값 사용).
- 저장: `save_application_config(path, cfg, error)` — 기존 파일의 다른 라인/섹션은 보존하고
  `[application]` 의 해당 5키를 제자리 치환(없으면 섹션 끝/파일 끝에 추가), 디렉토리 자동 생성.
- 경로:
  - 읽기 우선순위: `writable_config_path()` 파일이 존재하면 그것, 없으면 `APP_CONFIG_FILE`
    - device: `writable_config_path()` = `$XDG_CONFIG_HOME/zero-power-app/zero-power-app.conf`
      (기본 `~/.config/zero-power-app/zero-power-app.conf`), `APP_CONFIG_FILE` = `/etc/zero-power-app.conf`
    - desktop: 둘 다 `APP_CONFIG_FILE` (repo 의 `config/zero-power-app.conf`)
- 영속화: `persist_settings_observer` 가 5개 subject observer 에서 호출되어
  viewmodel → ApplicationConfig 전체를 저장하고 로그를 남김.

---

## 8. Idle 동작 (밝기 감소 · 화면 꺼짐)

`ShortcutController` 가 1초 주기 타이머(`idle_check_cb`)로 검사합니다.

```
이벤트: 모든 키 입력 → last_activity_ms_ = now, dimmed_ 이면 밝기 복원
타이머(1s):
  check_battery_warning()
  화면 꺼짐이면 return
  keep_on_charging && battery_charging → (dim 복원, activity 갱신) return
  elapsed = now - last_activity_ms_
  if dim_after > 0 && !dimmed_ && elapsed >= dim_after*1000:
       pre_dim_brightness_ = read_brightness()
       if cur > dim_brightness: set_brightness(dim_brightness)
       dimmed_ = true
  if screen_off_after > 0 && elapsed >= screen_off_after*1000:
       toggle_screen()          # 화면 off (dimmed_ 유지 → 깨우면 원래 밝기 복원)
```

- 화면 상태는 `screen_on_subject`(= backlight brightness > 0) 기준.
- 화면 꺼짐 → `zero-power screen off` 가 현재 밝기를 `/tmp/zero-power-screen.brightness` 에 저장
  (이미 0이면 저장하지 않음). 깨우면 `zero-power screen on` 이 저장값 복원 →
  이어서 `restore_brightness()` 가 dim 이전 밝기로 되돌림.
- `dim_after == 0` 이면 감소 없음, `screen_off_after == 0` 이면 자동 꺼짐 없음.

### 배터리 경고 (`app/battery_warning.h`)

```cpp
struct BatteryWarnState { int stage{0}; };   // 0 없음, 1 = 20% 경고함, 2 = 10% 경고함
int battery_warn_update(int percent, bool charging, BatteryWarnState& state);
```
- `charging || percent > 25` → `stage = 0`
- `stage < 2 && percent <= 10` → `stage = 2`, 반환 10
- `stage < 1 && percent <= 20` → `stage = 1`, 반환 20
- 그 외 0 (반환값 > 0 이면 토스트: `배터리 N% 이하 — 충전하세요`, Warning, 4000ms)
- 화면이 꺼져 있으면 검사하지 않음(깨어날 때 발생).

---

## 9. 로그

`logger::Logger` (태그 `zero-power`, 형식 `[zero-power][I][file:line] message`).
주요 로그: `loaded config: ... (dark_mode=.. dim_after=.. ...)`, `saved config: ...`,
`screenshot saved: <path>`, `status popup shown`, `battery warning: N% (threshold M%)`.
기기에서 stdout 은 systemd/journal 또는 실행 터미널로 나감.

---

## 10. CLI 스크립트 (`scripts/zero-power` → 기기 `/usr/bin/zero-power`)

| 명령 | 동작 |
| --- | --- |
| `zero-power ac\|bat\|min` | 프로필 적용: governor+wifi 절전 + `/etc/zero-power-mode`/`/etc/zero-power-last` 기록 |
| `zero-power auto` | mode=auto 기록, 감지된 소스에 맞은 프로필 즉시 적용(히스테리시스 상태 초기화) |
| `zero-power auto-apply` | systemd 타이머(15초)용: auto 모드일 때만 감지→전환 |
| `zero-power detect` | 전원 소스 판정 출력: `ac` / `bat` / `unknown` |
| `zero-power status` | 모드·governor·freq·cpuidle·wifi ps·배터리·backlight·hdmi 출력 |
| `zero-power apply` | 부팅 시: 저장된 모드 적용 (auto 면 소스 감지 후) |
| `zero-power wifips on\|off` | `iw dev <if> set power_save on/off` |
| `zero-power screen off\|on` | backlight 0/복원(저장값 또는 50), `vcgencmd display_power 0/1` |
| `zero-power bri <0-100>` | backlight 밝기 설정 |

프로필 매핑: `ac` → governor performance + wifi ps off, `bat` → schedutil + wifi ps on,
`min` → powersave + wifi ps on. **auto**: `ac`→ac, `bat`→bat, 단 배터리 잔량 ≤ `ZP_LOW_BAT`(기본 20)
이면 `min`. 히스테리시스: 같은 판정이 **2회 연속**일 때만 전환(`/tmp/zero-power-src.prev|count`).
전원 판정: `status`에 Discharging → bat, Charging → ac, `current_now` 음수 → bat,
양수 → ac, 그 외 unknown. 파일 쓰기는 root 여부에 따라 직접 또는 `sudo -n tee` (`wfile`).

---

## 11. 빌드 · 배포

```bash
source ~/opt/env.sh
cmake --workflow --preset cp0-cross-package     # configure+build+deb
# 산출물: dist/zeropowerapp_0.1.0-1_arm64.deb
sudo dpkg -i zeropowerapp_0.1.0-1_arm64.deb  # 기기 설치: /usr/bin/zero_power_app
```

- CMake 정의: `APP_NAME=zero_power_app`, `APP_CONFIG_FILE`(device `/etc/zero-power-app.conf`),
  `APP_FRAMEBUFFER_DEVICE`(`/dev/fb0`), 설치 경로 `…/APPLaunch/applications/*.desktop`
  (cmake/cm0-package.cmake).
- **deb 패키지 내용** (store 설치 한 번으로 동작하도록 all-in-one):
  - `/usr/bin/zero_power_app`, `/usr/share/APPLaunch/applications/zero_power_app.desktop`
  - `/usr/bin/zero-power` — CLI 헬퍼 (`scripts/zero-power`)
  - `/usr/lib/systemd/system/zero-power.service` (부팅 시 `zero-power apply`)
  - `/usr/lib/systemd/system/zero-power-auto.service` + `zero-power-auto.timer` (15초 `auto-apply`)
  - `/etc/zero-power-app.conf` (conffile), `/usr/share/zero_power_app/{fonts,images,audio}`,
    `/usr/share/APPLaunch/share/images/zeropower*.png`
  - control 스크립트: `postinst`(unit enable, `zero-power.service`/`zero-power-auto.timer`),
    `prerm`(remove/deconfigure 시 disable), `conffiles`
- **권한 요구**: CLI 는 `/sys` 와 `iw` 쓰기에 `sudo -n`(비번 없는 sudo)을 사용 —
  CardputerZero 기본 사용자 기준. sudo 불가 시 프로필/화면/밝기 변경만 실패하고 앱은 계속 동작.
- `deploy.sh`: 워크플로 실행 후 `scp` 로 deb 전송 (REMOTE_USER/REMOTE_HOST 환경변수).
- 기기 실행: APPLaunch 메뉴의 "Zero Power" 또는 `/usr/bin/zero_power_app`.
  앱 자체의 자동 시작 서비스는 없음(fb0 직접 렌더 → 다른 패널 앱과 충돌 회피).
  (systemd 유닛은 CLI 헬퍼용: 부팅 적용 + auto 타이머)

---

## 12. 제약 · 주의점

1. `/dev/fb0` 직접 렌더 앱 — APPLaunch 와 동시 표시 충돌 가능 → 수동 실행 용도.
2. 이 기기에서 `vcgencmd display_power` 는 화면이 꺼져도 1을 반환 → 화면 상태는 backlight 로 판정.
3. 상태 팝업은 `lv_layer_top()` → 스크린샷은 `lv_layer_top` 합성 코드가 있어야 팝업이 담김.
4. 320x170 패널: 상태 팝업은 300x166, 행 폰트 11, 8줄. 행 추가 시 레이아웃 재검토 필요.
5. 설정 observer 는 등록 시 1회 콜백 → 시작 직후 같은 값으로 1회 저장이 추가로 일어남(무해).
6. `SETTINGS` 에서 `'1'` 은 설정 페이지에서만 동작, 다른 페이지에서는 소비만 됨(동작 없음).
7. `navShortcutMode`(ESC→4 등) 는 이 앱에서 미사용.

## 스토어 제출 메타데이터 (`app-builder.json`)

CardputerZero Store 규정(cardputer.cc/#/documents/cp0-dev, cp0-submit)에 맞춘 값:

| 필드 | 값 |
| --- | --- |
| `app_name` / `package_name` | `ZeroPower` / `zeropowerapp` (deb 패키지명과 동일한 lowercase) |
| `version` | `0.1.0` → deb `zeropowerapp_0.1.0-1_arm64.deb` (Debian revision `1`) |
| `store.summary` / `description` | 영문 한 줄 + 상세 설명 (`locales.ja`, `locales.zh-CN` 요약 포함) |
| `store.categories` | `["System Tools"]` |
| `store.icon` | `assets/images/store_icon.png` — 256x256 정사각 PNG, 라운드/테두리 없음 (`tools/gen_icon.py` 생성). 런처용 100/80px 아이콘은 별도 `zeropower*.png` |
| `store.screenshots` | `screenshot/store-main.png`, `store-status.png`, `store-settings.png` (320x170 실기기 캡처) |
| `store.license` | `MIT` (SPDX) |
| `store.author` | `{"github": "deskmake", "display_name": "deskmake"}` |
| `store.share_code` | `ZPWR` |
| `store.permissions` | 7항목 모두 false (camera/microphone/imu/network/additional_hardware/background_service/external_display) |
| `store.source_repo` | https://github.com/deskmake/cardputerzero |

- deb 파일명 규격 `<packagename>_<version>-<revision>_<arch>.deb` —
  `cmake/cm0-package.cmake` 의 `CPACK_PACKAGE_FILE_NAME`, `APP_DEBIAN_REVISION=1`,
  maintainer `deskmake <deskmake@users.noreply.github.com>`.
- 제출: czdev(AppBuilder) 또는 https://dev.cardputer.cc/ → `CardputerZero/packages` PR +
  PR 댓글에 실기 데모 영상(실행·주요기능·종료) 필요.
- (참고) 앱 프로세스는 사용자 권한(`deskmake`)으로 실행 — root 앱 금지 규정 준수.
  다만 `/usr/bin/zero-power` 호출에 `sudo -n` 을 쓰므로 심사에서 설명이 필요할 수 있음.

## 참고한 부분 (References)

- **CardputerZero/Template**(https://github.com/CardputerZero/Template): 앱 스캐폴드(LVGL 9
  fbdev, reactive subject/binding, ScreenManager, 위젯, CMake preset/cm0-package, 데스크톱
  시뮬레이터)를 기반으로 프로필/설정/상태 팝업/절전 로직을 추가.
- **M5Stack CardputerZero 공식 문서**: 하드웨어 사양·키보드 사용법 근거.
- **LVGL 9**: subject/observer 바인딩, `lv_snapshot_take` + `lv_layer_top` 합성, fbdev 드라이버.
- **Linux sysfs·유틸**: `power_supply/bq27220-0`, `thermal_zone0`, `cpufreq`,
  `backlight`, `vcgencmd`.
- **기기 벤더 zero-power 산출물**: 프로필(mode/last) 파일 컨벤션, auto 타이머.
- **실측 근거**: 폰트 폭/행높이(PIL), `vcgencmd display_power` 이상 동작 실측(→ backlight
  기준 화면 판정), uinput 키 주입 테스트.
- 전체 목록: [REFERENCES.md](REFERENCES.md)

---

_문서 작성: Hermes Agent (AI) — 소스 코드를 직접 읽고 작성. 모델: `deepseek/deepseek-v4.1-flash-1214`, `Qwen4-35B-A3B-Basalt`_
