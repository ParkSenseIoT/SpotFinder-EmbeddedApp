/* ============================================================================
 *  SpotFinder DevKit - AUTOTEST DE HARDWARE  |  ParkSense IoT
 *  ----------------------------------------------------------------------------
 *  Prueba CADA componente del Parking Spot Node por separado (sin WiFi/edge).
 *  Placa Arduino IDE: "ESP32 Dev Module"  |  Puerto: COM4 (CP2102)
 *  Libreria requerida: "ESP32Servo" (Tools > Manage Libraries > ESP32Servo)
 *
 *  Lee EN VIVO (cada 500 ms): HC-SR04 (cm), MQ-2 (gas), boton, IR-in, IR-out.
 *  Acciona por teclado en el Serial Monitor (115200), escribe una letra + Enter:
 *        g = LED verde     r = LED rojo      o = ambos LEDs OFF
 *        b = buzzer beep   1 = servo ABRE    0 = servo CIERRA
 *        a = secuencia auto de salidas       h = ayuda
 *
 *  PINES (mismos del firmware real):
 *    HC-SR04 TRIG=5  ECHO=18 | MQ-2 AO=34 | BUZZER=25 | BOTON=13(a GND)
 *    SERVO=26 | IR-in=14 | IR-out=27 | LED verde=32 | LED rojo=33
 * ============================================================================ */
#include <Arduino.h>
#include <ESP32Servo.h>

#define PIN_TRIG       5
#define PIN_ECHO       18
#define PIN_MQ2        34   // ADC1, solo entrada
#define PIN_BUZZER     25
#define PIN_BTN        13   // INPUT_PULLUP (LOW = presionado)
#define PIN_SERVO      26
#define PIN_IR_IN      14   // LOW = auto detectado
#define PIN_IR_OUT     27   // LOW = auto detectado
#define PIN_LED_GREEN  32
#define PIN_LED_RED    33

Servo barrier;
unsigned long lastPrint = 0;

// ---- Buzzer pasivo (tono por software, igual que el firmware real) ----
void beep(int freq, int ms) {
  long cycles = (long)freq * ms / 1000;
  int half = 500000 / freq;
  for (long i = 0; i < cycles; i++) {
    digitalWrite(PIN_BUZZER, HIGH); delayMicroseconds(half);
    digitalWrite(PIN_BUZZER, LOW);  delayMicroseconds(half);
  }
}

float readDistanceCm() {
  digitalWrite(PIN_TRIG, LOW);  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  long us = pulseIn(PIN_ECHO, HIGH, 30000);
  return us == 0 ? 999.0f : us / 58.0f;
}

int readGas() {
  long s = 0;
  for (int i = 0; i < 8; i++) { s += analogRead(PIN_MQ2); delay(2); }
  return (int)(s / 8);
}

void outputSequence() {
  Serial.println(">> Secuencia de salidas: verde, rojo, buzzer, servo");
  digitalWrite(PIN_LED_GREEN, HIGH); Serial.println("   verde ON");  delay(700);
  digitalWrite(PIN_LED_GREEN, LOW);
  digitalWrite(PIN_LED_RED, HIGH);   Serial.println("   rojo ON");   delay(700);
  digitalWrite(PIN_LED_RED, LOW);
  Serial.println("   buzzer beep");  for (int f = 400; f <= 1200; f += 200) beep(f, 80);
  Serial.println("   servo ABRE (90)"); barrier.write(90); delay(1000);
  Serial.println("   servo CIERRA (0)"); barrier.write(0); delay(700);
  Serial.println(">> Fin secuencia.");
}

void help() {
  Serial.println("--- Comandos: g=verde r=rojo o=off b=buzzer 1=servo-abre 0=servo-cierra a=auto h=ayuda ---");
}

void setup() {
  Serial.begin(115200);
  delay(300);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BTN, INPUT_PULLUP);
  pinMode(PIN_IR_IN, INPUT);
  pinMode(PIN_IR_OUT, INPUT);
  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_LED_RED, OUTPUT);
  digitalWrite(PIN_LED_GREEN, LOW);
  digitalWrite(PIN_LED_RED, LOW);
  barrier.setPeriodHertz(50);
  barrier.attach(PIN_SERVO, 500, 2400);
  barrier.write(0);

  Serial.println("\n==== SpotFinder DevKit - AUTOTEST DE HARDWARE ====");
  help();
  outputSequence();
  Serial.println("Lecturas en vivo (cada 500 ms). Manipula los sensores y observa:");
}

void loop() {
  // Comandos por serial (un caracter)
  if (Serial.available()) {
    char c = Serial.read();
    switch (c) {
      case 'g': digitalWrite(PIN_LED_GREEN, HIGH); digitalWrite(PIN_LED_RED, LOW); Serial.println(">> LED verde ON"); break;
      case 'r': digitalWrite(PIN_LED_RED, HIGH); digitalWrite(PIN_LED_GREEN, LOW); Serial.println(">> LED rojo ON"); break;
      case 'o': digitalWrite(PIN_LED_GREEN, LOW); digitalWrite(PIN_LED_RED, LOW); Serial.println(">> LEDs OFF"); break;
      case 'b': Serial.println(">> buzzer"); for (int f = 400; f <= 1200; f += 200) beep(f, 80); break;
      case '1': barrier.write(90); Serial.println(">> servo ABRE (90)"); break;
      case '0': barrier.write(0);  Serial.println(">> servo CIERRA (0)"); break;
      case 'a': outputSequence(); break;
      case 'h': help(); break;
      default: break;  // ignora \r \n y otros
    }
  }

  // Lecturas de entradas cada 500 ms
  if (millis() - lastPrint > 500) {
    lastPrint = millis();
    float cm = readDistanceCm();
    int gas = readGas();
    bool btn = (digitalRead(PIN_BTN) == LOW);      // LOW = presionado
    bool irIn = (digitalRead(PIN_IR_IN) == LOW);   // LOW = auto
    bool irOut = (digitalRead(PIN_IR_OUT) == LOW);
    Serial.printf("HC-SR04=%6.1f cm | MQ2=%4d | boton=%s | IR-in=%s | IR-out=%s\n",
                  cm, gas,
                  btn ? "PRESIONADO" : "libre  ",
                  irIn ? "AUTO" : "----",
                  irOut ? "AUTO" : "----");
  }
}
