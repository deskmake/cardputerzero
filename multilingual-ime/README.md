# multilingual-ime (libczime)

CardputerZero(M5CardputerZero, Raspberry Pi CM0)용 **독립 다국어 입력기**입니다.
`LD_PRELOAD` 셰임(libczime.so)으로 libinput · xkbcommon 키 경로를 후크해
한국어(2벌식) / 일본어(로마자→가나) / 중국어(병음→한자) 조성을 제공합니다.

## 구성

| 파일 | 역할 |
| --- | --- |
| `src/engine.{c,h}` | 언어 라우터 (`czime_key`, `czime_set_lang`) |
| `src/hangul.{c,h}` | 한국어 2벌식 조성 (받침 분리 `T_TO_L`, 겹받침 등) |
| `src/ja.{c,h}` | 일본어 로마자 → 가나 |
| `src/zh.{c,h}`, `src/zh_dict.h` | 중국어 병음 → 한자 (정적 사전) |
| `src/ime.c` | LD_PRELOAD 셰임: libinput/xkb 후크, 설정, skip 목록, 로그 |
| `settings/czime_settings_app.py` | 기기용 설정 앱 (fb0 렌더 + evdev, EVIOCGRAB 없음) |
| `deploy/` | APPLaunch 드롭인 활성화/롤백 스크립트, 설정 앱 .desktop |
| `test/` | 호스트 단위 테스트 (korean / ja / zh) |
| `tools/` | 사전 생성, 렌더, 호스트 스모크 테스트 |

## 후크 지점

- `libinput_get_event`, `libinput_event_keyboard_get_key`, `libinput_event_keyboard_get_key_state`
- `xkb_state_key_get_one_sym`, `xkb_state_key_get_syms`, `xkb_state_key_get_utf8`, `xkb_state_key_get_utf32`
- `xkb_keymap_key_repeats`

조성 결과는 합성 키(`keycode 0`)로 큐에 쌓아 서빙합니다.

## 설정

`~/.config/czime/config` (mtime 변경 시 자동 리로드)

```ini
start=ko            # 시작 언어: ko|en|ja|zh
langs=ko,en         # 토글 순환 언어
toggle=ctrl+space   # ctrl+space | shift+space
skip=M5CardputerZero-APPLaunch,M5CardputerZero-AppStore
```

- `skip=`: 실행파일 이름 부분일치로 조성에서 제외(완전 패스스루)합니다.
  기본값은 런처와 AppStore — 두 앱은 `F/X/Z/C` 문자키를 방향키로 쓰기 때문입니다.
  다른 LVGL 앱이 한글 모드에서 먹통이면 해당 실행파일 이름을 여기에 추가하세요.
- 로그: `~/.cache/czime/czime.log` (로드 + 언어 전환만 기록)

## 빌드

```bash
bash build.sh                 # aarch64 cross → build/libczime.so
```

호스트 테스트:

```bash
gcc -I src test/test_korean.c src/engine.c src/hangul.c src/ja.c src/zh.c -o build/test_korean && ./build/test_korean
gcc -I src test/test_ja.c     src/engine.c src/hangul.c src/ja.c src/zh.c -o build/test_ja     && ./build/test_ja
gcc -I src test/test_zh.c     src/engine.c src/hangul.c src/ja.c src/zh.c -o build/test_zh     && ./build/test_zh
```

## 배포 (기기)

```bash
scp build/libczime.so <device>:~/czime-deploy/libczime.so
bash deploy/activate.sh        # APPLaunch systemd user 드롭인에 LD_PRELOAD 등록 + 재시작
```

- 설정 앱: `settings/czime_settings_app.py` + `deploy/czime-settings.desktop`
  (`/usr/share/APPLaunch/applications/czime-settings.desktop`)
