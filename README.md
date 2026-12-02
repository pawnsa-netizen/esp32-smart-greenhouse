# ESP32 Smart Greenhouse

This ESP32 greenhouse controller uses FreeRTOS and runs in Wokwi. It reads temperature, humidity, soil moisture, ambient light, and tank water level. In automatic mode, it uses those readings to run the fan, pump, grow light, and window. In manual mode, you can control each one from a Node-RED dashboard over MQTT.

![Wokwi simulation showing the ESP32, sensors, relays, window servo, and OLED during the original automatic-mode trial](docs/simulation.png)

**Cyber-Physical Systems course project - June 2025 - Amirkabir University of Technology**

Developed by **Nima Taraghi and Mahsa Panjehbashi**. [Nima’s repository](https://github.com/nimataraghii/smart-greenhouse-esp32-wokwi-mqtt) contains the earlier GitHub upload of our team project.

## The automatic controller

To try the automatic controller:
1. Open this folder in VS Code with PlatformIO IDE and Wokwi installed. Activate Wokwi for VS Code if prompted.
2. Run **PlatformIO: Build** or, from a PlatformIO terminal, run `pio run -e esp32dev`.
3. Run **Wokwi: Start Simulator** from the command palette. The OLED starts in manual mode. Press and release the green button to switch to automatic.
4. Set the DHT22 to about **10 °C and 88% humidity**. Turn the potentiometer until the OLED shows **soil below 30%**, and set the ultrasonic distance to **165 cm**. The model now has **235 cm of water**. Within the next sensor update, the fan should turn on, the window should stay closed and the blue pump indicator should light for a ten-second irrigation pulse.
5. Set the ultrasonic distance to **397 cm**. At the next sample, expect **3 cm** on the OLED, a low-water warning and the pump off. Hold the button for at least five seconds and release it to restart.

Local simulation works with the default configuration. To add remote controls and live charts, follow the [dashboard setup](docs/dashboard.md).

## Controller decision logic

| Output | Automatic rule |
| --- | --- |
| Fan | On above 30 °C **or** above 70% relative humidity. |
| Window | Opens to 90° above 30 °C **and** above 50% relative humidity. Otherwise closes to 0°. |
| Pump | Starts a 10 s pulse below 30% soil moisture with more than 10 cm of water. A low or missing tank reading interrupts the pulse. |
| Grow light | Full brightness below 50% ambient light, off above 70%. Holds its current setting between those limits. |

The 5 cm alarm and the 10 cm irrigation threshold serve different purposes. At 8 cm the dashboard can show **Running** while automatic irrigation stays off.

## Run on Linux

To check on Linux, a C++ compiler is enough to run the controller checks. From the repository root:

```sh
g++ -std=c++11 -Wall -Wextra -Iinclude tests/control.cpp -o /tmp/greenhouse-check
/tmp/greenhouse-check
```

The checks cover the automatic rules, threshold boundaries, irrigation timing and missing tank echoes. For original simulation results, pin assignments and implementation changes, see the [engineering report](docs/engineering-report.md).

[Wokwi setup guide](https://docs.wokwi.com/vscode/getting-started)
