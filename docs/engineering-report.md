# Greenhouse controller | Engineering report

**Amirkabir University of Technology · Cyber-Physical Systems · June 2025**  
Original team: Nima Taraghi and Mahsa Panjehbashi

## System design

The ESP32 samples temperature, humidity, soil moisture, ambient light and tank level roughly every five seconds. The soil input is a potentiometer. The light reading is an inverted ADC percentage. Both are relative simulator inputs. For the tank, the ultrasonic sensor looks down from the top of a modeled 400 cm reservoir. A larger echo distance therefore means less available water.

```mermaid
flowchart TD
  S["DHT22, ADC inputs and tank echo"] --> E["ESP32 sensor snapshot"]
  E --> C["Local automatic rules"]
  E --> O["OLED"]
  E --> B["MQTT broker"]
  B --> D["Node-RED dashboard"]
  D -->|Manual commands| B
  B --> M["ESP32 manual control"]
  C --> A["Relays, PWM light and window servo"]
  M --> A
```

| Signal | ESP32 GPIO | Interpretation |
| --- | --- | --- |
| DHT22 data | 15 | Temperature in °C and relative humidity in % |
| Soil / photoresistor | 35 / 34 | ADC percentages from 0 to 100 |
| Ultrasonic trigger / echo | 14 / 12 | Water height = 400 − echo time in µs × 0.017, limited to 0–400 cm |
| Pump / fan relay | 26 / 27 | Blue / green load indicator |
| Grow light | 5 | One 5 kHz PWM output shared by all three RGB channels |
| Window servo | 18 | Manual range 0–180°, automatic positions 0° and 90° |
| Mode button | 16 | Active low, internal pull-up |
| OLED SDA / SCL | 21 / 22 | 128 × 64 display at I²C address 0x3C |
| Wi-Fi / MQTT indicators | 23 / 17 | Red / yellow connection LEDs |

## What the original simulation showed

| Trial in the course report | Observation |
| --- | --- |
| Manual telemetry | The dashboard received 48.9 °C, 61.5% humidity, 35% soil moisture, 75% light and a 217 cm tank level. |
| Manual actuation | Separate dashboard commands set brightness to 96%, the window to 122°, and both relays on. The report shows the simulated outputs. |
| Low tank and reset | Below 5 cm, the OLED and dashboard reported low water. The report also records a restart after a five-second button hold. |
| Cool, humid and dry soil | At 9.9 °C, 87.5% humidity, 4% soil moisture, 7% light and 235 cm water, the fan and grow light turned on, the window stayed closed, and the report describes a ten-second irrigation pulse. |
| Hot air and low tank | Raising temperature above 30 °C with sufficiently high humidity opened the window. With water below 10 cm, the pump stayed off despite dry soil. |

![Original dashboard capture with three sensor gauges, two time-series plots, four manual controls and tank status](dashboard.png)

The switches and sliders show operator commands. The course flow has no separate feedback topic for measured actuator position or relay state. The report demonstrates simulated behavior. Physical calibration, crop response, water savings and network latency were outside the evaluation.

## Changes in the public edition

The original firmware used four FreeRTOS tasks for sensing, control, the button and the OLED. MQTT operations ran from two tasks, the ten-second pump delay paused other automatic decisions, and Wi-Fi connection was required before local tasks started.

The revised firmware gives one task ownership of MQTT. It passes manual commands to the control loop through a queue. The sensor task copies each complete sample under a short critical section, so the control loop, network task and OLED task each see a consistent set of readings. Local controls start independently of broker availability.

Irrigation now uses elapsed time. After a full pulse, another pulse requires a fresh qualifying sample. A missing echo suppresses the water-level publication, reports a sensor fault and stops automatic irrigation. Manual pump commands remain under operator control. The light maps 100% to 255 on the eight-bit PWM output. The debounced button measures the length of the press on release. Changing mode clears previous outputs before the new mode takes control.

The original client used TLS with server verification disabled. The revised client takes a broker hostname, credentials and trusted root certificate from local settings. It waits for time synchronization before connecting. The ESP32 continues servicing MQTT in automatic mode and discards manual commands received in that mode.

**Verification scope.** The Linux C++ checks exercise the revised control logic. The figures and end-to-end observations above belong to the June 2025 submission. A fresh ESP32 build, simulator session and broker-to-dashboard run are still to be verified for this edition.
