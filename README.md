# M5StickC ESP-NOW trigger test

M5StickC（初代）を複数台使い、ボタンAの押下をESP-NOWのブロードキャストで通知するテストプログラムです。通知を受信したM5StickCは内蔵LEDを200ms（0.2秒）点灯します。

## 動作

- ボタンAを押す（GPIO37）と、全台宛てにESP-NOWパケットを送信
- 有効なパケットを受信すると、内蔵LED（GPIO10、Active LOW）を200ms点灯
- すべての端末を同じファームウェアにできます
- ESP-NOWのチャンネルは1に固定しています。Wi-Fi接続は不要です

送信元自身の受信動作はESP32の無線動作に依存するため、確実に確認する場合は2台以上でテストしてください。

## ビルドと書き込み（PlatformIO）

1. VS CodeにPlatformIO IDEをインストール
2. このリポジトリをGitHubからclone
3. M5StickCをUSB接続
4. PlatformIOの環境 `m5stick-c` で **Upload** を実行
5. 2台目以降にも同じ手順で書き込み
6. シリアルモニターを115200bpsで開く

CLIを使う場合：

```bash
pio run -e m5stick-c
pio run -e m5stick-c -t upload
pio device monitor -b 115200
```

## 実機確認

1. 2台以上を起動し、シリアルモニターで各端末の `MAC:` と `ESP-NOW channel: 1` を確認
2. いずれかの端末でボタンAを押す
3. 他の端末のシリアルに `received trigger #...` が表示され、LEDが約0.2秒点灯することを確認
4. 送信側の `send: OK` は無線送信処理の結果です。受信台数の確認は各端末のログで行います

## GitHub経由で使う場合

GitHubにpushした後、各PCでcloneまたはpullしてから、USB接続したM5StickCへPlatformIOで書き込みます。GitHub Actionsはこのリポジトリのビルド確認用であり、通常のGitHubホストランナーから手元のUSB機器へ直接書き込むことはできません。

> 注意：このコードはESP-NOWの暗号化を使っていません。実験用です。実運用では固定MACのpeer登録と暗号化キーを設定してください。
