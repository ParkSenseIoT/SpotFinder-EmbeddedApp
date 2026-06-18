#ifndef SPOTFINDER_CONFIG_BUILD_CONFIG_H
#define SPOTFINDER_CONFIG_BUILD_CONFIG_H

/**
 * @file build_config.h
 * @brief Compile-time configuration for the SpotFinder embedded node.
 *
 * One firmware, two targets selected from platformio.ini:
 *   - esp32_sim : Wokwi simulation (reaches the edge on the host via host.wokwi.internal)
 *   - esp32_hw  : real ESP32 on the parking Wi-Fi (edge = laptop LAN IP)
 *
 * The node talks HTTP/REST to the SpotFinder Edge Gateway, never directly to the
 * cloud backend. The edge does the debounce/threshold and forwards upstream.
 */

#if defined(SPOTFINDER_TARGET_SIM) && defined(SPOTFINDER_TARGET_HW)
#error "SPOTFINDER_TARGET_SIM and SPOTFINDER_TARGET_HW cannot both be defined."
#endif
#if !defined(SPOTFINDER_TARGET_SIM) && !defined(SPOTFINDER_TARGET_HW)
#error "Define a build target: SPOTFINDER_TARGET_SIM or SPOTFINDER_TARGET_HW."
#endif

#if defined(SPOTFINDER_TARGET_SIM)
#define SPOTFINDER_TARGET_NAME "simulation"
#define SPOTFINDER_WIFI_SSID "Wokwi-GUEST"
#define SPOTFINDER_WIFI_PASSWORD ""
#define SPOTFINDER_WIFI_CHANNEL 6
// Special Wokwi hostname that reaches services running on the host machine
// (the edge gateway on the laptop's localhost:5000).
#define SPOTFINDER_EDGE_HOST "host.wokwi.internal"
#endif

#if defined(SPOTFINDER_TARGET_HW)
#define SPOTFINDER_TARGET_NAME "hardware"
#define SPOTFINDER_WIFI_SSID "YOUR_WIFI_2.4GHZ"      // ESP32 is 2.4 GHz only
#define SPOTFINDER_WIFI_PASSWORD "YOUR_PASSWORD"
#define SPOTFINDER_WIFI_CHANNEL 0                     // 0 = auto
#define SPOTFINDER_EDGE_HOST "192.168.1.40"           // laptop running the edge gateway
#endif

// ---- Edge gateway contract (see SpotFinder-EdgeGateway) ----
#define SPOTFINDER_EDGE_PORT 5000
#define SPOTFINDER_PATH_READINGS "/api/v1/monitoring/sensor-readings"
#define SPOTFINDER_PATH_GAS "/api/v1/monitoring/gas-analysis"
#define SPOTFINDER_DEVICE_ID "spotfinder-node-001"    // must match a node in the edge
#define SPOTFINDER_API_KEY "test-api-key-123"
#define SPOTFINDER_SLOT_ID "1"                         // logical slot this node watches

// ---- Pins (physical build; "Dxx" silk = GPIOxx) ----
#define PIN_TRIG 5
#define PIN_ECHO 18
#define PIN_MQ2 34          // ADC1 (input only)
#define PIN_BUZZER 25
#define PIN_BTN 13          // INPUT_PULLUP
#define PIN_SERVO 26
#define PIN_IR_IN 14        // LOW = vehicle detected
#define PIN_IR_OUT 27
#define PIN_LED_GREEN 32    // available
#define PIN_LED_RED 33      // occupied / alarm

// ---- Thresholds ----
#define OCCUPIED_CM 100.0f
#define GAS_THRESHOLD 2200  // local fallback; the edge owns the authoritative threshold

#endif // SPOTFINDER_CONFIG_BUILD_CONFIG_H
