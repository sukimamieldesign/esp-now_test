#include <Arduino.h>
#include <M5StickC.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

// M5StickCのボタンAを押すとESP-NOWで通知し、
// 通知を受信した端末の内蔵LEDを0.2秒点灯するテストです。
namespace {
constexpr uint8_t kLedPin = 10;       // 内蔵LED（LOWで点灯）
constexpr uint8_t kButtonAPin = 37;   // ボタンAのGPIO（M5.begin側でも使用）
constexpr uint8_t kEspNowChannel = 6; // 全端末で同じチャンネルにする
constexpr uint32_t kLedOnTimeMs = 200; // LEDの点灯時間（ミリ秒）
constexpr uint32_t kMagic = 0x4D355354; // パケット識別用の値（"M5ST"）

// MACアドレスを指定せず、同じチャンネル上の全端末へ送信する。
uint8_t kBroadcastAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

// ESP-NOWで送る最小限のデータ。packedで余分な詰め物を防ぐ。
struct __attribute__((packed)) TriggerPacket {
  uint32_t magic;    // このテスト用パケットであることを確認する値
  uint32_t sequence; // 送信回数の通し番号
};

// 無線コールバックでは画面やLEDを直接操作せず、フラグだけ設定する。
// 実際の処理はloop()で行う。
volatile bool triggerReceived = false;
volatile uint32_t receivedSequence = 0;
uint32_t sentSequence = 0;
uint32_t ledOffAt = 0;

// LEDを点灯し、loop()で消灯する時刻を登録する。
void startLedTimer() {
  digitalWrite(kLedPin, LOW);
  ledOffAt = millis() + kLedOnTimeMs;
}

// 送信完了コールバック。ESP32 Arduino Core 2.xと3.xで引数形式が異なる。
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
void onDataSent(const wifi_tx_info_t *, esp_now_send_status_t status) {
#else
void onDataSent(const uint8_t *, esp_now_send_status_t status) {
#endif
  Serial.printf("send: %s\n", status == ESP_NOW_SEND_SUCCESS ? "OK" : "FAIL");
}

// 受信コールバックは無線タスクから呼ばれるため、ここではデータ検証と
// loop()へ渡すための最小限の値の保存だけを行う。
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
void onDataReceived(const esp_now_recv_info_t *, const uint8_t *data, int length) {
#else
void onDataReceived(const uint8_t *, const uint8_t *data, int length) {
#endif
  if (length != static_cast<int>(sizeof(TriggerPacket))) {
    return;
  }

  TriggerPacket packet;
  memcpy(&packet, data, sizeof(packet));
  if (packet.magic != kMagic) {
    return;
  }

  receivedSequence = packet.sequence;
  triggerReceived = true;
}

// Wi-FiをSTAモードにしてESP-NOWを初期化する。
// ESP-NOWはWi-Fi接続なしでも動作するが、全端末のチャンネルは一致させる。
bool setupEspNow() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_channel(kEspNowChannel, WIFI_SECOND_CHAN_NONE);

  Serial.print("MAC: ");
  Serial.println(WiFi.macAddress());
  Serial.printf("ESP-NOW channel: %u\n", kEspNowChannel);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ERROR: esp_now_init failed");
    return false;
  }

  esp_now_register_send_cb(onDataSent);
  esp_now_register_recv_cb(onDataReceived);

  // ブロードキャストMACをpeerとして登録する。
  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, kBroadcastAddress, ESP_NOW_ETH_ALEN);
  peerInfo.channel = kEspNowChannel;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("ERROR: failed to add broadcast peer");
    return false;
  }
  return true;
}

// ボタンA押下時にブロードキャストパケットを送信する。
void sendTrigger() {
  TriggerPacket packet{ kMagic, ++sentSequence };
  esp_err_t result = esp_now_send(kBroadcastAddress,
                                  reinterpret_cast<const uint8_t *>(&packet),
                                  sizeof(packet));
  Serial.printf("trigger #%lu queued: %s\n",
                static_cast<unsigned long>(packet.sequence),
                result == ESP_OK ? "YES" : "NO");
}
} // namespace

void setup() {
  // M5StickCのLCD、ボタンなどを初期化する。
  M5.begin();
  M5.Lcd.setRotation(1);
  M5.Lcd.fillScreen(BLACK);
  M5.Lcd.setTextColor(WHITE, BLACK);
  M5.Lcd.setTextSize(1);
  M5.Lcd.setCursor(0, 0);
  M5.Lcd.println("ESP-NOW test");
  M5.Lcd.println("Button A: send");
  M5.Lcd.println("LED: receive");

  pinMode(kLedPin, OUTPUT);
  digitalWrite(kLedPin, HIGH);
  pinMode(kButtonAPin, INPUT_PULLUP);

  Serial.begin(115200);
  delay(100);
  Serial.println("\nM5StickC ESP-NOW trigger test");
  setupEspNow();
}

void loop() {
  M5.update();

  // ボタンAが押されたら、全端末へトリガを送信する。

  if (M5.BtnA.wasPressed()) {
    sendTrigger();
  }

  // 受信コールバックから通知されたトリガをメインループで処理する。
  if (triggerReceived) {
    noInterrupts();
    const uint32_t sequence = receivedSequence;
    triggerReceived = false;
    interrupts();

    Serial.printf("received trigger #%lu\n", static_cast<unsigned long>(sequence));
    startLedTimer();
  }

  // 点灯時間が経過したら、Active LOWのLEDを消灯する。
  if (ledOffAt != 0 && static_cast<int32_t>(millis() - ledOffAt) >= 0) {
    digitalWrite(kLedPin, HIGH);
    ledOffAt = 0;
  }

  delay(2);
}
