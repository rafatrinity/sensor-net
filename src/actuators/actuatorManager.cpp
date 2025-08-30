// src/actuators/actuatorManager.cpp
#include "actuatorManager.hpp"
#include <Arduino.h>           // Para pinMode, digitalWrite, Serial, etc.
#include <math.h>              // Para isnan
#include <time.h>              // Para struct tm
#include "utils/logger.hpp"

namespace GrowController {

// Definição das constantes estáticas
const TickType_t ActuatorManager::LIGHT_CHECK_INTERVAL_MS = pdMS_TO_TICKS(5000);     // 5 segundos
const TickType_t ActuatorManager::HUMIDITY_CHECK_INTERVAL_MS = pdMS_TO_TICKS(10000); // 10 segundos

// --- Construtor e Destrutor ---

// <<< ASSINATURA DO CONSTRUTOR ATUALIZADA para receber TimeService&
ActuatorManager::ActuatorManager(const GPIOControlConfig& config,
                                 TargetDataManager& targetMgr,
                                 SensorManager& sensorMgr,
                                 TimeService& timeSvc) : // <<< Parâmetro timeSvc adicionado
    gpioConfig(config),
    targetDataManager(targetMgr),
    sensorManager(sensorMgr),
    timeService(timeSvc),       // <<< Inicializa o membro timeService com o parâmetro timeSvc
    lastLightState(-1),
    lightTaskHandle(nullptr),
    humidityTaskHandle(nullptr),
    initialized(false)
{} // Corpo do construtor vazio, inicialização feita na lista

ActuatorManager::~ActuatorManager() {
    // Parar tarefas se estiverem rodando
    if (lightTaskHandle != nullptr) {
        vTaskDelete(lightTaskHandle);
        lightTaskHandle = nullptr;
    }
    if (humidityTaskHandle != nullptr) {
        vTaskDelete(humidityTaskHandle);
        humidityTaskHandle = nullptr;
    }
    Logger::info("ActuatorManager: Destroyed.");
}

// --- Inicialização ---

bool ActuatorManager::initialize() {
     if (initialized) {
        Logger::warn("ActuatorManager: Already initialized.");
        return true;
    }
    Logger::info("ActuatorManager: Initializing Actuator GPIOs...");

    // Configura Pino da Luz;
    Logger::info(" - Light Control Pin: %d", gpioConfig.lightControlPin);
    pinMode(gpioConfig.lightControlPin, OUTPUT);
    digitalWrite(gpioConfig.lightControlPin, LOW); // Estado inicial desligado
    pinMode(gpioConfig.lightControlPin2, OUTPUT);
    digitalWrite(gpioConfig.lightControlPin2, LOW); // Estado inicial desligado

    // Configura Pino de Umidade
    Logger::info(" - Humidity Control Pin: %d", gpioConfig.humidifierControlPin);
    pinMode(gpioConfig.humidifierControlPin, OUTPUT);
    digitalWrite(gpioConfig.humidifierControlPin, LOW); // Estado inicial desligado

    initialized = true;
    Logger::info("ActuatorManager: GPIOs Initialized.");
    return true; // Assumindo sucesso
}

bool ActuatorManager::isInitialized() const {
     return initialized;
}


// --- Métodos de Controle (Internos) ---

void ActuatorManager::checkAndControlLight(const struct tm& lightOn, const struct tm& lightOff) {
    struct tm timeinfo = {0};
    // <<< USA O MEMBRO timeService injetado para chamar getCurrentTime
    if (!timeService.getCurrentTime(timeinfo)) {
        Logger::warn("ActuatorManager: Failed to get current time for light control!");
        return;
    }

    int nowMinutes = timeinfo.tm_hour * 60 + timeinfo.tm_min;
    int startMinutes = lightOn.tm_hour * 60 + lightOn.tm_min;
    int endMinutes = lightOff.tm_hour * 60 + lightOff.tm_min;
    bool shouldBeOn = false;

    if (startMinutes == endMinutes) {
        shouldBeOn = false; // Sempre desligado se on=off
    } else if (startMinutes < endMinutes) { // Horário diurno
        shouldBeOn = (nowMinutes >= startMinutes && nowMinutes < endMinutes);
    } else { // Horário noturno (atravessa meia-noite)
        shouldBeOn = (nowMinutes >= startMinutes || nowMinutes < endMinutes);
    }

    // Aplica o estado e loga apenas na mudança
    int desiredState = shouldBeOn ? HIGH : LOW;

    int currentState = digitalRead(gpioConfig.lightControlPin);
    if (desiredState != currentState) { 
        digitalWrite(gpioConfig.lightControlPin, desiredState);
        // digitalWrite(gpioConfig.lightControlPin2, desiredState); 
     }


    if (desiredState != this->lastLightState) {
        Logger::info("ActuatorManager: Light state changed to %s (Pin: %d, Schedule: %02d:%02d-%02d:%02d, Now: %02d:%02d)",
                      shouldBeOn ? "ON" : "OFF",
                      gpioConfig.lightControlPin,
                      lightOn.tm_hour, lightOn.tm_min,
                      lightOff.tm_hour, lightOff.tm_min,
                      timeinfo.tm_hour, timeinfo.tm_min);
        this->lastLightState = desiredState;
    }
}

void ActuatorManager::checkAndControlHumidity(float currentHumidity, float targetHumidity) {
    // Validação dos dados de entrada
    if (isnan(currentHumidity) || isnan(targetHumidity) || targetHumidity <= 0.0f || currentHumidity <= 0.0f) {
        if (digitalRead(gpioConfig.humidifierControlPin) == HIGH) {
            digitalWrite(gpioConfig.humidifierControlPin, LOW);
            Logger::info("ActuatorManager: Humidifier turned OFF due to invalid data (Current: %.1f, Target: %.1f, Pin: %d)",
                          currentHumidity, targetHumidity, gpioConfig.humidifierControlPin);
        }
        if (digitalRead(gpioConfig.dehumidifierControlPin) == HIGH) {
            digitalWrite(gpioConfig.dehumidifierControlPin, LOW);
            Logger::info("ActuatorManager: Dehumidifier turned OFF due to invalid data (Current: %.1f, Target: %.1f, Pin: %d)",
                          currentHumidity, targetHumidity, gpioConfig.dehumidifierControlPin);
        }
        return;
    }

    // Calcula a diferença absoluta entre a umidade atual e o alvo
    float humidityDifference = abs(currentHumidity - targetHumidity);
    bool humidifierShouldBeOn = false;
    bool dehumidifierShouldBeOn = false;

    // Verifica se está fora da tolerância de 5 pontos percentuais
    if (humidityDifference > 5.0f) {
        humidifierShouldBeOn = (currentHumidity < targetHumidity);
        dehumidifierShouldBeOn = (currentHumidity > targetHumidity);
    }

    // Controla o umidificador
    int humidifierCurrentState = digitalRead(gpioConfig.humidifierControlPin);
    int humidifierDesiredState = humidifierShouldBeOn ? HIGH : LOW;

    if (humidifierDesiredState != humidifierCurrentState) {
        digitalWrite(gpioConfig.humidifierControlPin, humidifierDesiredState);
        Logger::info("ActuatorManager: Humidifier state changed to %s (Current: %.1f%%, Target: %.1f%%, Pin: %d)",
                      humidifierShouldBeOn ? "ON" : "OFF",
                      currentHumidity, targetHumidity, gpioConfig.humidifierControlPin);
    }

    // Controla o desumidificador
    int dehumidifierCurrentState = digitalRead(gpioConfig.dehumidifierControlPin);
    int dehumidifierDesiredState = dehumidifierShouldBeOn ? HIGH : LOW;

    if (dehumidifierDesiredState != dehumidifierCurrentState) {
        digitalWrite(gpioConfig.dehumidifierControlPin, dehumidifierDesiredState);
        Logger::info("ActuatorManager: Dehumidifier state changed to %s (Current: %.1f%%, Target: %.1f%%, Pin: %d)",
                      dehumidifierShouldBeOn ? "ON" : "OFF",
                      currentHumidity, targetHumidity, gpioConfig.dehumidifierControlPin);
    }
}

// --- Gerenciamento das Tarefas ---

bool ActuatorManager::startControlTasks(UBaseType_t lightTaskPriority,
                                        UBaseType_t humidityTaskPriority,
                                        uint32_t stackSize)
{
     if (!initialized) {
         Logger::error("ActuatorManager: Cannot start tasks, manager not initialized.");
         return false;
    }
    if (lightTaskHandle != nullptr || humidityTaskHandle != nullptr) {
        Logger::warn("ActuatorManager: Tasks already started.");
        return true; // Ou false?
    }

    Logger::info("ActuatorManager: Starting control tasks...");
    bool success = true;

    // Inicia Tarefa de Luz
    BaseType_t lightResult = xTaskCreate(
        lightControlTaskWrapper,
        "LightCtrlTask",
        stackSize, // Usar stack size comum ou individual?
        this,      // Passa ponteiro da instância
        lightTaskPriority,
        &this->lightTaskHandle
    );
    if (lightResult != pdPASS) {
        lightTaskHandle = nullptr;
        Logger::error("ActuatorManager: Failed to create Light Control task! Code: %d", lightResult);
        success = false;
    }

    // Inicia Tarefa de Umidade
    BaseType_t humidityResult = xTaskCreate(
        humidityControlTaskWrapper,
        "HumidCtrlTask",
        stackSize,
        this,
        humidityTaskPriority,
        &this->humidityTaskHandle
    );
     if (humidityResult != pdPASS) {
        humidityTaskHandle = nullptr;
        Logger::error("ActuatorManager: Failed to create Humidity Control task! Code: %d", humidityResult);
        success = false;
    }

    if (success) {
        Logger::info("ActuatorManager: Control tasks started.");
    } else {
         // Se uma falhou, talvez parar a outra?
         if (lightTaskHandle) { vTaskDelete(lightTaskHandle); lightTaskHandle = nullptr; }
         // (humidityTaskHandle já seria null se falhou)
    }

    return success;
}


// --- Implementação das Tarefas (Wrappers e Loops) ---

void ActuatorManager::lightControlTaskWrapper(void* pvParameters) {
     ActuatorManager* instance = static_cast<ActuatorManager*>(pvParameters);
     if (instance) {
         instance->runLightControlTask();
     }
     vTaskDelete(NULL); // Garante término
}

void ActuatorManager::runLightControlTask() {
    Logger::info("ActuatorManager: Light Control Task started.");
    while (true) {
        // Obtém alvos do TargetDataManager injetado
        struct tm onTime = targetDataManager.getLightOnTime();
        struct tm offTime = targetDataManager.getLightOffTime();

        // Chama método de controle interno (que agora usa o timeService injetado)
        checkAndControlLight(onTime, offTime);

        vTaskDelay(LIGHT_CHECK_INTERVAL_MS);
    }
}


void ActuatorManager::humidityControlTaskWrapper(void* pvParameters) {
    ActuatorManager* instance = static_cast<ActuatorManager*>(pvParameters);
     if (instance) {
         instance->runHumidityControlTask();
     }
     vTaskDelete(NULL);
}

void ActuatorManager::runHumidityControlTask() {
    Logger::info("ActuatorManager: Humidity Control Task started.");
    while (true) {
        // Obtém umidade atual do SensorManager injetado (THREAD-SAFE getter)
        float currentAirHumidity = sensorManager.getHumidity();

        // Obtém umidade alvo do TargetDataManager injetado (THREAD-SAFE getter)
        float targetAirHumidity = targetDataManager.getTargetAirHumidity();

        // Chama método de controle interno
        checkAndControlHumidity(currentAirHumidity, targetAirHumidity);

        vTaskDelay(HUMIDITY_CHECK_INTERVAL_MS);
    }
}

bool ActuatorManager::isLightRelayOn() const {
    if (!initialized) return false; // Ou o estado padrão que você preferir se não inicializado
    // A lógica do relé pode ser invertida (LOW para ON). Ajuste conforme necessário.
    return digitalRead(gpioConfig.lightControlPin) == HIGH;
}

bool ActuatorManager::isHumidifierRelayOn() const {
    if (!initialized) return false;
    return digitalRead(gpioConfig.humidifierControlPin) == HIGH;
}
} // namespace GrowController