#include <Arduino.h>
#include <M5StickC.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

namespace {
constexpr uint8_t kLedPin = 10;       // M5StickC built-in LED, active LOW
constexpr uint8_t kButtonAPin = 37;   // M5StickC button A
constexpr uint8_t kEspNowChannel = 1;
constexpr uint32_t kLedOnTimeMs = 200;
constexpr uint32_t kMagic = 0x4D355354; // "M5ST"

uint8_t kBroadcastAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

struct __attribute__((packed)) TriggerPacket {
  uint32_t magic;
  uint32_t sequence;
};

volatile bool triggerReceived = false;
volatile uint32_t receivedSequence = 0;
uint32_t sentSequence = 0;
uint32_t ledOffAt = 0;

void startLedTimer() {
  digitalWrite(kLedPin, LOW);
  ledOffAt = millis() + kLedOnTimeMs;
}

void onDataSent(const uint8_t *, esp_now_send_status_t status) {
  Serial.printf("send: %s\n", status == ESP_NOW_SEND_SUCCESS ? "OK" : "FAIL");
}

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

  if (M5.BtnA.wasPressed()) {
    sendTrigger();
  }

  if (triggerReceived) {
    noInterrupts();
    const uint32_t sequence = receivedSequence;
    triggerReceived = false;
    interrupts();

    Serial.printf("received trigger #%lu\n", static_cast<unsigned long>(sequence));
    startLedTimer();
  }

  if (ledOffAt != 0 && static_cast<int32_t>(millis() - ledOffAt) >= 0) {
    digitalWrite(kLedPin, HIGH);
    ledOffAt = 0;
  }

  delay(2);
}
