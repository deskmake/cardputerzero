# ZeroPowerApp

CardputerZero 핸드헬드의 전원 프로필 제어 앱입니다. AC / BAT / MIN 전원 프로필,
WiFi 절전 전환, 화면 켜기/끄기를 버튼과 단축키로 제어합니다.

## 동작 방식

- 전원 프로필 변경은 기기의 `/usr/local/bin/zero-power` CLI 스크립트를 호출합니다
  (`zero-power ac|bat|min`, `zero-power wifips on|off`, `zero-power screen off|on`).
- 전원/배터리/CPU 상태는 sysfs(`/sys/class/power_supply`, `/sys/devices/system/cpu/*/cpufreq`,
  `/etc/zero-power-mode`)에서 읽고, WiFi 절전 상태는 `iw`로 조회합니다.
- 상태 갱신: 시작 시 1회 전체 갱신 + 2초마다 sysfs 전용(light) 갱신.

## 필수 요구 사항

- 기기에 `/usr/local/bin/zero-power` 스크립트가 설치되어 있어야 합니다
  (CPU governor 프로필 + WiFi 절전 + 화면 전원 제어, 모드는 `/etc/zero-power-mode`에 저장).

## 키 매핑

| 키 | 동작 |
| --- | --- |
| 4 / 5 / 6 | 전원 페이지: AC / BAT / MIN 프로필 · 상세 페이지: WiFi 절전 / 테마 / 화면 |
| 7 | 페이지 전환 |
| 8 | 전원 페이지: 화면 켜기/끄기 · 상세 페이지: 종료 |
| ESC (길게) | 앱 종료 |
| FN+H | 도움말 팝업 |
| FN+J | 스크린샷 저장 |

## 빌드

```bash
source ~/opt/env.sh
cd ~/CardputerZero-apps/zero-power
cmake --preset cp0-cross
cmake --build --preset cp0-cross-rel
cpack --preset cp0-cross-deb
```

산출물: `dist/ZeroPowerApp_0.1.0_rev1_arm64.deb`

## 기기 설치

```bash
sudo apt install ./ZeroPowerApp_0.1.0_rev1_arm64.deb
```

APPLaunch 메뉴에서 "Zero Power"를 실행하거나 `/usr/bin/zero_power_app`을 직접 실행합니다.

## 참고

- 의도적으로 systemd 자동 시작 서비스를 설치하지 않습니다. 앱이 `/dev/fb0`에
  직접 그리기 때문에 다른 패널 앱과 충돌할 수 있으므로, APPLaunch 메뉴에서
  수동으로 실행하는 용도입니다.
- 설정 파일: `/etc/zero-power-app.conf` (다크 모드 등). 테마를 전환하면
  `~/.config/zero-power-app/zero-power-app.conf`에 사용자 설정이 저장됩니다.