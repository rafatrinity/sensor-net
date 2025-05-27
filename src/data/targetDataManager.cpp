#include "data/targetDataManager.hpp"
#include "utils/logger.hpp"
#include <stdio.h>
#include <string.h>
#include <math.h>

namespace GrowController
{

  // --- Construtor ---
  TargetDataManager::TargetDataManager()
  {
    dataMutex = xSemaphoreCreateMutex();
    if (dataMutex == nullptr)
    {
      Logger::error("TargetMgr: Failed to create data mutex!");
    }
    // Inicializar struct tm com zeros
    memset(&currentTargets.lightOnTime, 0, sizeof(struct tm));
    memset(&currentTargets.lightOffTime, 0, sizeof(struct tm));
    // Outros floats já inicializam como NAN no HPP
    Logger::info("TargetMgr: TargetDataManager initialized.");
  }

  // --- Destrutor ---
  TargetDataManager::~TargetDataManager()
  {
    if (dataMutex != nullptr)
    {
      vSemaphoreDelete(dataMutex);
    }
  }

  // --- updateTargetsFromJson ---
  bool TargetDataManager::updateTargetsFromJson(const JsonDocument &doc)
  {
    bool updated = false;
    if (dataMutex == nullptr)
    {
      Logger::error("TargetMgr: Mutex not initialized in updateTargetsFromJson!");
      return false;
    }

    if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE)
    {
      updated |= _updateFloatValue("targetAirHumidity", doc, currentTargets.airHumidity);
      updated |= _updateFloatValue("vpd", doc, currentTargets.vpd);
      updated |= _updateFloatValue("soilHumidity", doc, currentTargets.soilHumidity);
      updated |= _updateFloatValue("temperature", doc, currentTargets.temperature);
      updated |= _updateTimeValue("lightOnTime", doc, currentTargets.lightOnTime);
      updated |= _updateTimeValue("lightOffTime", doc, currentTargets.lightOffTime);

      xSemaphoreGive(dataMutex);

      if (updated)
      {
        Logger::info("TargetMgr: Targets updated via JSON.");
      }
      else
      {
        Logger::warn("TargetMgr: Received JSON did not contain valid target keys/values or values were unchanged.");
      }
    }
    else
    {
      Logger::error("TargetMgr: Failed to take mutex for updateTargetsFromJson!");
    }
    return updated;
  }

  // --- getTargets ---
  TargetValues TargetDataManager::getTargets() const
  {
    TargetValues localCopy = {};
    memset(&localCopy.lightOnTime, 0, sizeof(struct tm));
    memset(&localCopy.lightOffTime, 0, sizeof(struct tm));

    if (dataMutex == nullptr)
    {
      Logger::error("TargetMgr: Mutex not initialized in getTargets!");
      return localCopy;
    }

    if (xSemaphoreTake(dataMutex, mutexTimeout) == pdTRUE)
    {
      localCopy = currentTargets;
      xSemaphoreGive(dataMutex);
    }
    else
    {
      Logger::warn("TargetMgr: Failed to take mutex for getTargets within timeout.");
    }
    return localCopy;
  }

  // --- getTargetAirHumidity ---
  float TargetDataManager::getTargetAirHumidity() const
  {
    float value = NAN;
    if (dataMutex == nullptr)
    {
      Logger::error("TargetMgr: Mutex not initialized in getTargetAirHumidity!");
      return NAN;
    }

    if (xSemaphoreTake(dataMutex, mutexTimeout) == pdTRUE)
    {
      value = currentTargets.airHumidity;
      xSemaphoreGive(dataMutex);
    }
    else
    {
      Logger::warn("TargetMgr: Failed to take mutex for getTargetAirHumidity within timeout.");
    }
    return value;
  }

  // --- getLightOnTime ---
  struct tm TargetDataManager::getLightOnTime() const
  {
    struct tm timeCopy = {};
    if (dataMutex == nullptr)
    {
      Logger::error("TargetMgr: Mutex not initialized in getLightOnTime!");
      return timeCopy;
    }

    if (xSemaphoreTake(dataMutex, mutexTimeout) == pdTRUE)
    {
      timeCopy = currentTargets.lightOnTime;
      xSemaphoreGive(dataMutex);
    }
    else
    {
      Logger::warn("TargetMgr: Failed to take mutex for getLightOnTime within timeout.");
    }
    return timeCopy;
  }

  // --- getLightOffTime ---
  struct tm TargetDataManager::getLightOffTime() const
  {
    struct tm timeCopy = {};
    if (dataMutex == nullptr)
    {
      Logger::error("TargetMgr: Mutex not initialized in getLightOffTime!");
      return timeCopy;
    }
    if (xSemaphoreTake(dataMutex, mutexTimeout) == pdTRUE)
    {
      timeCopy = currentTargets.lightOffTime;
      xSemaphoreGive(dataMutex);
    }
    else
    {
      Logger::warn("TargetMgr: Failed to take mutex for getLightOffTime within timeout.");
    }
    return timeCopy;
  }

  // --- Helper _updateFloatValue ---
  bool TargetDataManager::_updateFloatValue(const char *key, const JsonDocument &doc, float &outValue)
  {
    // Usa doc[key].is<float>() que já verifica existência e tipo.
    if (doc[key].is<float>())
    {
      float newValue = doc[key].as<float>();
      if (isnan(outValue) != isnan(newValue) || (!isnan(outValue) && !isnan(newValue) && fabs(outValue - newValue) > 1e-6)) {
          outValue = newValue;
          Logger::debug("TargetMgr: Updated %s to: %.2f", key, outValue);
          return true;
      }
    }
    // Se a chave existe (não é null) mas não é float, então é um tipo errado.
    else if (!doc[key].isNull())
    {
      Logger::warn("TargetMgr: JSON key '%s' exists but is not a float. Value: %s", key, doc[key].as<String>().c_str());
    }
    // Se doc[key].isNull() for true, a chave não existe ou seu valor é explicitamente null.
    // Nesses casos, não fazemos nada e não logamos warning, apenas retornamos false.
    return false;
  }

  // --- Helper _updateTimeValue ---
  bool TargetDataManager::_updateTimeValue(const char *key, const JsonDocument &doc, struct tm &outValue)
  {
    // Usa doc[key].is<String>() que já verifica existência e tipo.
    if (doc[key].is<String>())
    {
      int h = -1, m = -1;
      int result = sscanf(doc[key].as<const char *>(), "%d:%d", &h, &m);
      if (result == 2 && h >= 0 && h <= 23 && m >= 0 && m <= 59)
      {
        if (outValue.tm_hour != h || outValue.tm_min != m) {
            outValue.tm_hour = h;
            outValue.tm_min = m;
            Logger::debug("TargetMgr: Updated %s to: %02d:%02d", key, h, m);
            return true;
        }
      }
      else
      {
        Logger::warn("TargetMgr: Failed to parse time string for key '%s'. Expected HH:MM, got: %s", key, doc[key].as<const char *>());
      }
    }
    // Se a chave existe (não é null) mas não é String, então é um tipo errado.
    else if (!doc[key].isNull())
    {
      Logger::warn("TargetMgr: JSON key '%s' exists but is not a String. Value: %s", key, doc[key].as<String>().c_str());
    }
    // Se doc[key].isNull() for true, a chave não existe ou seu valor é explicitamente null.
    // Nesses casos, não fazemos nada e não logamos warning, apenas retornamos false.
    return false;
  }

} // namespace GrowController