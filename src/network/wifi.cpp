#include "wifi.hpp"
#include <Arduino.h>
#include <WiFi.h>

namespace GrowController {

WiFiManager::WiFiManager() {
    // Inicialização básica, Preferences será inicializado em métodos específicos
}

bool WiFiManager::begin(const WiFiConfig& config, DisplayManager& displayMgr, BLEManager& bleMgr) {
    WiFiTaskParams params = { &config, &displayMgr, &bleMgr };
    BaseType_t result = xTaskCreate(connectToWiFiTask, "WiFiTask", 4096, &params, 2, nullptr);
    if (result != pdPASS) {
        Logger::error("WiFiManager: Failed to start WiFi connection task! Code: %d", result);
        return false;
    }
    Logger::info("WiFiManager: WiFi connection task started.");
    return true;
}

void WiFiManager::saveWiFiCredentials(const char* ssid, const char* password) {
    if (xSemaphoreTake(wifiMutex.get(), pdMS_TO_TICKS(100)) == pdTRUE) {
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

bool WiFiManager::loadWiFiCredentials(char* ssid, char* password, size_t maxLength) {
    if (xSemaphoreTake(wifiMutex.get(), pdMS_TO_TICKS(100)) == pdTRUE) {
        preferences.begin("wifi", true);
        String storedSSID = preferences.getString("ssid", "");
        String storedPassword = preferences.getString("password", "");
        preferences.end();
        xSemaphoreGive(wifiMutex.get());

        if (storedSSID.length() > 0 && storedPassword.length() > 0) {
            strncpy(ssid, storedSSID.c_str(), maxLength);
            ssid[maxLength - 1] = '\0';
            strncpy(password, storedPassword.c_str(), maxLength);
            password[maxLength - 1] = '\0';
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
    WiFiTaskParams* params = static_cast<WiFiTaskParams*>(parameter);
    if (params == nullptr || params->wifiConfig == nullptr || params->displayMgr == nullptr || params->bleMgr == nullptr) {
        Logger::error("WiFiManager: Task received NULL parameters!");
        vTaskDelete(NULL);
        return;
    }

    const WiFiConfig* wifiConfig = params->wifiConfig;
    DisplayManager* displayMgr = params->displayMgr;
    BLEManager* bleMgr = params->bleMgr;

    const uint32_t maxRetries = 20;
    const uint32_t retryDelayMs = 500;
    if (displayMgr->isInitialized()) {
        displayMgr->showConnectingWiFi();
    }

    char loaded_ssid[32];
    char loaded_password[64];

    WiFiManager wifiMgr; // Instância temporária para acessar métodos protegidos por mutex

    if (wifiMgr.loadWiFiCredentials(loaded_ssid, loaded_password, sizeof(loaded_ssid))) {
        Logger::info("WiFiManager: Loaded credentials: SSID=%s", loaded_ssid);
        #if STATIC_IP_ENABLED
        if (xSemaphoreTake(wifiMgr.wifiMutex.get(), pdMS_TO_TICKS(100)) == pdTRUE) {
            if (!WiFi.config(LOCAL_IP, GATEWAY_IP, SUBNET_MASK, PRIMARY_DNS_IP, SECONDARY_DNS_IP)) {
                Logger::error("WiFiManager: Failed to configure static IP, falling back to DHCP.");
            }
            xSemaphoreGive(wifiMgr.wifiMutex.get());
        } else {
            Logger::error("WiFiManager: Failed to acquire mutex for IP configuration.");
        }
        #endif
        if (xSemaphoreTake(wifiMgr.wifiMutex.get(), pdMS_TO_TICKS(100)) == pdTRUE) {
            WiFi.begin(loaded_ssid, loaded_password);
            xSemaphoreGive(wifiMgr.wifiMutex.get());
        } else {
            Logger::error("WiFiManager: Failed to acquire mutex for WiFi connection.");
            vTaskDelete(NULL);
            return;
        }
    } else {
        Logger::info("WiFiManager: No saved credentials found. Using default credentials: SSID=%s", wifiConfig->ssid);
        if (xSemaphoreTake(wifiMgr.wifiMutex.get(), pdMS_TO_TICKS(100)) == pdTRUE) {
            WiFi.begin(wifiConfig->ssid, wifiConfig->password);
            xSemaphoreGive(wifiMgr.wifiMutex.get());
        } else {
            Logger::error("WiFiManager: Failed to acquire mutex for default WiFi connection.");
            vTaskDelete(NULL);
            return;
        }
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
        Logger::info("WiFiManager: Entering BLE configuration mode...");
        bleMgr->activatePairingMode(*displayMgr);
    }

    Logger::info("WiFiManager: WiFi task finished.");
    vTaskDelete(NULL);
}

} // namespace GrowController