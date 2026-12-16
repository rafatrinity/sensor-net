// src/network/webServerManager.cpp
#include "webServerManager.hpp"
#include <LittleFS.h>
#include <Arduino.h> // Para millis() e outras funções do Arduino
#include "utils/logger.hpp"
#include <ArduinoJson.h> // Incluído para JsonDocument, etc.

namespace GrowController {

// Assume-se que eventIntervalMs_ é um membro de WebServerManager
// e é inicializado em algum lugar (ex: construtor ou método de init).
// Exemplo: const unsigned long WebServerManager::eventIntervalMs_ = 2000; // 2 segundos

WebServerManager::WebServerManager(uint16_t port,
                                   SensorManager* sensorMgr,
                                   TargetDataManager* targetMgr,
                                   ActuatorManager* actuatorMgr,
                                   DataHistoryManager* historyMgr) :
    sensorManager_(sensorMgr),
    targetDataManager_(targetMgr),
    actuatorManager_(actuatorMgr),
    dataHistoryManager_(historyMgr),
    server_(port),
    events_("/events"), // Define o endpoint para SSE
    port_(port),
    lastSensorEventTime_(0), // Inicializa os temporizadores de eventos
    lastStatusEventTime_(0)
    // Se eventIntervalMs_ não for estático, inicialize aqui:
    // eventIntervalMs_(2000) // Exemplo: intervalo de 2 segundos
{
    if (!sensorManager_) {
        Logger::error("WebServerManager: SensorManager pointer is null!");
    }
    if (!targetDataManager_) {
        Logger::error("WebServerManager: TargetDataManager pointer is null!");
    }
    if (!actuatorManager_) {
        Logger::error("WebServerManager: ActuatorManager pointer is null!");
    }
    if (!dataHistoryManager_) {
        Logger::error("WebServerManager: DataHistoryManager pointer is null!");
    }
}

WebServerManager::~WebServerManager() {
    server_.end();
    events_.close(); // Fecha todos os clientes SSE
    Logger::info("WebServerManager: Server stopped and SSE clients closed.");
}

void WebServerManager::begin() { 
    Logger::info("WebServerManager: Initializing...");

        events_.onConnect([this](AsyncEventSourceClient *client){
        if(client->lastId()){
            Logger::info("SSE Client Reconnected. Last ID: %u", client->lastId());
        } else {
            Logger::info("SSE Client connected.");
        }
        // Enviar um conjunto inicial de dados ao conectar
        // Não precisa de throttling aqui, pois é apenas no onConnect
        if (sensorManager_) { // Verifica se sensorManager_ é válido
            JsonDocument sensorDoc;
            float temp = sensorManager_->getTemperature();
            float airHum = sensorManager_->getHumidity();
            float soilHum = sensorManager_->getSoilHumidity();
            float vpd = sensorManager_->getVpd();
            if (!isnan(temp)) sensorDoc["temperature"] = temp; else sensorDoc["temperature"] = nullptr;
            if (!isnan(airHum)) sensorDoc["airHumidity"] = airHum; else sensorDoc["airHumidity"] = nullptr;
            if (!isnan(soilHum)) sensorDoc["soilHumidity"] = soilHum; else sensorDoc["soilHumidity"] = nullptr;
            if (!isnan(vpd)) sensorDoc["vpd"] = vpd; else sensorDoc["vpd"] = nullptr;
            String jsonString;
            serializeJson(sensorDoc, jsonString);
            client->send(jsonString.c_str(), "sensor_update", millis()); // Envia direto para o client que conectou
        }

        if (targetDataManager_ && actuatorManager_) { // Verifica se são válidos
            JsonDocument statusDoc;
            JsonObject light = statusDoc["light"].to<JsonObject>();
            light["isOn"] = actuatorManager_->isLightRelayOn();
            struct tm lightOn = targetDataManager_->getLightOnTime();
            struct tm lightOff = targetDataManager_->getLightOffTime();
            char timeBuf[6];
            sprintf(timeBuf, "%02d:%02d", lightOn.tm_hour, lightOn.tm_min);
            light["onTime"] = String(timeBuf);
            sprintf(timeBuf, "%02d:%02d", lightOff.tm_hour, lightOff.tm_min);
            light["offTime"] = String(timeBuf);
            JsonObject humidifier = statusDoc["humidifier"].to<JsonObject>();
            humidifier["isOn"] = actuatorManager_->isHumidifierRelayOn();
            JsonObject dehumidifier = statusDoc["dehumidifier"].to<JsonObject>();
            dehumidifier["isOn"] = actuatorManager_->isDehumidifierRelayOn();
            float targetAirHum = targetDataManager_->getTargetAirHumidity();
            if (!isnan(targetAirHum)) humidifier["targetAirHumidity"] = targetAirHum; else humidifier["targetAirHumidity"] = nullptr;
            String jsonString;
            serializeJson(statusDoc, jsonString);
            client->send(jsonString.c_str(), "status_update", millis()); // Envia direto para o client que conectou
        }
    });

    server_.addHandler(&events_);

    Logger::info("WebServerManager: SSE endpoint /events configured.");

    bool indexExists = LittleFS.exists("/index.html.gz") || LittleFS.exists("/index.html");
    if (!indexExists) {
        Logger::warn("WebServerManager: index.html (ou .gz) não encontrado no LittleFS. A UI pode não funcionar.");
    } else {
        Logger::info("WebServerManager: index.html encontrado.");
    }

    server_.serveStatic("/", LittleFS, "/").setDefaultFile("index.html.gz").setCacheControl("max-age=600");
    server_.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
        if (LittleFS.exists("/index.html.gz")) {
            request->send(LittleFS, "/index.html.gz", "text/html");
        } else if (LittleFS.exists("/index.html")) {
            request->send(LittleFS, "/index.html", "text/html");
        } else {
            request->send(404, "text/plain", "Index file not found.");
        }
    });

    server_.on("/api/initial-data", HTTP_GET, [this](AsyncWebServerRequest *request){
        JsonDocument doc;
        JsonObject sensors = doc["sensors"].to<JsonObject>();
        if (sensorManager_) {
            float temp = sensorManager_->getTemperature();
            float airHum = sensorManager_->getHumidity();
            float soilHum = sensorManager_->getSoilHumidity();
            float vpd = sensorManager_->getVpd();
            if (!isnan(temp)) sensors["temperature"] = temp; else sensors["temperature"] = nullptr;
            if (!isnan(airHum)) sensors["airHumidity"] = airHum; else sensors["airHumidity"] = nullptr;
            if (!isnan(soilHum)) sensors["soilHumidity"] = soilHum; else sensors["soilHumidity"] = nullptr;
            if (!isnan(vpd)) sensors["vpd"] = vpd; else sensors["vpd"] = nullptr;
        }

        JsonObject status = doc["status"].to<JsonObject>();
        if (targetDataManager_ && actuatorManager_) {
            JsonObject light = status["light"].to<JsonObject>();
            light["isOn"] = actuatorManager_->isLightRelayOn();
            struct tm lightOn = targetDataManager_->getLightOnTime();
            struct tm lightOff = targetDataManager_->getLightOffTime();
            char timeBuf[6];
            sprintf(timeBuf, "%02d:%02d", lightOn.tm_hour, lightOn.tm_min);
            light["onTime"] = String(timeBuf);
            sprintf(timeBuf, "%02d:%02d", lightOff.tm_hour, lightOff.tm_min);
            light["offTime"] = String(timeBuf);

            JsonObject humidifier = status["humidifier"].to<JsonObject>();
            humidifier["isOn"] = actuatorManager_->isHumidifierRelayOn();
            JsonObject dehumidifier = status["dehumidifier"].to<JsonObject>();
            dehumidifier["isOn"] = actuatorManager_->isDehumidifierRelayOn();
            float targetAirHum = targetDataManager_->getTargetAirHumidity();
            if (!isnan(targetAirHum)) humidifier["targetAirHumidity"] = targetAirHum; else humidifier["targetAirHumidity"] = nullptr;
        
            // Add new fields for alert and Telegram status
            if (targetDataManager_) { 
                status["targetAlertTemperature"] = targetDataManager_->getTargets().temperature; 
                status["temperatureAlertThreshold"] = targetDataManager_->getTemperatureAlertThreshold();
                status["humidityAlertThreshold"] = targetDataManager_->getHumidityAlertThreshold();
                
                String token = targetDataManager_->getTelegramBotToken();
                String chatId = targetDataManager_->getTelegramChatId();
                status["isTelegramConfigured"] = (!token.isEmpty() && !chatId.isEmpty());
            }
        }

        String jsonResponse;
        serializeJson(doc, jsonResponse);
        request->send(200, "application/json", jsonResponse);
    });

    server_.on("/api/sensors", HTTP_GET, [this](AsyncWebServerRequest *request){
        if (!sensorManager_) {
            Logger::error("GET /api/sensors: SensorManager not available.");
            request->send(500, "application/json", "{\"error\":\"SensorManager not available\"}");
            return;
        }
        JsonDocument doc;
        float temp = sensorManager_->getTemperature();
        float airHum = sensorManager_->getHumidity();
        float soilHum = sensorManager_->getSoilHumidity();
        float vpd = sensorManager_->getVpd();

        if (!isnan(temp)) doc["temperature"] = temp; else doc["temperature"] = nullptr;
        if (!isnan(airHum)) doc["airHumidity"] = airHum; else doc["airHumidity"] = nullptr;
        if (!isnan(soilHum)) doc["soilHumidity"] = soilHum; else doc["soilHumidity"] = nullptr;
        if (!isnan(vpd)) doc["vpd"] = vpd; else doc["vpd"] = nullptr;

        String jsonResponse;
        serializeJson(doc, jsonResponse);
        request->send(200, "application/json", jsonResponse);
    });

    server_.on("/api/status", HTTP_GET, [this](AsyncWebServerRequest *request){
        if (!targetDataManager_ || !actuatorManager_) {
            Logger::error("GET /api/status: DataManager or ActuatorManager not available.");
            request->send(500, "application/json", "{\"error\":\"DataManager or ActuatorManager not available\"}");
            return;
        }
        JsonDocument doc;
        JsonObject light = doc["light"].to<JsonObject>();
        light["isOn"] = actuatorManager_->isLightRelayOn();
        struct tm lightOn = targetDataManager_->getLightOnTime();
        struct tm lightOff = targetDataManager_->getLightOffTime();
        char timeBuf[6];
        sprintf(timeBuf, "%02d:%02d", lightOn.tm_hour, lightOn.tm_min);
        light["onTime"] = String(timeBuf);
        sprintf(timeBuf, "%02d:%02d", lightOff.tm_hour, lightOff.tm_min);
        light["offTime"] = String(timeBuf);

        JsonObject humidifier = doc["humidifier"].to<JsonObject>();
        humidifier["isOn"] = actuatorManager_->isHumidifierRelayOn();
        JsonObject dehumidifier = doc["dehumidifier"].to<JsonObject>();
        dehumidifier["isOn"] = actuatorManager_->isDehumidifierRelayOn();
        float targetAirHum = targetDataManager_->getTargetAirHumidity();
        if (!isnan(targetAirHum)) humidifier["targetAirHumidity"] = targetAirHum;
        else humidifier["targetAirHumidity"] = nullptr;

        String jsonResponse;
        serializeJson(doc, jsonResponse);
        request->send(200, "application/json", jsonResponse);
    });

    server_.on("/api/history", HTTP_GET, [this](AsyncWebServerRequest *request){
        if (!dataHistoryManager_) {
            Logger::error("GET /api/history: DataHistoryManager not available.");
            request->send(500, "application/json", "{\"error\":\"DataHistoryManager not available\"}");
            return;
        }
        Logger::info("/api/history: Request received. Sending simplified response.");
        request->send(200, "application/json", "{\"status\":\"history_ok_simplified\", \"data\":[]}");
    });

    server_.on("/api/targets", HTTP_POST,
        [](AsyncWebServerRequest *request){},
        NULL,
        [this](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
            GrowController::Logger::info("onBody /api/targets: index=%u, len=%u, total=%u", index, len, total);
            if (index + len == total) {
                GrowController::Logger::info("onBody /api/targets: Full body received (total %u bytes).", total);
                GrowController::Logger::info("Body content: %.*s", total, (char*)data);

                if (!targetDataManager_) {
                    GrowController::Logger::error("/api/targets POST: TargetDataManager is null!");
                    request->send(500, "application/json", "{\"error\":\"Internal server error: TargetDataManager not available\"}");
                    return;
                }
                JsonDocument doc;
                DeserializationError error = deserializeJson(doc, (const char*)data, total);
                if (error) {
                    GrowController::Logger::error("Failed to parse /api/targets JSON: %s.", error.c_str());
                    request->send(400, "application/json", "{\"error\":\"Invalid JSON format\"}");
                    return;
                }
                bool success = targetDataManager_->updateTargetsFromJson(doc);
                if (success) {
                   GrowController::Logger::info("/api/targets: Targets updated successfully from JSON.");
                   request->send(200, "application/json", "{\"success\":true, \"message\":\"Targets updated successfully.\"}");
                } else {
                   GrowController::Logger::error("/api/targets: Failed to apply targets from JSON.");
                   request->send(500, "application/json", "{\"error\":\"Failed to apply targets.\"}");
                }
            } else {
                GrowController::Logger::info("onBody /api/targets: Received chunk, waiting for more data (total: %u, received so far: %u).", total, index + len);
            }
        }
    );

    server_.onNotFound([this](AsyncWebServerRequest *request){ // [this] para capturar o contexto da classe se necessário
        Logger::warn("WebServer: Resource Not Found - URL: %s, Method: %s",
                     request->url().c_str(), request->methodToString());

        if (request->method() == HTTP_OPTIONS) {
            AsyncWebServerResponse *response = request->beginResponse(204);
            response->addHeader("Access-Control-Allow-Methods", "POST, GET, OPTIONS");
            response->addHeader("Access-Control-Allow-Headers", "Content-Type");
            request->send(response);
            return;
        }

        // ***** MODIFICAÇÃO IMPORTANTE *****
        // Verifica se a URL é /events para evitar que seja tratada pelo fallback do SPA
        if (request->url().equals("/events")) {
            Logger::error("WebServer: /events was incorrectly routed to onNotFound. SSE handler might not be registered or has issues.");
            request->send(500, "text/plain", "SSE endpoint misconfiguration. This URL is reserved for Server-Sent Events.");
            return; // Importante: não continua para o código abaixo que serve index.html
        }

        if (request->url().startsWith("/api/")) {
             request->send(404, "application/json", "{\"error\":\"API endpoint not found\"}");
        } else {
            // Fallback para SPAs: servir index.html para rotas desconhecidas que não são API
            // e não são /events.
            if (LittleFS.exists("/index.html.gz")) {
                request->send(LittleFS, "/index.html.gz", "text/html");
            } else if (LittleFS.exists("/index.html")) {
                request->send(LittleFS, "/index.html", "text/html");
            } else {
                request->send(404, "text/plain", "Resource Not Found and no index file available.");
            }
        }
    });

    DefaultHeaders::Instance().addHeader("Access-Control-Allow-Origin", "*");

    // Add new POST endpoint /api/telegram-config
    server_.on("/api/telegram-config", HTTP_POST,
        [](AsyncWebServerRequest *request){}, // No upload handler needed for simple JSON
        NULL, // No upload handler needed
        [this](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
            if (!targetDataManager_) {
                Logger::error("/api/telegram-config POST: TargetDataManager is null!");
                request->send(500, "application/json", "{\"error\":\"Internal server error: TargetDataManager not available\"}");
                return;
            }

            if (index + len == total) { // Ensure full body is received
                JsonDocument doc;
                DeserializationError error = deserializeJson(doc, (const char*)data, total);

                if (error) {
                    Logger::error("Failed to parse /api/telegram-config JSON: %s (body %u bytes).", error.c_str(), static_cast<unsigned int>(total));
                    request->send(400, "application/json", "{\"error\":\"Invalid JSON format\"}");
                    return;
                }

                if (!doc["botToken"].is<String>() || !doc["chatId"].is<String>()) {
                    Logger::error("/api/telegram-config POST: Missing or invalid 'botToken' or 'chatId'.");
                    request->send(400, "application/json", "{\"error\":\"Missing or invalid 'botToken' or 'chatId' fields\"}");
                    return;
                }

                String botToken = doc["botToken"].as<String>();
                String chatId = doc["chatId"].as<String>();

                bool success = targetDataManager_->updateTelegramConfig(botToken, chatId);

                if (success) {
                    Logger::info("/api/telegram-config: Telegram config updated successfully.");
                    request->send(200, "application/json", "{\"success\":true, \"message\":\"Telegram configuration saved successfully.\"}");
                } else {
                    Logger::error("/api/telegram-config: Failed to update Telegram config.");
                    request->send(500, "application/json", "{\"error\":\"Failed to update Telegram configuration on server.\"}");
                }
            }
        }
    );

    server_.begin();
    Logger::info("WebServerManager: HTTP server started on port %d.", port_);
}

// Esta função deve ser chamada periodicamente do loop principal do seu sketch .ino
void WebServerManager::handlePeriodicEvents() {
    sendSensorUpdateEvent();
    sendStatusUpdateEvent();
}

void WebServerManager::sendSensorUpdateEvent() {
    if (!sensorManager_ || events_.count() == 0) {
        return;
    }
    // Certifique-se que eventIntervalMs_ está definido e é um membro da classe
    // Por exemplo: private: unsigned long eventIntervalMs_ = 2000;
    if (millis() - lastSensorEventTime_ < eventIntervalMs_ && lastSensorEventTime_ != 0) {
        return;
    }

    JsonDocument doc;
    float temp = sensorManager_->getTemperature();
    float airHum = sensorManager_->getHumidity();
    float soilHum = sensorManager_->getSoilHumidity();
    float vpd = sensorManager_->getVpd();

    if (!isnan(temp)) doc["temperature"] = temp; else doc["temperature"] = nullptr;
    if (!isnan(airHum)) doc["airHumidity"] = airHum; else doc["airHumidity"] = nullptr;
    if (!isnan(soilHum)) doc["soilHumidity"] = soilHum; else doc["soilHumidity"] = nullptr;
    if (!isnan(vpd)) doc["vpd"] = vpd; else doc["vpd"] = nullptr;

    String jsonString;
    serializeJson(doc, jsonString);
    // Logger::debug("SSE Sending sensor_update: %s", jsonString.c_str()); // Log de depuração
    events_.send(jsonString.c_str(), "sensor_update", millis());
    lastSensorEventTime_ = millis();
}

void WebServerManager::sendStatusUpdateEvent() {
    if (!targetDataManager_ || !actuatorManager_ || events_.count() == 0) {
        return;
    }
    // Certifique-se que eventIntervalMs_ está definido
    if (millis() - lastStatusEventTime_ < eventIntervalMs_ && lastStatusEventTime_ != 0) {
        return;
    }

    JsonDocument doc;
    JsonObject light = doc["light"].to<JsonObject>();
    light["isOn"] = actuatorManager_->isLightRelayOn();
    struct tm lightOn = targetDataManager_->getLightOnTime();
    struct tm lightOff = targetDataManager_->getLightOffTime();
    char timeBuf[6];
    sprintf(timeBuf, "%02d:%02d", lightOn.tm_hour, lightOn.tm_min);
    light["onTime"] = String(timeBuf);
    sprintf(timeBuf, "%02d:%02d", lightOff.tm_hour, lightOff.tm_min);
    light["offTime"] = String(timeBuf);

    JsonObject humidifier = doc["humidifier"].to<JsonObject>();
    humidifier["isOn"] = actuatorManager_->isHumidifierRelayOn();
    JsonObject dehumidifier = doc["dehumidifier"].to<JsonObject>();
    dehumidifier["isOn"] = actuatorManager_->isDehumidifierRelayOn();
    float targetAirHum = targetDataManager_->getTargetAirHumidity();
    if (isnan(targetAirHum)) humidifier["targetAirHumidity"] = nullptr;
    else humidifier["targetAirHumidity"] = targetAirHum;

    // Add new fields for alert and Telegram status for SSE
    doc["targetAlertTemperature"] = targetDataManager_->getTargets().temperature;
    doc["temperatureAlertThreshold"] = targetDataManager_->getTemperatureAlertThreshold();
    doc["humidityAlertThreshold"] = targetDataManager_->getHumidityAlertThreshold();

    String token = targetDataManager_->getTelegramBotToken();
    String chatId = targetDataManager_->getTelegramChatId();
    doc["isTelegramConfigured"] = (!token.isEmpty() && !chatId.isEmpty());

    String jsonString;
    serializeJson(doc, jsonString);
    // Logger::debug("SSE Sending status_update: %s", jsonString.c_str()); // Log de depuração
    events_.send(jsonString.c_str(), "status_update", millis());
    lastStatusEventTime_ = millis();
}

} // namespace GrowController