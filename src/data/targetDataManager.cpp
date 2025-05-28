#include "data/targetDataManager.hpp"
#include "utils/logger.hpp"
#include <stdio.h>
#include <string.h>
#include <math.h>

namespace GrowController
{

  const char* TargetDataManager::NVS_NAMESPACE = "targets_nvs";

  // --- Construtor ---
  TargetDataManager::TargetDataManager() : _nvsHandle(0) // Initialize _nvsHandle to 0 or a similar invalid value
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

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
      Logger::warn("TargetMgr: NVS no free pages or new version found, erasing flash...");
      if (nvs_flash_erase() != ESP_OK) {
        Logger::error("TargetMgr: Failed to erase NVS flash!");
      }
      err = nvs_flash_init();
    }
    if (err != ESP_OK)
    {
      Logger::error("TargetMgr: NVS flash init failed: %s", esp_err_to_name(err));
    }
    else
    {
      Logger::info("TargetMgr: NVS flash initialized successfully.");
      err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &_nvsHandle);
      if (err != ESP_OK)
      {
        Logger::error("TargetMgr: NVS open failed: %s", esp_err_to_name(err));
      }
      else
      {
        // Logger::info("TargetMgr: NVS opened successfully."); // Log moved to after load attempt
        _loadTargetsFromNVS(); // Call load method
      }
    }
  }

  // --- Destrutor ---
  TargetDataManager::~TargetDataManager()
  {
    if (_nvsHandle != 0) { // Check if _nvsHandle is valid before closing
        nvs_close(_nvsHandle);
        Logger::info("TargetMgr: NVS closed.");
    }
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
        _saveTargetsToNVS(); // Call save method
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

  // --- _loadTargetsFromNVS ---
  void TargetDataManager::_loadTargetsFromNVS()
  {
    Logger::info("TargetMgr: Attempting to load targets from NVS...");

    if (_nvsHandle == 0) {
      Logger::error("TargetMgr: NVS handle not initialized in _loadTargetsFromNVS. Aborting load.");
      return;
    }

    if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE)
    {
      esp_err_t err;
      size_t required_size;

      // Load airHumidity
      float tempAirHumidity = NAN;
      required_size = sizeof(float);
      err = nvs_get_blob(_nvsHandle, "TGT_AIR_HUM", &tempAirHumidity, &required_size);
      if (err == ESP_OK) {
        if (required_size == sizeof(float)) {
          currentTargets.airHumidity = tempAirHumidity;
          Logger::info("TargetMgr: Loaded airHumidity: %.2f from NVS.", currentTargets.airHumidity);
        } else {
          Logger::warn("TargetMgr: NVS TGT_AIR_HUM size mismatch. Expected %d, got %d.", (int)sizeof(float), (int)required_size);
        }
      } else if (err == ESP_ERR_NVS_NOT_FOUND) {
        Logger::info("TargetMgr: NVS key TGT_AIR_HUM not found. Using default/existing value: %.2f", currentTargets.airHumidity);
      } else {
        Logger::error("TargetMgr: Error reading TGT_AIR_HUM from NVS: %s", esp_err_to_name(err));
      }

      // Load vpd
      float tempVpd = NAN;
      required_size = sizeof(float);
      err = nvs_get_blob(_nvsHandle, "TGT_VPD", &tempVpd, &required_size);
      if (err == ESP_OK) {
        if (required_size == sizeof(float)) {
          currentTargets.vpd = tempVpd;
          Logger::info("TargetMgr: Loaded vpd: %.2f from NVS.", currentTargets.vpd);
        } else {
          Logger::warn("TargetMgr: NVS TGT_VPD size mismatch. Expected %d, got %d.", (int)sizeof(float), (int)required_size);
        }
      } else if (err == ESP_ERR_NVS_NOT_FOUND) {
        Logger::info("TargetMgr: NVS key TGT_VPD not found. Using default/existing value: %.2f", currentTargets.vpd);
      } else {
        Logger::error("TargetMgr: Error reading TGT_VPD from NVS: %s", esp_err_to_name(err));
      }

      // Load soilHumidity
      float tempSoilHumidity = NAN;
      required_size = sizeof(float);
      err = nvs_get_blob(_nvsHandle, "TGT_SOIL_HUM", &tempSoilHumidity, &required_size);
      if (err == ESP_OK) {
        if (required_size == sizeof(float)) {
          currentTargets.soilHumidity = tempSoilHumidity;
          Logger::info("TargetMgr: Loaded soilHumidity: %.2f from NVS.", currentTargets.soilHumidity);
        } else {
          Logger::warn("TargetMgr: NVS TGT_SOIL_HUM size mismatch. Expected %d, got %d.", (int)sizeof(float), (int)required_size);
        }
      } else if (err == ESP_ERR_NVS_NOT_FOUND) {
        Logger::info("TargetMgr: NVS key TGT_SOIL_HUM not found. Using default/existing value: %.2f", currentTargets.soilHumidity);
      } else {
        Logger::error("TargetMgr: Error reading TGT_SOIL_HUM from NVS: %s", esp_err_to_name(err));
      }

      // Load temperature
      float tempTemperature = NAN;
      required_size = sizeof(float);
      err = nvs_get_blob(_nvsHandle, "TGT_TEMP", &tempTemperature, &required_size);
      if (err == ESP_OK) {
        if (required_size == sizeof(float)) {
          currentTargets.temperature = tempTemperature;
          Logger::info("TargetMgr: Loaded temperature: %.2f from NVS.", currentTargets.temperature);
        } else {
          Logger::warn("TargetMgr: NVS TGT_TEMP size mismatch. Expected %d, got %d.", (int)sizeof(float), (int)required_size);
        }
      } else if (err == ESP_ERR_NVS_NOT_FOUND) {
        Logger::info("TargetMgr: NVS key TGT_TEMP not found. Using default/existing value: %.2f", currentTargets.temperature);
      } else {
        Logger::error("TargetMgr: Error reading TGT_TEMP from NVS: %s", esp_err_to_name(err));
      }

      // Load lightOnTime.tm_hour
      uint8_t tempHour = 0;
      err = nvs_get_u8(_nvsHandle, "TGT_L_ON_H", &tempHour);
      if (err == ESP_OK) {
        if (tempHour <= 23) { // Basic validation
          currentTargets.lightOnTime.tm_hour = tempHour;
          Logger::info("TargetMgr: Loaded lightOnTime.tm_hour: %d from NVS.", currentTargets.lightOnTime.tm_hour);
        } else {
          Logger::warn("TargetMgr: NVS TGT_L_ON_H invalid hour value: %d. Using default/existing: %d", tempHour, currentTargets.lightOnTime.tm_hour);
        }
      } else if (err == ESP_ERR_NVS_NOT_FOUND) {
        Logger::info("TargetMgr: NVS key TGT_L_ON_H not found. Using default/existing value: %d", currentTargets.lightOnTime.tm_hour);
      } else {
        Logger::error("TargetMgr: Error reading TGT_L_ON_H from NVS: %s", esp_err_to_name(err));
      }

      // Load lightOnTime.tm_min
      uint8_t tempMin = 0;
      err = nvs_get_u8(_nvsHandle, "TGT_L_ON_M", &tempMin);
      if (err == ESP_OK) {
         if (tempMin <= 59) { // Basic validation
          currentTargets.lightOnTime.tm_min = tempMin;
          Logger::info("TargetMgr: Loaded lightOnTime.tm_min: %d from NVS.", currentTargets.lightOnTime.tm_min);
        } else {
          Logger::warn("TargetMgr: NVS TGT_L_ON_M invalid minute value: %d. Using default/existing: %d", tempMin, currentTargets.lightOnTime.tm_min);
        }
      } else if (err == ESP_ERR_NVS_NOT_FOUND) {
        Logger::info("TargetMgr: NVS key TGT_L_ON_M not found. Using default/existing value: %d", currentTargets.lightOnTime.tm_min);
      } else {
        Logger::error("TargetMgr: Error reading TGT_L_ON_M from NVS: %s", esp_err_to_name(err));
      }

      // Load lightOffTime.tm_hour
      tempHour = 0; // Reset for next use
      err = nvs_get_u8(_nvsHandle, "TGT_L_OFF_H", &tempHour);
      if (err == ESP_OK) {
        if (tempHour <= 23) { // Basic validation
          currentTargets.lightOffTime.tm_hour = tempHour;
          Logger::info("TargetMgr: Loaded lightOffTime.tm_hour: %d from NVS.", currentTargets.lightOffTime.tm_hour);
        } else {
          Logger::warn("TargetMgr: NVS TGT_L_OFF_H invalid hour value: %d. Using default/existing: %d", tempHour, currentTargets.lightOffTime.tm_hour);
        }
      } else if (err == ESP_ERR_NVS_NOT_FOUND) {
        Logger::info("TargetMgr: NVS key TGT_L_OFF_H not found. Using default/existing value: %d", currentTargets.lightOffTime.tm_hour);
      } else {
        Logger::error("TargetMgr: Error reading TGT_L_OFF_H from NVS: %s", esp_err_to_name(err));
      }

      // Load lightOffTime.tm_min
      tempMin = 0; // Reset for next use
      err = nvs_get_u8(_nvsHandle, "TGT_L_OFF_M", &tempMin);
      if (err == ESP_OK) {
        if (tempMin <= 59) { // Basic validation
          currentTargets.lightOffTime.tm_min = tempMin;
          Logger::info("TargetMgr: Loaded lightOffTime.tm_min: %d from NVS.", currentTargets.lightOffTime.tm_min);
        } else {
          Logger::warn("TargetMgr: NVS TGT_L_OFF_M invalid minute value: %d. Using default/existing: %d", tempMin, currentTargets.lightOffTime.tm_min);
        }
      } else if (err == ESP_ERR_NVS_NOT_FOUND) {
        Logger::info("TargetMgr: NVS key TGT_L_OFF_M not found. Using default/existing value: %d", currentTargets.lightOffTime.tm_min);
      } else {
        Logger::error("TargetMgr: Error reading TGT_L_OFF_M from NVS: %s", esp_err_to_name(err));
      }

      xSemaphoreGive(dataMutex);
      Logger::info("TargetMgr: Finished loading targets from NVS.");
    }
    else
    {
      Logger::error("TargetMgr: Failed to take mutex for _loadTargetsFromNVS!");
    }
    // Moved the "NVS opened successfully" log to after the load attempt is finished or if NVS handle was bad.
    // This provides a clearer log sequence.
    if (_nvsHandle != 0) {
        Logger::info("TargetMgr: NVS open and load sequence completed.");
    }
  }

  // --- _saveTargetsToNVS ---
  void TargetDataManager::_saveTargetsToNVS()
  {
    Logger::info("TargetMgr: Attempting to save targets to NVS...");

    if (_nvsHandle == 0) {
      Logger::error("TargetMgr: NVS handle not initialized in _saveTargetsToNVS. Aborting save.");
      return;
    }

    if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE)
    {
      esp_err_t err;

      // Save airHumidity
      err = nvs_set_blob(_nvsHandle, "TGT_AIR_HUM", &currentTargets.airHumidity, sizeof(float));
      if (err == ESP_OK) {
        Logger::info("TargetMgr: Saved airHumidity: %.2f to NVS.", currentTargets.airHumidity);
      } else {
        Logger::error("TargetMgr: Error saving TGT_AIR_HUM to NVS: %s", esp_err_to_name(err));
      }

      // Save vpd
      err = nvs_set_blob(_nvsHandle, "TGT_VPD", &currentTargets.vpd, sizeof(float));
      if (err == ESP_OK) {
        Logger::info("TargetMgr: Saved vpd: %.2f to NVS.", currentTargets.vpd);
      } else {
        Logger::error("TargetMgr: Error saving TGT_VPD to NVS: %s", esp_err_to_name(err));
      }

      // Save soilHumidity
      err = nvs_set_blob(_nvsHandle, "TGT_SOIL_HUM", &currentTargets.soilHumidity, sizeof(float));
      if (err == ESP_OK) {
        Logger::info("TargetMgr: Saved soilHumidity: %.2f to NVS.", currentTargets.soilHumidity);
      } else {
        Logger::error("TargetMgr: Error saving TGT_SOIL_HUM to NVS: %s", esp_err_to_name(err));
      }

      // Save temperature
      err = nvs_set_blob(_nvsHandle, "TGT_TEMP", &currentTargets.temperature, sizeof(float));
      if (err == ESP_OK) {
        Logger::info("TargetMgr: Saved temperature: %.2f to NVS.", currentTargets.temperature);
      } else {
        Logger::error("TargetMgr: Error saving TGT_TEMP to NVS: %s", esp_err_to_name(err));
      }

      // Save lightOnTime.tm_hour
      uint8_t hour_to_save = static_cast<uint8_t>(currentTargets.lightOnTime.tm_hour);
      err = nvs_set_u8(_nvsHandle, "TGT_L_ON_H", hour_to_save);
      if (err == ESP_OK) {
        Logger::info("TargetMgr: Saved lightOnTime.tm_hour: %u to NVS.", hour_to_save);
      } else {
        Logger::error("TargetMgr: Error saving TGT_L_ON_H to NVS: %s", esp_err_to_name(err));
      }

      // Save lightOnTime.tm_min
      uint8_t min_to_save = static_cast<uint8_t>(currentTargets.lightOnTime.tm_min);
      err = nvs_set_u8(_nvsHandle, "TGT_L_ON_M", min_to_save);
      if (err == ESP_OK) {
        Logger::info("TargetMgr: Saved lightOnTime.tm_min: %u to NVS.", min_to_save);
      } else {
        Logger::error("TargetMgr: Error saving TGT_L_ON_M to NVS: %s", esp_err_to_name(err));
      }

      // Save lightOffTime.tm_hour
      hour_to_save = static_cast<uint8_t>(currentTargets.lightOffTime.tm_hour);
      err = nvs_set_u8(_nvsHandle, "TGT_L_OFF_H", hour_to_save);
      if (err == ESP_OK) {
        Logger::info("TargetMgr: Saved lightOffTime.tm_hour: %u to NVS.", hour_to_save);
      } else {
        Logger::error("TargetMgr: Error saving TGT_L_OFF_H to NVS: %s", esp_err_to_name(err));
      }

      // Save lightOffTime.tm_min
      min_to_save = static_cast<uint8_t>(currentTargets.lightOffTime.tm_min);
      err = nvs_set_u8(_nvsHandle, "TGT_L_OFF_M", min_to_save);
      if (err == ESP_OK) {
        Logger::info("TargetMgr: Saved lightOffTime.tm_min: %u to NVS.", min_to_save);
      } else {
        Logger::error("TargetMgr: Error saving TGT_L_OFF_M to NVS: %s", esp_err_to_name(err));
      }

      // Commit changes
      err = nvs_commit(_nvsHandle);
      if (err == ESP_OK) {
        Logger::info("TargetMgr: NVS commit successful.");
      } else {
        Logger::error("TargetMgr: NVS commit failed: %s", esp_err_to_name(err));
      }

      xSemaphoreGive(dataMutex);
    }
    else
    {
      Logger::error("TargetMgr: Failed to take mutex for _saveTargetsToNVS!");
    }
    Logger::info("TargetMgr: Save targets to NVS completed.");
  }

} // namespace GrowController