#include "alerts/AlertManager.hpp"
#include "GrowController/TelegramManager.hpp" // For TelegramManager
// #include <WiFiClientSecure.h> // Keep include for now, might be needed by TelegramManager via includes, review later if it can be removed from here
// #include <UniversalTelegramBot.h> // Keep include for now

// WiFiClientSecure clientSecure; // REMOVE
// UniversalTelegramBot* bot_ptr = nullptr; // REMOVE

namespace GrowController {

AlertManager::AlertManager(SensorManager* sensorMgr, TargetDataManager* targetMgr, GrowController::TelegramManager* telegramMgr) :
    sensorManager_(sensorMgr),
    targetDataManager_(targetMgr),
    telegramManager_(telegramMgr)
{
    if (!sensorManager_) {
        Logger::error("AlertManager: SensorManager pointer is null!");
    }
    if (!targetDataManager_) {
        Logger::error("AlertManager: TargetDataManager pointer is null!");
    }
    if (!telegramManager_) {
        Logger::error("AlertManager: TelegramManager pointer is null!");
    }
}

void AlertManager::begin() {
    Logger::info("AlertManager: Initialized. Alerts will be sent via TelegramManager if configured.");
    // If other non-Telegram initializations were here, they would remain.
}

void AlertManager::sendTelegramMessage(const String& message) {
    if (!telegramManager_) {
        Logger::error("AlertManager: TelegramManager not available to send message.");
        return;
    }
    // Optional: Check if telegramManager is enabled/configured if such a method exists
    // if (!telegramManager_->isEnabled()) {
    //     Logger::debug("AlertManager: TelegramManager is not enabled. Message not sent: %s", message.c_str());
    //     return;
    // }
    Logger::info("AlertManager: Relaying message to TelegramManager: %s", message.c_str());
    telegramManager_->sendMessage(message); // Assumes sendMessage is public in TelegramManager
}

void AlertManager::checkAlerts() {
    if (!sensorManager_ || !targetDataManager_) {
        Logger::error("AlertManager: Gerenciadores de sensor ou alvos não disponíveis!");
        return;
    }
    if (!telegramManager_ ) {
        Logger::debug("AlertManager: TelegramManager not available. Skipping alert checks.");
        return;
    }
    // Optional: Add if (!telegramManager_->isEnabled()) return;

    // Leitura dos sensores
    float currentTemperature = sensorManager_->getTemperature();
    float targetTemperature = targetDataManager_->getTargets().temperature;
    float tempThreshold = targetDataManager_->getTemperatureAlertThreshold();

    float currentHumidity = sensorManager_->getHumidity();
    float targetHumidity = targetDataManager_->getTargetAirHumidity();
    float humThreshold = targetDataManager_->getHumidityAlertThreshold();

    Logger::debug("AlertManager: Leituras - Temp: %.1f°C (alvo: %.1f±%.1f°C), Umid: %.1f%% (alvo: %.1f±%.1f%%)",
                 currentTemperature, targetTemperature, tempThreshold,
                 currentHumidity, targetHumidity, humThreshold);

    unsigned long currentTime = millis();
    String message = "";

    // Lógica de alerta de temperatura
    if (!isnan(currentTemperature) && !isnan(targetTemperature) && !isnan(tempThreshold) && tempThreshold > 0) {
        float upperTempLimit = targetTemperature + tempThreshold;
        float lowerTempLimit = targetTemperature - tempThreshold;

        if (currentTemperature > upperTempLimit || currentTemperature < lowerTempLimit) {
            Logger::warn("AlertManager: Temperatura fora dos limites! %.1f°C (limites: %.1f-%.1f°C)",
                        currentTemperature, lowerTempLimit, upperTempLimit);
            
            if (!tempAlertActive_ || (currentTime - lastTempAlertSentTime_ > ALERT_RESEND_INTERVAL_MS)) {
                message = String("⚠️ ALERTA TEMPERATURA!\n") +
                         "Atual: " + String(currentTemperature, 1) + "°C\n" +
                         "Alvo: " + String(targetTemperature, 1) + "°C (±" + String(tempThreshold, 1) + "°C)\n" +
                         "Limites: " + String(lowerTempLimit, 1) + "°C - " + String(upperTempLimit, 1) + "°C";
                
                Logger::info("AlertManager: Enviando alerta de temperatura...");
                sendTelegramMessage(message);
                tempAlertActive_ = true;
                lastTempAlertSentTime_ = currentTime;
            }
        } else if (tempAlertActive_) {
            Logger::info("AlertManager: Temperatura normalizada: %.1f°C", currentTemperature);
            message = String("✅ Temperatura normalizada\n") +
                     "Atual: " + String(currentTemperature, 1) + "°C";
            sendTelegramMessage(message);
            tempAlertActive_ = false;
        }
    } else if (tempAlertActive_) {
        Logger::warn("AlertManager: Dados de temperatura inválidos durante alerta ativo");
        tempAlertActive_ = false;
    }

    // Lógica de alerta de umidade
    if (!isnan(currentHumidity) && !isnan(targetHumidity) && !isnan(humThreshold) && humThreshold > 0) {
        float upperHumLimit = targetHumidity + humThreshold;
        float lowerHumLimit = targetHumidity - humThreshold;

        if (currentHumidity > upperHumLimit || currentHumidity < lowerHumLimit) {
            Logger::warn("AlertManager: Umidade fora dos limites! %.1f%% (limites: %.1f-%.1f%%)",
                        currentHumidity, lowerHumLimit, upperHumLimit);
            
            if (!humAlertActive_ || (currentTime - lastHumAlertSentTime_ > ALERT_RESEND_INTERVAL_MS)) {
                message = String("⚠️ ALERTA UMIDADE!\n") +
                         "Atual: " + String(currentHumidity, 1) + "%\n" +
                         "Alvo: " + String(targetHumidity, 1) + "% (±" + String(humThreshold, 1) + "%)\n" +
                         "Limites: " + String(lowerHumLimit, 1) + "% - " + String(upperHumLimit, 1) + "%";
                
                Logger::info("AlertManager: Enviando alerta de umidade...");
                sendTelegramMessage(message);
                humAlertActive_ = true;
                lastHumAlertSentTime_ = currentTime;
            }
        } else if (humAlertActive_) {
            Logger::info("AlertManager: Umidade normalizada: %.1f%%", currentHumidity);
            message = String("✅ Umidade normalizada\n") +
                     "Atual: " + String(currentHumidity, 1) + "%";
            sendTelegramMessage(message);
            humAlertActive_ = false;
        }
    } else if (humAlertActive_) {
        Logger::warn("AlertManager: Dados de umidade inválidos durante alerta ativo");
        humAlertActive_ = false;
    }
}

} // namespace GrowController
