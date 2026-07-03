#ifndef SPOTFINDER_TRANSPORT_EDGE_CLIENT_H
#define SPOTFINDER_TRANSPORT_EDGE_CLIENT_H

#include <stdint.h>

/**
 * @file edge_client.h
 * @brief WiFi/HTTP transport from the ESP32 node to the SpotFinder Edge Gateway.
 *
 * EdgeClient owns the Wi-Fi connection and the request formatting only; it knows
 * nothing about parking rules (those live on the edge). It posts occupancy and
 * gas readings to the edge's authenticated endpoints using the node's API key.
 */
struct EdgeEndpoint {
    const char* wifiSsid;
    const char* wifiPassword;
    int32_t wifiChannel;
    const char* host;
    uint16_t port;
    const char* deviceId;
    const char* apiKey;
};

class EdgeClient {
public:
    explicit EdgeClient(const EdgeEndpoint& endpoint);

    /** Join the configured Wi-Fi network. Returns true once associated. */
    bool begin(unsigned long timeoutMs = 20000);

    /** Whether the Wi-Fi station is currently connected. */
    bool isConnected() const;

    /**
     * POST one occupancy reading to the edge.
     * @return true when the edge accepts it (HTTP 200/201).
     */
    bool postOccupancy(const char* slotId, float distanceCm);

    /**
     * POST one gas reading to the edge and read back its decision.
     * @param outEmergency set to true when the edge replies status EMERGENCY.
     * @return true when the request succeeds (HTTP 200).
     */
    bool postGas(int gasLevel, bool& outEmergency);

    /**
     * GET the edge's barrier command. Returns true when the edge says OPEN
     * (a plate was just recognized by the CAM->edge->backend flow). The DevKit
     * still gates the actual opening with its own IR sensor.
     */
    bool barrierShouldOpen();

private:
    EdgeEndpoint endpoint;
};

#endif // SPOTFINDER_TRANSPORT_EDGE_CLIENT_H
