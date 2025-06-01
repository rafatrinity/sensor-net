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
    Logger::info("AlertManager: Iniciando configuração do sistema de alertas...");
    
    botToken_ = targetDataManager_->getTelegramBotToken();
    chatId_ = targetDataManager_->getTelegramChatId();

    Logger::debug("AlertManager: Token completo obtido [%s]", 
                 botToken_.isEmpty() ? "VAZIO" : botToken_.c_str());
    Logger::debug("AlertManager: Chat ID obtido [%s]", 
                 chatId_.isEmpty() ? "VAZIO" : chatId_.c_str());
    Logger::info("AlertManager: Status da configuração - Token: %s, ChatID: %s", 
                botToken_.isEmpty() ? "não configurado" : "configurado", 
                chatId_.isEmpty() ? "não configurado" : "configurado");

    if (!botToken_.isEmpty() && !chatId_.isEmpty()) {
        Logger::info("AlertManager: Configurando conexão segura...");
        clientSecure.setInsecure();
        
        if (bot_ptr == nullptr) {
            Logger::info("AlertManager: Criando nova instância do bot...");
            bot_ptr = new UniversalTelegramBot(botToken_, clientSecure);
            if (bot_ptr) {
                Logger::info("AlertManager: Bot Telegram inicializado! Últimos 8 caracteres do token: [%s]", 
                            botToken_.substring(botToken_.length() - 8).c_str());
                Logger::debug("AlertManager: Testando comunicação com chat ID [%s]...", chatId_.c_str());
                sendTelegramMessage("🟢 Sistema de alertas do GrowController iniciado.");
            } else {
                Logger::error("AlertManager: Falha ao criar instância do bot!");
            }
        } else {
            Logger::info("AlertManager: Bot já existe, mantendo configuração atual...");
            Logger::debug("AlertManager: Usando token terminado em [%s] e chat ID [%s]", 
                         botToken_.substring(botToken_.length() - 8).c_str(), 
                         chatId_.c_str());
        }
    } else {
        Logger::warn("AlertManager: Token ou ChatID do Telegram não configurados. Sistema de alertas desabilitado.");
        Logger::debug("AlertManager: Token %s, ChatID %s", 
                     botToken_.isEmpty() ? "está vazio" : "tem " + String(botToken_.length()) + " caracteres",
                     chatId_.isEmpty() ? "está vazio" : "tem " + String(chatId_.length()) + " caracteres");
    }
}

void AlertManager::sendTelegramMessage(const String& message) {
    if (!bot_ptr || botToken_.isEmpty() || chatId_.isEmpty()) {
        Logger::error("AlertManager: Tentativa de envio de mensagem com configuração inválida");
        Logger::debug("AlertManager: Estado atual da configuração:");
        Logger::debug(" - Bot: %s", bot_ptr ? "instância válida" : "NULO");
        Logger::debug(" - Token: %s", botToken_.isEmpty() ? "VAZIO" : 
                     "configurado [últimos 8 caracteres: " + botToken_.substring(botToken_.length() - 8) + "]");
        Logger::debug(" - ChatID: %s", chatId_.isEmpty() ? "VAZIO" : chatId_.c_str());
        return;
    }

    Logger::info("AlertManager: Enviando mensagem para Telegram...");
    Logger::debug("AlertManager: Detalhes do envio:");
    Logger::debug(" - Chat ID destino: [%s]", chatId_.c_str());
    Logger::debug(" - Token usado: [...%s]", botToken_.substring(botToken_.length() - 8).c_str());
    Logger::debug(" - Mensagem: %s", message.c_str());

    if (bot_ptr->sendMessage(chatId_, message, "")) {
        Logger::info("AlertManager: Mensagem enviada com sucesso para chat [%s]!", chatId_.c_str());
    } else {
        Logger::error("AlertManager: Falha ao enviar mensagem para o Telegram");
        Logger::debug("AlertManager: Detalhes da falha - Chat ID: [%s], Token final: [...%s]", 
                     chatId_.c_str(), botToken_.substring(botToken_.length() - 8).c_str());
        
        // Tenta enviar uma nova mensagem em caso de erro
        if (bot_ptr->sendMessage(chatId_, "⚠️ Erro ao enviar mensagem anterior", "")) {
            Logger::info("AlertManager: Mensagem de erro enviada com sucesso");
        } else {
            Logger::error("AlertManager: Falha completa na comunicação com Telegram");
            Logger::debug("AlertManager: Verifique se o token [...%s] e chat ID [%s] estão corretos", 
                         botToken_.substring(botToken_.length() - 8).c_str(), chatId_.c_str());
        }
    }
}

void AlertManager::checkAlerts() {
    if (!sensorManager_ || !targetDataManager_) {
        Logger::error("AlertManager: Gerenciadores de sensor ou alvos não disponíveis!");
        return;
    }
    
    String currentToken = targetDataManager_->getTelegramBotToken();
    String currentChatId = targetDataManager_->getTelegramChatId();

    if (currentToken.isEmpty() || currentChatId.isEmpty()) {
        Logger::debug("AlertManager: Configuração do Telegram não encontrada [Token: %s, ChatID: %s]", 
                     currentToken.isEmpty() ? "vazio" : "presente",
                     currentChatId.isEmpty() ? "vazio" : "presente");
        if (bot_ptr) {
            delete bot_ptr;
            bot_ptr = nullptr;
            Logger::info("AlertManager: Bot desativado por falta de configuração");
        }
        botToken_ = "";
        chatId_ = "";
        return;
    }

    // Verifica se a configuração mudou
    if (currentToken != botToken_ || currentChatId != chatId_) {
        Logger::info("AlertManager: Mudança na configuração detectada");
        Logger::debug("AlertManager: Token antigo [%s...] -> novo [%s...]", 
                     botToken_.isEmpty() ? "vazio" : botToken_.substring(0,8).c_str(),
                     currentToken.substring(0,8).c_str());
        
        if (bot_ptr) {
            delete bot_ptr;
            bot_ptr = nullptr;
            Logger::info("AlertManager: Instância antiga do bot removida");
        }

        botToken_ = currentToken;
        chatId_ = currentChatId;
        
        clientSecure.setInsecure();
        bot_ptr = new UniversalTelegramBot(botToken_, clientSecure);
        
        if (bot_ptr) {
            Logger::info("AlertManager: Bot reinicializado com nova configuração");
            sendTelegramMessage("🔄 Configuração do sistema de alertas atualizada");
        } else {
            Logger::error("AlertManager: Falha ao reinicializar bot com nova configuração");
            return;
        }
    }

    
    if (bot_ptr) {
        Logger::info("AlertManager: Bot Telegram inicializado/atualizado. Enviando mensagem de teste.");
        sendTelegramMessage("✅ GrowController: Alertas do Telegram configurados para este chat!");
    } else {
        Logger::error("AlertManager: Bot não inicializado, verificação de alertas cancelada");
        return;
    }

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
