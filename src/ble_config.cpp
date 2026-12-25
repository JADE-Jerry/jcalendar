#include "ble_config.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <NimBLEDevice.h>
#include <NimBLEServer.h>

#include "app_config.h"

#define NimBLE_SERVICE_UUID "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define NimBLE_RX_UUID "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
#define NimBLE_TX_UUID "6e400003-b5a3-f393-e0a9-e50e24dcca9e"

static const size_t MAX_CONFIG_SIZE = 8192;
static const size_t CONFIG_CHUNK_SIZE = 128;
static const unsigned long RECEIVE_TIMEOUT = 10000;
static const unsigned long NO_CONNECTION_TIMEOUT = 60UL * 1000UL;
static const unsigned long CONNECTION_TIMEOUT = 10UL * 60UL * 1000UL;

static NimBLEServer* server = nullptr;
static NimBLECharacteristic* txCharacteristic = nullptr;
static bool started = false;
static volatile bool connected = false;
static volatile bool receiving = false;
static volatile bool packetReady = false;
static volatile bool configRequested = false;
static size_t expectedLength = 0;
static String receiveBuffer;
static unsigned long lastReceiveMillis = 0;
static unsigned long advertisingStartedMillis = 0;
static unsigned long connectedAtMillis = 0;

static void ble_send(const String& message) {
    if (txCharacteristic == nullptr) return;
    txCharacteristic->notify(message);
}

static void ble_reset_receive() {
    receiving = false;
    expectedLength = 0;
    receiveBuffer = "";
}

static void ble_send_config() {
    if (!connected) return;

    AppConfig config = config_load();
    JsonDocument doc;
    const ConfigField* fields = config_fields();
    for (uint8_t i = 0; i < config_field_count(); i++) {
        doc[fields[i].id] = config.*(fields[i].member);
    }

    String payload;
    serializeJson(doc, payload);
    ble_send(String("JCFG1:") + String(payload.length()));
    for (size_t offset = 0; offset < payload.length() && connected; offset += CONFIG_CHUNK_SIZE) {
        ble_send(payload.substring(offset, offset + CONFIG_CHUNK_SIZE));
        delay(15);
    }
}

class ConfigServerCallbacks : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* server) override {
        connected = true;
        lastReceiveMillis = millis();
        connectedAtMillis = lastReceiveMillis;
    }

    void onDisconnect(NimBLEServer* server) override {
        connected = false;
        configRequested = false;
        ble_reset_receive();
        advertisingStartedMillis = millis();
        NimBLEDevice::startAdvertising();
    }
};

class ConfigRxCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* characteristic) override {
        NimBLEAttValue value = characteristic->getValue();
        size_t length = value.size();
        const uint8_t* data = value.data();
        if (length == 0) return;
        if (length == 10 && memcmp(data, "GET_CONFIG", 10) == 0) {
            if (!receiving && !packetReady) configRequested = true;
            return;
        }
        if (packetReady) return;

        if (length >= 6 && memcmp(data, "JCFG1:", 6) == 0) {
            String header;
            header.concat(reinterpret_cast<const char*>(data), length);
            char* end = nullptr;
            unsigned long size = strtoul(header.c_str() + 6, &end, 10);
            if (end == header.c_str() + 6 || *end != '\0' || size == 0 || size > MAX_CONFIG_SIZE) {
                ble_reset_receive();
                ble_send("ERR:invalid packet size");
                return;
            }
            ble_reset_receive();
            if (!receiveBuffer.reserve(size)) {
                ble_send("ERR:not enough memory");
                return;
            }
            expectedLength = size;
            receiving = true;
            lastReceiveMillis = millis();
            return;
        }

        if (!receiving) {
            ble_send("ERR:missing packet header");
            return;
        }
        if (receiveBuffer.length() + length > expectedLength) {
            ble_reset_receive();
            ble_send("ERR:packet too large");
            return;
        }
        receiveBuffer.concat(reinterpret_cast<const char*>(data), length);
        lastReceiveMillis = millis();
        if (receiveBuffer.length() == expectedLength) {
            receiving = false;
            packetReady = true;
        }
    }
};

void ble_config_start() {
    if (started) return;

    NimBLEDevice::init("J-Calendar");
    NimBLEDevice::setMTU(185);
    server = NimBLEDevice::createServer();
    server->setCallbacks(new ConfigServerCallbacks());

    NimBLEService* service = server->createService(NimBLE_SERVICE_UUID);
    txCharacteristic = service->createCharacteristic(NimBLE_TX_UUID, NIMBLE_PROPERTY::NOTIFY);

    NimBLECharacteristic* rxCharacteristic = service->createCharacteristic(
        NimBLE_RX_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    rxCharacteristic->setCallbacks(new ConfigRxCallbacks());
    service->start();

    NimBLEAdvertising* advertising = NimBLEDevice::getAdvertising();
    advertising->addServiceUUID(NimBLE_SERVICE_UUID);
    advertising->setScanResponse(true);
    advertisingStartedMillis = millis();
    NimBLEDevice::startAdvertising();
    started = true;
    Serial.println("NimBLE config started.");
}

void ble_config_process() {
    if (!started) return;

    unsigned long now = millis();
    if (connected && now - connectedAtMillis >= CONNECTION_TIMEOUT) {
        Serial.println("NimBLE config stopped: connected for 10 minutes.");
        ble_config_stop();
        return;
    }
    if (!connected && now - advertisingStartedMillis >= NO_CONNECTION_TIMEOUT) {
        Serial.println("NimBLE config stopped: no connection for 1 minute.");
        ble_config_stop();
        return;
    }

    if (configRequested) {
        configRequested = false;
        ble_send_config();
    }
    if (receiving && millis() - lastReceiveMillis > RECEIVE_TIMEOUT) {
        ble_reset_receive();
        ble_send("ERR:receive timeout");
    }
    if (!packetReady) return;

    String payload = receiveBuffer;
    ble_reset_receive();
    packetReady = false;

    JsonDocument doc;
    DeserializationError jsonError = deserializeJson(doc, payload);
    if (jsonError) {
        ble_send("ERR:invalid JSON");
        return;
    }

    AppConfig config;
    const ConfigField* fields = config_fields();
    for (uint8_t i = 0; i < config_field_count(); i++) {
        const ConfigField& field = fields[i];
        const char* value = doc[field.id].as<const char*>();
        if (value == nullptr) {
            ble_send(String("ERR:missing or invalid field ") + field.id);
            return;
        }
        config.*(field.member) = value;
    }

    String error;
    if (!config_save(config, error)) {
        ble_send("ERR:" + error);
        return;
    }

    ble_send("OK");
    Serial.println("NimBLE config saved. Restarting...");
    delay(800);
    ble_config_stop();
    ESP.restart();
}

void ble_config_stop() {
    if (!started) return;
    NimBLEDevice::deinit(true);
    server = nullptr;
    txCharacteristic = nullptr;
    connected = false;
    configRequested = false;
    ble_reset_receive();
    packetReady = false;
    started = false;
}

bool ble_config_active() {
    return started;
}
