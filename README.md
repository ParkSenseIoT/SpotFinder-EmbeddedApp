<h1 align="center">SpotFinder Embedded App</h1>

<div align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-Embedded-00599C?style=for-the-badge&logo=c%2B%2B&logoColor=white" alt="C++ Embedded" />
  <img src="https://img.shields.io/badge/ESP32-Arduino-E7352C?style=for-the-badge&logo=espressif&logoColor=white" alt="ESP32 Arduino" />
  <img src="https://img.shields.io/badge/PlatformIO-Build-F5822A?style=for-the-badge&logo=platformio&logoColor=white" alt="PlatformIO" />
  <img src="https://img.shields.io/badge/Wokwi-Simulation-2D8CFF?style=for-the-badge" alt="Wokwi" />
</div>

---

The **ESP32 firmware** for SpotFinder's IoT nodes. It reads the parking sensors,
drives the local actuators, and streams readings to the **SpotFinder Edge Gateway**
over HTTP/REST.

> This is **not** the mobile app. `SpotFinder-Flutter` is the driver/client app;
> this repository is the embedded firmware that runs on the microcontroller.

## What the node does

- **Parking Spot Node** — HC-SR04 (occupancy) + MQ-2 (gas) + 2 LEDs (green/red) + buzzer.
- **Access Barrier Node** — 2× IR sensors (entry/exit) + servo SG90 (barrier).

The node is deliberately **dumb**: it posts raw readings and shows immediate local
LED feedback. The **edge** owns the debounced/authoritative slot status and the gas
threshold, and forwards consolidated events to the cloud backend. (Barrier session
+ payment logic belongs to the backend's Access Control context — out of scope here.)

```
THIS NODE ──HTTP POST (X-API-Key)──▶ SpotFinder-EdgeGateway ──▶ SpotFinder-Backend
 occupancy / gas                      debounce + gas threshold     (Spring Boot)
```

## The edge connection (transport)

[`EdgeClient`](lib/spotfinder/src/transport/edge_client.cpp) owns the Wi-Fi
connection and the request formatting only:

- `POST /api/v1/monitoring/sensor-readings` — `{device_id, slot_id, distance_cm}`
- `POST /api/v1/monitoring/gas-analysis` — `{device_id, gas_level}` → reads back the
  edge's `EMERGENCY` decision to fire the buzzer/strobe

Both requests carry the header `X-API-Key`. All connection settings (Wi-Fi, edge
host/port, `device_id`, `api_key`) live in
[`include/config/build_config.h`](include/config/build_config.h).

## Pins (physical build)

| Component | GPIO | | Component | GPIO |
|---|---|---|---|---|
| HC-SR04 Trig / Echo | 5 / 18 | | Buzzer | 25 |
| MQ-2 AO | 34 | | Button | 13 |
| LED green / red | 32 / 33 | | Servo | 26 |
| IR entry / exit | 14 / 27 | | | |

## Build targets

| Target | Use | Edge host |
|---|---|---|
| `esp32_sim` | Wokwi simulation | `host.wokwi.internal` |
| `esp32_hw` | Real ESP32 | laptop LAN IP (edit `build_config.h`) |

```sh
pio run -e esp32_sim     # build for Wokwi
pio run -e esp32_hw -t upload   # build + flash real board
```

In `build_config.h` set your Wi-Fi (HW target) and `SPOTFINDER_EDGE_HOST` (the IP
of the laptop running the edge gateway). The ESP32 is **2.4 GHz only**.

## How to run the full loop

1. Start the edge: in `SpotFinder-EdgeGateway`, `python app.py` (listens on `:5000`).
2. Flash this firmware (or run the Wokwi simulation).
3. The node posts readings; check the edge's `GET /api/v1/monitoring/occupancy`.
4. (Optional) set `SPOTFINDER_BACKEND_URL` on the edge to forward to the backend.

## Wokwi simulation

`diagram.json` wires the ESP32 with the two LEDs, HC-SR04, the MQ-2 (as a
potentiometer), buzzer, button, servo and the two IR sensors (as buttons). Build
`esp32_sim` first so `wokwi.toml` finds the firmware binary.

## Related repositories

- **Edge gateway**: [`SpotFinder-EdgeGateway`](https://github.com/ParkSenseIoT/SpotFinder-EdgeGateway)
- **Cloud backend**: `SpotFinder-Backend` (Spring Boot)
- **Driver app**: `SpotFinder-Flutter` (this is a different thing — client mobile app)
