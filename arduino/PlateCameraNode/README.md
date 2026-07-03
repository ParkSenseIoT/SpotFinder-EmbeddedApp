# Plate Camera Node (ESP32-CAM)

Firmware **solo cámara** para el ESP32-CAM. Captura la placa y la envía (base64)
al **SpotFinder Edge Gateway** en bucle. **No** maneja IR ni servo — esos están
en el **ESP32 DevKit** (diseño Opción A).

```
ESP32-CAM (esta placa) --foto base64--> EDGE /access/plate --> BACKEND (ALPR)
ESP32 DevKit (IR + servo) --GET /access/barrier--> abre la barrera si OPEN
```

## Arduino IDE
- **Board:** `AI Thinker ESP32-CAM` · **Partition:** `Huge APP` · **Port:** el COM del CH340.
- Sin librerías extra (esp_camera, WiFi, HTTPClient, mbedtls vienen en el core).

## Config a editar (arriba del `.ino`)
`WIFI_SSID`, `WIFI_PASS`, `EDGE_HOST` (IP de la laptop del edge, **misma red**),
`DEVICE_ID` / `API_KEY` (los de prueba: `spotfinder-node-001` / `test-api-key-123`).

## Notas
- `xclk_freq_hz = 10 MHz` (más estable; si tu cámara daba frames vacíos, esto lo arregla).
- Captura a **VGA** para que la placa sea legible. Envía cada **2.5 s**.
- El **DevKit** debe correr `src/main.cpp` (que ya consulta `GET /access/barrier`).
