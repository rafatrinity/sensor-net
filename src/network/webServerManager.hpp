// src/network/webServerManager.hpp
#ifndef WEBSERVER_MANAGER_HPP
#define WEBSERVER_MANAGER_HPP

#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include "sensors/sensorManager.hpp"
#include "data/targetDataManager.hpp"
#include "actuators/actuatorManager.hpp"
#include "data/dataHistoryManager.hpp"
#include "data/historicDataPoint.hpp"

namespace GrowController
{

  /**
   * @brief Manages the ESPAsyncWebServer, handling HTTP requests and Server-Sent Events (SSE).
   *
   * This class is responsible for initializing the web server, setting up routes
   * (though route setup is typically done in the .cpp file), and sending real-time
   * updates to connected clients via SSE.
   */
  class WebServerManager
  {
  public:
    /**
     * @brief Constructs a new WebServerManager instance.
     * 
     * @param port The network port on which the server will listen.
     * @param sensorMgr Pointer to the SensorManager for accessing sensor data.
     * @param targetMgr Pointer to the TargetDataManager for accessing target data.
     * @param actuatorMgr Pointer to the ActuatorManager for accessing actuator status.
     * @param historyMgr Pointer to the DataHistoryManager for accessing historical data.
     */
    WebServerManager(uint16_t port,
                     SensorManager *sensorMgr,
                     TargetDataManager *targetMgr,
                     ActuatorManager *actuatorMgr,
                     DataHistoryManager *historyMgr);

    /**
     * @brief Destroys the WebServerManager instance.
     */
    ~WebServerManager();

    WebServerManager(const WebServerManager &) = delete;
    WebServerManager &operator=(const WebServerManager &) = delete;

    /**
     * @brief Initializes the web server and starts listening for incoming connections.
     * This method should set up all HTTP routes and SSE endpoints.
     */
    void begin();

    /**
     * @brief Manages the periodic dispatch of real-time data updates using Server-Sent Events (SSE).
     *
     * This function serves as the primary mechanism for pushing continuous updates
     * (like sensor readings and actuator statuses) to any connected web clients
     * listening on the SSE endpoint (`/events`). It is designed to be invoked
     * repeatedly from the main application loop.
     *
     * When called, it delegates to `sendSensorUpdateEvent()` and `sendStatusUpdateEvent()`.
     * These helper methods will:
     * 1. Check if any SSE clients are currently connected.
     * 2. Verify if enough time has elapsed since the last update of each type (sensor/status)
     *    based on `eventIntervalMs_` to avoid flooding clients.
     * 3. If conditions are met, they serialize the relevant data to JSON and send it
     *    as a named SSE event.
     *
     * @note For real-time updates on the client-side to function correctly, this
     *       method **must** be called periodically from a continuous loop (e.g., `loop()`
     *       in an Arduino sketch).
     * @warning Failing to call this method regularly will result in no live updates
     *          being sent to clients via SSE after the initial connection payload.
     *
     * @see sendSensorUpdateEvent() For details on sensor data transmission.
     * @see sendStatusUpdateEvent() For details on status data transmission.
     * @see eventIntervalMs_ Controls the minimum interval between SSE updates.
     * @see events_ The AsyncEventSource object handling SSE connections.
     */
    void handlePeriodicEvents();

    /**
     * @brief Sends an SSE event with the current sensor readings.
     * This method is typically called periodically or when sensor data changes significantly.
     * It respects the `eventIntervalMs_` to avoid flooding clients.
     */
    void sendSensorUpdateEvent();

    /**
     * @brief Sends an SSE event with the current status of actuators and target values.
     * This method is typically called periodically or when status/target data changes.
     * It respects the `eventIntervalMs_` to avoid flooding clients.
     */
    void sendStatusUpdateEvent();

  private:
    SensorManager *sensorManager_;
    TargetDataManager *targetDataManager_;
    ActuatorManager *actuatorManager_;
    DataHistoryManager *dataHistoryManager_;

    AsyncWebServer server_;
    AsyncEventSource events_;
    uint16_t port_;

    // Controle de frequência para eventos SSE (opcional, mas bom para evitar sobrecarga)
    unsigned long lastSensorEventTime_ = 0;
    unsigned long lastStatusEventTime_ = 0;
    const unsigned long eventIntervalMs_ = 2000;
  };

} // namespace GrowController

#endif // WEBSERVER_MANAGER_HPP