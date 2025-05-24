#include "webServerManager.hpp"
#include <LittleFS.h>
#include <Arduino.h>    // Para String, etc.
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
    dataHistoryManager_(historyMgr), // << INICIALIZA NOVO MEMBRO
    server_(port),
    events_("/events"), // Define o endpoint para SSE
    port_(port)
{
    if (!sensorManager_ || !targetDataManager_ || !actuatorManager_ || !dataHistoryManager_) {
        // Logger::error("WebServerManager: Null manager pointer(s) passed to constructor!");
        // Lançar exceção ou marcar um estado de erro interno seria mais robusto.
    }
}

WebServerManager::~WebServerManager() {
    server_.end();
    events_.close(); // Fecha todos os clientes SSE
}

void WebServerManager::begin() {
    // LittleFS.begin() é chamado no main.cpp
    if (!LittleFS.exists("/index.html")) {
        Logger::warn("WebServerManager: index.html not found in LittleFS. Web UI might not work.");
    }

    server_.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");

    server_.on("/api/sensors", HTTP_GET, [this](AsyncWebServerRequest *request){
        if (!sensorManager_) {
            request->send(500, "application/json", "{\"error\":\"SensorManager not available\"}");
            return;
        }
        JsonDocument doc;
        float temp = sensorManager_->getTemperature();
        float airHum = sensorManager_->getHumidity();
        float soilHum = sensorManager_->getSoilHumidity();
        float vpd = sensorManager_->getVpd();

        if (!isnan(temp)) doc["temperature"] = temp;
        if (!isnan(airHum)) doc["airHumidity"] = airHum;
        if (!isnan(soilHum)) doc["soilHumidity"] = soilHum;
        if (!isnan(vpd)) doc["vpd"] = vpd;

        String jsonResponse;
        serializeJson(doc, jsonResponse);
        request->send(200, "application/json", jsonResponse);
    });

    server_.on("/api/status", HTTP_GET, [this](AsyncWebServerRequest *request){
        if (!targetDataManager_ || !actuatorManager_) {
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

        String jsonResponse;
        serializeJson(doc, jsonResponse);
        request->send(200, "application/json", jsonResponse);
    });

    // >>> NOVO ENDPOINT: /api/history (SIMPLIFICADO TEMPORARIAMENTE)
    server_.on("/api/history", HTTP_GET, [this](AsyncWebServerRequest *request){
        // Retorna uma resposta simples para testar o watchdog
        request->send(200, "application/json", "{\"status\":\"history_ok\"}");
    });

    // Handler para POST /api/targets (SIMPLIFICADO TEMPORARIAMENTE)
    server_.onRequestBody([this](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
            GrowController::Logger::info("onRequestBody: URL=%s, Method=%s, TotalSize=%u, Index=%u, Len=%u",
                                 request->url().c_str(),
                                 request->methodToString(),
                                 total, index, len);

        if (request->url() == "/api/targets" && request->method() == HTTP_POST) {
            if (index + len == total) { // Corpo completo recebido
                // Retorna uma resposta simples para testar o watchdog
                request->send(200, "application/json", "{\"success\":true, \"message\":\"Targets updated (simulated).\"}");
            }
        }
    });

    // Configuração do Server-Sent Events
    events_.onConnect([this](AsyncEventSourceClient *client){
        if(client->lastId()){
            // Logger::info("SSE Client Reconnected. Last ID: %u", client->lastId());
        } else {
            // Logger::info("SSE Client connected");
        }
        // Enviar estado inicial imediatamente após a conexão
        sendSensorUpdateEvent();
        sendStatusUpdateEvent();
    });
    server_.addHandler(&events_);

    server_.onNotFound([](AsyncWebServerRequest *request){
        // Logger::warn("WebServer: Resource Not Found - %s", request->url().c_str());
        if (request->url().startsWith("/api/")) {
             request->send(404, "application/json", "{\"error\":\"API endpoint not found\"}");
        } else {
            // Para SPAs, pode ser necessário sempre servir index.html para rotas desconhecidas
            // request->send(LittleFS, "/index.html", "text/html");
            // Mas serveStatic com setDefaultFile já deve tratar isso.
            request->send(404, "text/plain", "Resource Not Found");
        }
    });

    server_.begin();
    Logger::info("WebServerManager: HTTP server started on port %d.", port_);
}

// Envio de eventos SSE
void WebServerManager::sendSensorUpdateEvent() {
    if (!sensorManager_ || events_.count() == 0) { // Só envia se houver clientes SSE conectados
        return;
    }
    // Controle de frequência (opcional, mas bom para não sobrecarregar)
    if (millis() - lastSensorEventTime_ < eventIntervalMs_ && lastSensorEventTime_ != 0) {
        return;
    }
    
    JsonDocument doc;
    float temp = sensorManager_->getTemperature();
    float airHum = sensorManager_->getHumidity();
    float soilHum = sensorManager_->getSoilHumidity();
    float vpd = sensorManager_->getVpd();
    if (!isnan(temp)) doc["temperature"] = temp;
    if (!isnan(airHum)) doc["airHumidity"] = airHum;
    if (!isnan(soilHum)) doc["soilHumidity"] = soilHum;
    if (!isnan(vpd)) doc["vpd"] = vpd;

    String jsonString;
    serializeJson(doc, jsonString);
    // events_.send(jsonString.c_str(), "sensor_update", millis());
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