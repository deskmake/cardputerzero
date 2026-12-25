# multilingual-ime (libczime) — 상세 문서

CardputerZero(M5CardputerZero, Raspberry Pi CM0 / aarch64)용 **독립 다국어 입력기**입니다.
`LD_PRELOAD` 셰임(`libczime.so`)이 앱 프로세스의 libinput · xkbcommon 키 경로를 후크해
한국어(2벌식) / 일본어(로마자→가나) / 중국어(병음→한자) 조성 결과를 앱에 주입합니다.

- 벤더 `hangul-ime` 엔진을 dlopen 하지 않고 **독립 구현**입니다 (테이블·규칙 모두 자체 작성).
- 컴파일 시 libinput / xkbcommon 헤더가 필요 없습니다: ABI 를 직접 선언하고
  `dlsym(RTLD_NEXT, …)` 로 실제 심볼을 지연 해석합니다.
- 키보드를 grab 하지 않습니다(EVIOCGRAB 금지, 읽기 전용) — 셰임은 이벤트를 "대체"만 합니다.

---

## 1. 처리 파이프라인

```
앱 (cp0 계열: ZClaw / AppStore / APPLaunch / LaunchWizard …)
  └─ libinput_get_event(ctx)            ← 후크 #1
        ├─ 실제 이벤트를 꺼내 키보드 종류이면 engine 에 전달
        │     czime_key(eng, evdev_code, state, out[], &n)
        │       0 = 통과 (원본 이벤트 반환)
        │       1 = 소비 (이벤트 파괴, 다음 이벤트로)
        │       2 = 대체: VKey 리스트를 큐에 넣고, 원본 이벤트를 pending 으로 잡아 보호
        └─ 대기 중이면 큐에서 VKey 하나를 꺼내 같은 이벤트 객체로 서빙
  └─ libinput_event_keyboard_get_key()     ← 후크 #2  (서빙 중인 VKey의 code)
  └─ libinput_event_keyboard_get_key_state()← 후크 #3  (pressed/released)
  └─ xkb_state_key_get_utf8()              ← 후크 #4  (조성 문자 UTF-8)
  └─ xkb_state_key_get_one_sym()           ← 후크 #5  (0x01000000 | cp, 커스텀 키심)
  └─ xkb_state_key_get_syms()              ← 후크 #6  (1 심, 같은 커스텀 키심)
  └─ xkb_state_key_get_utf32()             ← 후크 #7  (코드포인트)
  └─ xkb_keymap_key_repeats()              ← 후크 #8  (서빙 중이면 0)
  └─ libinput_event_destroy()              ← 후크 #9  (pending 이벤트는 보호)
```

**삭제 후 재입력(delete-then-retype) 프로토콜**: 조성 변경 시 엔진은
`BS, BS, 가` 처럼 VKey 목록을 돌려주고(예: ㄱ+ㅏ → 백스페이스 2번 + `가`), 셰임은
그 목록을 한 번에 하나씩 `libinput_get_event()` 호출마다 서빙합니다. 앱은 이벤트를 하나
받아 처리하고 다시 `libinput_get_event()`를 부르는 루프를 돌기 때문에 변환이 그대로 보입니다.

`czime_vkey_t` 필드 의미:

| 필드 | 의미 |
| --- | --- |
| `code` | evdev keycode (`text == 0` 일 때만 사용, 예: `KEY_BACKSPACE`=14) |
| `pressed` | 1 = 눌림, 0 = 뗌 |
| `text` | 삽입할 Unicode 코드포인트(0이 아니면 문자 이벤트) |

---

## 2. 파일 구성

| 파일 | 역할 |
| --- | --- |
| `src/engine.h` | 공개 API 헤더 (언어 enum, VKey 구조체, 결과 코드, 함수) |
| `src/engine.c` | 언어 라우터·상태(`czime_state_t`), `czime_state_new/free`, `czime_set_lang`, `czime_key` |
| `src/hangul.h/.c` | 한국어 2벌식 조성 엔진 (독립 구현, 295줄) |
| `src/ja.h/.c` | 일본어 로마자→히라가나 |
| `src/zh.h/.c` | 중국어 병음→한자 |
| `src/zh_dict.h` | 자동 생성 병음 사전 (`ZH_DICT[]`, 도구로 생성) |
| `src/ime.c` | LD_PRELOAD 셰임 본체 (후크 9개, 설정, skip 목록, 로그) |
| `settings/czime_settings_app.py` | 기기용 설정 앱 (fb0 렌더 + evdev 읽기 + ctypes 엔진) |
| `deploy/activate.sh` | APPLaunch systemd user 드롭인에 `LD_PRELOAD` 등록 + 런처 재시작 |
| `deploy/rollback.sh` | 벤더 설정으로 되돌리기 (드롭인 백업 복원) |
| `deploy/czime-settings.desktop` | APPLaunch 앱 목록용 `.desktop` (Name=IME Settings) |
| `test/test_korean.c` | 한국어 조성 단위 테스트 (11케이스) |
| `test/test_ja.c` | 일본어 단위 테스트 |
| `test/test_zh.c` | 중국어 단위 테스트 |
| `tools/gen_zh_dict.py` | `zh_dict.h` 생성기 (ibus-table 병음표 → C 테이블) |
| `tools/czime_render.py` | 설정 화면 PNG 미리보기 렌더러 (호스트) |
| `tools/loadtest.c` | 셰임 로딩/xkb 후크 스모크 테스트 (xkbcommon 링크) |
| `tools/test_settings_host.py` | 설정 앱 로직 호스트 스모크 테스트 |
| `build.sh` | 크로스 빌드 스크립트 |

---

## 3. 공개 인터페이스

### 3.1 `engine.h`

```c
typedef enum {
    CZIME_LANG_KO = 0, CZIME_LANG_EN = 1,
    CZIME_LANG_JA = 2, CZIME_LANG_ZH = 3,
    CZIME_LANG_COUNT
} czime_lang_t;                 /* 순서가 토글 순환 순서 */

typedef struct {                /* 12바이트, VKey 프로토콜 */
    unsigned code; int pressed; unsigned text;
} czime_vkey_t;

typedef int czime_result_t;     /* 0=통과, 1=소비, 2=대체(out[0..*n)) */

czime_state_t *czime_state_new(void);
void           czime_state_free(czime_state_t *s);
void           czime_set_lang(czime_state_t *s, czime_lang_t lang); /* 조성 상태 리셋 */
czime_lang_t   czime_get_lang(const czime_state_t *s);
void           czime_set_lang_enabled(czime_state_t *s, czime_lang_t lang, int enabled);
int            czime_get_lang_enabled(const czime_state_t *s, czime_lang_t lang);
czime_result_t czime_key(czime_state_t *s, unsigned evdev_code, int pressed,
                         czime_vkey_t *out, int *n);
const char    *czime_lang_name(czime_lang_t lang);   /* "ko"/"en"/"ja"/"zh" */
```

- `evdev_code` 는 **xkb 오프셋(+8) 없는 원본 evdev 코드**입니다.
- `out[]` 용량은 호출자 책임. 셰임은 `QMAX = 16` 슬롯을 쓰고, 그보다 긴 목록은 잘립니다.
- `CZIME_LANG_EN` 은 라우터에서 `0`(통과)을 반환합니다(영문은 셰임이 손대지 않음).
- `czime_set_lang()` 은 ko/ja/zh 조성 상태를 모두 리셋합니다.

### 3.2 `hangul.h` / `ja.h` / `zh.h`

동일한 시그니처의 언어별 핸들러 (각각 상태 구조체 + new/free/reset/key):

```c
czime_result_t hangul_key(hangul_state_t *s, unsigned code, int pressed,
                          czime_vkey_t *out, int *n);   /* out 용량 >= 24 */
czime_result_t ja_key(ja_state_t *s, unsigned code, int pressed,
                      czime_vkey_t *out, int *n);       /* out 용량 >= 48 */
czime_result_t zh_key(zh_state_t *s, unsigned code, int pressed,
                      czime_vkey_t *out, int *n);       /* out 용량 >= 48 */
```

`hangul_state_t`, `ja_state_t`, `zh_state_t` 는 불투명(opaque) 타입입니다.
각 `*_reset()` 은 조성 버퍼를 비웁니다.

### 3.3 `ime.c` 후크 목록

| 후크 심볼 | 동작 |
| --- | --- |
| `libinput_get_event` | 대기 큐 서빙 → 원본 이벤트 획득 → 키보드 이벤트가 아니면 통과, 수정자(Ctrl/Shift) 추적·통과, 토글 키(기본 Ctrl+Space) 감지 시 언어 전환 후 소비, 엔진 결과에 따라 통과/소비/대체. |
| `libinput_event_destroy` | `G.pending` 인 이벤트는 파괴하지 않음(여러 VKey가 공유). 그 외 실제 destroy. |
| `libinput_event_keyboard_get_key` | 대기 중이면 `G.cur.code`, 아니면 실제 값. |
| `libinput_event_keyboard_get_key_state` | 대기 중이면 `G.cur.pressed ? PRESSED : RELEASED`. |
| `xkb_state_key_get_utf8` | 대기 중이고 `cur.text != 0` 이면 UTF-8 인코딩한 코드포인트를 `buf`에, 바이트 길이 반환. |
| `xkb_state_key_get_one_sym` | 대기 중이면 `cur.text | 0x01000000` (커스텀 키심 평면). |
| `xkb_state_key_get_syms` | 대기 중이면 심 1개(같은 커스텀 키심)를 `*syms`에. `get_syms`가 0이면 키를 버리는 앱(ZClaw/AppStore 등) 대응. |
| `xkb_state_key_get_utf32` | 대기 중이면 `cur.text`. |
| `xkb_keymap_key_repeats` | 대기 중이면 0 (가상 키에 오토리핏 주지 않음). |

**전역 상태 (`G`, 프로세스당 1개)** : `eng`(엔진), `q[16]`/`qlimit`/`qpos`(대체 큐),
`pending`/`have_pending`(보호 중인 원본 이벤트), `cur`(서빙 중 VKey),
`ctrl`/`shift`(수정자 상태), `loaded`, `skip`(제외 프로세스 여부).

**수정자 추적 상수** (evdev): `KC_LCTRL=29`, `KC_RCTRL=97`, `KC_LSHIFT=42`,
`KC_RSHIFT=54`, `KC_SPACE=57`, `KEY_BACKSPACE=14`.

### 3.4 로딩·해석

- `__attribute__((constructor))` `czime_on_load()`: `resolve()` → `czime_state_new()` →
  `refresh_config()` → `G.skip = exe_on_skip_list()` → `czime_set_lang(CFG.start)` → 로그 1줄.
- `resolve()` 는 `dlsym(RTLD_NEXT, …)` 를 **지연** 호출(후크 진입 시마다 NULL 인 것만 채움).
  생성자 시점에는 호스트 앱이 libinput/xkbcommon 을 아직 안 올렸을 수 있기 때문입니다.
- 셰임은 `libczime.so` 를 `LD_PRELOAD` 로 로드하는 프로세스 전부에 적용됩니다.

---

## 4. 언어별 조성 규칙

### 4.1 한국어 (2벌식, `hangul.c`)

- 음절 공식: `S = 0xAC00 + (L*21 + V)*28 + T` — L 0..18, V 0..20, T 0..27(0=없음).
- 테이블: `L_CP[19]`, `V_CP[21]`(호환 자모 코드포인트), `key_base[56]`(evdev→자모,
  Q…M), `key_shift[56]`(ㅃㅉㄸㄲㅆ + ㅒㅖ), `vowel_combo[]`(겹모음 7종),
  `final_combo[]`(겹받침 11종), `single_batchim[]`(단일 받침 16종),
  `T_TO_L[28]`(받침 인덱스→다음 음절 초성 인덱스).
- 상태: `L, V, T` + `shift` + `pend[8]`/`pend_n`(화면에 표시 중인 미완성 음절의 코드포인트).
- 키 처리(`hangul_key`):
  - Shift 좌/우: `shift` 추적 후 통과(0).
  - `pressed == 0`: 0 (조성은 key-down 에서만).
  - **Backspace(14)**: 미완성 음절이 있으면 자모 단위로 삭제 — 겹받침은 왼쪽만 남기고,
    겹모음은 앞쪽만 남기고, 아니면 T→V→L 순서로 하나씩 제거. 변경 후 `BS*n + 새 펜딩`을
    대체 목록으로 반환. 미완성 음절이 없으면 0(통과 → 앱이 완성 글자를 통째로 지움).
  - `code >= 56` 또는 자모 테이블에 없는 키(숫자·Enter·ESC·Tab 등): 조성 확정(리셋) 후 통과(0).
  - 자모 키:
    - 모음 + 받침 있음 → 받침을 다음 음절 초성으로 이동(겹받침은 왼쪽 절반만 받침으로 남기고
      오른쪽을 이동, `T_TO_L` 사용). 이전 음절·새 음절을 재표시하는 대체 목록 반환.
    - 모음 + 받침 없음 → V 설정, 겹모음 조합 시도, 불가하면 새 음절 시작(new_syllable).
    - 자음 → 초성/받침 배치, 받침 조합 시도, ㄸㅃㅉ는 받침 불가(새 음절).
  - 변경 시: `old_n` 개 백스페이스(눌림+뗌 쌍) + 새 펜딩 코드포인트.
- 테스트 케이스(`test/test_korean.c`): ga, gan, gang, mal, geul, gwa, dallk, hangul, kka,
  rara(라라 → U+B77C U+B77C), dalgi(닭이 → U+B2EC U+AE30).

### 4.2 일본어 (로마자→히라가나, `ja.c`)

- 로마자 버퍼에 글자 키(evdev→US 배열 letter)를 쌓고 **최장 일치(greedy)** 규칙으로 변환.
- 촉음(っ), 문말/자음 앞 ん 처리, 변환 불가 접미는 "pending" 로마자로 그대로 표시(preedit).
- Backspace 는 버퍼의 마지막 로마자 제거 후 재변환.
- 출력은 한국어와 동일한 delete-then-retype VKey 프로토콜.

### 4.3 중국어 (병음→한자, `zh.c` + `zh_dict.h`)

- 병음 버퍼(최대 32바이트)를 사전 음절 집합에 대해 **최장 일치**로 분절하고,
  완성 음절마다 `ZH_DICT` 의 해당 음절 항목에서 **가장 빈도 높은 한자 1개**(UTF-8 첫 코드포인트)로
  변환합니다. 미완성 접미는 리터럴 병음으로 남습니다.
- `zh_dict.h` 는 `tools/gen_zh_dict.py` 로 생성(ibus-table pinyin_table 기반,
  각 항목 `{"syl", "hanzi-candidates"}` — 후보는 빈도순, 핸들러는 첫 글자 사용).
- 후보 순환/선택·공백 확정 등은 미구현(확장 여지).

---

## 5. 설정

파일: `~/.config/czime/config` — `libinput_get_event` 호출마다 `stat()` 후 **mtime 변경 시 재로드**
(리로드 시 조성 상태는 유지, 언어 활성 집합만 반영).

| 키 | 값 | 기본값 | 설명 |
| --- | --- | --- | --- |
| `start` | `ko`/`en`/`ja`/`zh` | `ko` | 프로세스 시작 시 활성 언어 |
| `langs` | 쉼표 목록 (예: `ko,en`) | `ko,en` | 토글 순환에 포함할 언어 |
| `toggle` | `ctrl+space` / `shift+space` | `ctrl+space` | 언어 전환 키(스페이스 + 수정자) |
| `skip` | 쉼표 목록(부분일치) | `M5CardputerZero-APPLaunch,M5CardputerZero-AppStore` | 조성에서 제외할 실행파일 이름 |

- 파싱 규칙: `key=value` 라인, `=` 기준 분리, 개행 제거, 공백 트리밍(값 내부).
- `skip`: `/proc/self/exe` 의 basename 에 대해 각 항목을 `strstr()` 로 부분일치.
  일치하면 그 프로세스는 **완전 통과**(`libinput_get_event` 즉시 실제 이벤트 반환,
  조성·토글·후크 모두 비활성). 런처/AppStore 가 `F/X/Z/C` 를 방향키로 쓰기 때문.
- 파일이 없으면 내장 기본값 사용(위 표의 기본값).

---

## 6. 로그

- 파일: `~/.cache/czime/czime.log` (append, 디렉터리 자동 생성)
- 기록 시점: 로드(생성자) 시 1줄, 설정 재로드 시 1줄, 언어 토글 시 1줄.
- 예: `[czime] loaded lang=ko en=ko,en, toggle=ctrl+space skip=yes exe=M5CardputerZero-APPLaunch skipstr=...`

---

## 7. 빌드

```bash
bash build.sh
# = aarch64-linux-gnu-gcc -shared -fPIC -O2 -Wall -o build/libczime.so \
#     src/engine.c src/hangul.c src/ja.c src/zh.c src/ime.c -ldl
```

- `~/opt/env.sh` 를 source 해 `aarch64-linux-gnu-gcc`(bootlin) 를 PATH 에 넣어야 함.
- 호스트 테스트용: 같은 소스로 `gcc -shared -fPIC -O2 -Wall -o build/libczime_host.so … -ldl`.

### 테스트

```bash
gcc -I src test/test_korean.c src/engine.c src/hangul.c src/ja.c src/zh.c -o build/test_korean && ./build/test_korean
gcc -I src test/test_ja.c     src/engine.c src/hangul.c src/ja.c src/zh.c -o build/test_ja     && ./build/test_ja
gcc -I src test/test_zh.c     src/engine.c src/hangul.c src/ja.c src/zh.c -o build/test_zh     && ./build/test_zh
python3 tools/test_settings_host.py      # build/libczime_host.so 필요
gcc -I. tools/loadtest.c -o build/loadtest -lxkbcommon && \
  LD_PRELOAD=$PWD/build/libczime_host.so ./build/loadtest
```

---

## 8. 배포 (기기)

```bash
scp build/libczime.so <device>:~/czime-deploy/libczime.so
bash deploy/activate.sh
```

- `activate.sh` 는 `~/.config/systemd/user/APPLaunch.service.d/90-hangul-ime.conf` 에
  `Environment=LD_PRELOAD=$HOME/czime-deploy/libczime.so` 를 쓰고
  `daemon-reload` + `systemctl --user restart APPLaunch.service`.
  (첫 실행 시 기존 드롭인을 `~/czime-deploy/90-hangul-ime.conf.bak` 로 백업)
- `rollback.sh` 는 백업 드롭인을 복원하고 재시작.
- APPLaunch 가 띄우는 앱들은 환경변수를 상속하므로 `LD_PRELOAD` 가 그대로 적용됩니다.
- 앱 종료/재시작 전에는 런처 재시작으로 실행 중인 앱이 함께 종료됩니다.

---

## 9. 설정 앱 (`settings/czime_settings_app.py`)

APPLaunch 앱 목록에 등록되는 **독립 실행 파이썬 앱** (desktop 파일: `deploy/czime-settings.desktop`,
`Name=IME Settings`, `Exec=/usr/bin/python3 ~/czime-deploy/czime_settings_app.py`).

| 항목 | 값 |
| --- | --- |
| 라이브러리 | `~/czime-deploy/libczime.so` (ctypes 로 로드) |
| 설정 파일 | `~/.config/czime/config` (`.tmp` → `rename` 원자적 쓰기) |
| 드롭인 | `~/.config/systemd/user/APPLaunch.service.d/90-hangul-ime.conf` |
| 키보드 | `/dev/input/cardputer-zero-internal` (없으면 `/dev/input/event3`), `O_RDONLY|O_NONBLOCK` — **EVIOCGRAB 없음** |
| 화면 | `/dev/fb_lcd` 우선, 없으면 `/dev/fb0` (320x170, 16bpp RGB565), `mmap` 직접 그리기 |
| 폰트 | NotoSansCJK `.ttc` (KR 인덱스 1) — Pillow |
| 화면 갱신 | 입력 이벤트 대기 `select(0.25s)`, 변경 시에만 framebuffer 갱신 |

### 화면 구성 (320x170)
- 제목 `다국어 입력기` + 우상단 상태(켜짐/꺼짐)
- 설정 행 4개: `다국어 입력기`(켜기/끄기), `시작 언어`, `사용 언어`, `전환 키`
- `입력 연습` 칸(행 4): 실제 `czime_key` 를 ctypes 로 실행해 조성 결과를 보여줌
- 하단 힌트: 목록에서는 `FX ↑↓ 고르기   ZC 바꾸기   Esc 나가기`,
  연습 칸에서는 `Esc 목록으로   <전환키> 한/영`

### 키 조작 (evdev, 다른 CardputerZero 앱과 동일한 별칭)
- `F/X`(33,39) → 위/아래(103/108), `Z/C`(44,46) → 좌/우(105/106),
  `;`/`.`(39/52) → 위/아래, `,`/`/`(51/53) → 좌/우 (별칭)
- 목록: 위/아래로 행 선택, 좌/우(또는 Enter/Space)로 값 변경, Esc(1) 또는 `` ` ``(41) 로 종료
- 첫 행(켜기/끄기) 변경 시: 안내 메시지 표시 → 1.5초 후 드롭인 쓰기/삭제 → `daemon-reload` →
  `systemctl --user --no-block restart APPLaunch.service` → 앱 종료
- 설정 변경 시 `write_config()` 로 저장 → 라이브러리가 mtime 으로 자동 반영 (재시작 불필요)
- 연습 칸: Esc/Up(1,103)으로 목록 복귀, Shift/전환키로 언어 토글, Backspace 자모 단위 삭제

---

## 10. 도구

| 도구 | 설명 |
| --- | --- |
| `tools/gen_zh_dict.py` | ibus-table `pinyin_table.txt.bz2` → `src/zh_dict.h` (음절별 빈도순 후보, `max_per_syl` 기본 60) |
| `tools/czime_render.py` | 설정 화면(320x170) PNG 미리보기 (framebuffer 없이 Pillow 로 렌더) |
| `tools/loadtest.c` | xkbcommon 링크 + `LD_PRELOAD` 로 셰임 로딩/후크 통과 동작 스모크 테스트 |
| `tools/test_settings_host.py` | 설정 앱 로직(ctypes 연습칸, 토글 주기, config 읽기/쓰기) 호스트 테스트 |

---

## 11. 알려진 제약 · 주의점

1. **앱별 skip 이 필요할 수 있음**: 어떤 앱이 문자키를 UI 조작에 쓰면(런처·AppStore의
   `F/X/Z/C` 별칭) 한글 모드에서 그 키가 조성으로 먹힙니다. `skip=` 에 exe 이름을 추가하세요.
2. skip 된 앱(런처·AppStore)에서는 한글 입력이 되지 않습니다(영문만) — 의도된 트레이드오프.
3. 후크가 없으면 조성이 안 보이는 앱: xkb 텍스트를 읽는 경로가 `get_utf8/get_utf32/get_syms/
   get_one_sym` 중 어느 것이든 지금은 커버됩니다.
4. 셰임 대체 큐 상한 16 VKey — 매우 긴 조성 목록은 잘릴 수 있음(실사용상 발생 안 함).
5. 언어가 **하나만** 활성인 설정에서는 토글 시 현재 언어가 유지되지 않고 다음 인덱스 후보로
   넘어가는 엣지 케이스가 있습니다(설정 앱은 `start`를 `langs`에 강제 포함하므로 일반적으론
   최소 2개 활성).
6. 중국어는 음절당 최빈 한자 1개만 출력(후보 선택/순환 미구현).
7. 셰임은 프로세스별 상태(언어 선택 포함)를 가지므로 앱마다 언어가 따로 놉니다 —
   시작 언어는 `start=` 로 고정됩니다.

## 참고한 부분 (References)

- **벤더 hangul-ime 셰임** — 원본 소스: https://github.com/terebyte/hangul-ime (MIT, `libhangul-ime.so`):
  libinput/xkbcommon 후크 지점과 VKey 대체 프로토콜(코드 0 합성키, delete-then-retype)의 형태,
  `LD_PRELOAD` 사용자 systemd 드롭인 방식을 참고. 조성 테이블·규칙·코드는 독립 작성(재사용 없음).
- **벤더 설정 앱**(`/usr/share/APPLaunch/apps/hangul-ime/app.py`): 설정 행 목록 + 입력 연습 칸
  구성, Pillow+Noto CJK 로 fb0 그리기, ctypes 로 엔진 호출하는 접근.
- **APPLaunch / AppStore / ZClaw 바이너리**: `F/X/Z/C` 문자키 내비게이션, AppStore 의
  `cp0_keyboard_navigation_alias`(F→↑, X→↓, Z→←, C→→) → `skip` 기본 목록 근거.
  ZClaw `process_key` 가 `xkb_state_key_get_syms` 를 먼저 호출해 0심이면 키를 버리는 흐름
  → `get_syms`/`get_utf32` 후크 근거.
- **데이터·폰트**: ibus-table pinyin_table(LGPL 2.1+, `zh_dict.h` 헤더에 고지),
  Noto Sans CJK, Linux evdev/xkbcommon/libinput.
- 전체 목록: [REFERENCES.md](REFERENCES.md)

---

_문서 작성: Hermes Agent (AI) — 소스 코드를 직접 읽고 작성. 모델: `deepseek/deepseek-v4.1-flash-1214`, `Qwen4-35B-A3B-Basalt`_
