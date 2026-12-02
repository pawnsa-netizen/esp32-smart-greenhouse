# Connect the Node-RED dashboard

Use a TLS-enabled MQTT broker reachable from both Wokwi and the Node-RED host. The original demonstration used HiveMQ Cloud. Use a broker account or namespace dedicated to this simulation because the topic names are fixed.

1. Copy `include/settings.example.h` to `include/settings.h`. Keep the Wokwi Wi-Fi defaults. Set the broker hostname without a URL scheme, the MQTT username and password, and the PEM root CA supplied by your broker. For a multiline certificate, assign the PEM text between `R"PEM(` and `)PEM"`. The local settings file is ignored by Git.
2. Build the firmware and start Wokwi. The simulated network needs outbound MQTT access on port 8883 and time synchronization. The red LED indicates Wi-Fi and the yellow LED indicates MQTT.
3. In a local Node-RED editor, open **Manage palette → Install** and install `node-red-dashboard` (classic, version 3.6.6). This flow uses the legacy dashboard widgets from the course project. The package is deprecated. [Dashboard package](https://flows.nodered.org/node/node-red-dashboard)
4. Choose **Import**, select `dashboard/greenhouse.json`, then import it. Open any MQTT node and edit the shared **Greenhouse broker** configuration. Replace `broker.example.invalid` with your hostname, keep TLS and server verification enabled, and enter your broker credentials in the Security tab. Configure the CA in the TLS settings if your broker uses a private CA.
5. Deploy and open the local dashboard, usually at `http://localhost:1880/ui`. Expect three gauges, two charts, four manual controls and a status indicator. With the OLED in manual mode, move the window slider to 122° and observe the servo. Switch to automatic and move the slider again. The local temperature and humidity rule now controls the servo.

## MQTT interface

All payloads are plain text. Sensor publications use QoS 0. Control commands are non-retained.

| Topic under `greenhouse/` | Direction relative to ESP32 | Payload |
| --- | --- | --- |
| `sensors/temperature`, `sensors/humidity` | Out | °C, relative humidity % |
| `sensors/soilMoisture`, `sensors/light` | Out | Relative input % |
| `sensors/waterLevel` | Out | Water height in cm |
| `status` | Out | `Running`, `Low Water` or `Water sensor unavailable` |
| `control/fan`, `control/pump` | In | `true` or `false` |
| `control/light`, `control/window` | In | Integer 0–100 (%) or 0–180 (degrees), respectively |

When the tank echo is missing, the chart retains the last published reading. Check the status text for the current fault. Each low-water status message also triggers a dashboard notification.
