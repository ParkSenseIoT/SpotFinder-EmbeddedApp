/* ============================================================================
 *  SpotFinder - Access Barrier Node  (ESP32-CAM)   |  ParkSense IoT
 *  ----------------------------------------------------------------------------
 *  Segundo nodo IoT (el de la barrera). Al detectar un vehiculo con el IR de
 *  entrada, CAPTURA la foto de la placa, la envia (base64) al SpotFinder Edge
 *  Gateway, y abre la barrera si el acceso es concedido.
 *
 *  Opcion A (centralizado en el edge):
 *     ESP32-CAM --foto base64--> EDGE /api/v1/access/plate --> BACKEND /access/entries
 *                                                              --> Plate Recognizer (ALPR)
 *
 *  Placa: "AI Thinker ESP32-CAM"   |   Partition: "Huge APP"   |   Puerto: COM del CH340
 *  Librerias: ESP32Servo (Library Manager). esp_camera, WiFi, HTTPClient y mbedtls
 *             vienen en el core del ESP32.
 * ============================================================================ */
#include "esp_camera.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include "mbedtls/base64.h"
#include <ESP32Servo.h>

// ======================= CONFIG QUE DEBES EDITAR ===========================
const char*    WIFI_SSID = "TU_WIFI_2.4GHZ";     // el ESP32 solo ve 2.4 GHz
const char*    WIFI_PASS = "TU_PASSWORD";
const char*    EDGE_HOST = "192.168.1.40";        // IP de la laptop con el edge
const uint16_t EDGE_PORT = 5000;
const char*    EDGE_PATH = "/api/v1/access/plate";
const char*    DEVICE_ID = "spotfinder-node-001"; // nodo registrado en el edge
const char*    API_KEY   = "test-api-key-123";
// ===========================================================================

// ---- Pines libres del ESP32-CAM (la camara y la microSD ocupan el resto) ----
#define PIN_IR_IN  13     // IR entrada (LOW = vehiculo detectado)
#define PIN_IR_OUT 15     // IR salida
#define PIN_SERVO  14     // barrera (PWM)

// ---- Pines de la camara (modelo AI-Thinker ESP32-CAM) ----
#define PWDN_GPIO_NUM  32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM   0
#define SIOD_GPIO_NUM  26
#define SIOC_GPIO_NUM  27
#define Y9_GPIO_NUM    35
#define Y8_GPIO_NUM    34
#define Y7_GPIO_NUM    39
#define Y6_GPIO_NUM    36
#define Y5_GPIO_NUM    21
#define Y4_GPIO_NUM    19
#define Y3_GPIO_NUM    18
#define Y2_GPIO_NUM     5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM  23
#define PCLK_GPIO_NUM  22

Servo barrier;

bool initCamera() {
    camera_config_t config = {};
    config.ledc_channel = LEDC_CHANNEL_0;   // la camara usa LEDC canal/timer 0
    config.ledc_timer   = LEDC_TIMER_0;
    config.pin_d0 = Y2_GPIO_NUM;  config.pin_d1 = Y3_GPIO_NUM;
    config.pin_d2 = Y4_GPIO_NUM;  config.pin_d3 = Y5_GPIO_NUM;
    config.pin_d4 = Y6_GPIO_NUM;  config.pin_d5 = Y7_GPIO_NUM;
    config.pin_d6 = Y8_GPIO_NUM;  config.pin_d7 = Y9_GPIO_NUM;
    config.pin_xclk = XCLK_GPIO_NUM; config.pin_pclk = PCLK_GPIO_NUM;
    config.pin_vsync = VSYNC_GPIO_NUM; config.pin_href = HREF_GPIO_NUM;
    config.pin_sccb_sda = SIOD_GPIO_NUM; config.pin_sccb_scl = SIOC_GPIO_NUM;
    config.pin_pwdn = PWDN_GPIO_NUM; config.pin_reset = RESET_GPIO_NUM;
    config.xclk_freq_hz = 20000000;
    config.pixel_format = PIXFORMAT_JPEG;
    config.grab_mode = CAMERA_GRAB_LATEST;
    config.fb_location = CAMERA_FB_IN_PSRAM;
    if (psramFound()) {
        config.frame_size = FRAMESIZE_VGA;   // 640x480, suficiente para la placa
        config.jpeg_quality = 12;
        config.fb_count = 1;
    } else {
        config.frame_size = FRAMESIZE_QVGA;  // 320x240 sin PSRAM
        config.jpeg_quality = 15;
        config.fb_count = 1;
    }
    esp_err_t err = esp_camera_init(&config);
    if (err != ESP_OK) {
        Serial.printf("cam: init FALLO (0x%x)\n", err);
        return false;
    }
    Serial.println("cam: OK");
    return true;
}

bool connectWifi(unsigned long timeoutMs = 20000) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    Serial.printf("WiFi: conectando a %s", WIFI_SSID);
    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - t0 > timeoutMs) { Serial.println(" -> timeout"); return false; }
        delay(300); Serial.print('.');
    }
    Serial.printf("\nWiFi OK. IP=%s\n", WiFi.localIP().toString().c_str());
    return true;
}

void openBarrier() {
    barrier.write(90); delay(3000); barrier.write(0);
}

// Captura la placa, la manda al edge en base64, y devuelve true si se concede acceso.
bool captureAndSend(const char* position) {
    if (WiFi.status() != WL_CONNECTED) { Serial.println("sin WiFi"); return false; }

    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) { Serial.println("cam: captura fallo"); return false; }

    // base64 de la imagen JPEG
    size_t b64cap = 4 * ((fb->len + 2) / 3) + 1;
    char* b64 = (char*) malloc(b64cap);
    if (!b64) { esp_camera_fb_return(fb); Serial.println("sin memoria"); return false; }
    size_t olen = 0;
    mbedtls_base64_encode((unsigned char*)b64, b64cap, &olen, fb->buf, fb->len);
    b64[olen] = '\0';
    Serial.printf("cam: %u bytes JPEG -> %u base64\n", (unsigned)fb->len, (unsigned)olen);
    esp_camera_fb_return(fb);

    // Cuerpo JSON: {device_id, image_data, camera_position}
    String body = String("{\"device_id\":\"") + DEVICE_ID +
                  "\",\"image_data\":\"" + b64 +
                  "\",\"camera_position\":\"" + position + "\"}";
    free(b64);

    char url[128];
    snprintf(url, sizeof(url), "http://%s:%u%s", EDGE_HOST, EDGE_PORT, EDGE_PATH);
    HTTPClient http;
    http.begin(url);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("X-API-Key", API_KEY);
    int code = http.POST(body);
    String resp = http.getString();
    http.end();

    Serial.printf("edge: POST /access/plate -> %d\n", code);
    Serial.println(resp);
    return (code == 200) && (resp.indexOf("FORWARDED") >= 0);   // acceso concedido
}

void setup() {
    Serial.begin(115200);
    delay(300);
    pinMode(PIN_IR_IN, INPUT_PULLUP);
    pinMode(PIN_IR_OUT, INPUT_PULLUP);

    // Servo en timers 1-3 (el 0 lo usa la camara para el XCLK -> evita conflicto)
    ESP32PWM::allocateTimer(1);
    ESP32PWM::allocateTimer(2);
    ESP32PWM::allocateTimer(3);
    barrier.setPeriodHertz(50);
    barrier.attach(PIN_SERVO, 500, 2400);
    barrier.write(0);

    Serial.println("\nSpotFinder Access Barrier Node (ESP32-CAM)");
    initCamera();
    connectWifi();
}

void loop() {
    if (digitalRead(PIN_IR_IN) == LOW) {          // vehiculo en la entrada
        Serial.println("[entrada] vehiculo -> captura placa");
        if (captureAndSend("entry")) {
            Serial.println("[entrada] ACCESO concedido -> abre barrera");
            openBarrier();
        } else {
            Serial.println("[entrada] acceso NO concedido");
        }
        delay(1500);                              // anti-rebote
    }

    if (digitalRead(PIN_IR_OUT) == LOW) {         // vehiculo en la salida
        Serial.println("[salida] vehiculo -> abre (verificacion de pago = siguiente paso)");
        openBarrier();
        delay(1500);
    }
}
