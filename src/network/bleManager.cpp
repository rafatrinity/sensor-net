#include "bleManager.hpp"
#include "utils/logMask.hpp"
#include <WiFi.h>
#include <Arduino.h> // Para ESP.restart() e pinMode()
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace GrowController {

const char* BLEManager::SERVICE_UUID = "12345678-1234-1234-1234-123456789abc";
const char* BLEManager::CHARACTERISTIC_UUID = "abcd1234-5678-1234-5678-123456789abc";

BLEManager::BLEManager(int pairingButtonPin, DisplayManager& displayMgr) 
    : server(nullptr), characteristic(nullptr), advertising(false), pairingButtonPin(pairingButtonPin), displayMgr(&displayMgr), credentialsCallback(nullptr) {
    pinMode(pairingButtonPin, INPUT_PULLUP);
}

void BLEManager::activatePairingMode(DisplayManager& displayMgr) {
    if (advertising) {
        Logger::info("BLEManager: Pairing mode already active.");
        return;
    }
    Logger::info("BLEManager: Activating pairing mode.");
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);

    BLEDevice::init("GrowControllerCFG");
    server = BLEDevice::createServer();

    BLEService* service = server->createService(SERVICE_UUID);
    characteristic = service->createCharacteristic(
        CHARACTERISTIC_UUID,
        BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_READ
    );
    characteristic->setCallbacks(new CharacteristicCallbacks(this));
    characteristic->setValue("Send WiFi JSON: {\"ssid\":\"yourSSID\",\"password\":\"yourPASS\"}");

    service->start();
    BLEAdvertising* pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(SERVICE_UUID);
    pAdvertising->setScanResponse(true);
    BLEDevice::startAdvertising();
    advertising = true;
    Logger::info("BLEManager: Advertising started. Waiting for credentials...");
    if (displayMgr.isInitialized()) {
        displayMgr.clear();
        displayMgr.printLine(0, "BLE Config Mode");
        displayMgr.printLine(1, "Send WiFi Creds");
    }
}

bool BLEManager::isAdvertising() const {
    return advertising;
}

bool BLEManager::startButtonTask() {
    BaseType_t result = xTaskCreate([](void* param) {
        BLEManager* bleMgr = static_cast<BLEManager*>(param);
        static unsigned long lastButtonCheck = 0;
        static bool buttonWasPressedState = false;
        while (true) {
            unsigned long currentMillis = millis();
            if (currentMillis - lastButtonCheck > 100) {
                bool buttonIsCurrentlyPressed = (digitalRead(bleMgr->pairingButtonPin) == LOW);
                if (buttonIsCurrentlyPressed && !buttonWasPressedState) {
                    Logger::info("BLEManager: Pairing button pressed. Activating BLE pairing mode.");
                    bleMgr->activatePairingMode(*(bleMgr->displayMgr));
                }
                buttonWasPressedState = buttonIsCurrentlyPressed;
                lastButtonCheck = currentMillis;
            }
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }, "ButtonTask", 2048, this, 1, nullptr);
    if (result != pdPASS) {
        Logger::error("BLEManager: Failed to start button task! Code: %d", result);
        return false;
    }
    Logger::info("BLEManager: Button task started.");
    return true;
}

void BLEManager::setCredentialsCallback(WiFiCredentialsCallback callback) {
    credentialsCallback = callback;
}

void BLEManager::CharacteristicCallbacks::onWrite(BLECharacteristic* pChar) {
    std::string value = pChar->getValue();
    if (value.length() > 0) {
        Logger::info("BLEManager: Data received (%u bytes).", static_cast<unsigned int>(value.length()));
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, value);
        if (error) {
            Logger::error("BLEManager: JSON parsing failed: %s", error.c_str());
            pChar->setValue("Error: Invalid JSON");
            return;
        }
        const char* ssid_ble = doc["ssid"];
        const char* password_ble = doc["password"];
        if (ssid_ble && password_ble) {
            Logger::info("BLEManager: Credentials received (SSID: %s, Password: %s).", maskSecret(ssid_ble).c_str(), maskPassword(password_ble).c_str());
            if (parent->credentialsCallback) {
                parent->credentialsCallback(ssid_ble, password_ble);
            }
            Logger::info("BLEManager: WiFi credentials saved. Restarting device.");
            ESP.restart();
        } else {
            Logger::error("BLEManager: SSID or password missing in JSON.");
            pChar->setValue("Error: Incomplete data");
        }
    } else {
        Logger::warn("BLEManager: No data received on write.");
    }
}

} // namespace GrowController