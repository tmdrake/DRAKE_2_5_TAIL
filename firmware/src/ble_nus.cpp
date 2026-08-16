#include "ble_nus.h"

#include <NimBLEDevice.h>

#include "commands.h"
#include "pins.h"

static NimBLEServer* server = nullptr;
static NimBLECharacteristic* txChar = nullptr;
static bool subscribed = false;
static bool connected = false;

class ServerCb : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* s) override {
    connected = true;
    Serial.println(F("BLE connect"));
  }
  void onDisconnect(NimBLEServer* s) override {
    connected = false;
    subscribed = false;
    Serial.println(F("BLE disconnect"));
    NimBLEDevice::startAdvertising();
  }
};

class RxCb : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* c) override {
    std::string v = c->getValue();
    if (v.empty()) return;
    processCommand(String(v.c_str()));
  }
};

class TxCb : public NimBLECharacteristicCallbacks {
  void onSubscribe(NimBLECharacteristic* c, ble_gap_conn_desc* desc,
                   uint16_t subValue) override {
    subscribed = subValue != 0;
    Serial.printf("BLE notify %s\n", subscribed ? "on" : "off");
  }
};

static ServerCb serverCb;
static RxCb rxCb;
static TxCb txCb;

void bleBegin() {
  NimBLEDevice::init(DEVICE_NAME);
  NimBLEDevice::setPower(ESP_PWR_LVL_P9);
  NimBLEDevice::setMTU(247);

  server = NimBLEDevice::createServer();
  server->setCallbacks(&serverCb);

  NimBLEService* svc = server->createService(NUS_SERVICE_UUID);

  txChar = svc->createCharacteristic(NUS_TX_UUID, NIMBLE_PROPERTY::NOTIFY);
  txChar->setCallbacks(&txCb);

  NimBLECharacteristic* rx =
      svc->createCharacteristic(NUS_RX_UUID, NIMBLE_PROPERTY::WRITE |
                                                 NIMBLE_PROPERTY::WRITE_NR);
  rx->setCallbacks(&rxCb);

  svc->start();

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(NUS_SERVICE_UUID);
  adv->setScanResponse(true);
  adv->start();
  Serial.println(F("BLE advertising TMDrake_2.5"));
}

void bleTick() {
  // Advertising is restarted from onDisconnect.
  (void)connected;
}

bool phoneSubscribed() { return subscribed; }

void notifyPhone(const String& line) {
  if (!subscribed || !txChar) return;
  String out = line + "\n";
  txChar->setValue((uint8_t*)out.c_str(), out.length());
  txChar->notify();
}
