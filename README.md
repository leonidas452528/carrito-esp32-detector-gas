# Carrito autónomo detector de gas/humo: ESP32 + Telegram

Proyecto final de **Electrónica Digital** (Universidad Libre, Cali). Un carrito que **explora solo, esquiva obstáculos y detecta gas o humo**. Cuando lo detecta, se detiene como baliza sonora en el lugar y avisa por **Telegram**; desde el chat se controla con comandos.

## Cómo funciona
1. **Exploración:** avanza y mide la distancia con un sensor ultrasónico HC-SR04. Si hay un obstáculo a menos de 15 cm, mira a ambos lados y gira hacia donde haya más espacio.
2. **Detección:** lee el sensor de gas MQ-2 por el ADC del ESP32 y **confirma 3 lecturas seguidas** sobre el umbral antes de alertar, para filtrar falsos positivos.
3. **Alerta:** se detiene, envía el mensaje por Telegram y pita cada 3 s como baliza hasta recibir una orden.
4. **Comandos del bot:** `/estado` (lectura actual), `/parar` (apaga el sistema) y `/continuar` (retoma la exploración).

## Hardware
ESP32 · puente H L298N con 2 motores DC · HC-SR04 · sensor de gas MQ-2 (analógico, GPIO 34) · buzzer.
Pines en las primeras líneas de [`carrito_esp32.ino`](carrito_esp32/carrito_esp32.ino).

## Compilar y cargar
```bash
cp carrito_esp32/secrets.example.h carrito_esp32/secrets.h   # WiFi + token del bot (no se sube a git)
arduino-cli lib install UniversalTelegramBot ArduinoJson
arduino-cli compile -b esp32:esp32:esp32 carrito_esp32
arduino-cli upload  -b esp32:esp32:esp32 -p /dev/ttyUSB0 carrito_esp32
```
(o abre la carpeta en Arduino IDE 2 con la placa *ESP32 Dev Module*).

## Documentación
- [Informe técnico](docs/informe-tecnico.pdf)
- [Autonomous IoT Gas Sentinel](docs/autonomous-iot-gas-sentinel.pdf) (presentación)

**Tecnologías:** C++ (Arduino), ESP32, WiFi + HTTPS (WiFiClientSecure), Telegram Bot API (UniversalTelegramBot), sensores y control de motores.

Equipo: William Andrés Ortiz, Ana Carolina Ocaña y Héctor Ortega.
