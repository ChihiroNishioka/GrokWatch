# v1.3.0 仕様（設定画面: 音量・画面の明るさ・Wi-Fi 接続先・版番号）

状態: 実装済み（ホストテスト・Python テスト・ESP-IDF ビルドまで）。**実機（StopWatch C152）では未検証。** 実装で仕様から絞った点は §6 の末尾にまとめる。前提は [Phase 3〜4 仕様](PHASE3_SPEC.md)、[v1.1.0 仕様](V1_1_SPEC.md)、[v1.2.0 仕様](V1_2_SPEC.md)。ここに書かない動きは変えない。版番号は firmware・gateway・bridge とも `1.3.0`（gateway と bridge は版番号だけ変える）。

本書の行番号は、ブランチ `feat/settings`（`origin/main` f353f56 = v1.2.0 と同じ内容）と、ESP-IDF v5.5.4、`firmware/managed_components/`（M5Unified 0.2.17、M5GFX 0.2.30）で読んだもの。

## 1. 目的

オーナーの依頼（2026-12-04）:「grok watchだけど、アプリをバージョンアップしたい。設定画面を作り、ボリュームや、画面の明るさ、Wi-Fi接続先などのメニュー作って」

| 依頼 | 今回やること |
| --- | --- |
| 設定画面 | A と B の同時長押しで開く丸い画面のメニュー。項目は 音量 / 明るさ / Wi-Fi / 版番号 / 戻る の 5 つ |
| ボリューム | 今の 52 段（0〜51）をそのまま画面で変える。ボタンの音量操作と同じ値 |
| 画面の明るさ | 8 段。最小でも真っ暗にならない。既定は今と同じ明るさ |
| Wi-Fi 接続先 | ビルド時に登録した最大 3 件の「保存済みネットワーク」から選ぶ。周りに見えるかと電波の強さを表示する。失敗したら元の接続へ戻る |
| （暗黙）再起動後も残る | 音量・明るさ・選んだネットワークの番号を NVS に 4 バイトだけ保存する。元のファームの NVS を壊さないための事前検査を入れ、検査に通らなければ保存せずに動く |

端末の上だけで新しいネットワーク（SSID とパスワード）を足すことは今回やらない（§3.8.1 で比べた結果。範囲外 §7）。

## 2. 事実（ファイル:行）

### 2.1 入力と既存の操作

| 事実 | 場所 |
| --- | --- |
| A（GPIO2）と B（GPIO1）は `gpio_get_level` で 10 ms ごとに読み、`VolumeKeys::sample` で段を決める | `firmware/main/button_task.cpp:14-26`、`firmware/components/grokwatch_core/include/grokwatch/volume.hpp:11-23` |
| 両方を押すと `Locked` になり、両方離すまで何もしない（今は「両押し無効」） | `firmware/components/grokwatch_core/src/volume.cpp:84-92`、`:112-117` |
| 片方を押した瞬間（3 サンプル安定 = 約 30 ms 後）に 1 段変わる。続けて押すと 400 ms 後から加速 | `volume.cpp:89-108`、`volume.hpp:18-21`、`docs/PHASE3_SPEC.md` §14 |
| ボタンタスクは gesture のキューにも M5.Speaker にも触れない。これをテストが守る | `tests/repo/test_firmware_volume.py:4-16`、`:58-63` |
| タッチは touch タスクが `GestureDetector` で tap / long press / drag に変え、`app.gestures` キューへ入れる | `firmware/main/touch_task.cpp:37-39`、`grokwatch/gesture.hpp:14` |
| gesture は net タスクが受け、`AvatarStateMachine::touch` と `FaceAnimator::touch` に渡す。長押しで会話が始まる | `firmware/main/net_task.cpp:280-287`、`docs/PHASE3_SPEC.md` §4.4（600 ms） |
| ウェイクワードの収音は「接続済み・gateway 対応・Idle」のとき。条件が外れると区間と判定待ちを捨てる | `net_task.cpp:479-485` |
| 電源ボタンはファームで読んでいない（`BtnPWR`、`M5.Power` の使用をテストが禁止） | `tests/repo/test_firmware_volume.py:10-16` |

### 2.2 画面と明るさ

| 事実 | 場所 |
| --- | --- |
| 描画は render タスクが 466×466 の PSRAM スプライトに描き、約 33 ms ごとに転送する | `firmware/main/render_task.cpp:95-126` |
| M5GFX の明るさは `setBrightness(uint8_t)`。値を覚えて panel に渡す。`getBrightness()` で読める。初期値 `_brightness = 127` | `m5stack__m5gfx/src/lgfx/v1/LGFXBase.hpp:1460-1461`、`:1519` |
| StopWatch の panel（CO5300 / AMOLED、フレームバッファ経由）はコマンド `0x51` に 0〜255 をそのまま送る。0 は最も暗い | `lgfx/v1/panel/Panel_AMOLED.inl:174-184`、`:655-658`、`M5GFX.cpp:726-751` |
| panel 初期化コマンドは `0x51 = 0xA0`（160）だが、`M5.begin` は初期化の前後で `getBrightness()`（127）を保存・復元するので、今のファームの実効値は 127 と読める（実機では未確認） | `M5GFX.cpp:744`、`m5stack__m5unified/src/M5Unified.hpp:345-346`、`:603-604` |
| ASCII 用の内蔵フォント FreeSans / FreeSansBold の行の高さ（yAdvance）は 9pt 22 px、12pt 29 px、18pt 42 px、24pt 56 px。対象は 0x20〜0x7E だけ | `lgfx/v1/lgfx_fonts.hpp:379-385`、`lgfx/Fonts/GFXFF/FreeSans12pt7b.h:268`、`FreeSansBold18pt7b.h:479`、`FreeSansBold24pt7b.h:782` |
| GFXFF フォントの同梱ライセンスは BSD（Adafruit） | `lgfx/Fonts/GFXFF/license.txt:1-3` |
| 日本語フォント `lgfxJapanGothic_24` は 278,669 B、`_28` は 335,355 B、`_32` は 396,778 B（IPA フォント。別ライセンス） | `lgfx/Fonts/IPA/lgfx_font_japan.c:95585`、`:104303`、`:114792`、`lgfx/Fonts/IPA/IPA_Font_License_Agreement_v1.0.txt` |
| LGFX のスプライトは PNG を作れる（`createPng`） | `lgfx/v1/LGFXBase.hpp:986` |
| M5GFX はデスクトップ向けの SDL2 と Linux フレームバッファの描画先を持つ | `lgfx/v1/platforms/common.hpp:51-87`、`lgfx/v1/platforms/sdl/`、`m5stack__m5gfx/examples/PlatformIO_SDL` |

### 2.3 音量

| 事実 | 場所 |
| --- | --- |
| 段 0〜51、既定 26、master 値は 5 倍 | `volume.hpp:11-16` |
| スピーカーへの反映は audio タスクだけ。起動時は既定値を入れ、ループで `app.volume.value()` と違えば入れ直す | `firmware/main/audio_task.cpp:201-221`、`tests/repo/test_firmware_volume.py:19-42` |
| 顔の大きさは render が `app.volume.value()` から決める。render_task.cpp に「volume bar」の文字があるとテストが落ちる | `render_task.cpp:112-119`、`tests/repo/test_firmware_volume.py:45-55` |

### 2.4 Wi-Fi と gateway

| 事実 | 場所 |
| --- | --- |
| 接続先は Kconfig の `GROKWATCH_WIFI_SSID` / `_PASSWORD` の 1 件だけ。既定値は空。ローカル値は Git 管理外の `sdkconfig.local.defaults` | `firmware/main/Kconfig.projbuild:3-9`、`firmware/main/config_store.cpp:6-14`、`firmware/CMakeLists.txt:3-8` |
| `Config::ready()` は SSID、ホスト、ポート、32 文字以上のトークンを要求する | `grokwatch/config.hpp:15-17` |
| Wi-Fi は `nvs_enable = false`、`WIFI_STORAGE_RAM`。パスワードがあれば `WIFI_AUTH_WPA2_PSK` 以上を要求 | `net_task.cpp:88-108`（`:94`、`:96`、`:104`） |
| Wi-Fi と PHY の NVS 保存が有効ならビルドを止める | `net_task.cpp:24-26`、`firmware/sdkconfig.defaults:10-11` |
| 起動時の診断スキャンは同期（blocking）で、AP 記録 20 件を静的配列に置く。SSID はログに出さない | `net_task.cpp:58-86`、`tests/repo/test_stack_frames.py:134` |
| IP を失うと 20 秒待ってから再接続、失敗はバックオフ | `net_task.cpp:308-326` |
| Wi-Fi が落ちると `LinkSupervisor` が WebSocket を閉じ、IP が戻ると接続し直して `hello` から始める | `net_task.cpp:308-316`、`docs/PHASE3_SPEC.md` §4.6、E4 |
| gateway のホストは Kconfig 固定。別の LAN に切り替えると、その LAN から gateway に届かない限り会話できない | `Kconfig.projbuild:11-13`、`docs/PHASE3_SPEC.md` §4.10 |
| ログに SSID、パスワード、トークン、ホスト、ポート、アドレスを出さないことをテストが守る | `tests/repo/test_firmware_config.py:46-60` |
| `diag` と `volume` のログ書式は許可リストで固定 | `tests/repo/test_firmware_config.py:63-81` |

### 2.5 NVS とフラッシュ

| 事実 | 場所 |
| --- | --- |
| 今のファームは NVS を一切使わない。L10 の検査は `nvs_\w+(`、`*flash_*erase*(`、`(esp_partition|spi_flash|esp_flash)_(erase|write)*(` を `firmware/main` と `components` で禁止 | `docs/PHASE3_SPEC.md` §4.10、L10、`tests/repo/test_firmware_config.py:37-43` |
| 実機は元のパーティション表（nvs 0x9000 16 KiB、otadata、ota_0、ota_1、storage、coredump）のまま ota_1 で動く。NVS の中身、暗号化の有無、版は分かっていない | 依頼文、音量の仕様（[Phase 3〜4 仕様](PHASE3_SPEC.md) の音量の節） |
| リポジトリの `partitions.csv`（nvs 24 KiB、factory 4 MB）はビルド用で、実機と違う | `firmware/partitions.csv:2-4`、`scripts/check_firmware_build.py:18-23`、`docs/TEST_REPORT.md:43-44` |
| `nvs_flash_init` の中で書き込み・消去が起こり得る。有効なページが 1 枚もなければ新しいページを有効にする（書く）。電源断で残った重複項目を消す。FREEING のページがあれば新ページへ写して元を消去する。空きページがなければ `ESP_ERR_NVS_NO_FREE_PAGES` | `esp-idf-v5.5.4/components/nvs_flash/src/nvs_pagemanager.cpp:47-49`、`:59-93`、`:95-128`、`:130-133` |
| ヘッダが「未使用」なのに中身が 0xFF でないページ、ヘッダの CRC が合わないページは CORRUPT になる。CORRUPT のページは次に有効化されるときに**消去される** | `nvs_page.cpp:44-79`、`nvs_pagemanager.cpp:205-216` |
| ページヘッダは 32 B: 状態 4 B、通し番号 4 B、版 1 B、予約 19 B（0xFF）、CRC 4 B。CRC は通し番号から予約まで 24 B を `esp_rom_crc32_le(0xFFFFFFFF, …)` で計算（関数の中で反転するので、実質は初期値 0、最後に反転） | `nvs_page.hpp:162-166`、`nvs_page.cpp:20-25`、`esp_rom/linux/esp_rom_crc.c:166-174` |
| 状態の値: 未使用 0xFFFFFFFF、ACTIVE 0xFFFFFFFE、FULL 0xFFFFFFFC、FREEING 0xFFFFFFF8、CORRUPT 0xFFFFFFF0。版は 0xFE。1 ページ 4,096 B、項目 126 個 | `nvs_flash/private_include/nvs_constants.h:13-54` |
| 版の値が 0xFE より小さいページがあると `ESP_ERR_NVS_NEW_VERSION_FOUND` | `nvs_page.cpp:74-75` |
| 実行中のアプリのパーティションへの書き込みは「危険な書き込み」として止まる（`CONFIG_SPI_FLASH_DANGEROUS_WRITE_ABORTS=y`。値はローカル生成の `firmware/sdkconfig:2132`） | `esp_partition/partition_target.c:222-234` |
| M5GFX 0.2.30 はボード判定のキャッシュを NVS に読み書きする。今はビルド時のコピーでその部分を外している（NVS を初期化すると、外していなければ書き込む） | `firmware/CMakeLists.txt:14-56`、`m5stack__m5gfx/src/M5GFX.cpp:1039-1042`、`:1109-1112` |
| M5Unified の IMU 補正も NVS に書く。今は `internal_imu = false` | `m5stack__m5unified/src/utility/IMU_Class.cpp:328-342`、`firmware/main/board.cpp:12` |
| IDF には NVS の吸い出しを読むツールがある | `esp-idf-v5.5.4/components/nvs_flash/nvs_partition_tool/nvs_tool.py` |
| main タスクのスタックは 3,584 B（ローカル生成の `firmware/sdkconfig:1330`） | — |

### 2.6 スタック・ビルド・版

| 事実 | 場所 |
| --- | --- |
| タスクと枠: buttons 3,072、render 6,144、touch 4,096、audio 6,144、net 12,288 B | `firmware/main/app_main.cpp:27-31` |
| 検査器は 5 タスクの入口から `gwapp::` と `grokwatch::` の直接呼び出しだけをたどり、各関数枠 2,048 B 以下、余裕（net 3,072、audio 3,072、render 3,072、buttons 2,048、touch 3,072 B）を足してタスク枠に収まるかを見る。間接呼び出し、ライブラリ内部、event タスクは見ない | `scripts/check_stack_frames.py:18-26`、`:55-61`、`docs/PHASE3_SPEC.md`「タスクのスタック予算」 |
| 前回の見積もり: net 5,648、render 4,208、buttons 2,192 B | `docs/PHASE3_SPEC.md` 同節の表 |
| アプリは約 1.2 MB。実機の ota_1 は 5,177,344 B、リポジトリの factory は 4 MB | `docs/TEST_REPORT.md:42-44`、`:120` |
| 内部 DRAM の静的空きは 127,573 B（修正後の測定） | `docs/TEST_REPORT.md:90` |
| 版番号は `release_version.py` が firmware/CMakeLists.txt、gateway/pyproject.toml、bridge/pyproject.toml の一致を見る | `scripts/release_version.py:13-17`、`firmware/CMakeLists.txt:10` |
| "1.2.0" を持つ他の場所: `uv.lock:323-336`（gateway と bridge の版。CI は `uv run --locked`）、`gateway/src/grokwatch_gateway/__main__.py:100`（`/healthz` の version）、`gateway/tests/test_realtime.py:294`、`gateway/tests/test_reply.py:302`、`gateway/tests/test_wake.py:299`、`tests/repo/test_realtime_setup.py:279-286`（補助コマンドの版 = release）と `:297-300`、`tools/grokwatch-context/Info.plist:10`、`:12`、`tools/grokwatch-context/main.swift:11`、`README.md:5` | 各行 |
| 素材の形式許可リストは PNG を拒む。`screenshots/` は `.gitignore` 済み。CI は成果物をアップロードしない | `tests/repo/test_assets.py:6-16`、`.gitignore`、`tests/repo/test_workflows.py:23` |
| core のヘッダは標準ライブラリ（algorithm array charconv cmath cstddef cstdint limits optional random string string_view utility variant vector）と `grokwatch/` だけ | `firmware/host_test/check_core_includes.cmake:7` |

## 3. 決めたこと

### 3.1 開き方と閉じ方

| 項目 | 決定 | 理由 |
| --- | --- | --- |
| 開く | **A と B を両方押したまま 1,000 ms**。両方が安定（各 3 サンプル）した時点から数える | 両押しは今「無効」で、どの操作とも重ならない。タッチ（tap = 瞬き・視線、長押し = 会話、drag = 視線）と電源ボタン（書き込みモード）には触れない。1,000 ms は誤操作を防ぎつつ待たされない長さ（実機で見直す） |
| 和音の最初の 1 段 | 先に押したボタンで 1 段変わった後、**300 ms 以内**にもう一方が押され、そのまま開いたときは、音量を押す前の段に戻す。開かずに離したときは今と同じ（戻さない） | 2 つを完全に同時に押すのは難しく、開くたびに音量が 1 段ずれるのを防ぐ。開かなかった場合の動きは変えない |
| 開ける状態 | Idle、Disconnected、Error のとき。Listening、Thinking、Speaking では和音を無視する（音量操作も今と同じく止まる） | 会話中に画面を隠すと状態が見えなくなる。取り消しのための新しい送信（プロトコル変更）を作らずに済む。会話中の音量はボタンで今どおり変えられる |
| 閉じる | ①メニューの「Back」をタップ ②同じ和音（両押し 1,000 ms）③**最後の操作（ボタンかタッチ）から 30,000 ms** で自動で閉じる | 自動で閉じないと、アバターに戻らず会話できないままになる |
| 自動で閉じない間 | Wi-Fi の切り替え中（§3.8）は数えない。結果表示が消えてから数え直す | 接続を待つ間に閉じると結果が分からない |
| 閉じたあと | 和音で閉じたときは両方を離すまでボタンは何もしない（今の `Locked` と同じ） | 閉じた直後に音量が動かないように |

設定を開いている間の扱い:

| 対象 | 扱い |
| --- | --- |
| 画面の長押し | 会話を始めない。設定画面への入力としても使わない（無視） |
| tap | 設定画面の操作だけに使う。アバターの瞬き・視線には渡さない |
| drag | 無視 |
| 「Hi Grok」 | 収音を止める。`wakeListening` の条件に「設定が閉じている」を足す。止めたときは今と同じく区間と判定待ちを捨てる（遅れて届いた `wake` は無視される） |
| 再生中の音声 | 起こらない（Speaking では開かない）。開いている間に gateway から音声は来ない（端末が会話を始めないため） |
| 接続 | 開いていても Wi-Fi と WebSocket の維持（ping、再接続）は続ける |
| アバター | 描かない。状態機械と瞬き・漂いの計時は裏で進める（閉じたら続きから描く） |

### 3.2 画面の中の操作

ボタンは「移動と値の増減」、タッチ（tap）は「選んで決める」に分ける。どのページもボタンだけでは決定できないが、tap 1 回で決まる。

| ページ | A（上げる / 黄） | B（下げる / 青） | tap |
| --- | --- | --- | --- |
| メニュー | 1 つ上の項目へ | 1 つ下の項目へ（端で止まる。折り返さない） | 中央の項目: 開く。上下の項目: そこへ移動 |
| Volume | 1 段上げる（今と同じ加速） | 1 段下げる | 「−」「+」: 1 段。「Back」: メニューへ |
| Brightness | 1 段明るく | 1 段暗く（加速あり、端で止まる） | 「−」「+」: 1 段。「Back」: メニューへ |
| Wi-Fi | 1 つ上の行へ | 1 つ下の行へ | 行: 確認画面へ（今の接続先の行は何もしない）。「Back」: メニューへ |
| Wi-Fi 確認 | — | — | 「Connect」: 切り替え開始。「Cancel」: Wi-Fi へ |
| 切り替え中 | — | — | 何もしない |
| 結果 | — | — | 「OK」: Wi-Fi へ（5,000 ms で自動で Wi-Fi へ） |
| Version | — | — | 「Back」: メニューへ |

- 値は変えた瞬間に効く（音量はスピーカーと顔の大きさ、明るさは画面）。「保存」ボタンはない（保存は §3.5 の自動保存）。
- タップの当たり判定は、描画と同じ core の配置データ（§3.9）から決める。当たり領域は見た目より外側に 8 px 広げる。
- 音量の確認音は鳴らさない（今と同じ）。

### 3.3 文言と文字

- **英語**にする。M5GFX 内蔵の FreeSans / FreeSansBold（ASCII 0x20〜0x7E、BSD ライセンス同梱）を使う。
  - 日本語フォントは 24 px で 278,669 B、28 px で 335,355 B 増え、IPA フォントのライセンス確認が増える（[LESSONS](../LESSONS.md) の素材の権利）。項目名は短い英単語で足り、増やす価値が小さいため見送る。
- 文字の大きさ:

| 用途 | フォント | 行の高さ |
| --- | --- | --- |
| 選んでいる項目、SSID（選択中）、ボタン名 | FreeSansBold18pt7b | 42 px |
| 前後の項目、SSID（非選択） | FreeSans18pt7b | 42 px |
| 見出し、補足（Saving: on など） | FreeSans12pt7b | 29 px |
| 数値（音量の段、明るさの段、版番号） | FreeSansBold24pt7b | 56 px |

最小は 12pt（29 px）。9pt は使わない。実際の見やすさ（mm）は実機で確かめる。

- 文言（すべて固定）: `Settings`、`Volume`、`Brightness`、`Wi-Fi`、`Version`、`Back`、`Connect`、`Cancel`、`Switch to`、`Connecting...`、`Attempt 1/2`、`Connected`、`Couldn't connect`、`Back to`、`OK`、`Not seen`、`Scanning...`、`Saving: on`、`Saving: off`。
- 配置は丸い画面（中心 233,233）の内側、**半径 225 px の円**に文字と当たり領域の外接矩形がすべて収まること（core のテストで守る）。

### 3.4 メニュー項目と画面

項目は 5 つ、この順: `Volume`、`Brightness`、`Wi-Fi`、`Version`、`Back`。開いたときは `Volume` を選んだ状態。

| ページ | 配置（y は中心の座標） |
| --- | --- |
| メニュー | 見出し `Settings`（12pt、灰 #A0A0A0）y=80。前の項目 y=163（18pt、灰）、選択中 y=233（Bold 18pt、白。幅 300・高さ 64・角丸 32 の帯 #1E3A5F の上）、次の項目 y=303（18pt、灰）。補足 `Tap to open`（12pt、灰）y=392 |
| Volume | 見出し y=90。数値（段 0〜51）y=233。外周に 270° のゲージ（半径 205〜219、135° から時計回り、背景 #303030、値の分を #22C7FF）。「−」「+」は半径 36 の円、中心 (123,330) と (343,330)。`Back` の帯 y=405 |
| Brightness | Volume と同じ形。数値は段 1〜8、ゲージは 8 区切り、色 #FFD54A |
| Wi-Fi | 見出し y=80。保存済みネットワークの行（最大 3 行）を y=163、233、303。各行: 今の接続先の印（白い点、半径 6）、SSID、右端に電波の棒 4 本（または `Not seen`）。選択中の行に帯。補足（12pt）y=372: 接続状態 `Gateway: online` / `Gateway: offline`。`Back` y=420 |
| Wi-Fi 確認 | `Switch to`（12pt）y=150、SSID（Bold 18pt）y=210、`Connect`（x=150）と `Cancel`（x=316）の帯（幅 130・高さ 60）y=310 |
| 切り替え中 | `Connecting...` y=170、SSID y=230、`Attempt 1/2` と残り秒（12pt）y=290。外周に Thinking と同じ回転する弧（#B07CFF、100°、1 周 1,000 ms） |
| 結果 | 成功: `Connected`（#3DDC84）と SSID。失敗: `Couldn't connect`（#FFB000）、`Back to`、元の SSID。`OK` y=390 |
| Version | `GrokWatch` y=170、`v1.3.0`（Bold 24pt、`esp_app_get_description()->version` に `v` を付ける）y=235、`Saving: on` / `Saving: off`（12pt）y=310、`Back` y=400 |

背景は黒、文字は白。アドレス、MAC、ホスト名、トークン、パスワードは**どのページにも出さない**。

### 3.5 明るさ

| 項目 | 値 | 理由 |
| --- | --- | --- |
| 段 | 1〜8 の 8 段 | 丸い画面の少ないタップで端から端へ行ける。音量の 52 段ほど細かくは要らない |
| 値（`setBrightness` に渡す 0〜255） | 32, 64, 96, 127, 160, 192, 224, 255 | ほぼ等間隔。段 4 を今の実効値 127 にそろえる |
| 既定 | 段 4（127） | 今のファームと同じ明るさ（§2.2。実機の見え方は未確認） |
| 最小 | 段 1（32）。0 は使わない | 0 は panel の最も暗い値で、見えなくなると設定画面も見えず戻せない。32 で見えるかは実機で確かめ、暗すぎたら最小を上げる（段の数は変えない） |
| 設定方法 | `M5.Display.setBrightness(value)`（`LGFXBase.hpp:1460`。CO5300 にコマンド 0x51 を送る `Panel_AMOLED.inl:174-184`） | M5GFX の公開 API |
| 呼ぶ場所 | **render タスクだけ**。フレームの間で、適用済みの値と違うときだけ呼ぶ（audio の音量と同じ形） | 同じ QSPI バスへ描画とコマンドを別タスクから出さない |
| 起動時 | `initBoard()`（`M5.begin` が 127 を入れる）のあと、保存値を読んだら render の最初のフレームで入れる | M5.begin の中の保存・復元とぶつけない |

core に段→値の表、範囲外の段を 1〜8 に丸める関数を置く。

### 3.6 音量

- 設定画面の Volume は `app.volume`（同じ 52 段）を変える。ボタンでも画面でも同じ値。スピーカーへの反映は今どおり audio タスクだけ、顔の大きさは閉じたあと今どおり音量に従う。
- Volume ページの A/B は今の `VolumeKeys` と同じ反応（初回遅延 400 ms、加速、端で停止）。
- 「−」「+」のタップは 1 段ずつ（加速なし）。
- 設定を閉じているときのボタンの動きは今と同じ（和音だけが増える）。

### 3.7 値の保存（再起動後も残す）

#### 3.7.1 方式の比較

| 案 | 再起動後 | 元のファームのデータへの影響 | 実装量 | 判断 |
| --- | --- | --- | --- | --- |
| 保存しない（今） | 既定に戻る | なし | なし | 不採用。依頼に合わない |
| ota_1（自分のアプリ領域）の余りに独自形式で書く | 残る | なし | 中 | **不可**。実行中のアプリのパーティションへの書き込みは IDF が止める（`partition_target.c:222-234`） |
| 新しいパーティションを足す | 残る | パーティション表（0x8000）の書き換えが要る | 中 | 不採用。実機の表を変える承認と復旧の危険が大きい |
| ota_0（元のファーム）の領域を使う | 残る | 元のファームを壊す | — | 不可 |
| storage パーティション | 残る | 中身と使い道が分かっていない | 中 | 不採用。元のファームのデータの可能性がある |
| gateway に預ける | 接続後に戻る | なし | 大（プロトコルと gateway） | 不採用。Wi-Fi の選択は接続前に要る。gateway が止まっていると音量・明るさが既定のまま |
| RTC メモリ | 電源を切ると消える | なし | 小 | 不採用 |
| **元の nvs パーティションに自分の名前空間で 4 バイト** | 残る | 自分の名前空間の項目が増える。ページの整理（GC）で元の項目が別ページへ写ることがある（中身は保たれる） | 中 | **採用**。ただし §3.7.2 の事前検査に通ったときだけ使う |

#### 3.7.2 NVS を壊さない手順

1. **初期化の順番**: `initBoard()` の後、タスクを作る前に `app_main` の中で行う（main タスク 3,584 B。IDF の Wi-Fi の例も同じ場所で NVS を初期化する）。M5GFX のボード判定キャッシュを外すパッチ（`firmware/CMakeLists.txt:14-56`）と `internal_imu = false` は残す。外すと M5GFX と M5Unified が NVS に書く。
2. **事前検査**。データ型 `nvs_keys` のパーティションがある、フラッシュ暗号化が有効、対象パーティションの `encrypted` が真のいずれかなら、対象を読む前に保存を無効にする。ほかの場合は `esp_partition_read` で 512 B ずつ読み、core で 1 ページ（4,096 B）ごとに判定する。次の場合も NVS を初期化せず、保存を無効にする。
   - `nvs` パーティションが見つからない、大きさが 4,096 の倍数でない、3 ページ未満
   - ヘッダが未使用（0xFFFFFFFF）なのに、ページの中に 0xFF でないバイトがある（IDF は CORRUPT とみなし、後で消去する）
   - ページヘッダの CRC が合わない
   - ACTIVE・FULL ページで書き込み済み項目のヘッダ CRC、または項目が占めるスロットの範囲・状態が検査に合わない。文字列や blob の継続スロットはヘッダ CRC の対象外
   - 状態が ACTIVE・FULL 以外（FREEING、CORRUPT、その他。FREEING は初期化の中で消去を伴う復旧が走る）
   - 版が 0xFE 以外（新しい版は初期化が失敗する。古い版 0xFF は形式変換の書き込みがあり得るので使わない）
   - 完全に空のページが 2 枚未満（空きがないと初期化が失敗し、1 枚だと書くたびに整理が走る）
3. **初期化**: 検査に通ったら `nvs_flash_init_partition("nvs")` を 1 回だけ呼ぶ。戻り値が `ESP_OK` 以外なら、**どんなエラーでも消去しない**。保存なしで既定値のまま動く（IDF の例にある「`NO_FREE_PAGES` なら erase して再初期化」は書かない）。
4. **読み出し**: `nvs_open("grokwatch", NVS_READONLY)` → `nvs_get_u32("settings")` → `nvs_close`。名前空間がない・キーがない・型違いは既定値（このとき何も書かない。読み取り専用で開くので名前空間も作らない）。
5. **書き込み**: net タスクだけが行う。`nvs_open("grokwatch", NVS_READWRITE)` → `nvs_set_u32("settings", v)` → `nvs_commit` → `nvs_close`。どれかが失敗したら、その起動中は保存をやめる（ログ 1 行。消去・再初期化はしない）。
6. 使う NVS 関数は `nvs_flash_init_partition`、`nvs_open`、`nvs_get_u32`、`nvs_set_u32`、`nvs_commit`、`nvs_close`。事前検査には `esp_partition_find_first`、`esp_partition_read`、`esp_flash_encryption_enabled` を使う。呼び出しは `firmware/main/settings_store.cpp` に置く。
7. Kconfig `GROKWATCH_SETTINGS_SAVE`（bool、既定 y）。n のときは NVS の関数を 1 つも呼ばないビルドになる（`Saving: off`）。

保存状態のログは `settings store=%s`。値は `ready`、`disabled`、`no_partition`、`encrypted`、`precheck`、`init_failed`、`open_failed`、`write_failed`。Version ページに `Saving: on/off` を出す。

#### 3.7.3 保存する値

キー `settings`（u32、名前空間 `grokwatch`）に 4 つを詰める。

| ビット | 内容 | 範囲 | 範囲外のとき |
| --- | --- | --- | --- |
| 0〜7 | 形式の版 | 1 | 1 以外なら全部既定 |
| 8〜15 | 音量の段 | 0〜51 | 26 |
| 16〜23 | 明るさの段 | 1〜8 | 4 |
| 24〜31 | Wi-Fi の番号 | 1〜3 | 1 |

Wi-Fi の番号が空のスロット（SSID が空）を指していたら 1 番を使う（保存値は書き換えない）。u32 にするのは、NVS の 1 項目（32 B）で済み、blob（索引 + データで 2 項目以上）より書く量が少ないため。

**パスワードは NVS に保存しない**（`nvs_set_str`、`nvs_set_blob` は使わない。テストで禁止）。パスワードは今どおりファームの中（Kconfig）にだけある。

#### 3.7.4 いつ書くか

core の `SaveScheduler` が決める。

| 規則 | 値 |
| --- | --- |
| 最後の変更から | 5,000 ms 変化がなければ 1 回書く（ボタンを押し続けている間・連打の間は書かない） |
| 同じ値 | 最後に書いた（または起動時に読んだ）値と同じなら書かない。起動時に既定値を書くこともしない |
| 書き込みの間隔 | 前の書き込みから 60,000 ms 以上 |
| 会話中 | Listening、Thinking、Speaking の間と Wi-Fi 切り替え中は待つ（フラッシュ書き込みでキャッシュが止まる間に収音・再生を乱さない） |
| 1 回の起動での上限 | 100 回。超えたら次の起動まで書かない（ログ 1 行） |
| Wi-Fi の番号 | 切り替えが成功したときだけ値に反映する（失敗して戻した番号は書かない） |
| 保存できないとき | 何もしない |

書き込み回数の考え方: 1 回の書き込みは 32 B の項目 1 つと、古い項目に「消した」印を付けるだけ。1 ページ 126 項目なので、元の項目を含めて最悪 60 回に 1 回ページの整理（1 セクタの消去）が起こるとみる。16 KiB（4 ページ）に分散するので、各セクタはおよそ 240 回の書き込みで 1 回消去される。消去の寿命を 10 万回（一般的なフラッシュの値。この基板の部品では未確認）とすると約 2,400 万回まで書ける。60 秒に 1 回の上限で毎日休まず書いても 1,440 回 / 日で 40 年以上かかる。上限 100 回 / 起動は、不具合で書き続ける事故の歯止め。

#### 3.7.5 書き込み前の確認（実機に書く前。承認の手順に足す）

書き込み前バックアップ（`docs/FLASHING.md`）の nvs 領域（0x9000 から 16 KiB）を切り出し、Mac 上で `nvs_tool.py` で読み、ページの状態・版・空きページ数を非公開の記録に残す。事前検査の結果（`ready` になるはずか）をオーナーに示してから書き込む。中身（キー名と値）は公開物に書かない。

### 3.8 Wi-Fi 接続先

#### 3.8.1 方式の比較

| 案 | 新しいネットワークの追加 | 実装量 | フラッシュ / RAM / スタック（見積もり、未計測） | セキュリティ | 判断 |
| --- | --- | --- | --- | --- | --- |
| A. 周りの SSID を探し、画面のキーボードでパスワードを打つ | 端末だけでできる | 大（丸い画面のキー配置、大文字・記号の切替、編集、伏字） | +10〜20 KB / 小 / render と net に追加 | パスワードが画面に出る。NVS に平文で残る | 不採用。466 px の丸い画面で 10 列のキーは 1 個 30〜40 px で、8〜63 文字の入力は押し間違いが多く現実的でない |
| B. SoftAP と設定用 Web ページ | スマホから入れられる | 中〜大（AP+STA、HTTP サーバ、フォーム、保存） | +40〜60 KB / HTTP サーバのタスク 4 KB と接続ごとのバッファ / 新しいタスクは今の検査器の対象外 | AP のパスワードを画面に出す必要。HTTP は平文。NVS に平文 | 次の版の候補 |
| C. gateway 経由で追加 | Mac mini から入れられる | 中（プロトコル、gateway、CLI） | 小 | ws:// は LAN 上で平文。NVS に平文 | 不採用。新しい場所では gateway に届かない（追加したいときに使えない） |
| D. WPS（ルーターのボタン） | ボタンだけでできる | 小〜中 | +20〜40 KB / 小 | WPS の受付中は誰でも入れる。NVS に平文 | 次の版の候補（オーナーのルーターが WPS 対応か未確認） |
| E. BLE でプロビジョニング | アプリから | 大 | +300 KB 以上 / 大 | — | 不採用（LESSONS の BLE 名の衝突も） |
| **F. ビルド時に最大 3 件を登録し、画面で選ぶ** | ビルドし直し（今と同じ手順） | **小** | +1 KB 未満 / 静的 1 KB 未満 / net に小さな関数 | **秘密は今と同じ場所（ファームの中）だけ。NVS に秘密を置かない** | **採用** |

F を採る理由: 依頼の「Wi-Fi 接続先のメニュー」を、新しい秘密の置き場所を作らずに満たせる。公開リポジトリにも NVS にもパスワードが増えない。家の中で使い分ける（親機とつなぎ直し用の中継機、ゲスト用など）場面に足りる。gateway のホストは Kconfig 固定なので、別の場所の Wi-Fi を足しても会話には使えないことが多く（§2.4）、端末だけでの追加は今の構成では効果が小さい。

#### 3.8.2 保存済みネットワーク

- Kconfig: 既存の `GROKWATCH_WIFI_SSID` / `GROKWATCH_WIFI_PASSWORD` を 1 番。`GROKWATCH_WIFI2_SSID` / `_PASSWORD`、`GROKWATCH_WIFI3_SSID` / `_PASSWORD` を足す（既定は空）。値は今どおり `sdkconfig.local.defaults` にだけ書く。
- 1 番は今どおり必須（`Config::ready()` は変えない）。2・3 番は空なら一覧に出さない。
- Gateway への接続許可はスロットごとの bool で指定する。`GROKWATCH_WIFI_GATEWAY` の既定は `y`、`GROKWATCH_WIFI2_GATEWAY` と `GROKWATCH_WIFI3_GATEWAY` の既定は `n`。
- 起動時は保存した番号（なければ 1 番）につなぐ。つながらなくても他の番号へ自動では移らない（今の「1 件に再接続し続ける」動きを変えない）。

#### 3.8.3 一覧の並べ方と表示

- 並びは**番号順（1、2、3）で固定**。電波の強さで並べ替えない（スキャン結果が届いた瞬間に行が動き、押し間違えるのを防ぐ）。
- Wi-Fi ページを開いたとき、非同期スキャン（`esp_wifi_scan_start(nullptr, false)`、終わりは `WIFI_EVENT_SCAN_DONE` の印を event ハンドラが立てるだけ）を始め、開いている間は 15,000 ms ごとに繰り返す。切り替え中はスキャンしない。結果は既存の静的 AP 記録配列（20 件）を使い回す。届くまで右端は `Scanning...`。
- 電波の棒（同じ SSID が複数あれば最も強い値）: −55 dBm 以上 4 本、−65 以上 3 本、−75 以上 2 本、それ未満 1 本。スキャンに無ければ `Not seen`（隠し SSID もこうなるが、選んで接続はできる）。
- SSID の表示:
  - 0x20〜0x7E 以外のバイトは、UTF-8 の 1 文字（続きのバイトを含む）ごとに `?` 1 つに置き換える。制御文字も `?`。
  - 幅は 220 px まで。超えたら末尾を `...`（ピリオド 3 つ。フォントに「…」がない）にして収まるところまで切る。
  - 幅は core に持つ FreeSans18pt7b / FreeSansBold18pt7b の文字送り表（0x20〜0x7E の 95 文字）で測る。表が M5GFX の `textWidth` と一致することをスクリーンショットのツールで確かめる（§3.9）。
- パスワードはどこにも表示しない。

#### 3.8.4 切り替えと失敗時の戻し

core の `WifiSwitch`（状態機械）が決め、net タスクが ESP-IDF を呼ぶ。

| 段階 | 動き |
| --- | --- |
| 開始 | 確認画面で `Connect`。今の番号 p を覚え、WebSocket を閉じる。その後 `esp_wifi_disconnect` → `esp_wifi_set_config`（新しい番号 k）→ `esp_wifi_connect`。1 回目の試行、期限は開始から 15,000 ms |
| 2 回目 | 15,000 ms までに IP が取れなければ、もう一度 `disconnect` → `connect`。期限は開始から 30,000 ms |
| 成功 | 開始後に新しく `IP_EVENT_STA_GOT_IP` が来たら成功（IP の「取得回数」を event で数え、開始時の値より増えたかで見る。切断前の古い IP の印では判定しない）。結果画面 `Connected`。番号 k を保存の対象にする |
| 失敗 | 30,000 ms で取れなければ `disconnect` → `set_config`（元の p）→ `connect`。結果画面 `Couldn't connect / Back to <元の SSID>`。番号は p のまま |
| 戻した後 | 元の接続にも失敗したら、今の再接続（20 秒、バックオフ）に任せる。何度でも試す |
| 切り替え中の既存処理 | `pollWifi` の再接続（`esp_wifi_disconnect` / `connect`）は止める。Wi-Fi の上下は今どおり `LinkSupervisor` に伝える |
| 今の接続先を選んだ | 何もしない |
| 切り替え中の新しい要求 | 受け付けない |
| 切り替え中に設定を閉じた | 切り替えは最後まで続く（成功・戻しとも）。結果はログだけ |
| 画面 | 切り替え中は残り秒と `Attempt 1/2`。結果は 5,000 ms 表示して Wi-Fi ページへ |

- 成功の判定は「IP が取れたこと」まで。gateway に届くかは見ない（gateway が一時的に止まっているだけで Wi-Fi まで戻すのを避ける）。gateway につながったかは Wi-Fi ページの `Gateway: online/offline` で分かる。
- 切り替えの開始時に `LinkSupervisor` が WebSocket を閉じ、アバターは Disconnected になる。許可済みスロットで IP を取得し、実際の接続先の SSID がそのスロットと一致することを確認してから WebSocket を開く。許可のないスロットでは Disconnected のまま待機し、Wi-Fi ページに `Gateway: offline` と表示する。
- 失敗の理由（パスワード違いなど）は画面に分けて出さない。理由コードはログ（今の `diag wifi: disconnected reason=%d`）にだけ出る。
- ログ: `wifi switch: start slot=%u`、`wifi switch: ok slot=%u`、`wifi switch: reverted slot=%u`（番号だけ。SSID は出さない）。

### 3.9 スクリーンショット（実機に書かずに PNG を残す）

1. core が設定画面を**純粋なデータ**（`SettingsScene`: 塗り円、角丸矩形、円弧、文字列〔フォント・位置・揃え・色〕、当たり領域の並び）として出す。呼び出し側が渡す静的な領域に書く（render のスタックに置かない）。
2. ファームの render は、そのデータを M5GFX で描く（`firmware/main/scene_draw.hpp`）。タップの当たり判定も同じデータから決める。
3. ホストのツール `tools/settings_snapshot/`（C++17、CMake、外部ライブラリなし）は、同じ `SettingsScene` を自前の簡易ラスタライザ（矩形・角丸・円・弧と、M5GFX の GFXFF フォント表を読む文字描画）で 466×466 の PNG にし、`screenshots/settings/` に 14 枚を書く。円の外側は暗い灰色で塗り、見える範囲を示す。
4. 場面: メニュー（選択 5 通り）、Volume（26）、Brightness（4）、Wi-Fi（3 行: 今の接続先 `ExampleNet`、見えない `ExampleGuest`、切り詰める長い架空 SSID）、確認、切り替え中、成功、失敗、Version（Saving: on / off）。値はすべて架空。
5. core の文字送り表が GFXFF 表の `xAdvance` と 95 文字すべてで一致することをホストテストで確かめる。
6. PNG はコミットしない（`screenshots/` は無視済み）。CI でも作らない（M5GFX のフォント表が CI のホストジョブにないため）。

### 3.10 core に置く純粋なロジック

core は ESP-IDF・M5Unified・M5GFX を include しない（`check_core_includes` で守る）。

| モジュール（新規） | 中身 |
| --- | --- |
| `settings_keys` | 和音の判定（1,000 ms）、最初の 1 段の取り消し（300 ms）、ページごとの A/B の振り分け（音量の加速は `VolumeKeys` と同じ規則を使う） |
| `settings_menu` | ページと選択の状態機械、開けるかどうか（会話の状態）、自動で閉じる時間、tap の当たり判定からの遷移、long press と drag の無視、`wakeAllowed(linkReady, wakeEnabled, state, settingsOpen)` |
| `brightness` | 段→値の表、丸め、既定 |
| `settings_store` | u32 の詰め方・取り出し方と範囲検査、`SaveScheduler` |
| `nvs_precheck` | ページヘッダの判定、CRC32（IDF と同じ計算）、空きページの数え方、最終判定 |
| `wifi_switch` | `WifiSwitch` の状態機械、保存済み一覧の行の作り方、電波の棒、SSID の置き換えと切り詰め |
| `settings_scene` | 各ページの配置データ、文字送り表（`font_metrics`） |

既存の `VolumeKeys` と `test_volume_keys` は振る舞いを変えない。

### 3.11 タスクとスタック

| 対象 | 変更 | 理由 |
| --- | --- | --- |
| main（`app_main`） | NVS の事前検査・初期化・読み出し。終わりに `diag stack free main=%u` を 1 回出す | 検査器の対象外なので実機で残量を見る |
| buttons | 枠 3,072 → **4,096 B** | 和音と設定の振り分けで `grokwatch::` の関数が増える（前回 2,192 / 3,072 B） |
| render | 枠 6,144 → **8,192 B**、余裕 3,072 → **4,096 B** | 文字描画（GFX フォント）の連鎖を見込む。`SettingsScene` は静的領域 |
| net | 枠は 12,288 B のまま、余裕 3,072 → **4,096 B** | NVS 書き込み（`nvs_set_u32` から `esp_flash_write` まで）とスキャンの連鎖を見込む（前回 5,648 B） |
| touch、audio | 変えない | — |
| Wi-Fi の event ハンドラ（sys_evt タスク 2,304 B） | 印（atomic）を立てるだけ。スキャン結果は net タスクで読む | event タスクは検査器の対象外 |

タスク枠の合計は 31,744 → 34,816 B（buttons +1,024、render +2,048 で +3,072 B）。内部 DRAM の静的空き 127,573 B（§2.6）に対して小さい。新しい静的領域（スキャン結果の変換 20 件、`SettingsScene`、NVS 検査の 512 B バッファ）は合わせて 6 KB 未満の見込み。

### 3.12 版番号

v1.3.0。gateway と bridge のコードは変えず、版番号だけそろえる。

| ファイル | 変更 |
| --- | --- |
| `firmware/CMakeLists.txt:10` | `PROJECT_VER "1.3.0"` |
| `gateway/pyproject.toml:3`、`bridge/pyproject.toml:3` | `1.3.0` |
| `uv.lock:325`、`:336` | `uv lock` で更新（CI は `--locked`） |
| `gateway/src/grokwatch_gateway/__main__.py:100` | `/healthz` の version を `1.3.0` |
| `gateway/tests/test_realtime.py:294`、`test_reply.py:302`、`test_wake.py:299` | 期待値 `1.3.0` |
| `tests/repo/test_realtime_setup.py:297-300` | テスト名と期待値を `1_3_0` / `1.3.0` |
| `tools/grokwatch-context/Info.plist:10`、`:12`、`main.swift:11` | `1.3.0`（`test_realtime_setup.py:279-286` が release との一致を見る） |
| `README.md:5` | v1.3.0 の一行と仕様へのリンク |

## 4. 変更するファイル

| ファイル | 内容 |
| --- | --- |
| `firmware/components/grokwatch_core/include/grokwatch/{settings_keys,settings_menu,brightness,settings_store,nvs_precheck,wifi_switch,settings_scene,font_metrics}.hpp` と `src/*.cpp`（新規） | §3.10 |
| `firmware/components/grokwatch_core/CMakeLists.txt` | 新しい src を足す |
| `firmware/components/grokwatch_core/include/grokwatch/config.hpp` | 保存済みネットワーク 3 件（1 件目は今の `ssid` / `password`） |
| `firmware/host_test/test_{settings_keys,settings_menu,brightness,settings_store,nvs_precheck,wifi_switch,settings_scene}.cpp`（新規） | §5 |
| `firmware/main/settings_store.{hpp,cpp}`（新規） | 事前検査、NVS の初期化・読み出し・書き込み。NVS を呼ぶ唯一の場所 |
| `firmware/main/scene_draw.hpp`（新規） | `SettingsScene` を M5GFX で描く（ファームとツールで共用） |
| `firmware/main/app.hpp` | 設定の状態、明るさの段、保存可否、切り替えの状態 |
| `firmware/main/app_main.cpp` | 読み出しの呼び出し、buttons 4,096 / render 8,192 B、main の残量ログ |
| `firmware/main/button_task.cpp` | 和音と振り分け（gesture と M5.Speaker には触れないまま） |
| `firmware/main/net_task.cpp` | gesture の振り分け、ウェイク条件、非同期スキャン、`WifiSwitch` の実行、`SaveScheduler` と書き込み、新しいログ |
| `firmware/main/render_task.cpp` | 開いているときは `drawScene`。明るさの適用 |
| `firmware/main/config_store.cpp`、`Kconfig.projbuild` | Wi-Fi 2・3 番、`GROKWATCH_SETTINGS_SAVE` |
| `firmware/main/CMakeLists.txt` | `settings_store.cpp`、`PRIV_REQUIRES` に `nvs_flash`、`esp_partition` |
| `tools/settings_snapshot/{CMakeLists.txt,main.cpp}`（新規） | §3.9 |
| `scripts/check_stack_frames.py` | 余裕: net 4,096、render 4,096 B |
| `tests/repo/test_firmware_config.py` | L10 の書き換え（§5 の G10）、`REQUIRED_STRINGS` に WIFI2/3、ログ書式の許可リストに新しい書式 |
| `tests/repo/test_firmware_settings.py`（新規） | 構造の検査（§5） |
| `tests/repo/test_stack_frames.py` | 余裕の値の変更に合わせる（あれば） |
| `.github/workflows/ci.yml` | 変えない（スクリーンショットは手元だけ。§3.9） |
| 版番号の各ファイル | §3.12 |
| `docs/V1_3_SPEC.md`（新規）、`docs/PHASE3_SPEC.md`（§4.10、§14、L10、スタック予算の表）、`docs/FLASHING.md`（「NVS を使わない」の記述と §3.7.5 の確認）、`docs/SETUP.md`（Wi-Fi 2・3 番の書き方。値は架空）、`docs/PROGRESS.md`、`docs/TEST_REPORT.md` | 文書 |

変えないもの: `firmware/partitions.csv`、`scripts/check_firmware_build.py`、`sdkconfig.defaults` の Wi-Fi / PHY の NVS 無効、M5GFX のパッチ、gateway・bridge のコード、プロトコル。

## 5. GREEN when

確かめ方の印: [host] `ctest` のテスト名、[repo] `pytest tests/repo` のテスト名、[CI] ビルドや検査のジョブ、[目視] PNG や差分を人が見る、[実機] Phase 5 で承認を得てから。

| # | GREEN when | 確かめ方 |
| --- | --- | --- |
| G1 | A と B が両方安定してから 1,000 ms で開き、999 ms では開かない。開いている間の同じ操作で閉じる。閉じたあと両方を離すまでボタンは何もしない | [host] `settings_chord_opens_and_closes` |
| G2 | 先の 1 段から 300 ms 以内にもう一方を押して開いたとき、音量は押す前の段に戻る。301 ms 以上、または開かずに離したときは戻さない | [host] `settings_chord_undoes_first_volume_step` |
| G3 | Idle・Disconnected・Error では開き、Listening・Thinking・Speaking では開かない。設定を閉じている間のボタンの動きは既存の `test_volume_keys` が全部通る | [host] `settings_open_only_outside_conversation`、既存の `test_volume_keys` 全件 |
| G4 | 最後の操作から 30,000 ms で閉じ、29,999 ms では閉じない。切り替え中は数えず、結果が消えてから数え直す | [host] `settings_auto_close` |
| G5 | 5 項目の順、A/B とタップでの移動、端で止まる、各ページへの出入り、Back で閉じる、Wi-Fi の今の接続先の行は何もしない。long press と drag は状態を変えない | [host] `settings_menu_navigation`、`settings_ignores_long_press_and_drag` |
| G6 | 設定が開いていると `wakeAllowed` は false。net タスクは開いている間 gesture をアバターと顔に渡さない | [host] `wake_not_allowed_while_settings_open`、[repo] `test_settings_routes_gestures_away_from_avatar` |
| G7 | 明るさの段 1〜8 が 32, 64, 96, 127, 160, 192, 224, 255。既定は段 4（127）。0 や 9 は 1 と 8 に丸める。`setBrightness` を呼ぶのは render_task.cpp だけ | [host] `brightness_steps`、[repo] `test_brightness_is_applied_by_render_only` |
| G8 | u32 の詰め方が §3.7.3 のとおりで往復で戻る。形式の版が違えば全部既定、各項目の範囲外はその項目だけ既定 | [host] `settings_pack_roundtrip_and_validation` |
| G9 | `SaveScheduler`: 変更後 4,999 ms では書かず 5,000 ms で 1 回。同じ値は書かない。起動直後は書かない。前回から 60,000 ms 未満は待つ。会話中・切り替え中は待つ。101 回目は書かない。保存不可なら何もしない | [host] `save_scheduler_quiet_period_and_same_value`、`save_scheduler_interval_busy_and_cap` |
| G10 | 空のページと有効な ACTIVE・FULL ページを受け入れる。未使用ページの非 0xFF バイト、ページまたは書き込み済み項目のヘッダ CRC 不一致、非対応の状態・版、空き 2 枚未満、全体 3 枚未満を拒む。CRC は IDF 5.5.4 の生成データと照合する | [host] `nvs_precheck_accepts_valid_pages`、`nvs_precheck_rejects_unsafe_pages`、`nvs_header_crc_matches_idf`、`nvs_precheck_requires_plaintext_item_headers` |
| G11 | L10 の NVS 関数は §3.7.2 の 6 個に限定し、`settings_store.cpp` の名前空間 `grokwatch` だけを使う。フラッシュの直接書き込み・消去 API は呼ばない。暗号化を示す 3 条件のいずれかが成立すれば、読み取り・初期化の前に保存を無効にする | [repo] `test_nvs_calls_are_allowlisted`、`test_no_flash_mutation_calls`、`test_settings_store_rejects_encryption_before_nvs_access` |
| G12 | `settings_store.cpp` で事前検査が `nvs_flash_init_partition` より前にあり、`app_main.cpp` で読み出しが `initBoard()` の後・`xTaskCreate` の前にある。M5GFX のパッチ（`M5GFX still contains NVS calls`）、`internal_imu = false`、Wi-Fi / PHY の NVS 無効の `#error` が残っている | [repo] `test_settings_store_order_and_guards` |
| G13 | `WifiSwitch`: 15,000 ms で 2 回目、30,000 ms で元へ戻す、開始後の新しい IP 取得だけを成功とみる（開始前の IP の印では成功にしない）、今の番号は何もしない、切り替え中の要求は無視、成功時だけ番号を保存の対象にする | [host] `wifi_switch_succeeds_on_new_ip`、`wifi_switch_retries_then_reverts`、`wifi_switch_ignores_stale_ip_and_repeats` |
| G14 | 保存済みの行: 番号順、空のスロットは出さない、電波の棒のしきい値（−55 / −65 / −75）、同じ SSID は最大の値、見えないものは `Not seen`。SSID の非 ASCII は 1 文字ごとに `?`、220 px を超えると `...` で収まる（32 バイトの最長 SSID でも） | [host] `saved_network_rows`、`ssid_display_replaces_and_truncates` |
| G15 | 14 の場面すべてで、文字と当たり領域が半径 225 px の円の内側にあり、当たり領域が重ならず、各ページのタップが §3.2 の遷移になる | [host] `settings_scene_fits_round_screen`、`settings_scene_hits_match_actions` |
| G16 | スクリーンショットのツールが 14 枚の 466×466 の PNG を出し、文字送り表が GFXFF 表の `xAdvance` と 95 文字すべてで一致する。PNG を目で見て、切れ・重なり・読めない色がない | [host] 文字送り表のテスト、[手元] ツールの実行、[目視] `screenshots/settings/*.png` |
| G17 | Wi-Fi 2・3 番の SSID・パスワードの既定値は空。Gateway の許可は bool で、既定では 1 番だけ許可する。WebSocket は許可済みスロットの SSID に接続中の場合だけ開始する。ログは許可書式に限り、秘密とアドレスを出さない | [host] `config_limits_gateway_connections_to_enabled_networks`、[repo] `test_wifi_gateway_flags_are_boolean_and_opt_in_for_extra_slots`、`test_websocket_start_requires_gateway_enabled_wifi`、`test_no_secret_defaults`、`test_no_secret_logging`、`test_no_address_logging`、`test_log_formats_allowlisted` |
| G18 | クリーンビルド（追跡ファイルだけを展開した場所、`sdkconfig.local.defaults` なし）が通り、パーティション検査とアプリの大きさ（4 MB 以下）が通る。スタック検査が新しい枠と余裕で合格する | [CI] `firmware-build`（`check_firmware_build.py`、`check_stack_frames.py`） |
| G19 | `release_version.py` が `1.3.0` を返し、`uv run --locked` が通り、gateway の `/healthz` と補助コマンドの版が `1.3.0`。既存のホストテスト（通常・サニタイザ）、pytest（3.11 / 3.13）、秘密検査がすべて通る | [repo] `test_release_version_script_passes_at_1_3_0`、[CI] `host-tests`、`python`、`secrets-pii.yml` |
| G20 | 実機で: 和音で開閉できる。明るさ段 1 でも画面が読める。音量・明るさ・番号が再起動後に戻る（ログ `settings store=ready`）。2 件目へ切り替えて成功し、存在しない SSID では 30 秒以内に元へ戻って会話できる。`diag stack free` の全タスクと main が 1,024 B 以上 | [実機]（§8。結果は TEST_REPORT に自動検証と分けて書く） |

## 6. 既知の制限

- 端末だけでは新しいネットワークを足せない。足すには `sdkconfig.local.defaults` を書いてビルドし直し、書き込む（今と同じ手順。書き込みは承認が要る）。
- 保存済みネットワークは 3 件まで。
- SSID の日本語などは `?` で表示する。同じ見た目の行が並ぶことがある（番号順で区別する）。
- WPA3 だけの AP にはつながらない（今の `WIFI_AUTH_WPA2_PSK` のまま）。
- 切り替えの成功は IP 取得まで。gateway に届かない Wi-Fi に切り替えると会話できないが、設定画面で戻せる。
- 起動時に保存した接続先が見つからなくても、他の番号へは自動で移らない。
- 失敗の理由（パスワード違い、AP が見えない）は画面で分けない。
- NVS の書き込みやページの整理の間（数 ms〜数十 ms）はフラッシュのキャッシュが止まり、描画や Idle の収音が一瞬止まることがある。会話中は書かない。
- ページの整理で、元のファームの NVS の項目が別のページへ写ることがある。内容は保たれるが、バイト単位では書き込み前と変わる。元に戻すときはバックアップから書き戻す（`docs/FLASHING.md`）。
- 事前検査が拒むと保存されない（`Saving: off`）。値は毎回既定から始まる。
- 項目ヘッダの CRC は平文形式の検査に使う。データ本体の検証や、初期化時の項目修復の抑止までは行わない。
- Gateway の許可はビルド時の LAN に対する指定。許可済み LAN で使う平文 WebSocket に接続先の真正性を検証する機能はない。
- 和音で開かなかったとき（1,000 ms 未満で離した）、先に押した 1 段は残る（今と同じ）。
- 自動で閉じる時間（30 秒）、和音の時間（1,000 ms）は画面から変えられない。
- 音量を変えても確認音は鳴らない。
- 明るさの値と見た目の明るさが比例するかは分からない。
- スキャン中は WebSocket の送受信が一時的に遅れることがある（会話中はスキャンしない）。
- タッチは tap だけ。指でなぞってのスクロールはない。
- 表示は英語だけ。

設定画面レビューで残った制限は以下のとおり。

- Wi-Fi 切り替え中に旧接続の IP 取得通知が遅れて届くと、新しい接続先を成功扱いにすることがある。
- 設定を開く操作とウェイクワードの収音が重なると、開いた直後にウェイク用音声が送られることがある。
- 起動直後にボタンで音量を変えると、保存処理の初期値の読み取りと競合し、変更が保存されないことがある。
- 中断したスキャンの完了通知が後続スキャンに重なり、後続の一覧が空になることがある。
- 長い SSID と `Scanning...` は最大で 4 px 重なる。スキャン表示は選択帯の右端からはみ出す。
- Wi-Fi が 1 件だけの場合、追加や切り替えの案内が画面に出ない。
- `Back` を選んでも `Tap to open` と表示する。メニューの未選択行はタップで選択してから開く。Wi-Fi の行は 1 回のタップで確認画面に進む。
- 画面の音量ボタンは 1 タップで 1 段動く。長押しでの連続変更は A/B ボタンで行う。
- 接続失敗の表示は 5 秒で閉じる。
- 音量を下げるボタンの `-` は `+` より小さく見える。
- スタック検査（`scripts/check_stack_frames.py`）は、この版では CI の `firmware-build` で失敗する。`objdump` が関数の入口を読み違え、存在しない内部呼び出し（例 `WifiSwitch::tick -> Network::publishNetworks+0x4`）を報告するためで、コードを変えるたびに場所が移る。新しいタスク枠での使用量はこの検査では測れていない。2026-12-05 に持ち主の判断で既知の制限とした。G18 のスタック検査の項目は満たしていない。実機の余裕は書き込み後に diag の stack free で確かめる。
- 円内の描画テスト 14 場面では、スキャン中、gateway 未接続、残り秒の 3 桁表示、2 回目の接続試行を網羅していない。
- §4 の設定用ホストテストのファイル一覧と、実装の `test_settings.cpp`、`test_settings_fonts.cpp` が一致していない。
- 接続確認画面は 30 秒間操作しないと予告なしに閉じる。

### 実装で仕様から絞った点（v1.3.0）

- スクリーンショットは M5GFX をホストでビルドせず、簡易ラスタライザで描く近似。実機の表示と画素単位では一致しない（アンチエイリアス、色の量子化、パネルの γ は再現しない）。
- スクリーンショットのツールは CI で動かさない。PNG の確認は手元の目視だけ。
- 和音の時間、取り消しの時間、自動で閉じる時間、明るさの表、文字の大きさは仕様の値のまま。実機での見直しはしていない。
- G20（実機の確認）は未実施。

## 7. 範囲外

- 端末での新しいネットワークの追加（画面のキーボード、SoftAP の設定ページ、WPS、gateway 経由、BLE）。次の版の候補は SoftAP の設定ページか WPS（§3.8.1）
- Wi-Fi パスワードの NVS 保存と、保存したネットワークの削除（`nvs_erase_key` が要り、L10 をさらに変えることになる）
- gateway のホスト・ポート・トークンの画面からの変更
- 画面の自動消灯、スリープ、時計表示
- 日本語表示、言語の切り替え
- 音量の確認音、音量のプレビュー再生
- プロトコル、gateway、bridge の機能変更（版番号以外）
- パーティション表の変更、OTA

## 8. 実機でしか確かめられないこと

承認を得てから進める（AGENTS.md の停止条件）。書き込む前に §3.7.5 の確認をする。

- 和音（両押し 1,000 ms）の押しやすさと、先の 1 段の取り消しが自然に感じるか。A/B の物理位置と「上・下」の対応
- 文字の大きさ（12pt 29 px 〜 24pt 56 px）が腕の距離で読めるか。丸い画面の縁で欠けないか
- 明るさの段 1（32）で読めるか、段 8 で眩しすぎないか。M5.begin 後の実際の明るさが 127 相当か
- 実機の nvs（16 KiB）で事前検査が `ready` になるか。`settings store=` のログ
- 再起動・電源の入れ直しの後に音量・明るさ・番号が戻るか。同じ値で書かないこと、書き込みの間隔（ログの回数）
- 元のファームのデータが書き込み後も残っているか（バックアップと書き込み後の吸い出しを `nvs_tool.py` で比べる。結果は非公開）
- NVS 書き込みの間に描画や Idle の収音が目立って止まらないか
- 2 件目のネットワークへの切り替え、存在しない SSID や違うパスワードでの 30 秒以内の戻し、戻した後の gateway への再接続と会話
- Wi-Fi ページのスキャン中に WebSocket が切れないか
- main タスク（NVS 初期化）と buttons・render・net の `diag stack free`（1,024 B 以上）
- 設定を開いている間に「Hi Grok」が反応しないこと、閉じた後に戻ること
- 30 fps を保てるか（文字の描画が増える）
