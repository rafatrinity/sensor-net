#include "network/telegramManager.hpp"
#include <time.h>

namespace GrowController {

TelegramManager::TelegramManager(TargetDataManager* targetMgr, 
                               SensorManager* sensorMgr,
                               ActuatorManager* actuatorMgr) 
    : targetDataManager_(targetMgr)
    , sensorManager_(sensorMgr)
    , actuatorManager_(actuatorMgr)
    , bot_(nullptr) {
    
    if (!targetDataManager_) {
        Logger::error("TelegramManager: TargetDataManager pointer é nulo!");
    }
    if (!sensorManager_) {
        Logger::error("TelegramManager: SensorManager pointer é nulo!");
    }
    if (!actuatorManager_) {
        Logger::error("TelegramManager: ActuatorManager pointer é nulo!");
    }
}

void TelegramManager::begin() {
    Logger::info("TelegramManager: Iniciando configuração...");
    
    // Obter credenciais do TargetDataManager
    checkCredentialsUpdate();
    
    // Configurar cliente seguro
    client_.setInsecure(); // Necessário para ESP32
    
    if (!botToken_.isEmpty() && !chatId_.isEmpty()) {
        // Criar instância do bot
        bot_.reset(new UniversalTelegramBot(botToken_, client_));
        
        // Criar tarefa FreeRTOS
        xTaskCreate(
            taskFunction,
            "TelegramTask",
            STACK_SIZE,
            this,
            PRIORITY,
            &taskHandle_
        );
        
        Logger::info("TelegramManager: Tarefa iniciada com sucesso");
    } else {
        Logger::warn("TelegramManager: Token ou ChatID não configurados");
    }
}

void TelegramManager::taskFunction(void* pvParameters) {
    auto* manager = static_cast<TelegramManager*>(pvParameters);
    
    while (true) {
        manager->processNewMessages();
        vTaskDelay(pdMS_TO_TICKS(CHECK_INTERVAL_MS));
    }
}

void TelegramManager::processNewMessages() {
    if (!bot_ || botToken_.isEmpty() || chatId_.isEmpty()) {
        return;
    }

    int numNewMessages = bot_->getUpdates(bot_->last_message_received + 1);

    for (int i = 0; i < numNewMessages; i++) {
        const String& chat_id = bot_->messages[i].chat_id;
        const String& text = bot_->messages[i].text;
        const String& from_name = bot_->messages[i].from_name;

        if (!validateChatId(chat_id)) {
            Logger::warn("TelegramManager: Mensagem recebida de chat_id não autorizado: %s", chat_id.c_str());
            continue;
        }

        handleCommand(text, chat_id, from_name);
    }
}

bool TelegramManager::validateChatId(const String& chat_id) const {
    return chat_id == chatId_;
}

void TelegramManager::handleCommand(const String& text, const String& chat_id, const String& from_name) {
    Logger::info("TelegramManager: Comando recebido de %s: %s", from_name.c_str(), text.c_str());
    
    if (text == "/status") {
        handleStatusCommand(chat_id);
    }
    else if (text.startsWith("/set_target_humidity ")) {
        handleSetTargetHumidity(chat_id, text.substring(19));
    }
    else if (text.startsWith("/set_target_temperature ")) {
        handleSetTargetTemperature(chat_id, text.substring(22));
    }
    else if (text.startsWith("/set_light_on_time ")) {
        handleSetLightTime(chat_id, text.substring(17), true);
    }
    else if (text.startsWith("/set_light_off_time ")) {
        handleSetLightTime(chat_id, text.substring(18), false);
    }
    else if (text == "/help") {
        handleHelpCommand(chat_id);
    }
    else {
        String helpMsg = "Comando não reconhecido. Use /help para ver os comandos disponíveis.";
        sendMessage(helpMsg);
    }
}

void TelegramManager::handleStatusCommand(const String& chat_id) {
    String message = "📊 Status do Sistema:\n\n";
    message += formatSensorStatus();
    message += "\n";
    message += formatActuatorStatus();
    message += "\n";
    message += formatTargetValues();
    
    sendMessage(message);
}

String TelegramManager::formatSensorStatus() const {
    String status = "🌡️ Sensores:\n";
    status += String("Temperatura: ") + String(sensorManager_->getTemperature(), 1) + "°C\n";
    status += String("Umidade do Ar: ") + String(sensorManager_->getHumidity(), 1) + "%\n";
    status += String("Umidade do Solo: ") + String(sensorManager_->getSoilHumidity(), 1) + "%\n";
    status += String("VPD: ") + String(sensorManager_->getVpd(), 2) + " kPa";
    return status;
}

String TelegramManager::formatActuatorStatus() const {
    String status = "⚙️ Atuadores:\n";
    status += String("Luz: ") + (actuatorManager_->isLightRelayOn() ? "Ligada" : "Desligada") + "\n";
    status += String("Umidificador: ") + (actuatorManager_->isHumidifierRelayOn() ? "Ligado" : "Desligado");
    return status;
}

String TelegramManager::formatTargetValues() const {
    auto targets = targetDataManager_->getTargets();
    String status = "🎯 Valores Alvo:\n";
    status += String("Temperatura: ") + String(targets.temperature, 1) + "°C\n";
    status += String("Umidade: ") + String(targets.airHumidity, 1) + "%\n";
    
    char timeStr[6];
    strftime(timeStr, sizeof(timeStr), "%H:%M", &targets.lightOnTime);
    status += String("Luz Liga: ") + timeStr + "\n";
    
    strftime(timeStr, sizeof(timeStr), "%H:%M", &targets.lightOffTime);
    status += String("Luz Desliga: ") + timeStr;
    return status;
}

void TelegramManager::sendMessage(const String& message) {
    if (!bot_ || chatId_.isEmpty()) {
        Logger::error("TelegramManager: Tentativa de envio com configuração inválida");
        return;
    }

    if (bot_->sendMessage(chatId_, message, "")) {
        Logger::debug("TelegramManager: Mensagem enviada com sucesso");
    } else {
        Logger::error("TelegramManager: Falha ao enviar mensagem");
    }
}

void TelegramManager::handleSetTargetHumidity(const String& chat_id, const String& param) {
    float humidity = param.toFloat();
    if (humidity < 0 || humidity > 100) {
        sendMessage("❌ Erro: Umidade deve estar entre 0 e 100%");
        return;
    }

    JsonDocument doc;
    doc["targetAirHumidity"] = humidity;

    if (targetDataManager_->updateTargetsFromJson(doc)) {
        String msg = "✅ Umidade alvo atualizada para " + String(humidity, 1) + "%";
        sendMessage(msg);
    } else {
        sendMessage("❌ Erro ao atualizar umidade alvo");
    }
}

void TelegramManager::handleSetTargetTemperature(const String& chat_id, const String& param) {
    float temp = param.toFloat();
    if (temp < 0 || temp > 50) {
        sendMessage("❌ Erro: Temperatura deve estar entre 0 e 50°C");
        return;
    }

    JsonDocument doc;
    doc["temperature"] = temp;

    if (targetDataManager_->updateTargetsFromJson(doc)) {
        String msg = "✅ Temperatura alvo atualizada para " + String(temp, 1) + "°C";
        sendMessage(msg);
    } else {
        sendMessage("❌ Erro ao atualizar temperatura alvo");
    }
}

void TelegramManager::handleSetLightTime(const String& chat_id, const String& param, bool isOn) {
    // Validar formato HH:MM
    if (param.length() != 5 || param[2] != ':') {
        sendMessage("❌ Erro: Formato inválido. Use HH:MM (ex: 06:00)");
        return;
    }

    JsonDocument doc;
    doc[isOn ? "lightOnTime" : "lightOffTime"] = param;

    if (targetDataManager_->updateTargetsFromJson(doc)) {
        String msg = "✅ Horário de " + String(isOn ? "ligar" : "desligar") + 
                    " luz atualizado para " + param;
        sendMessage(msg);
    } else {
        sendMessage("❌ Erro ao atualizar horário da luz");
    }
}

void TelegramManager::handleHelpCommand(const String& chat_id) {
    String helpMsg = "📝 Comandos disponíveis:\n\n";
    helpMsg += "/status - Mostra status atual do sistema\n";
    helpMsg += "/set_target_humidity XX.X - Define umidade alvo\n";
    helpMsg += "/set_target_temperature XX.X - Define temperatura alvo\n";
    helpMsg += "/set_light_on_time HH:MM - Define horário para ligar luz\n";
    helpMsg += "/set_light_off_time HH:MM - Define horário para desligar luz\n";
    helpMsg += "/help - Mostra esta mensagem de ajuda";
    
    sendMessage(helpMsg);
}

void TelegramManager::checkCredentialsUpdate() {
    String newToken = targetDataManager_->getTelegramBotToken();
    String newChatId = targetDataManager_->getTelegramChatId();

    if (newToken != botToken_ || newChatId != chatId_) {
        Logger::info("TelegramManager: Atualizando credenciais");
        botToken_ = newToken;
        chatId_ = newChatId;
        
        if (!botToken_.isEmpty() && !chatId_.isEmpty()) {
            bot_.reset(new UniversalTelegramBot(botToken_, client_));
        } else {
            bot_.reset();
        }
    }
}

bool TelegramManager::isEnabled() const {
    return bot_ != nullptr && !botToken_.isEmpty() && !chatId_.isEmpty();
}

} // namespace GrowController
