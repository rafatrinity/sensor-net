# Guia de Primeira Utilização

Este guia ajudará você a configurar, compilar e rodar o projeto de controle de estufa.

1. **Pré-requisitos de Hardware:**
    * **Placa ESP32:** Uma placa de desenvolvimento ESP32 compatível (ex: ESP32 DevKit, Seeed Studio XIAO ESP32-C3).
    * **Sensores:**
        * Sensor de temperatura e umidade: DHT11 ou DHT22.
        * Sensor de umidade do solo: Um sensor analógico comum.
    * **Atuadores:**
        * Módulos relé (compatíveis com 3.3V ou com conversor de nível) para controlar o umidificador e as luzes.
    * **Display:** Um display LCD I2C (ex: 16x2) compatível com a biblioteca `LiquidCrystal_I2C`.
    * **Botão (Opcional):** Um botão momentâneo para ativar o modo de configuração Wi-Fi via BLE.
    * **Fiação:** Conecte todos os componentes aos pinos corretos do ESP32 conforme definido nos arquivos de configuração da placa em `src/boards/` (ex: `board_esp32_dev.hpp` ou `board_xiao_c3.hpp`).
    * **Relés ativos em HIGH:** `HIGH` liga e `LOW` desliga (`RELAY_ACTIVE_HIGH=1` nas duas placas). Pinagem dos relés: DevKit — luz GPIO16, umidificador GPIO17, desumidificador GPIO18; XIAO ESP32-C3 — luz GPIO4/D2, umidificador GPIO5/D3, desumidificador GPIO3/D1. Não use GPIO de UART/strapping para relé.
    * **Religação obrigatória ao atualizar firmware antigo no DevKit:** com as cargas AC desligadas, mova **luz GPIO5 → GPIO16**, **umidificador GPIO2 → GPIO17** e **desumidificador GPIO3 → GPIO18** antes de religar as cargas.
    * **Atenção WROVER/PSRAM:** em módulos ESP32-WROVER, GPIO16 e GPIO17 são usados pela PSRAM e não devem acionar relés; use outro conjunto de pinos seguros e ajuste `board_esp32_dev.hpp` antes de compilar.
    * **Pull-down nos relés ativos em HIGH:** coloque um resistor de pull-down (ex.: 10 kΩ) de cada entrada de relé para GND, para a entrada não flutuar nem acionar a carga durante reset/boot, antes de o firmware configurar os GPIOs como saída em `LOW`.

2. **Pré-requisitos de Software:**
    * **Visual Studio Code:** Com a extensão PlatformIO IDE instalada.
    * **Git:** Para clonar o repositório do projeto.

3. **Configuração Inicial do Projeto:**
    * **Clone o Repositório:** Se você ainda não o fez, clone o projeto para o seu computador.
    * **Abra no VSCode:** Abra a pasta do projeto no Visual Studio Code. O PlatformIO deve reconhecer o projeto.
    * **Verifique a Configuração da Placa:**
        * Abra `platformio.ini` e certifique-se que o `default_envs` corresponde à sua placa (ex: `esp32` ou `seeed_xiao_esp32c3`).
        * Revise o arquivo de configuração da sua placa em `src/boards/`. Por exemplo, se estiver usando um ESP32 DevKit, verifique `src/boards/board_esp32_dev.hpp`. Ajuste:
            * `DHT_PIN`, `SOIL_HUMIDITY_PIN`, `GPIO_HUMIDITY_PIN`, `GPIO_LIGHT_PIN`, `SDA`, `SCL`, `PAIRING_BUTTON_PIN` se a sua fiação for diferente.
            * `LCD_I2C_ADDR` para o endereço I2C do seu display.
            * Credenciais Wi-Fi (`WIFI_SSID`, `WIFI_PASSWORD`) e MQTT (`MQTT_SERVER`, `MQTT_PORT`, `MQTT_ROOM_TOPIC`, `MQTT_CLIENT_ID`), especialmente se não for usar o modo de configuração BLE ou se quiser definir padrões para testes.
            * Se for usar IP estático, ajuste `LOCAL_IP`, `GATEWAY_IP`, etc. em `src/config.hpp`.

4. **Compilação e Upload do Firmware e Sistema de Arquivos:**
    * **Selecionar Ambiente (se necessário):** Na barra de status do PlatformIO (geralmente na parte inferior do VSCode), clique no nome do ambiente (ex: `Default (nome_do_projeto)`) para escolher o ambiente correto para a sua placa (ex: `env:esp32` ou `env:seeed_xiao_esp32c3`).
    * **Compilar o Projeto:**
        * Clique no ícone de "Build" (verificação ✔️) na barra de ferramentas do PlatformIO.
        * Ou abra um terminal PlatformIO (`Ctrl+Shift+P` ou `Cmd+Shift+P`, procure por "PlatformIO: New Terminal") e execute: `pio run`
    * **Fazer Upload do Firmware:**
        * Conecte sua placa ESP32 ao computador via USB.
        * Clique no ícone de "Upload" (seta ➡️) na barra de ferramentas do PlatformIO.
        * Ou no terminal PlatformIO, execute: `pio run -t upload`
    * **Fazer Upload do Sistema de Arquivos (LittleFS):** Este passo é **essencial** para a interface web funcionar. Ele envia os arquivos da pasta `web/` para o ESP32.
        * Clique no ícone "PlatformIO" na barra lateral do VSCode.
        * Expanda o menu do seu ambiente (ex: `env:esp32`).
        * Expanda "Platform" e clique em "Upload Filesystem Image".
        * Ou no terminal PlatformIO, execute: `pio run -t uploadfs`

5. **Primeira Execução e Configuração Wi-Fi:**
    * **Monitor Serial:** Abra o Monitor Serial do PlatformIO (ícone de tomada 🔌 ou comando `pio device monitor`) com o Baud Rate configurado em `115200` (definido em `config.hpp`). Você verá os logs de inicialização.
    * **Conexão Wi-Fi:**
        * **Automática:** Se você pré-configurou credenciais válidas, o ESP32 tentará conectar-se automaticamente.
        * **Modo de Configuração BLE:**
            * Se as credenciais salvas falharem ou se você pressionar o `PAIRING_BUTTON_PIN` (conectado ao GND) durante o boot, o dispositivo entrará no modo de configuração BLE.
            * O display (se conectado e funcionando) mostrará "BLE Config Mode" e o log serial indicará o mesmo.
            * **No seu celular/computador:** Use um aplicativo scanner BLE (como "nRF Connect for Mobile", "LightBlue", ou similar).
            * Procure por um dispositivo chamado "**GrowControllerCFG**" e conecte-se a ele.
            * Localize o serviço com UUID `12345678-1234-1234-1234-123456789abc`.
            * Dentro deste serviço, encontre a característica com UUID `abcd1234-5678-1234-5678-123456789abc`.
            * Escreva (write) para esta característica uma string JSON no seguinte formato:
                `{"ssid":"NOME_DA_SUA_REDE_WIFI","password":"SENHA_DA_SUA_REDE_WIFI"}`
                Substitua `NOME_DA_SUA_REDE_WIFI` e `SENHA_DA_SUA_REDE_WIFI` pelos seus dados.
            * Após receber as credenciais, o ESP32 as salvará na NVS e reiniciará automaticamente, tentando conectar-se à nova rede.
    * **Verifique a Conexão:** O Monitor Serial e o display LCD (se houver) informarão o endereço IP do ESP32 quando conectado.

6. **Acessando a Interface Web:**
    * Com o ESP32 conectado à sua rede Wi-Fi, abra um navegador de internet no mesmo computador ou dispositivo móvel conectado à mesma rede.
    * Digite o endereço IP do ESP32 na barra de endereços (ex: `http://192.168.1.X`).
    * Alternativamente, se sua rede suportar mDNS e ele estiver funcionando, você pode tentar acessar via `http://greenhouse.local`.
    * A página "GrowController Dashboard" deve carregar.

7. **Utilizando a Interface Web:**
    * **Visualizar Dados:** Observe os valores dos sensores (Temperatura, Umidade do Ar, Umidade do Solo, VPD) e o status dos atuadores. Eles devem se atualizar automaticamente.
    * **Configurar Alvos:** Na seção "Controles (Alvos)":
        * Insira a "Umidade do Ar Alvo (%)" desejada.
        * Defina o horário para "Ligar Luz às (HH:MM)".
        * Defina o horário para "Desligar Luz às (HH:MM)".
        * Clique no botão "Atualizar Alvos".
    * As novas configurações devem ser aplicadas e refletidas no status dos atuadores.

8. **Monitoramento e Controle via MQTT (Opcional):**
    * Se configurado, você pode usar um cliente MQTT (como MQTT Explorer):
        * **Conecte-se** ao broker MQTT definido em `src/boards/your_board.hpp`.
        * **Inscreva-se (Subscribe)** nos tópicos para ver os dados dos sensores:
            * `NOME_DO_TOPICO_DO_COMODO/sensors/temperature`
            * `NOME_DO_TOPICO_DO_COMODO/sensors/air_humidity`
            * `NOME_DO_TOPICO_DO_COMODO/sensors/soil_humidity`
            * `NOME_DO_TOPICO_DO_COMODO/sensors/vpd`
            * `NOME_DO_TOPICO_DO_COMODO/devices` (para a mensagem de presença)
        * **Para controlar:** Publique uma mensagem JSON no tópico `NOME_DO_TOPICO_DO_COMODO/control`. O payload deve ser similar ao enviado pela interface web, por exemplo:
            `{"targetAirHumidity": 65.5, "lightOnTime": "07:00", "lightOffTime": "21:00"}`

9. **Verificando o Display LCD:**
    * O display físico deve mostrar informações como temperatura, umidade do ar, umidade do solo e a hora atual, além de mensagens de status durante a inicialização e operação.
