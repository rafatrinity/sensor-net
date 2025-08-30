#include "timeService.hpp"
#include <Arduino.h>           // Para Serial e funções de tempo do ESP-IDF via Arduino core
#include <time.h>              // Para configTime, getLocalTime, struct tm
#include <string.h>            // Para strlen
#include <RTClib.h>            // Para o RTC DS3231
#include <freertos/FreeRTOS.h> // Para xTaskCreate
#include <freertos/task.h>     // Para vTaskDelay

namespace GrowController
{

    TimeService::TimeService() : serviceInitializedState(false), rtcAvailable(false), lastSyncTime(0)
    {
        // Inicialização básica, o trabalho pesado fica no método initialize()
    }

    TimeService::~TimeService()
    {
        // Nada específico para limpar aqui no momento
    }

    bool TimeService::initialize(const TimeConfig &config)
    {
        if (serviceInitializedState)
        {
            GrowController::Logger::info("TimeService WARN: Already initialized.");
            return true;
        }

        // Inicializa o RTC DS3231, se habilitado
        if (config.enableRTC && !rtc.begin())
        {
            GrowController::Logger::error("TimeService ERROR: Couldn't find RTC DS3231.");
            rtcAvailable = false;
        }
        else if (config.enableRTC)
        {
            rtcAvailable = true;
            GrowController::Logger::info("TimeService: RTC DS3231 found and initialized.");
        }
        else
        {
            GrowController::Logger::info("TimeService: RTC disabled in configuration.");
            rtcAvailable = false;
        }

        // Configuração do NTP
        if (config.ntpServer == nullptr || strlen(config.ntpServer) == 0)
        {
            GrowController::Logger::error("TimeService ERROR: Invalid NTP server in configuration.");
            // Se RTC estiver disponível, ainda consideramos inicializado
            serviceInitializedState = rtcAvailable;
            return serviceInitializedState;
        }

        GrowController::Logger::info("TimeService: Configuring NTP with server: %s", config.ntpServer);
        GrowController::Logger::info("UTC Offset: %ld", config.utcOffsetInSeconds);

        // Configura o cliente SNTP interno do ESP-IDF
        configTime(config.utcOffsetInSeconds, 0, config.ntpServer);

        // Tenta obter a hora inicial via NTP para verificar a configuração
        GrowController::Logger::debug("TimeService: Waiting for initial NTP sync...");
        struct tm timeinfo;
        int retryCount = 0;
        const int maxRetries = 10; // Tenta por até ~10 segundos
        while (!getLocalTime(&timeinfo, 1000) && retryCount < maxRetries)
        {
            retryCount++;
            vTaskDelay(pdMS_TO_TICKS(500));
        }

        if (retryCount >= maxRetries)
        {
            GrowController::Logger::error("TimeService ERROR: Failed to obtain NTP time after multiple retries.");
            // Se RTC estiver disponível, consideramos inicializado mesmo sem NTP
            serviceInitializedState = true;
            if (!rtcAvailable)
            {
                GrowController::Logger::error("TimeService ERROR: No time source available (NTP and RTC failed).");
            }
            return true;
        }
        else
        {
            GrowController::Logger::info("TimeService: Initial NTP time synchronized successfully!");
            char timeBuffer[64];
            strftime(timeBuffer, sizeof(timeBuffer), "%A, %B %d %Y %H:%M:%S", &timeinfo);
            GrowController::Logger::info("TimeService: Current Time: %s", timeBuffer);

            // Sincroniza RTC com NTP se disponível
            if (rtcAvailable)
            {
                syncRTCFromNTP();
            }

            serviceInitializedState = true;
            return true;
        }
    }

    bool TimeService::getCurrentTime(struct tm &timeinfo)
    {
        if (!serviceInitializedState)
        {
            return false; // Não tenta obter a hora se o serviço não foi configurado
        }

        // Tenta obter a hora via NTP primeiro
        if (getLocalTime(&timeinfo, 10))
        {
            if (rtcAvailable && (millis() - lastSyncTime > 3600000UL))
            {
                syncRTCFromNTP();
                lastSyncTime = millis();
            }
            return true;
        }

        // Fallback para RTC se NTP falhar
        if (rtcAvailable && xSemaphoreTake(rtcMutex.get(), pdMS_TO_TICKS(100)) == pdTRUE)
        {
            DateTime now = rtc.now();
            xSemaphoreGive(rtcMutex.get());
            timeinfo.tm_year = now.year() - 1900; // tm_year é anos desde 1900
            timeinfo.tm_mon = now.month() - 1;    // tm_mon é 0-11
            timeinfo.tm_mday = now.day();
            timeinfo.tm_hour = now.hour();
            timeinfo.tm_min = now.minute();
            timeinfo.tm_sec = now.second();
            timeinfo.tm_isdst = -1; // DST desconhecido
            return true;
        }

        if (!rtcAvailable)
        {
            // Fallback para tempo interno do ESP32 se tudo falhar
            time_t now = time(nullptr);
            localtime_r(&now, &timeinfo);
            GrowController::Logger::info("TimeService: Fallback to internal ESP32 time.");
            return true;
        }

        // Se nem NTP nem RTC estão disponíveis
        GrowController::Logger::error("TimeService ERROR: No time source available (NTP and RTC failed).");
        return false;
    }

    bool TimeService::isInitialized() const
    {
        return serviceInitializedState;
    }

    bool TimeService::syncRTCFromNTP()
    {
        struct tm timeinfo;
        if (!getLocalTime(&timeinfo, 10))
        {
            return false; // Não sincroniza se NTP não estiver disponível
        }

        DateTime ntpTime(timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
                         timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);

        // Verifica discrepância com RTC (ex: > 60s)
        if (rtcAvailable && xSemaphoreTake(rtcMutex.get(), pdMS_TO_TICKS(100)) == pdTRUE)
        {
            DateTime rtcTime = rtc.now();
            if (std::labs(static_cast<long>(ntpTime.unixtime()) - static_cast<long>(rtcTime.unixtime())) > 60)
            {
                rtc.adjust(ntpTime);
                xSemaphoreGive(rtcMutex.get());
                GrowController::Logger::info("TimeService: RTC updated from NTP.");
                return true;
            }
            xSemaphoreGive(rtcMutex.get());
        }
        return false; // Não precisou atualizar ou RTC não disponível
    }

bool TimeService::startSyncTask()
{
    if (syncTaskHandle != nullptr)
    {
        GrowController::Logger::warn("TimeService: Sync task already running.");
        return true;
    }

    BaseType_t result = xTaskCreate(
        [](void *param)
        {
            TimeService *ts = static_cast<TimeService *>(param);
            while (true)
            {
                if (ts->isInitialized())
                {
                    ts->syncRTCFromNTP();
                }
                vTaskDelay(pdMS_TO_TICKS(3600000)); // 1 hora
            }
        },
        "TimeSyncTask",
        2048,
        this,
        1,
        &syncTaskHandle // <<< aqui guardamos o handle
    );

    if (result != pdPASS)
    {
        GrowController::Logger::error("TimeService: Failed to start sync task! Code: %d", result);
        syncTaskHandle = nullptr; // garante consistência
        return false;
    }

    GrowController::Logger::info("TimeService: Time sync task started.");
    return true;
}


} // namespace GrowController