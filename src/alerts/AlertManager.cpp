#include "alerts/AlertManager.hpp"
#include <WiFiClientSecure.h> // For HTTPS
#include <UniversalTelegramBot.h> // Chosen Telegram library

// Define bot_ and clientSecure_ instances here if they are not pointers in HPP
WiFiClientSecure clientSecure; // Global or static if preferred, or member
UniversalTelegramBot* bot_ptr = nullptr; // Global pointer for the bot instance

namespace GrowController {

AlertManager::AlertManager(SensorManager* sensorMgr, TargetDataManager* targetMgr) :
    sensorManager_(sensorMgr),
    targetDataManager_(targetMgr)
    // bot_(nullptr) // Initialize pointer if it's a member
    {
    if (!sensorManager_) {
        Logger::error("AlertManager: SensorManager pointer is null!");
    }
    if (!targetDataManager_) {
        Logger::error("AlertManager: TargetDataManager pointer is null!");
    }
}

void AlertManager::begin() {
    botToken_ = targetDataManager_->getTelegramBotToken();
    chatId_ = targetDataManager_->getTelegramChatId();

    if (!botToken_.isEmpty() && !chatId_.isEmpty()) {
        // Configure WiFiClientSecure for ESP32
        // clientSecure_.setCACert(TELEGRAM_CERTIFICATE_ROOT); // Optional: for certificate pinning
        // For ESP32, setInsecure() can be used if not doing certificate pinning,
        // but it's less secure. Proper certificate handling is recommended for production.
        clientSecure.setInsecure(); // For simplicity in this example. NOT RECOMMENDED FOR PRODUCTION.
        
        // bot_ = new UniversalTelegramBot(botToken_, clientSecure_);
        // Or if bot_ptr is global/static:
        if (bot_ptr == nullptr) {
            bot_ptr = new UniversalTelegramBot(botToken_, clientSecure);
        } else { // Update token if it changed
            //delete bot_ptr; // this might invalidate clientSecure if it was passed by pointer
            //bot_ptr = new UniversalTelegramBot(botToken_, clientSecure);
            // Simpler: assume token doesn't change after first init or handle bot recreation carefully.
            // For now, we initialize once. If token/chatId can change at runtime and bot needs re-init,
            // 'begin' might need to be callable multiple times or handle this.
        }
        
        if (bot_ptr) { // Check if bot_ (or bot_ptr) was initialized
            Logger::info("AlertManager: Telegram Bot initialized. Token: [%s...], ChatID: [%s]", botToken_.substring(0,5).c_str(), chatId_.c_str());
            // Optional: Send a startup message
            // sendTelegramMessage("GrowController alerts activated.");
        } else {
            Logger::error("AlertManager: Failed to initialize Telegram Bot.");
        }
    } else {
        Logger::warn("AlertManager: Telegram Bot Token or Chat ID is not configured. Alerts disabled.");
    }
}

void AlertManager::sendTelegramMessage(const String& message) {
    // if (!bot_ || botToken_.isEmpty() || chatId_.isEmpty()) { // if bot_ is a member
    if (!bot_ptr || botToken_.isEmpty() || chatId_.isEmpty()) { // if bot_ptr is global
        // Logger::debug("AlertManager: Telegram not configured or bot not initialized, message not sent: %s", message.c_str());
        return;
    }

    Logger::info("AlertManager: Sending Telegram message: %s", message.c_str());
    // if (bot_->sendMessage(chatId_, message, "")) { // if bot_ is a member
    if (bot_ptr->sendMessage(chatId_, message, "")) { // if bot_ptr is global
        Logger::info("AlertManager: Telegram message sent successfully.");
    } else {
        Logger::warn("AlertManager: Failed to send Telegram message.");
        // Consider logging bot_->last_error_message or similar if available
    }
}

void AlertManager::checkAlerts() {
    if (!sensorManager_ || !targetDataManager_) {
        // Logger::debug("AlertManager: Managers not available.");
        return;
    }
    
    // Refresh token and chatID in case they were updated via UI
    // This might be inefficient if called very frequently. Consider a better way if needed.
    String currentToken = targetDataManager_->getTelegramBotToken();
    String currentChatId = targetDataManager_->getTelegramChatId();

    if (currentToken.isEmpty() || currentChatId.isEmpty()) {
        // Logger::debug("AlertManager: Telegram not configured. Skipping alert checks.");
        if (bot_ptr) { // If it was configured and now it's not, clean up.
            delete bot_ptr;
            bot_ptr = nullptr;
            Logger::info("AlertManager: Telegram configuration removed, bot instance deleted.");
        }
        botToken_ = ""; // Clear local copies
        chatId_ = "";
        return;
    }

    // If config changed, re-initialize bot (simple re-init on change)
    if (currentToken != botToken_ || currentChatId != chatId_) {
        Logger::info("AlertManager: Telegram configuration changed. Re-initializing bot.");
        if (bot_ptr) {
            delete bot_ptr;
            bot_ptr = nullptr;
        }
        botToken_ = currentToken;
        chatId_ = currentChatId;
        // Call begin again, or parts of it
        clientSecure.setInsecure(); // Ensure client is set up for new bot instance
        bot_ptr = new UniversalTelegramBot(botToken_, clientSecure);
        if (bot_ptr) {
            Logger::info("AlertManager: Telegram Bot re-initialized with new config.");
        } else {
            Logger::error("AlertManager: Failed to re-initialize Telegram Bot with new config.");
            return; // Can't send alerts if bot fails
        }
    }
    
    // If bot_ptr is still null after trying to init/re-init, means setup failed.
    if (!bot_ptr) {
        // Logger::debug("AlertManager: Bot not initialized. Skipping alert checks.");
        return;
    }

    float currentTemperature = sensorManager_->getTemperature();
    float targetTemperature = targetDataManager_->getTargets().temperature; // Base alert temp
    float tempThreshold = targetDataManager_->getTemperatureAlertThreshold();

    float currentHumidity = sensorManager_->getHumidity();
    float targetHumidity = targetDataManager_->getTargetAirHumidity(); // Base target hum
    float humThreshold = targetDataManager_->getHumidityAlertThreshold();

    unsigned long currentTime = millis();
    String message = "";

    // Temperature Alert Logic
    if (!isnan(currentTemperature) && !isnan(targetTemperature) && !isnan(tempThreshold) && tempThreshold > 0) {
        float upperTempLimit = targetTemperature + tempThreshold;
        float lowerTempLimit = targetTemperature - tempThreshold;

        if (currentTemperature > upperTempLimit || currentTemperature < lowerTempLimit) {
            if (!tempAlertActive_ || (currentTime - lastTempAlertSentTime_ > ALERT_RESEND_INTERVAL_MS)) {
                message = String("ALERTA TEMPERATURA!\n") +
                          "Atual: " + String(currentTemperature, 1) + "°C\n" +
                          "Alvo: " + String(targetTemperature, 1) + "°C (±" + String(tempThreshold, 1) + "°C)\n" +
                          "Limites: " + String(lowerTempLimit, 1) + "°C - " + String(upperTempLimit, 1) + "°C";
                sendTelegramMessage(message);
                tempAlertActive_ = true;
                lastTempAlertSentTime_ = currentTime;
            }
        } else {
            if (tempAlertActive_) {
                // Optional: Send a "back to normal" message
                // message = String("Temperatura normalizada.\n") +
                //           "Atual: " + String(currentTemperature, 1) + "°C";
                // sendTelegramMessage(message);
                Logger::info("AlertManager: Temperature is back in range.");
                tempAlertActive_ = false;
            }
        }
    } else {
         if (tempAlertActive_) { // If it was active and now data is NAN, consider it resolved or log warning
            Logger::warn("AlertManager: Temperature data became invalid while alert was active.");
            tempAlertActive_ = false;
         }
    }

    // Humidity Alert Logic
    if (!isnan(currentHumidity) && !isnan(targetHumidity) && !isnan(humThreshold) && humThreshold > 0) {
        float upperHumLimit = targetHumidity + humThreshold;
        float lowerHumLimit = targetHumidity - humThreshold;

        if (currentHumidity > upperHumLimit || currentHumidity < lowerHumLimit) {
            if (!humAlertActive_ || (currentTime - lastHumAlertSentTime_ > ALERT_RESEND_INTERVAL_MS)) {
                message = String("ALERTA UMIDADE!\n") +
                          "Atual: " + String(currentHumidity, 1) + "%\n" +
                          "Alvo: " + String(targetHumidity, 1) + "% (±" + String(humThreshold, 1) + "%)\n" +
                          "Limites: " + String(lowerHumLimit, 1) + "% - " + String(upperHumLimit, 1) + "%";
                sendTelegramMessage(message);
                humAlertActive_ = true;
                lastHumAlertSentTime_ = currentTime;
            }
        } else {
            if (humAlertActive_) {
                // Optional: Send a "back to normal" message
                // message = String("Umidade normalizada.\n") +
                //           "Atual: " + String(currentHumidity, 1) + "%";
                // sendTelegramMessage(message);
                Logger::info("AlertManager: Humidity is back in range.");
                humAlertActive_ = false;
            }
        }
    } else {
        if (humAlertActive_) { // If it was active and now data is NAN, consider it resolved or log warning
            Logger::warn("AlertManager: Humidity data became invalid while alert was active.");
            humAlertActive_ = false;
        }
    }
}

} // namespace GrowController
