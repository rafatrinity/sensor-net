// src/network/webServerManager.cpp
#include "webServerManager.hpp"
#include <LittleFS.h>
#include <Arduino.h>
#include "utils/logger.hpp"

namespace GrowController {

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
    port_(port)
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

    bool indexExists = LittleFS.exists("/index.html.gz") || LittleFS.exists("/index.html");
    if (!indexExists) {
        Logger::warn("WebServerManager: index.html (ou .gz) não encontrado no LittleFS. A UI pode não funcionar.");
    } else {
        Logger::info("WebServerManager: index.html encontrado.");
    }

    // server_.serveStatic irá lidar com arquivos .gz automaticamente se o cliente aceitar.
    server_.serveStatic("/", LittleFS, "/").setDefaultFile("index.html.gz").setCacheControl("max-age=600");
    // Fallback para /index.html se /index.html.gz não for encontrado/aceito e index.html existir.
    // O serveStatic com setDefaultFile deve cobrir isso, mas um handler explícito para "/" pode ser usado como garantia.
    server_.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
        if (LittleFS.exists("/index.html.gz")) {
            request->send(LittleFS, "/index.html.gz", "text/html"); // A lib adiciona Content-Encoding: gzip se necessário
        } else if (LittleFS.exists("/index.html")) {
            request->send(LittleFS, "/index.html", "text/html");
        } else {
            request->send(404, "text/plain", "Index file not found.");
        }
    });


    // Novo endpoint unificado: /api/initial-data
    server_.on("/api/initial-data", HTTP_GET, [this](AsyncWebServerRequest *request){
        JsonDocument doc;

        // --- Sensores ---
        JsonObject sensors = doc["sensors"].to<JsonObject>();
        if (sensorManager_) {
            float temp = sensorManager_->getTemperature();
            float airHum = sensorManager_->getHumidity();
            float soilHum = sensorManager_->getSoilHumidity();
            float vpd = sensorManager_->getVpd();
            if (!isnan(temp)) sensors["temperature"] = temp;
            if (!isnan(airHum)) sensors["airHumidity"] = airHum;
            if (!isnan(soilHum)) sensors["soilHumidity"] = soilHum;
            if (!isnan(vpd)) sensors["vpd"] = vpd;
        }

        // --- Status/Atuadores ---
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
            float targetAirHum = targetDataManager_->getTargetAirHumidity();
            if (!isnan(targetAirHum)) humidifier["targetAirHumidity"] = targetAirHum;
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
        float targetAirHum = targetDataManager_->getTargetAirHumidity();
        if (!isnan(targetAirHum)) humidifier["targetAirHumidity"] = targetAirHum;
        else humidifier["targetAirHumidity"] = nullptr;

        String jsonResponse;
        serializeJson(doc, jsonResponse);
        request->send(200, "application/json", jsonResponse);
    });

    // Endpoint /api/history simplificado para garantir a compilação
    server_.on("/api/history", HTTP_GET, [this](AsyncWebServerRequest *request){
        if (!dataHistoryManager_) {
            Logger::error("GET /api/history: DataHistoryManager not available.");
            request->send(500, "application/json", "{\"error\":\"DataHistoryManager not available\"}");
            return;
        }
        // Retorna uma resposta simples para teste e para evitar erros de compilação
        // com getLastNRecords ou membros de HistoricDataPoint.
        // Você precisará implementar a lógica correta aqui depois.
        Logger::info("/api/history: Request received. Sending simplified response.");
        request->send(200, "application/json", "{\"status\":\"history_ok_simplified\", \"data\":[]}");
    });

    // Handler específico para POST /api/targets (mantido da sugestão anterior)
    server_.on("/api/targets", HTTP_POST,
        [](AsyncWebServerRequest *request){
            // Logger::info("/api/targets POST request received. Waiting for body.");
        },
        NULL, // onUpload (para uploads de arquivos)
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

    // Configuração do Server-Sent Events
    events_.onConnect([this](AsyncEventSourceClient *client){
        // Removida a tentativa de logar client->remoteIP() para evitar erro de compilação.
        if(client->lastId()){
            Logger::info("SSE Client Reconnected. Last ID: %u", client->lastId());
        } else {
            Logger::info("SSE Client connected.");
        }
        sendSensorUpdateEvent();
        sendStatusUpdateEvent();
    });
    server_.addHandler(&events_);
    Logger::info("WebServerManager: SSE endpoint /events configured.");

    server_.onNotFound([](AsyncWebServerRequest *request){
        Logger::warn("WebServer: Resource Not Found - URL: %s, Method: %s",
                     request->url().c_str(), request->methodToString());

        if (request->method() == HTTP_OPTIONS) { 
            AsyncWebServerResponse *response = request->beginResponse(204);
            response->addHeader("Access-Control-Allow-Methods", "POST, GET, OPTIONS");
            response->addHeader("Access-Control-Allow-Headers", "Content-Type");
            request->send(response);
            return;
        }

        if (request->url().startsWith("/api/")) {
             request->send(404, "application/json", "{\"error\":\"API endpoint not found\"}");
        } else {
            // Para SPAs, servir index.html para rotas desconhecidas que não sejam API.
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

    server_.begin();
    Logger::info("WebServerManager: HTTP server started on port %d.", port_);
}

void WebServerManager::sendSensorUpdateEvent() {
    if (!sensorManager_ || events_.count() == 0) {
        return;
    }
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
    events_.send(jsonString.c_str(), "sensor_update", millis());
    lastSensorEventTime_ = millis();
}

void WebServerManager::sendStatusUpdateEvent() {
    if (!targetDataManager_ || !actuatorManager_ || events_.count() == 0) {
        return;
    }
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
    float targetAirHum = targetDataManager_->getTargetAirHumidity();
    if (isnan(targetAirHum)) humidifier["targetAirHumidity"] = nullptr;
    else humidifier["targetAirHumidity"] = targetAirHum;

    String jsonString;
    serializeJson(doc, jsonString);
    events_.send(jsonString.c_str(), "status_update", millis());
    lastStatusEventTime_ = millis();
}

} // namespace GrowController