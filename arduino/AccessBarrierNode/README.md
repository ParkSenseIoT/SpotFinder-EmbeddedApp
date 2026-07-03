# Access Barrier Node (ESP32-CAM)

Firmware del **segundo nodo** de SpotFinder: la barrera con cámara. Es un sketch
de **Arduino IDE** (no PlatformIO) porque el ESP32-CAM se flashea desde ahí.

## Qué hace
Al detectar un vehículo (IR de entrada), **captura la foto de la placa**, la envía
en **base64** al **SpotFinder Edge Gateway** (`POST /api/v1/access/plate`), y **abre
la barrera** si el acceso es concedido.

```
ESP32-CAM --foto base64--> EDGE /access/plate --> BACKEND /access/entries --> Plate Recognizer
```

## Ajustes en Arduino IDE
- **Board:** `AI Thinker ESP32-CAM`
- **Partition Scheme:** `Huge APP (3MB No OTA/1MB SPIFFS)`
- **Port:** el COM del CH340 (la base ESP32-CAM-MB)
- **Librería:** `ESP32Servo` (Library Manager). `esp_camera`, `WiFi`, `HTTPClient`
  y `mbedtls` ya vienen en el core del ESP32.

## Config a editar (arriba del `.ino`)
`WIFI_SSID`, `WIFI_PASS`, `EDGE_HOST` (IP de la laptop del edge), `DEVICE_ID`,
`API_KEY` (deben coincidir con un nodo del edge; el de prueba es
`spotfinder-node-001` / `test-api-key-123`).

## Cableado (pines libres del ESP32-CAM)
| Componente | GPIO |
|---|---|
| IR entrada (FC-51, `LOW`=vehículo) | 13 |
| IR salida (FC-51) | 15 |
| Servo barrera (PWM) | 14 |

- La **cámara ya viene integrada** en la placa.
- IR: alimentar a **3.3 V**. Servo: **5 V externo** (≥2 A) + tierra común.

## Notas
- El servo usa los timers LEDC **1–3**; el timer **0** queda para el XCLK de la
  cámara (evita conflicto). Si el servo vibra o la cámara falla, es lo primero a revisar.
- La verificación de **pago en la salida** es el siguiente paso (hoy la salida solo abre).
