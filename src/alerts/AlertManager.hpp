#ifndef ALERT_MANAGER_HPP
#define ALERT_MANAGER_HPP

#include <Arduino.h>
#include "sensors/sensorManager.hpp"
#include "data/targetDataManager.hpp"
#include "utils/logger.hpp"

// Forward declare if needed, or include directly
// #include <WiFiClientSecure.h> 
// #include <UniversalTelegramBot.h>

// It's better to forward declare and include in CPP if possible,
// but for simplicity in this subtask, direct includes are fine if worker handles it.
// Assuming WiFiClientSecure and UniversalTelegramBot will be available.

namespace GrowController {

class AlertManager {
public:
    AlertManager(SensorManager* sensorMgr, TargetDataManager* targetMgr);
    void begin(); // To initialize bot, etc.
    void checkAlerts();

private:
    SensorManager* sensorManager_;
    TargetDataManager* targetDataManager_;
    
    // Telegram Bot related members
    String botToken_;
    String chatId_;
    // WiFiClientSecure clientSecure_; // If using UniversalTelegramBot with secure connection
    // UniversalTelegramBot* bot_;     // Pointer to the bot instance

    // State to prevent spamming alerts
    bool tempAlertActive_ = false;
    bool humAlertActive_ = false;
    
    unsigned long lastTempAlertSentTime_ = 0;
    unsigned long lastHumAlertSentTime_ = 0;
    static const unsigned long ALERT_RESEND_INTERVAL_MS = 30 * 60 * 1000; // e.g., 30 minutes

    void sendTelegramMessage(const String& message);
};

} // namespace GrowController

#endif // ALERT_MANAGER_HPP
