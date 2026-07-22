# M5StickC ESP-NOWトリガーテスト

M5StickC（初代）を複数台使い、ボタンAの押下をESP-NOWで通知するテストプログラムです。

- ボタンAを押した端末が、全端末宛てにトリガーパケットを送信
- 有効なパケットを受信した端末が、内蔵LEDを200ms（0.2秒）点灯
- 全端末に同じファームウェアを書き込んで使用
- ESP-NOWチャンネルは **6** に固定
- Wi-Fiネットワークへの接続は不要

## ファイル構成

```text
.
├── platformio.ini
├── src/
│   └── main.cpp                              # PlatformIO版
└── arduino/
    └── M5StickC_ESPNow_Trigger/
        └── M5StickC_ESPNow_Trigger.ino       # Arduino IDE版
```

PlatformIO版とArduino IDE版は、同じ処理内容をそれぞれの開発環境用の形式で保持しています。コードを変更する場合は、両方のファイルに反映してください。現在は日本語コメントも含めて同じ内容に揃えています。

## 動作仕様

| 項目 | 内容 |
|---|---|
| 対象ボード | M5StickC 初代（ESP32） |
| トリガー | ボタンA、GPIO37 |
| LED | 内蔵LED、GPIO10、Active LOW |
| LED点灯時間 | 200ms |
| 無線 | ESP-NOWブロードキャスト |
| 無線チャンネル | 6 |
| シリアル速度 | 115200bps |
| 暗号化 | なし（実験用） |

### 送受信の流れ

1. `M5.BtnA.wasPressed()` でボタンAの押下を検出
2. マジック値と通し番号を含むパケットをブロードキャスト送信
3. 受信コールバックでパケット長とマジック値を検証
4. メインループでLEDを200ms点灯

無線コールバック内ではLCDやLEDを直接操作せず、受信フラグだけを設定しています。実際の表示・LED操作はメインループで行います。

## チャンネルについて

ESP-NOWは独自の無線チャンネルを持つのではなく、ESP32の2.4GHz Wi-Fi無線チャンネルを利用します。利用可能な範囲は地域設定によりますが、日本では一般的に1〜13、国によっては1〜11です。

2.4GHz帯の20MHz幅では、1・6・11が比較的重なりにくい代表的なチャンネルです。ただし、チャンネル6を選んでも他のWi-Fi機器との混信を完全に避けられるわけではありません。

このプロジェクトはチャンネル6を使用します。送信側・受信側の全M5StickCで同じチャンネルにする必要があります。変更する場合は、両方のソースファイルにある次の値を全端末で同じように変更してください。

```cpp
constexpr uint8_t kEspNowChannel = 6;
```

送信元自身が送信したブロードキャストを受信するかどうかは無線動作に依存するため、確実な確認には2台以上を使用してください。

## Arduino IDEでビルド・書き込み

PlatformIOを使わず、従来どおりArduino IDEで書き込めます。

### 初回設定

1. Arduino IDE 2.xをインストール
2. **ファイル > 環境設定**を開く
3. 「追加のボードマネージャのURL」に次のURLを追加

   ```text
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```

4. **ツール > ボード > ボードマネージャ**で `esp32 by Espressif Systems` をインストール
5. **ツール > ライブラリを管理**で `M5StickC`（M5Stack）をインストール
6. **ツール > ボード**で `M5StickC` または `M5Stick-C` を選択
7. M5StickCをUSB接続して、正しいシリアルポートを選択

### 書き込み手順

1. `arduino/M5StickC_ESPNow_Trigger/M5StickC_ESPNow_Trigger.ino`を開く
2. **検証**を実行してコンパイル
3. **マイコンボードに書き込む**を実行
4. シリアルモニターを開き、速度を115200bpsに設定
5. 2台目以降にも同じ手順で書き込む

ESP32ボードパッケージは、既存環境との互換性を優先する場合は2.x系から始めるのがおすすめです。ソースコードはESP32 Arduino Core 2.x / 3.xで異なるESP-NOWコールバック形式を切り替えるようにしています。

## PlatformIOでビルド・書き込み

PlatformIOを使う場合は、VS CodeにPlatformIO IDEをインストールして、このリポジトリを開きます。環境名は `m5stick-c` です。

CLIの場合：

```bash
pio run -e m5stick-c
pio run -e m5stick-c -t upload
pio device monitor -b 115200
```

設定は `platformio.ini` にあります。使用ライブラリは次のとおりです。

```text
m5stack/M5StickC@^0.2.9
```

## 実機確認

1. 2台以上に同じプログラムを書き込む
2. 各端末を起動し、シリアルモニターを115200bpsで開く
3. 各端末に次のような表示が出ることを確認

   ```text
   M5StickC ESP-NOW trigger test
   MAC: xx:xx:xx:xx:xx:xx
   ESP-NOW channel: 6
   ```

4. いずれかの端末でボタンAを押す
5. 送信側に次のようなログが出ることを確認

   ```text
   trigger #1 queued: YES
   send: OK
   ```

6. 他の端末に次のログが出て、内蔵LEDが約0.2秒点灯することを確認

   ```text
   received trigger #1
   ```

`send: OK`は送信処理の結果です。実際に何台が受信したかは、それぞれの端末の`received trigger`ログで確認します。

## Arduino IDEを使い続ける場合の注意点

Arduino IDEは今回のような小規模な実機テストに十分使えます。初期設定が分かりやすく、USB書き込みも簡単です。一方、長期運用や複数人での開発では次の点に注意が必要です。

- **ビルドが遅くなりやすい**：ライブラリ探索や再ビルドが発生しやすく、複数台へ繰り返し書き込む場合に時間がかかることがあります。
- **依存関係の再現性が低い**：ライブラリやESP32ボードパッケージのバージョンがプロジェクトファイルに固定されにくく、別PCで結果が変わる場合があります。
- **IDE設定を共有しにくい**：ボード、Flash設定、Partition Scheme、CPU周波数、Upload Speedなどが画面上の設定に分散します。
- **複数プロジェクトの切り替えが面倒**：ESP32の世代やライブラリのバージョンが違うプロジェクトを並行管理しにくいです。
- **自動ビルドと相性が悪い**：GitHub Actionsなどで毎回コンパイルする場合は、PlatformIOの方が設定しやすいです。
- **コード補完やエラー解析が限定的**：コードが大きくなると、VS Code + PlatformIOの方が管理しやすい場合があります。

ただし、これらは「Arduino IDEでは動かない」という意味ではありません。まずArduino IDE版で実機確認を行い、必要になった段階でPlatformIOへ移行する運用で問題ありません。

## GitHub経由で利用する場合

GitHubからcloneまたはpullした後、Arduino IDEまたはPlatformIOでUSB接続したM5StickCへ書き込みます。通常のGitHubホストランナーから、手元のUSB機器へ直接書き込むことはできません。

Pull Request：

https://github.com/sukimamieldesign/esp-now_test/pull/1

## 注意事項

このプログラムは動作確認用です。ESP-NOWの暗号化は設定していません。実運用では、固定MACアドレスのpeer登録、暗号化キー、重複パケット対策、送信元の認証などを追加してください。
