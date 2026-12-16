document.addEventListener('DOMContentLoaded', function() {
    const tempValueEl = document.getElementById('temp-value');
    const airHumidityValueEl = document.getElementById('air-humidity-value');
    const soilHumidityValueEl = document.getElementById('soil-humidity-value');
    const vpdValueEl = document.getElementById('vpd-value');

    const lightStatusEl = document.getElementById('light-status');
    const lightOnTimeEl = document.getElementById('light-on-time');
    const lightOffTimeEl = document.getElementById('light-off-time');
    const humidifierStatusEl = document.getElementById('humidifier-status');
    const dehumidifierStatusEl = document.getElementById('dehumidifier-status');
    const currentTargetAirHumidityEl = document.getElementById('current-target-air-humidity');

    const targetsForm = document.getElementById('targets-form');
    const targetAirHumidityInput = document.getElementById('target-air-humidity');
    const targetLightOnInput = document.getElementById('target-light-on');
    const targetLightOffInput = document.getElementById('target-light-off');
    const formMessageEl = document.getElementById('form-message');

    // New input elements for alert configuration
    const targetAlertTemperatureInput = document.getElementById('target-alert-temperature');
    const targetTempAlertThresholdInput = document.getElementById('target-temp-alert-threshold');
    const targetHumAlertThresholdInput = document.getElementById('target-hum-alert-threshold');

    // Telegram setup UI elements
    const telegramSetupButton = document.getElementById('telegram-setup-button');
    const telegramSetupModalEl = document.getElementById('telegramSetupModal');
    const telegramBotTokenInput = document.getElementById('telegram-bot-token');
    const telegramChatIdInput = document.getElementById('telegram-chat-id');
    const saveTelegramConfigButton = document.getElementById('save-telegram-config');
    const telegramFormMessageEl = document.getElementById('telegram-form-message');
    let telegramSetupModal; // To be initialized as a Bootstrap Modal instance

    function updateSensorUI(data) {
        tempValueEl.textContent = (typeof data.temperature === 'number') ? data.temperature.toFixed(1) : 'ERR';
        airHumidityValueEl.textContent = (typeof data.airHumidity === 'number') ? data.airHumidity.toFixed(1) : 'ERR';
        soilHumidityValueEl.textContent = (typeof data.soilHumidity === 'number') ? data.soilHumidity.toFixed(1) : 'ERR';
        vpdValueEl.textContent = (typeof data.vpd === 'number') ? data.vpd.toFixed(2) : 'ERR';
    }

    function updateStatusUI(data) {
        // Atualiza status da luz
        lightStatusEl.textContent = data.light.isOn ? 'Ligada' : 'Desligada';
        const lightIcon = document.getElementById('light-status-icon');
        lightIcon.classList.toggle('active', data.light.isOn);
        lightIcon.classList.toggle('inactive', !data.light.isOn);
        lightOnTimeEl.textContent = data.light.onTime;
        lightOffTimeEl.textContent = data.light.offTime;

        // Atualiza status do umidificador
        humidifierStatusEl.textContent = data.humidifier.isOn ? 'Ligado' : 'Desligado';
        const humidifierIcon = document.getElementById('humidifier-status-icon');
        humidifierIcon.classList.toggle('active', data.humidifier.isOn);
        humidifierIcon.classList.toggle('inactive', !data.humidifier.isOn);

        const dehumidifierOn = !!(data.dehumidifier && data.dehumidifier.isOn);
        dehumidifierStatusEl.textContent = dehumidifierOn ? 'Ligado' : 'Desligado';
        const dehumidifierIcon = document.getElementById('dehumidifier-status-icon');
        dehumidifierIcon.classList.toggle('active', dehumidifierOn);
        dehumidifierIcon.classList.toggle('inactive', !dehumidifierOn);
        
        if (typeof data.humidifier.targetAirHumidity === 'number') {
            currentTargetAirHumidityEl.textContent = data.humidifier.targetAirHumidity.toFixed(1);
            if (targetAirHumidityInput.value === '') {
                targetAirHumidityInput.value = data.humidifier.targetAirHumidity.toFixed(1);
            }
        } else {
            currentTargetAirHumidityEl.textContent = '--';
        }

        // Atualiza campos do formulário se vazios
        if (targetLightOnInput.value === '') {
            targetLightOnInput.value = data.light.onTime;
        }
        if (targetLightOffInput.value === '') {
            targetLightOffInput.value = data.light.offTime;
        }

        // Populate new target inputs
        if (typeof data.targetAlertTemperature === 'number') {
            if (targetAlertTemperatureInput.value === '' || document.activeElement !== targetAlertTemperatureInput) {
                 targetAlertTemperatureInput.value = data.targetAlertTemperature.toFixed(1);
            }
        }
        if (typeof data.temperatureAlertThreshold === 'number') {
            if (targetTempAlertThresholdInput.value === '' || document.activeElement !== targetTempAlertThresholdInput) {
                targetTempAlertThresholdInput.value = data.temperatureAlertThreshold.toFixed(1);
            }
        }
        if (typeof data.humidityAlertThreshold === 'number') {
            if (targetHumAlertThresholdInput.value === '' || document.activeElement !== targetHumAlertThresholdInput) {
                targetHumAlertThresholdInput.value = data.humidityAlertThreshold.toFixed(1);
            }
        }

        // Update Telegram button/icon based on configuration status
        if (telegramSetupButton) {
            if (data.isTelegramConfigured) {
                telegramSetupButton.classList.remove('btn-outline-info');
                telegramSetupButton.classList.add('btn-success'); // Change to green if configured
                telegramSetupButton.title = 'Telegram Configurado';
            } else {
                telegramSetupButton.classList.remove('btn-success');
                telegramSetupButton.classList.add('btn-outline-info');
                telegramSetupButton.title = 'Configurar Telegram';
            }
        }
    }

    async function fetchInitialData() {
        try {
            const response = await fetch('/api/initial-data');
            if (response.ok) {
                const data = await response.json();
                updateSensorUI(data.sensors);
                updateStatusUI(data.status);
            } else {
                console.error('Error fetching initial data:', response.status);
            }
        } catch (error) {
            console.error('Failed to fetch initial data:', error);
        }
    }

    // Fetch initial data on load
    fetchInitialData();

    // Server-Sent Events for real-time updates
    if (!!window.EventSource) {
        const source = new EventSource('/events');

        source.addEventListener('sensor_update', function(event) {
            console.log("Sensor update event received");
            const data = JSON.parse(event.data);
            updateSensorUI(data);
        });

        source.addEventListener('status_update', function(event) {
            console.log("Status update event received");
            const data = JSON.parse(event.data);
            updateStatusUI(data);
        });

        source.onerror = function(err) {
            console.error('EventSource failed:', err);
            // Optionally, try to reconnect or notify user
        };
    } else {
        console.warn('EventSource not supported by this browser. No real-time updates.');
        // Fallback to polling if needed, but SSE is preferred
        // setInterval(fetchInitialData, 5000); // Example: Poll every 5 seconds
    }

    // Handle form submission for targets
    targetsForm.addEventListener('submit', async function(event) {
        event.preventDefault();
        formMessageEl.textContent = '';
        formMessageEl.className = 'mt-3';


        const payload = {
            targetAirHumidity: parseFloat(targetAirHumidityInput.value),
            lightOnTime: targetLightOnInput.value,
            lightOffTime: targetLightOffInput.value,
            // New fields:
            targetAlertTemperature: parseFloat(targetAlertTemperatureInput.value),
            temperatureAlertThreshold: parseFloat(targetTempAlertThresholdInput.value),
            humidityAlertThreshold: parseFloat(targetHumAlertThresholdInput.value)
        };

        try {
            const response = await fetch('/api/targets', {
                method: 'POST',
                headers: {
                    'Content-Type': 'application/json'
                },
                body: JSON.stringify(payload)
            });

            const result = await response.json();

            if (response.ok && result.success) {
                formMessageEl.textContent = result.message || 'Alvos atualizados com sucesso!';
                formMessageEl.classList.add('alert', 'alert-success');
                // Optionally, refresh status data or wait for SSE update
                // fetchInitialData(); // Or rely on SSE to update the "current target" display
            } else {
                formMessageEl.textContent = result.message || 'Erro ao atualizar alvos.';
                formMessageEl.classList.add('alert', 'alert-danger');
            }
        } catch (error) {
            console.error('Error submitting targets:', error);
            formMessageEl.textContent = 'Erro de comunicação ao enviar alvos.';
            formMessageEl.classList.add('alert', 'alert-danger');
        }
         // Clear message after some time
        setTimeout(() => {
            formMessageEl.textContent = '';
            formMessageEl.className = 'mt-3';
        }, 5000);
    });

    // Initialize Bootstrap modal instance
    if (telegramSetupModalEl) {
        telegramSetupModal = new bootstrap.Modal(telegramSetupModalEl);
    }

    // Event Listeners for Telegram Setup
    if (telegramSetupButton && telegramSetupModal) {
        telegramSetupButton.addEventListener('click', function() {
            telegramFormMessageEl.textContent = ''; // Clear previous messages
            telegramFormMessageEl.className = 'mt-3';
            // Optionally, fetch current Telegram config here to pre-fill if desired
            // For now, we assume fields are blank or pre-filled by initial data / previous user input
            telegramSetupModal.show();
        });
    }

    if (saveTelegramConfigButton) {
        saveTelegramConfigButton.addEventListener('click', async function() {
            telegramFormMessageEl.textContent = '';
            telegramFormMessageEl.className = 'mt-3';

            const botToken = telegramBotTokenInput.value.trim();
            const chatId = telegramChatIdInput.value.trim();

            // Validação do Chat ID - deve ser numérico
            if (isNaN(chatId) || !chatId) {
                telegramFormMessageEl.textContent = 'Erro: O Chat ID deve ser um número válido';
                telegramFormMessageEl.className = 'mt-3 text-danger';
                return;
            }

            if (!botToken || !chatId) {
                telegramFormMessageEl.textContent = 'Token do Bot e User/Chat ID são obrigatórios.';
                telegramFormMessageEl.classList.add('alert', 'alert-danger');
                return;
            }

            const payload = {
                botToken: botToken,
                chatId: chatId
            };

            try {
                const response = await fetch('/api/telegram-config', {
                    method: 'POST',
                    headers: {
                        'Content-Type': 'application/json'
                    },
                    body: JSON.stringify(payload)
                });

                const result = await response.json();

                if (response.ok && result.success) {
                    telegramFormMessageEl.textContent = result.message || 'Configuração do Telegram salva com sucesso!';
                    telegramFormMessageEl.classList.add('alert', 'alert-success');
                    
                    if (telegramSetupButton) {
                       telegramSetupButton.classList.remove('btn-outline-info');
                       telegramSetupButton.classList.add('btn-success');
                       telegramSetupButton.title = 'Telegram Configurado';
                    }

                    setTimeout(() => {
                        if (telegramSetupModal && telegramSetupModal.hide) {
                           telegramSetupModal.hide();
                        }
                        telegramFormMessageEl.textContent = '';
                        telegramFormMessageEl.className = 'mt-3';
                    }, 2000);
                } else {
                    telegramFormMessageEl.textContent = result.message || 'Erro ao salvar configuração do Telegram.';
                    telegramFormMessageEl.classList.add('alert', 'alert-danger');
                }
            } catch (error) {
                console.error('Error submitting Telegram config:', error);
                telegramFormMessageEl.textContent = 'Erro de comunicação ao salvar configuração do Telegram.';
                telegramFormMessageEl.classList.add('alert', 'alert-danger');
            }
        });
    }
});