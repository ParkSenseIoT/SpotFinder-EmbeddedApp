/**
 * @file edge_client.cpp
 * @brief HTTP/REST transport to the SpotFinder Edge Gateway.
 */

#include "spotfinder/transport/edge_client.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>

#include "config/build_config.h"

EdgeClient::EdgeClient(const EdgeEndpoint& endpoint) : endpoint(endpoint) {}

bool EdgeClient::begin(unsigned long timeoutMs) {
    Serial.printf("WiFi: connecting to \"%s\"...\n", endpoint.wifiSsid);
    WiFi.mode(WIFI_STA);
    WiFi.begin(endpoint.wifiSsid, endpoint.wifiPassword, endpoint.wifiChannel);

    const unsigned long startedAt = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - startedAt >= timeoutMs) {
            Serial.println("\nWiFi: connection timed out (running offline)");
            return false;
        }
        delay(250);
        Serial.print('.');
    }
    Serial.printf("\nWiFi: connected, IP=%s\n", WiFi.localIP().toString().c_str());
    return true;
}

bool EdgeClient::isConnected() const {
    return WiFi.status() == WL_CONNECTED;
}

bool EdgeClient::postOccupancy(const char* slotId, float distanceCm) {
    if (!isConnected()) {
        Serial.println("edge: skipped occupancy (no WiFi)");
        return false;
    }

    char url[160] = {};
    snprintf(url, sizeof(url), "http://%s:%u%s", endpoint.host, endpoint.port,
             SPOTFINDER_PATH_READINGS);

    char body[192] = {};
    snprintf(body, sizeof(body),
             "{\"device_id\":\"%s\",\"slot_id\":\"%s\",\"distance_cm\":%.2f}",
             endpoint.deviceId, slotId, distanceCm);

    HTTPClient http;
    http.begin(url);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("X-API-Key", endpoint.apiKey);

    const int code = http.POST(reinterpret_cast<uint8_t*>(body), strlen(body));
    const bool accepted = (code == HTTP_CODE_OK || code == HTTP_CODE_CREATED);
    Serial.printf("edge: POST readings slot=%s d=%.1f -> %d\n", slotId, distanceCm, code);
    http.end();
    return accepted;
}

bool EdgeClient::postGas(int gasLevel, bool& outEmergency) {
    outEmergency = false;
    if (!isConnected()) {
        return false;
    }

    char url[160] = {};
    snprintf(url, sizeof(url), "http://%s:%u%s", endpoint.host, endpoint.port,
             SPOTFINDER_PATH_GAS);

    char body[128] = {};
    snprintf(body, sizeof(body), "{\"device_id\":\"%s\",\"gas_level\":%d}",
             endpoint.deviceId, gasLevel);

    HTTPClient http;
    http.begin(url);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("X-API-Key", endpoint.apiKey);

    const int code = http.POST(reinterpret_cast<uint8_t*>(body), strlen(body));
    const bool ok = (code == HTTP_CODE_OK);
    if (ok) {
        // The edge replies e.g. {"status":"EMERGENCY","actuator_action":"EVACUATE",...}
        outEmergency = http.getString().indexOf("EMERGENCY") >= 0;
    }
    Serial.printf("edge: POST gas=%d -> %d (emergency=%d)\n", gasLevel, code, outEmergency);
    http.end();
    return ok;
}

bool EdgeClient::barrierShouldOpen() {
    if (!isConnected()) return false;

    char url[160] = {};
    snprintf(url, sizeof(url), "http://%s:%u/api/v1/access/barrier",
             endpoint.host, endpoint.port);

    HTTPClient http;
    http.begin(url);
    const int code = http.GET();
    bool open = false;
    if (code == HTTP_CODE_OK) {
        // The edge replies e.g. {"command":"OPEN","plate":"ABC-123"} or {"command":"IDLE",...}
        open = http.getString().indexOf("OPEN") >= 0;
    }
    http.end();
    return open;
}
