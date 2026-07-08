/**
 * SpotFinder Embedded App -- ESP32 node firmware.
 *
 * Reads the Parking Spot Node sensors (HC-SR04 occupancy, MQ-2 gas) and the
 * Access Barrier inputs (2x IR), drives the local actuators (2 LEDs, buzzer,
 * servo), and streams readings to the SpotFinder Edge Gateway over HTTP/REST.
 *
 * The node is intentionally "dumb": it forwards raw readings and shows immediate
 * local LED feedback; the EDGE owns the debounced/authoritative status and the
 * gas threshold (and forwards consolidated events to the cloud backend).
 */

#include <Arduino.h>
#include <ESP32Servo.h>

#include "config/build_config.h"
#include "spotfinder/transport/edge_client.h"

EdgeClient edge({SPOTFINDER_WIFI_SSID, SPOTFINDER_WIFI_PASSWORD, SPOTFINDER_WIFI_CHANNEL,
                 SPOTFINDER_EDGE_HOST, SPOTFINDER_EDGE_PORT, SPOTFINDER_DEVICE_ID,
                 SPOTFINDER_API_KEY});

Servo barrier;
unsigned long lastReadingMs = 0;
unsigned long lastGasMs = 0;
bool slotOccupied = false;

// ---- Barrier state (robust to noisy IR modules) ----
bool barrierOpen = false;
unsigned long barrierOpenedAt = 0;
int prevIrOut = HIGH;                 // for exit falling-edge detection
const unsigned long BARRIER_MAX_OPEN_MS = 10000;  // safety auto-close

// ---- LEDs (2 discrete) ----
void ledGreen() { digitalWrite(PIN_LED_GREEN, HIGH); digitalWrite(PIN_LED_RED, LOW); }
void ledRed()   { digitalWrite(PIN_LED_GREEN, LOW);  digitalWrite(PIN_LED_RED, HIGH); }
void ledOff()   { digitalWrite(PIN_LED_GREEN, LOW);  digitalWrite(PIN_LED_RED, LOW); }

// ---- Passive buzzer (software tone; no LEDC conflict with the servo) ----
void beep(int freq, int ms) {
    long cycles = (long)freq * ms / 1000;
    int half = 500000 / freq;
    for (long i = 0; i < cycles; i++) {
        digitalWrite(PIN_BUZZER, HIGH); delayMicroseconds(half);
        digitalWrite(PIN_BUZZER, LOW);  delayMicroseconds(half);
    }
}

// ---- HC-SR04 with a small median to ignore stray 999 reads ----
float readDistanceCm() {
    digitalWrite(PIN_TRIG, LOW);  delayMicroseconds(2);
    digitalWrite(PIN_TRIG, HIGH); delayMicroseconds(10);
    digitalWrite(PIN_TRIG, LOW);
    long us = pulseIn(PIN_ECHO, HIGH, 30000);
    return us == 0 ? 999.0f : us / 58.0f;
}

float readDistanceStable() {
    float v[5];
    int n = 0;
    for (int i = 0; i < 5; i++) {
        float d = readDistanceCm();
        if (d < 998.0f) v[n++] = d;
        delay(15);
    }
    if (n == 0) return 999.0f;
    for (int i = 0; i < n - 1; i++)
        for (int j = i + 1; j < n; j++)
            if (v[j] < v[i]) { float t = v[i]; v[i] = v[j]; v[j] = t; }
    return v[n / 2];
}

int readGas() {
    long s = 0;
    for (int i = 0; i < 8; i++) { s += analogRead(PIN_MQ2); delay(2); }
    return s / 8;
}

void handleBarrier() {
    // Split design: the ESP32-CAM only sends the photo. When THIS node's ENTRY IR
    // sees a car, the DevKit asks the edge whether a plate was recognized
    // (GET /api/v1/access/barrier) and, only if the edge says OPEN, raises the
    // barrier ONCE and leaves it up.
    if (!barrierOpen && digitalRead(PIN_IR_IN) == LOW) {   // vehicle at entry
        Serial.println("[barrier] IR entrada -> consulto al edge");
        if (edge.barrierShouldOpen()) {
            Serial.println("[barrier] edge: OPEN (placa reconocida) -> ABRE");
            barrier.write(90);
            barrierOpen = true;
            barrierOpenedAt = millis();
        } else {
            Serial.println("[barrier] edge: sin acceso todavia");
        }
        delay(300);
    }

    // EXIT: close on the exit IR FALLING EDGE (a fresh detection), not while it is
    // held LOW -- so a mis-aimed/noisy exit sensor cannot slam the barrier shut.
    int irOut = digitalRead(PIN_IR_OUT);
    if (barrierOpen && irOut == LOW && prevIrOut == HIGH) {
        Serial.println("[barrier] IR salida -> CIERRA");
        barrier.write(0);
        barrierOpen = false;
    }
    prevIrOut = irOut;

    // Safety: never stay open forever (covers a stuck/absent exit IR).
    if (barrierOpen && millis() - barrierOpenedAt > BARRIER_MAX_OPEN_MS) {
        Serial.println("[barrier] auto-cierre (timeout)");
        barrier.write(0);
        barrierOpen = false;
    }
}

void setup() {
    Serial.begin(115200);
    delay(250);
    pinMode(PIN_TRIG, OUTPUT); pinMode(PIN_ECHO, INPUT);
    pinMode(PIN_BUZZER, OUTPUT);
    pinMode(PIN_BTN, INPUT_PULLUP);
    pinMode(PIN_IR_IN, INPUT_PULLUP); pinMode(PIN_IR_OUT, INPUT_PULLUP);
    pinMode(PIN_LED_GREEN, OUTPUT); pinMode(PIN_LED_RED, OUTPUT);
    ledOff();

    ESP32PWM::allocateTimer(0); ESP32PWM::allocateTimer(1);
    ESP32PWM::allocateTimer(2); ESP32PWM::allocateTimer(3);
    barrier.setPeriodHertz(50);
    barrier.attach(PIN_SERVO, 500, 2400);
    barrier.write(0);

    Serial.printf("SpotFinder node (%s target). Edge: http://%s:%u\n",
                  SPOTFINDER_TARGET_NAME, SPOTFINDER_EDGE_HOST, SPOTFINDER_EDGE_PORT);
    edge.begin();
    ledGreen();
}

void loop() {
    handleBarrier();

    // Manual publish on button press (short press).
    if (digitalRead(PIN_BTN) == LOW) {
        delay(30);
        if (digitalRead(PIN_BTN) == LOW) {
            Serial.println("[btn] manual publish");
            edge.postOccupancy(SPOTFINDER_SLOT_ID, readDistanceStable());
            while (digitalRead(PIN_BTN) == LOW) delay(10);
        }
    }

    const unsigned long now = millis();

    // Gas every 1 s -> edge decides EMERGENCY; node reacts locally if so.
    if (now - lastGasMs > 1000) {
        lastGasMs = now;
        bool emergency = false;
        edge.postGas(readGas(), emergency);
        if (emergency) {
            for (int i = 0; i < 5; i++) { ledRed(); delay(120); ledOff(); delay(120); }
            for (int f = 400; f <= 1200; f += 100) beep(f, 60);
            slotOccupied ? ledRed() : ledGreen();
        }
    }

    // Occupancy every 1 s -> immediate local LED + push raw reading to the edge.
    if (now - lastReadingMs > 1000) {
        lastReadingMs = now;
        float cm = readDistanceStable();
        if (cm < 998.0f) {
            bool occ = cm < OCCUPIED_CM;
            if (occ != slotOccupied) {
                slotOccupied = occ;
                slotOccupied ? ledRed() : ledGreen();
            }
            edge.postOccupancy(SPOTFINDER_SLOT_ID, cm);
        }
    }
}
