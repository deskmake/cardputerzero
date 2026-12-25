# ZeroPowerApp

CardputerZero 핸드헬드의 **전원 관리 앱**입니다. 전원 프로필(AC / BAT / MIN / AUTO),
화면 밝기·자동 꺼짐 설정, 상태 팝업(배터리 상세·온도), 배터리 경고를 제공합니다.

## 기능

- **전원 프로필**: AC(고성능) / BAT(균형) / MIN(절전) / AUTO(전원 소스 감지 자동 전환,
  배터리 20% 이하이면 MIN)
- **3페이지**: 전원 → 상세 → 설정 (화살표 버튼으로 순환)
- **상태 팝업 (키 9)**: 프로필, governor·주파수, 전원+배터리, 전압/전류,
  배터리 온도·사이클·건강도, CPU 온도, WiFi 절전, 화면 + 배터리 바
- **설정 페이지**: 밝기 감소 시간(0/5/10/20/30/60/120초), 감소 시 밝기(10~50%),
  화면 꺼짐 시간(0/15/30/60/120/300초), 충전 중 유지(키 1)
- **밝기 프리셋 (키 0)**: 100 → 70 → 50 → 30 → 100 순환
- **자동 감소 → 꺼짐**: 감소 시간 후 밝기를 낮추고, 키 입력 시 원래 밝기로 복원.
  꺼짐 시간 후 화면 off, 아무 키로 깨어나면 원래 밝기 복원.
  "충전 중 유지"를 켜면 충전 중에는 자동 감소/꺼짐을 하지 않음.
- **배터리 경고 토스트**: 잔량 20% · 10% 이하에서 경고 (충전 중이거나 25% 초과로 회복 시 리셋)
- **스크린샷 (FN+J)**: `~/Pictures/Screenshots/` 에 저장. `lv_layer_top()`(팝업/토스트)을
  합성해 포함.
- 도움말(FN+H), 종료(ESC 길게 또는 상세/설정 페이지의 8 버튼)

## 키 매핑

| 페이지 | 4 | 5 | 6 | 7 | 8 |
| --- | --- | --- | --- | --- | --- |
| 전원 | AC | BAT | MIN | AUTO | 다음 페이지 |
| 상세 | WiFi 절전 | 테마 | 화면 켜기/끄기 | 다음 페이지 | 종료 |
| 설정 | 밝기 감소 시간 | 감소 시 밝기 | 화면 꺼짐 시간 | 다음 페이지 | 종료 |

공통: `9` 현재 상태 팝업 · `0` 밝기 프리셋 · `1` (설정 페이지) 충전 중 유지 ·
`FN+H` 도움말 · `FN+J` 스크린샷 · `ESC` 길게 종료

## 동작 방식

- 프로필/화면/밝기 변경은 `/usr/bin/zero-power` CLI를 호출합니다
  (`zero-power ac|bat|min|auto`, `zero-power wifips on|off`,
  `zero-power screen on|off`, `zero-power bri <0-100>`).
  같은 스크립트가 `scripts/zero-power`에 있습니다.
- 상태는 sysfs에서 읽습니다: `/sys/class/power_supply/bq27220-0/*`(전압/전류/온도/사이클/
  건강도), `/sys/class/thermal/thermal_zone0/temp`, `/sys/devices/system/cpu/*/cpufreq`,
  `/sys/class/backlight/backlight/brightness`(0=화면 꺼짐 판정 — 이 기기에서
  `vcgencmd display_power`는 항상 1이라 사용하지 않음).
- 상태 갱신: 시작 시 1회 전체 + 2초마다 sysfs 전용(light) 갱신.
- 설정 저장: `~/.config/zero-power-app/zero-power-app.conf` (`[application]` 섹션)
  - `dark_mode=yes|no`
  - `dim_after=<초>` (0=끄기), `dim_brightness=<%>`
  - `screen_off_after=<초>` (0=끄기)
  - `keep_on_charging=yes|no`
- 기본값은 `/etc/zero-power-app.conf`(또는 내장 기본값: 10초 후 20% 감소, 30초 후 꺼짐).

## 패키지 구성 (deb)

deb 하나만 설치하면 동작에 필요한 것이 모두 들어갑니다:

- `/usr/bin/zero_power_app` — 앱 본체 (+ `/usr/share/APPLaunch/applications/zero_power_app.desktop`)
- `/usr/bin/zero-power` — CLI 헬퍼 (`scripts/zero-power`): governor / WiFi power-save / 화면 / 밝기,
  모드 파일 `/etc/zero-power-mode`, 적용 기록 `/etc/zero-power-last`
- `/usr/lib/systemd/system/zero-power.service` — 부팅 시 저장 프로필 적용 (`zero-power apply`)
- `/usr/lib/systemd/system/zero-power-auto.service` + `zero-power-auto.timer` — AUTO 모드 15초 주기 자동 전환
- `/etc/zero-power-app.conf` (conffile), `/usr/share/zero_power_app/{fonts,images,audio}`

`postinst`/`prerm` 이 `zero-power.service` 와 `zero-power-auto.timer` 를 enable/disable 합니다.

**요구사항**: CLI 는 sysfs(`/sys/...`) 와 `iw` 에 쓰기 위해 `sudo -n`(비번 없는 sudo)을
사용합니다(CardputerZero 기본 사용자 기준). sudo 가 없으면 프로필/화면/밝기 변경만 실패합니다.

## 빌드

```bash
source ~/opt/env.sh
cd ~/CardputerZero-apps/zero-power
cmake --workflow --preset cp0-cross-package
```

산출물: `dist/zeropowerapp_0.1.0-1_arm64.deb`

## 기기 설치

```bash
sudo dpkg -i zeropowerapp_0.1.0-1_arm64.deb
```

APPLaunch 메뉴에서 "Zero Power"를 실행하거나 `/usr/bin/zero_power_app`을 직접 실행합니다.

## 참고

- 의도적으로 systemd 자동 시작 서비스를 설치하지 않습니다. 앱이 `/dev/fb0`에
  직접 그리기 때문에 다른 패널 앱과 충돌할 수 있으므로, APPLaunch 메뉴에서
  수동으로 실행하는 용도입니다.
- 이 소스는 `CardputerZero/Template.git`(zero-power 템플릿)을 기반으로
  CardputerZero 앱 생태계용으로 개조한 것입니다.
