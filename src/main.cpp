#include "config.hpp"
#include "network/wifi.hpp"
#include "network/mqttManager.hpp"
#include "sensors/sensorManager.hpp"
#include "actuators/actuatorManager.hpp"
#include "data/targetDataManager.hpp"
#include "utils/timeService.hpp"
#include "ui/displayManager.hpp"
#include "network/webServerManager.hpp"
#include "data/dataHistoryManager.hpp"
#include "utils/logger.hpp"
#include "alerts/AlertManager.hpp"
#include "network/bleManager.hpp"

#include <WiFi.h>
#include <Wire.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <ESPmDNS.h>

/**
 * @brief Estrutura para gerenciar o estado do sistema.
 */
struct SystemStatus {
    bool displayOk = false;
    bool sensorsOk = false;
    bool actuatorsOk = false;
    bool wifiOk = false;
    bool timeOk = false;
    bool mqttSetupOk = false;
    bool mqttTaskOk = false;
    bool sensorTaskOk = false;
    bool actuatorTasksOk = false;
    bool littleFsOk = false;
    bool dataHistoryOk = false;

    /**
     * @brief Verifica se o sistema está em modo degradado.
     * @return true Se algum componente essencial falhou.
     */
    bool isDegraded() const {
        return !littleFsOk || !dataHistoryOk || !sensorsOk || !actuatorsOk || !wifiOk ||
               !mqttTaskOk || !sensorTaskOk || !actuatorTasksOk || !timeOk;
    }
};

// --- Instâncias Principais (Managers Globais) ---
AppConfig appConfig;
GrowController::TargetDataManager targetManager;
GrowController::TimeService timeService;
GrowController::DataHistoryManager dataHistoryMgr;
GrowController::DisplayManager displayMgr(LCD_I2C_ADDR, LCD_COLS, LCD_ROWS, timeService);
GrowController::MqttManager mqttMgr(appConfig.mqtt, targetManager);
GrowController::SensorManager sensorMgr(appConfig.sensor, timeService, &dataHistoryMgr, &displayMgr, &mqttMgr);
GrowController::ActuatorManager actuatorMgr(appConfig.gpioControl, targetManager, sensorMgr, timeService);
GrowController::WebServerManager webServerManager(HTTP_PORT, &sensorMgr, &targetManager, &actuatorMgr, &dataHistoryMgr);
GrowController::AlertManager alertManager(&sensorMgr, &targetManager);
GrowController::BLEManager bleManager(PAIRING_BUTTON_PIN, displayMgr);
GrowController::WiFiManager wifiManager;
SystemStatus systemStatus;

/**
 * @brief Inicializa o sistema, configurando todos os managers e serviços.
 * @param status Estrutura para armazenar o estado de inicialização dos componentes.
 * @return bool true se a inicialização foi bem-sucedida, false caso contrário.
 */
bool initializeSystem(SystemStatus& status) {
    Serial.begin(BAUD);
    GrowController::Logger::init(Serial, GrowController::LogLevel::DEBUG);
    GrowController::Logger::info("\n--- Booting Application ---");
    GrowController::Logger::info("Board: %s", BOARD_NAME);
    GrowController::Logger::info("Firmware Version: %s %s", __DATE__, __TIME__);

    // Inicializa o barramento I2C
    Wire.begin(SDA, SCL);
    GrowController::Logger::info("I2C Bus Initialized (SDA=%d, SCL=%d)", SDA, SCL);

    // Inicializa Display
    GrowController::Logger::info("Initializing Display Manager...");
    status.displayOk = displayMgr.initialize();
    if (!status.displayOk) {
        GrowController::Logger::error("FATAL: Display Manager Initialization Failed!");
    } else {
        displayMgr.showBooting();
    }

    // Inicializa LittleFS
    GrowController::Logger::info("Initializing LittleFS...");
    int retries = INIT_RETRY_COUNT;
    while (!LittleFS.begin(true) && retries-- > 0) {
        vTaskDelay(pdMS_TO_TICKS(INIT_RETRY_DELAY_MS));
    }
    status.littleFsOk = (retries > 0);
    if (!status.littleFsOk) {
        GrowController::Logger::error("LittleFS Mount Failed!");
        if (status.displayOk) displayMgr.showError("FS Mount Fail");
    } else {
        GrowController::Logger::info("LittleFS Mounted successfully.");
    }

    // Inicializa Data History Manager
    if (status.littleFsOk) {
        GrowController::Logger::info("Initializing Data History Manager...");
        status.dataHistoryOk = dataHistoryMgr.initialize("hist_mgr_v1");
        if (!status.dataHistoryOk) {
            GrowController::Logger::error("Data History Manager Initialization Failed!");
            if (status.displayOk) displayMgr.showError("Hist Init Fail");
        } else {
            GrowController::Logger::info("Data History Manager Initialized. Records: %d", dataHistoryMgr.getRecordCount());
        }
    } else {
        GrowController::Logger::warn("Skipping Data History Manager initialization (LittleFS not OK).");
    }

    // Configura o callback do BLEManager para salvar credenciais
    bleManager.setCredentialsCallback([](const char* ssid, const char* password) {
        wifiManager.saveWiFiCredentials(ssid, password);
        ESP.restart();
    });

    // Verifica o modo de pareamento BLE
    if (digitalRead(PAIRING_BUTTON_PIN) == LOW) {
        bleManager.activatePairingMode(displayMgr);
        return true; // Modo BLE ativado, pular outras inicializações
    }

    // Inicializa WiFi
    GrowController::Logger::info("Starting WiFi Manager...");
    if (!wifiManager.begin(appConfig.wifi, displayMgr, bleManager)) {
        GrowController::Logger::error("FATAL ERROR: Failed to start WiFi Manager!");
        if (status.displayOk) displayMgr.showError("WiFi Mgr Fail");
        while (1) { vTaskDelay(pdMS_TO_TICKS(1000)); }
    }

    uint32_t wifiWaitStart = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - wifiWaitStart < 30000)) {
        vTaskDelay(pdMS_TO_TICKS(250));
        if (status.displayOk) displayMgr.updateSpinner();
    }

    if (WiFi.status() == WL_CONNECTED) {
        status.wifiOk = true;
        GrowController::Logger::info("WiFi Connected! IP Address: %s", WiFi.localIP().toString().c_str());
        if (status.displayOk) displayMgr.showWiFiConnected(WiFi.localIP().toString().c_str());
    } else {
        status.wifiOk = false;
        GrowController::Logger::error("WiFi Connection Failed (Timeout or error in task)!");
        if (status.displayOk) displayMgr.showError("WiFi Fail");
    }

    // Inicializa mDNS
    if (status.wifiOk) {
        GrowController::Logger::info("Configuring mDNS responder...");
        if (MDNS.begin(MDNS_HOSTNAME)) {
            GrowController::Logger::info("MDNS responder started. Access at: http://%s.local", MDNS_HOSTNAME);
            MDNS.addService("http", "tcp", HTTP_PORT);
        } else {
            GrowController::Logger::error("Error setting up MDNS responder!");
            if (status.displayOk) displayMgr.showError("mDNS Fail");
        }
    } else {
        GrowController::Logger::warn("Skipping mDNS setup (No WiFi).");
    }

    // Inicializa Web Server
    if (status.wifiOk && status.littleFsOk) {
        GrowController::Logger::info("Starting Web Server...");
        webServerManager.begin();
    } else {
        GrowController::Logger::warn("Skipping Web Server start (No WiFi or LittleFS not mounted).");
    }

    // Inicializa Alert Manager
    if (status.wifiOk) {
        GrowController::Logger::info("Initializing Alert Manager...");
        alertManager.begin();
    } else {
        GrowController::Logger::warn("Skipping Alert Manager initialization (WiFi not connected).");
    }

    // Inicializa TimeService
    GrowController::Logger::info("Initializing Time Service...");
    if (status.displayOk) displayMgr.showNtpSyncing();
    status.timeOk = timeService.initialize(appConfig.time);
    if (!status.timeOk) {
        GrowController::Logger::error("Failed to configure Time Service (e.g. invalid NTP server string and no RTC)!");
        if (status.displayOk) displayMgr.showError("Time Cfg Fail");
    } else {
        struct tm timeinfo_local_var;
        if (timeService.getCurrentTime(timeinfo_local_var)) {
            if (status.displayOk) displayMgr.showNtpSynced();
            GrowController::Logger::info("Time Service initial sync successful.");
        } else {
            if (status.displayOk) displayMgr.showError("Time SyncPend");
            GrowController::Logger::warn("Time Service configured, but initial sync pending/failed.");
        }
        // Inicia a tarefa de sincronização de tempo
        if (!timeService.startSyncTask()) {
            GrowController::Logger::error("Failed to start Time Sync Task!");
            if (status.displayOk) displayMgr.showError("Task Time Fail");
        }
    }

    // Inicializa outros managers
    if (!bleManager.isAdvertising()) {
        GrowController::Logger::info("Setting up MQTT Manager...");
        status.mqttSetupOk = false; // mqttMgr.setup();

        GrowController::Logger::info("Initializing Sensor Manager...");
        status.sensorsOk = sensorMgr.initialize();
        if (!status.sensorsOk) {
            GrowController::Logger::error("Sensor Manager Initialization Failed!");
            if (status.displayOk) displayMgr.showError("SensorInitFail");
        }

        GrowController::Logger::info("Initializing Actuator Manager...");
        status.actuatorsOk = actuatorMgr.initialize();
        if (!status.actuatorsOk) {
            GrowController::Logger::error("Actuator Manager Initialization Failed!");
            if (status.displayOk) displayMgr.showError("ActuatorIFail");
        }

        if (status.wifiOk && status.mqttSetupOk) {
            GrowController::Logger::info("Starting MQTT Task...");
            if (status.displayOk) displayMgr.showMqttConnecting();
            BaseType_t mqttTaskResult = xTaskCreate(GrowController::MqttManager::taskRunner, "MQTTTask", 4096, &mqttMgr, 1, nullptr);
            status.mqttTaskOk = (mqttTaskResult == pdPASS);
            if (!status.mqttTaskOk) {
                GrowController::Logger::error("Failed to start MQTT Task! Code: %d", mqttTaskResult);
                if (status.displayOk) displayMgr.showError("Task MQTT Fail");
            }
        } else {
            GrowController::Logger::warn("Skipping MQTT Task start (No WiFi or MQTT Setup failed).");
            status.mqttTaskOk = false;
        }

        if (status.sensorsOk) {
            GrowController::Logger::info("Starting Sensor Reading Task...");
            status.sensorTaskOk = sensorMgr.startSensorTask(1, 4096);
            if (!status.sensorTaskOk) {
                GrowController::Logger::error("Failed to start Sensor Task!");
                if (status.displayOk) displayMgr.showError("Task Sens Fail");
            }
        } else {
            GrowController::Logger::warn("Skipping Sensor Task start (Sensor Init failed).");
            status.sensorTaskOk = false;
        }

        bool canStartActuatorTasks = status.actuatorsOk && timeService.isInitialized() && sensorMgr.isInitialized();
        if (canStartActuatorTasks) {
            GrowController::Logger::info("Starting Actuator Control Tasks...");
            status.actuatorTasksOk = actuatorMgr.startControlTasks(1, 1, 2560);
            if (!status.actuatorTasksOk) {
                GrowController::Logger::error("Failed to start one or both Actuator Tasks!");
                if (status.displayOk) displayMgr.showError("Task Act Fail");
            }
        } else {
            GrowController::Logger::warn("Skipping Actuator Tasks start (Prerequisites not met: Act:%d, TimeCfg:%d, Sens:%d).",
                status.actuatorsOk, timeService.isInitialized(), sensorMgr.isInitialized());
            status.actuatorTasksOk = false;
        }
    }

    // Inicia a tarefa de monitoramento do botão
    if (!bleManager.startButtonTask()) {
        GrowController::Logger::error("Failed to start BLE Button Task!");
        if (status.displayOk) displayMgr.showError("Task BLE Fail");
    }

    return !status.isDegraded();
}

/**
 * @brief Tarefa FreeRTOS para monitoramento periódico de eventos.
 */
void eventTask(void* pvParameters) {
    SystemStatus* status = static_cast<SystemStatus*>(pvParameters);
    static unsigned long lastSseSendTime = 0;
    while (true) {
        if (status->wifiOk && status->littleFsOk && !bleManager.isAdvertising()) {
            unsigned long currentMillis = millis();
            if (currentMillis - lastSseSendTime > 2000) {
                webServerManager.sendSensorUpdateEvent();
                webServerManager.sendStatusUpdateEvent();
                lastSseSendTime = currentMillis;
            }
            webServerManager.handlePeriodicEvents();
            if (status->wifiOk) {
                // alertManager.checkAlerts();
            }
        }
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

void watchdogTask(void* pvParameters) {
    while (true) {
        if (WiFi.status() != WL_CONNECTED) {
            GrowController::Logger::warn("Watchdog: WiFi lost. Reconnecting...");
            WiFi.reconnect();
        }
        vTaskDelay(pdMS_TO_TICKS(60000)); // Verifica a cada 1 minuto
    }
}

/**
 * @brief Configuração inicial do sistema.
 */
void setup() {
    if (initializeSystem(systemStatus)) {
        GrowController::Logger::info("--- Setup Complete ---");
        GrowController::Logger::info("Free Heap: %u bytes", ESP.getFreeHeap());
        if (systemStatus.displayOk && !bleManager.isAdvertising()) {
            if (systemStatus.isDegraded()) {
                displayMgr.printLine(0, "System Started");
                displayMgr.printLine(1, systemStatus.wifiOk ? WiFi.localIP().toString().c_str() : "Degraded Mode");
            } else if (systemStatus.wifiOk && systemStatus.littleFsOk) {
                displayMgr.printLine(0, "System OK");
            }
        }
    } else {
        GrowController::Logger::error("System initialization failed. Entering degraded mode.");
    }

    // Inicia tarefa de monitoramento de eventos
    xTaskCreate(eventTask, "EventTask", 2048, &systemStatus, 1, nullptr);
    xTaskCreate(watchdogTask, "WatchdogTask", 2048, nullptr, 1, nullptr);
}

/**
 * @brief Loop principal (vazio, já que a lógica está em tarefas FreeRTOS).
 */
void loop() {
    vTaskDelay(portMAX_DELAY); // Loop vazio, tudo gerenciado por tarefas
}