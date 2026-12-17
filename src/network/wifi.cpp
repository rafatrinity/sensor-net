#include "wifi.hpp"
#include <Arduino.h>
#include <WiFi.h>

namespace GrowController {

WiFiManager::WiFiManager() {
    // Inicialização básica, Preferences será inicializado em métodos específicos
}

bool WiFiManager::begin(const WiFiConfig& config, DisplayManager& displayMgr, BLEManager& bleMgr) {
    taskParams_.wifiConfig = &config;
    taskParams_.displayMgr = &displayMgr;
    taskParams_.bleMgr = &bleMgr;

    BaseType_t result = xTaskCreate(connectToWiFiTask, "WiFiTask", 4096, this, 2, nullptr);
    if (result != pdPASS) {
        Logger::error("WiFiManager: Failed to start WiFi connection task! Code: %d", result);
        return false;
    }
    Logger::info("WiFiManager: WiFi connection task started.");
    return true;
}

void WiFiManager::saveWiFiCredentials(const char* ssid, const char* password) {
    if (wifiMutex.get() != nullptr && xSemaphoreTake(wifiMutex.get(), pdMS_TO_TICKS(100)) == pdTRUE) {
        preferences.begin("wifi", false);
        preferences.putString("ssid", ssid);
        preferences.putString("password", password);
        preferences.end();
        xSemaphoreGive(wifiMutex.get());
        Logger::info("WiFiManager: WiFi credentials saved successfully.");
    } else {
        Logger::error("WiFiManager: Failed to acquire mutex for saving credentials.");
    }
}

bool WiFiManager::loadWiFiCredentials(char* ssid, size_t ssidMaxLength, char* password, size_t passwordMaxLength) {
    if (ssid == nullptr || password == nullptr || ssidMaxLength == 0 || passwordMaxLength == 0) {
        Logger::error("WiFiManager: Invalid buffer parameters for loading credentials.");
        return false;
    }

    if (wifiMutex.get() != nullptr && xSemaphoreTake(wifiMutex.get(), pdMS_TO_TICKS(100)) == pdTRUE) {
        preferences.begin("wifi", true);
        String storedSSID = preferences.getString("ssid", "");
        String storedPassword = preferences.getString("password", "");
        preferences.end();
        xSemaphoreGive(wifiMutex.get());

        if (storedSSID.length() > 0 && storedPassword.length() > 0) {
            strncpy(ssid, storedSSID.c_str(), ssidMaxLength - 1);
            ssid[ssidMaxLength - 1] = '\0';
            strncpy(password, storedPassword.c_str(), passwordMaxLength - 1);
            password[passwordMaxLength - 1] = '\0';
            Logger::info("WiFiManager: Loaded credentials: SSID=%s", ssid);
            return true;
        }
        Logger::warn("WiFiManager: No saved WiFi credentials found.");
        return false;
    } else {
        Logger::error("WiFiManager: Failed to acquire mutex for loading credentials.");
        return false;
    }
}

void WiFiManager::connectToWiFiTask(void* parameter) {
    WiFiManager* self = static_cast<WiFiManager*>(parameter);
    if (self == nullptr ||
        self->taskParams_.wifiConfig == nullptr ||
        self->taskParams_.displayMgr == nullptr ||
        self->taskParams_.bleMgr == nullptr) {
        Logger::error("WiFiManager: Task received NULL parameters!");
        vTaskDelete(NULL);
        return;
    }

    const WiFiConfig* wifiConfig = self->taskParams_.wifiConfig;
    DisplayManager* displayMgr = self->taskParams_.displayMgr;
    BLEManager* bleMgr = self->taskParams_.bleMgr;
    (void)bleMgr;

    const uint32_t maxRetries = 20;
    const uint32_t retryDelayMs = 500;
    if (displayMgr->isInitialized()) {
        displayMgr->showConnectingWiFi();
    }

    char loaded_ssid[33] = {0};
    char loaded_password[64] = {0};
    const char* targetSsid = wifiConfig->ssid;
    const char* targetPassword = wifiConfig->password;

    if (self->loadWiFiCredentials(loaded_ssid, sizeof(loaded_ssid), loaded_password, sizeof(loaded_password))) {
        Logger::info("WiFiManager: Loaded credentials: SSID=%s", loaded_ssid);
        targetSsid = loaded_ssid;
        targetPassword = loaded_password;
    } else {
        Logger::info("WiFiManager: No saved credentials found. Using default credentials: SSID=%s", wifiConfig->ssid);
    }

#if STATIC_IP_ENABLED
    if (self->wifiMutex.get() != nullptr && xSemaphoreTake(self->wifiMutex.get(), pdMS_TO_TICKS(100)) == pdTRUE) {
        if (!WiFi.config(LOCAL_IP, GATEWAY_IP, SUBNET_MASK, PRIMARY_DNS_IP, SECONDARY_DNS_IP)) {
            Logger::error("WiFiManager: Failed to configure static IP, falling back to DHCP.");
        }
        xSemaphoreGive(self->wifiMutex.get());
    } else {
        Logger::error("WiFiManager: Failed to acquire mutex for IP configuration.");
    }
#endif

    if (self->wifiMutex.get() != nullptr && xSemaphoreTake(self->wifiMutex.get(), pdMS_TO_TICKS(100)) == pdTRUE) {
        WiFi.begin(targetSsid, targetPassword);
        xSemaphoreGive(self->wifiMutex.get());
    } else {
        Logger::error("WiFiManager: Failed to acquire mutex for WiFi connection.");
        vTaskDelete(NULL);
        return;
    }

    uint32_t attempt = 0;
    while (WiFi.status() != WL_CONNECTED && attempt < maxRetries) {
        vTaskDelay(pdMS_TO_TICKS(retryDelayMs));
        if (displayMgr->isInitialized()) {
            displayMgr->updateSpinner();
        }
        attempt++;
    }

    if (WiFi.status() == WL_CONNECTED) {
        String ipAddr = WiFi.localIP().toString();
        Logger::info("WiFiManager: Connected to WiFi! IP Address: %s", ipAddr.c_str());
        if (displayMgr->isInitialized()) {
            displayMgr->showWiFiConnected(ipAddr.c_str());
        }
    } else {
        Logger::error("WiFiManager: Failed to connect to WiFi after %u attempts.", maxRetries);
        if (displayMgr->isInitialized()) {
            displayMgr->showError("WiFi Fail");
        }
    }

    Logger::info("WiFiManager: WiFi task finished.");
    vTaskDelete(NULL);
}

} // namespace GrowController