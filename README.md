# Pico Flash Diagnostics

Raspberry Pi Pico W の外部フラッシュメモリの起動・書き込み異常を段階的に切り分ける診断プロジェクトです。

フラッシュから起動できない Pico W に対して、RP2040 の SRAM 上で診断プログラムを実行し、QSPI 通信、JEDEC ID、ステータスレジスタ、書き込み許可ラッチ、Page Program の動作を確認します。

## 背景と目的

Pico W の Wi-Fi 機能の学習中に、OpenOCD によるフラッシュ書き込みで検証エラーが発生しました。BOOTSEL モードでの UF2 コピーや picotool による書き込みでも起動できず、GDB で確認すると `main()` に到達していませんでした。

同じ UF2 を予備の Pico W にロードすると、書き込み検証に成功し、LED 点滅と USB CDC ログ出力も確認できました。

そこで、ソフトウェアのビルド・通信環境だけでなく、故障疑いのボードのフラッシュ制御を直接調査することにしました。

## 開発環境

| 項目 | 内容 |
| --- | --- |
| 開発用 OS | Linux Mint |
| ターゲット | Raspberry Pi Pico W (RP2040 / Cortex-M0+) |
| フラッシュ | Winbond W25Q16JV、16 Mbit（2 MiB、認識結果） |
| SDK | Raspberry Pi Pico C/C++ SDK 2.2.0 |
| コンパイラ | arm-none-eabi-gcc（診断時のログでは 14.3.1） |
| ビルド | CMake、GNU Make |
| デバッガ | CMSIS-DAP、OpenOCD 0.12.0、GDB |
| ロード・検証 | picotool 2.3.1 |
| ログ確認 | USB CDC、minicom |

## ディレクトリ構成

```text
029-PicoFlashDiag/
├── 01_ram_exec/       # SRAM 実行確認
├── 02_jedec_id/       # JEDEC ID 読み出し
├── 03_status_reg/     # ステータスレジスタ読み出し
├── 04_write_enable/   # WEL のセット・クリア確認
├── 05_page_program/   # Page Program とデータ検証
└── README.md
```

各サンプルは独立した CMake プロジェクトです。

## ビルドと実行

事前に Pico SDK と必要なサブモジュール、ARM クロスコンパイラ、CMake、picotool を準備してください。

### 1. SDK のパス設定

```bash
export PICO_SDK_PATH="$HOME/Public/pico/pico-sdk"
```

実際の SDK インストール先に合わせて変更してください。

### 2. ビルド

各サンプルのディレクトリで実行します。以下は SRAM 実行確認の例です。

```bash
cd 01_ram_exec

cmake -S . -B build \
    -DPICO_BOARD=pico_w \
    -DCMAKE_BUILD_TYPE=Debug

cmake --build build -j2
```

生成される UF2 と ELF のファイル名は以下のとおりです。

| ディレクトリ | ターゲット名 |
| --- | --- |
| 01_ram_exec | ram_exec |
| 02_jedec_id | jedec_id |
| 03_status_reg | status_reg |
| 04_write_enable | write_enable |
| 05_page_program | page_program |

### 3. SRAM 配置の確認

```bash
arm-none-eabi-nm -n build/ram_exec.elf | grep 'T main$'
arm-none-eabi-readelf -l build/ram_exec.elf
```

コードのロード先が SRAM 領域（0x20000000 付近）になっていることを確認します。

### 4. SRAM へのロード

Pico W を BOOTSEL モードで USB 接続します。接続後は BOOTSEL ボタンを離してください。

```bash
sudo "$(which picotool)" load -v -x build/ram_exec.uf2
```

- `-v`：ロード後に検証
- `-x`：ロードしたプログラムを実行

他のサンプルでは、対応する UF2 ファイルに変更してください。

picotool に PATH が通っていない場合は、インストール先を PATH に追加してください。USB のアクセス権限が設定済みであれば sudo は不要です。

SRAM 上のプログラムは電源を切ると失われるため、実行後は USB ケーブルを抜かないでください。

### 5. ログ確認

```bash
ls /dev/ttyACM*
minicom -D /dev/ttyACM0 -b 115200
```

デバイス名は環境に合わせて変更してください。次のサンプルをロードするときは、再度 BOOTSEL モードで接続します。

> **注意：05_page_program はフラッシュへデータを書き込みます。** 診断対象を間違えないよう、故障疑いの Pico W だけを接続してください。試験アドレスは 2 MiB のフラッシュを前提としています。正常機や必要なデータが保存されているボードで安易に実行しないでください。全消去は保存データを失う操作です。

## 診断手順と実機検証結果

検証日：2026-12-19

### STEP 1：SRAM 実行確認

CMake のバイナリタイプを `no_flash` に設定し、フラッシュを実行元としないプログラムを生成しました。

```cmake
pico_set_binary_type(ram_exec no_flash)
```

ELF の確認結果：

```text
20000ac4 T main

Entry point 0x20000001
LOAD  VirtAddr 0x20000000  PhysAddr 0x20000000
LOAD  VirtAddr 0x20041000  PhysAddr 0x20041000
```

実機ログ：

```text
Pico Flash Diagnostics
SRAM Execution Test
RAM running: 0
RAM running: 1
RAM running: 2
RAM running: 3
```

**結果：PASS**

故障疑いのボードでも、SRAM へのロード、プログラム実行、USB CDC による継続的なログ出力を確認できました。

### STEP 2：JEDEC ID の読み出し

JEDEC ID を読み出すコマンド 0x9F を QSPI フラッシュへ送信します。

```text
TX: 9F 00 00 00
RX: XX EF 40 15
```

実機ログ：

```text
JEDEC ID Test
JEDEC ID: EF 40 15
JEDEC ID: EF 40 15
JEDEC ID: EF 40 15
```

| 値 | 内容 |
| --- | --- |
| EF | Winbond |
| 40 | メモリ種別 |
| 15 | 容量コード（16 Mbit） |

**結果：PASS**

RP2040 とフラッシュ間の基本的なコマンド通信が成立しており、安定して識別情報を取得できることを確認しました。JEDEC ID だけではパッケージや細かな製品仕様までは特定できないため、OpenOCD の認識結果とデータシートも参考にします。

### STEP 3：ステータスレジスタの読み出し

| 読み出し対象 | コマンド |
| --- | --- |
| Status Register 1 | 0x05 |
| Status Register 2 | 0x35 |
| Status Register 3 | 0x15 |

実機ログ：

```text
Pico Flash Diagnostics
Status Register Test
SR1: 0x00  SR2: 0x02  SR3: 0x60
SR1: 0x00  SR2: 0x02  SR3: 0x60
```

主な解析結果：

| 項目 | 値 | 解釈 |
| --- | --- | --- |
| BUSY (SR1 bit 0) | 0 | 待機状態 |
| WEL (SR1 bit 1) | 0 | 書き込み許可前の状態 |
| BP[2:0] | 000 | ブロック保護なし（CMP=0） |
| CMP (SR2 bit 6) | 0 | 保護範囲の反転なし |
| QE (SR2 bit 1) | 1 | Quad SPI 許可 |
| SRL (SR2 bit 0) | 0 | ステータスレジスタロックなし |
| WPS (SR3 bit 2) | 0 | 通常のブロック保護方式 |
| DRV[1:0] | 11 | 出力ドライブ強度 25%（規定値） |

**結果：PASS**

読み出した値に、通常のメモリ領域の書き込みを禁止する保護設定は確認されませんでした。レジスタ設定の書き換えは行っていません。

### STEP 4：書き込み許可ラッチ（WEL）の確認

次のコマンドを使い、一時的な書き込み許可状態が正常に変化するか確認します。

| コマンド | 値 |
| --- | --- |
| Write Enable (WREN) | 0x06 |
| Write Disable (WRDI) | 0x04 |

実機ログ：

```text
Pico Flash Diagnostics
Write Enable Test
Before WREN: 0x00
After WREN : 0x02
After WRDI : 0x00
```

```text
WEL=0 → WREN → WEL=1 → WRDI → WEL=0
```

**結果：PASS**

WREN と WRDI により、WEL が期待どおりに変化しました。この試験ではメモリ配列や不揮発性の保護設定を変更していません。

### STEP 5：Page Program 試験

フラッシュを全消去済みの故障疑いのボードに対し、最終セクタの先頭に 4 バイトを書き込みます。

| 項目 | 内容 |
| --- | --- |
| Read Data | 0x03 |
| Page Program | 0x02 |
| フラッシュ内オフセット | 0x001FF000 |
| XIP アドレス（対応する位置） | 0x101FF000 |
| 書き込みデータ | A5 5A 00 F0 |
| 事前確認 | 対象 4 バイトがすべて FF |
| 書き込み後の待機 | 10 ms（簡易診断） |

実機ログ：

```text
Pico Flash Diagnostics
Page Program Test
Before: FF FF FF FF
After WREN: 0x02
After Program SR1: 0x00
After: FF FF FF FF
Result: FAIL
```

**結果：FAIL**

書き込み許可状態は確認できましたが、書き込み後にも読み出したデータは FF のままでした。

書き込み後の SR1 は BUSY=0、WEL=0 でした。ただし、試験では書き込み開始直後の BUSY の遷移を観測していません。Page Program が内部で実行されたか、正しく完了したかまでは確定できません。

## Pico SDK 2.2.0 における実装上の課題

当初は SDK の `flash_do_cmd()` を使用する予定でしたが、SRAM 実行形式のビルドでリンクエラーが発生しました。

```text
undefined reference to 'flash_do_cmd'
```

使用した SDK の `src/rp2_common/hardware_flash/flash.c` を確認すると、当該関数の実装は `#if !PICO_NO_FLASH` の条件内にありました。

そこで SDK 本体を変更せずに、RP2040 の Boot ROM 関数と SSI レジスタを利用した診断専用関数 `diag_flash_do_cmd()` を作成しました。

### 診断用コマンド処理

```text
SRAM 上の診断プログラム
    ↓
Boot ROM の関数を取得
    ↓
QSPI 接続・XIP モード解除
    ↓
CS Low
    ↓
SSI レジスタによる送受信
    ↓
CS High
    ↓
キャッシュ処理・標準 XIP モード復帰
    ↓
QSPI パッド設定と割り込み状態の復元
```

主な実装要素：

- `rom_func_lookup_inline()` による Boot ROM 関数の取得
- QSPI チップセレクトの明示的な制御
- SSI ステータスレジスタとデータレジスタを使用した 1 バイト単位の送受信
- FIFO 待ちのタイムアウト
- QSPI パッド設定の保存・復元
- 割り込み状態の保存・復元

SRAM 実行形式では、フラッシュ内の boot2 を実行せず、Boot ROM の標準 XIP 設定関数を利用できます。本実装は診断用のシングルコア RP2040 専用処理で、一般用途のフラッシュドライバとしての検証は行っていません。

## 故障切り分けの経過

2026-12-17 に発生した起動異常の確認結果：

- OpenOCD：フラッシュ書き込み後の Verify Failed。
- BOOTSEL：UF2 コピー後も正常起動せず。
- GDB：main() に到達せず、PC は Boot ROM 領域（0x000020E0）、SP は USB DPRAM 領域に存在。
- OpenOCD の先頭 256 バイト読み出しは 0x00。XIP 設定の影響が考えられるため、物理フラッシュの内容と断定しない。
- picotool：先頭 256 バイトを読み出すとすべて 0xFF。
- picotool の 2 MiB 全消去コマンド後も書き込み検証失敗。全領域の消去結果そのものは独立して確認していない。
- 予備の Pico W：同じ Wi-Fi 初期化 UF2 で書き込み検証、LED 点滅、USB CDC 出力に成功。

## 総合結果

| 診断項目 | 結果 |
| --- | --- |
| SRAM 上での実行 | PASS |
| USB CDC ログ出力 | PASS |
| JEDEC ID 読み出し | PASS |
| ステータスレジスタの読み出し | PASS |
| 通常のブロック保護 | なし |
| WREN / WRDI | PASS |
| OpenOCD の書き込み検証 | FAIL |
| picotool の書き込み検証 | FAIL |
| Page Program と読み戻し | FAIL |
| 復旧 | 未達成 |

## 考察・結論

故障疑いの Pico W では、SRAM 実行とフラッシュの基本的なコマンド通信が可能でした。JEDEC ID、ステータスレジスタ、WEL の応答は安定しており、読み出した設定から通常の書き込み保護は確認されませんでした。

一方、複数の書き込み手段で検証が失敗し、独自の Page Program 試験でもデータが変化しませんでした。

これらの結果から、問題の範囲はフラッシュメモリへの書き込み経路、チップ内部の書き込み機能、電源・周辺回路などに絞られ、ボードに固有のハードウェア異常が強く疑われます。ただし、物理的な故障箇所を特定したわけではありません。

復旧はできなかったものの、原因の切り分け、ROM API の利用、SRAM 実行、SSI レジスタ制御、NOR フラッシュ の保護機構を学ぶことができました。

## 未実施の調査

- Page Program 中の BUSY の遷移と処理時間の測定
- フラッシュの電源電圧と QSPI 波形の測定
- 正常機での独自診断コードの比較（破壊的な書き込みは安全な試験範囲の確保後に実施）
- フラッシュチップおよび周辺回路の物理的な故障箇所の特定

これらは追加調査の候補であり、復旧が保証されるものではありません。

## 参考資料

- [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk)
- [RP2040 Datasheet](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf)
- [Pico SDK Hardware APIs](https://www.raspberrypi.com/documentation/pico-sdk/hardware.html)
- [Winbond W25Q16JV Datasheet](https://akizukidenshi.com/goodsaffix/w25q16jv.pdf)
- [picotool](https://github.com/raspberrypi/picotool)

診断用フラッシュ通信の実装は Pico SDK の hardware_flash モジュールを参考にしています。公開時は参照・流用した SDK コードの著作権表示と BSD-3-Clause ライセンスの条件を保持してください。
