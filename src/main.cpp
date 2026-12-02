#include <Arduino.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include <ESP32Servo.h>
#include <PubSubClient.h>
#include <WiFiClientSecure.h>
#include <WiFi.h>
#include <Wire.h>
#include <time.h>
#include "control.h"
#if __has_include("settings.h")
#include "settings.h"
#else
#include "settings.example.h"
#endif

namespace {
constexpr int dhtPin = 15, soilPin = 35, lightPin = 34, trigger = 14, echo = 12;
constexpr int fanPin = 27, pumpPin = 26, lampPin = 5, servoPin = 18, button = 16;
constexpr int wifiLed = 23, mqttLed = 17, pwmChannel = 6;
constexpr char commandPrefix[] = "greenhouse/control/";
DHT dht(dhtPin, DHT22);
Servo vent;
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
WiFiClientSecure transport;
PubSubClient mqtt(transport);

struct State {
    Sample sample;
    bool manual = true;
    unsigned modeEpoch = 0;
};
State shared;
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
State snapshot() {
    portENTER_CRITICAL(&lock);
    State copy = shared;
    portEXIT_CRITICAL(&lock);
    return copy;
}

enum class Actuator { Fan, Pump, Lamp, Vent };
struct Command { Actuator actuator; int value; unsigned epoch; };
QueueHandle_t commands;
Outputs outputs;
Irrigation irrigation;

void onMessage(char* topic, byte* data, unsigned length) {
    State state = snapshot();
    if (!state.manual || !length || length > 5) return;
    if (strncmp(topic, commandPrefix, sizeof(commandPrefix) - 1)) return;
    const char* name = topic + sizeof(commandPrefix) - 1;
    char value[6] = {};
    memcpy(value, data, length);
    Command cmd{};
    cmd.epoch = state.modeEpoch;
    if (!strcmp(name, "fan") || !strcmp(name, "pump")) {
        cmd.actuator = !strcmp(name, "fan") ? Actuator::Fan : Actuator::Pump;
        if (length == 4 && !memcmp(data, "true", 4)) cmd.value = 1;
        else if (length != 5 || memcmp(data, "false", 5)) return;
    } else {
        if (!strcmp(name, "light")) cmd.actuator = Actuator::Lamp;
        else if (!strcmp(name, "window")) cmd.actuator = Actuator::Vent;
        else return;
        for (unsigned i = 0; i < length; ++i)
            if (value[i] < '0' || value[i] > '9') return;
        cmd.value = atoi(value);
        if (cmd.value > (cmd.actuator == Actuator::Lamp ? 100 : 180)) return;
    }
    if (xQueueSend(commands, &cmd, 0) != pdTRUE) Serial.println("Command queue full");
}

void sampleTask(void*) {
    unsigned sequence = 0;
    for (;;) {
        Sample s;
        s.temperature = dht.readTemperature();
        s.humidity = dht.readHumidity();
        s.soil = analogRead(soilPin) * 100 / 4095;
        s.light = 100 - analogRead(lightPin) * 100 / 4095;
        digitalWrite(trigger, LOW);
        delayMicroseconds(2);
        digitalWrite(trigger, HIGH);
        delayMicroseconds(10);
        digitalWrite(trigger, LOW);
        unsigned long us = pulseIn(echo, HIGH, 30000);
        if (us) s.water = constrain(400.0f - us * 0.017f, 0.0f, 400.0f);
        s.sequence = ++sequence;
        portENTER_CRITICAL(&lock);
        shared.sample = s;
        portEXIT_CRITICAL(&lock);
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

void publishReading(const char* topic, float value) {
    if (std::isfinite(value)) mqtt.publish(topic, String(value, 2).c_str());
}

void networkTask(void*) {
    WiFi.begin(wifiName, wifiPassword);
    configTime(0, 0, "pool.ntp.org", "time.google.com");
    transport.setCACert(brokerCA);
    mqtt.setServer(brokerHost, 8883);
    mqtt.setCallback(onMessage);
    String id = "greenhouse-" + WiFi.macAddress();
    unsigned sent = 0;
    uint32_t lastAttempt = millis() - 5000U;
    for (;;) {
        bool online = WiFi.status() == WL_CONNECTED;
        digitalWrite(wifiLed, online);
        if (online && time(nullptr) > 1700000000 && !mqtt.connected()
            && millis() - lastAttempt >= 5000U) {
            lastAttempt = millis();
            if (mqtt.connect(id.c_str(), brokerUser, brokerPassword)) {
                if (!mqtt.subscribe("greenhouse/control/+")) mqtt.disconnect();
                sent = 0;
            }
        }
        if (online && mqtt.connected()) {
            mqtt.loop();
            Sample s = snapshot().sample;
            if (s.sequence && sent != s.sequence) {
                publishReading("greenhouse/sensors/temperature", s.temperature);
                publishReading("greenhouse/sensors/humidity", s.humidity);
                publishReading("greenhouse/sensors/light", s.light);
                publishReading("greenhouse/sensors/soilMoisture", s.soil);
                publishReading("greenhouse/sensors/waterLevel", s.water);
                mqtt.publish("greenhouse/status", tankStatus(s.water));
                sent = s.sequence;
            }
        }
        digitalWrite(mqttLed, online && mqtt.connected());
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

void displayTask(void*) {
    for (;;) {
        State state = snapshot();
        Sample s = state.sample;
        oled.clearDisplay();
        oled.setCursor(0, 0);
        oled.println(state.manual ? "Manual" : "Automatic");
        if (s.sequence) {
            oled.printf("Temp %.1f C\nHumidity %.1f %%\nSoil %d %%\nLight %d %%\nWater %.1f cm\n",
                        s.temperature, s.humidity, s.soil, s.light, s.water);
            if (!std::isfinite(s.water)) oled.println("No tank echo");
            else if (s.water < 5) oled.println("LOW WATER");
        } else oled.println("Sampling...");
        oled.display();
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

void checkButton(uint32_t now) {
    static bool raw = HIGH, stable = HIGH;
    static uint32_t changed = 0, pressed = 0;
    bool reading = digitalRead(button);
    if (reading != raw) { raw = reading; changed = now; }
    if (stable == raw || now - changed < 30) return;
    stable = raw;
    if (stable == LOW) { pressed = now; return; }
    if (now - pressed >= 5000U) { ESP.restart(); return; }
    portENTER_CRITICAL(&lock);
    shared.manual = !shared.manual;
    ++shared.modeEpoch;
    portEXIT_CRITICAL(&lock);
    outputs = Outputs{};
    irrigation = Irrigation{};
}

void applyOutputs() {
    digitalWrite(fanPin, outputs.fan);
    digitalWrite(pumpPin, outputs.pump);
    ledcWrite(pwmChannel, (outputs.brightness * 255 + 50) / 100);
    vent.write(outputs.window);
}
} // namespace

void setup() {
    Serial.begin(115200);
    for (int pin : {fanPin, pumpPin, trigger, wifiLed, mqttLed}) {
        pinMode(pin, OUTPUT);
        digitalWrite(pin, LOW);
    }
    pinMode(echo, INPUT);
    pinMode(button, INPUT_PULLUP);
    dht.begin();
    ESP32PWM::allocateTimer(0);
    vent.setPeriodHertz(50);
    vent.attach(servoPin, 500, 2500);
    ledcSetup(pwmChannel, 5000, 8);
    ledcAttachPin(lampPin, pwmChannel);
    applyOutputs();
    commands = xQueueCreate(12, sizeof(Command));
    Wire.begin(21, 22);
    if (oled.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
        oled.setTextSize(1);
        oled.setTextColor(SSD1306_WHITE);
        xTaskCreate(displayTask, "display", 4096, nullptr, 1, nullptr);
    }
    xTaskCreate(sampleTask, "sensors", 4096, nullptr, 1, nullptr);
    if (commands && brokerHost[0] && brokerCA[0])
        xTaskCreate(networkTask, "mqtt", 12288, nullptr, 1, nullptr);
    else Serial.println("Local mode: dashboard connection disabled");
}

void loop() {
    uint32_t now = millis();
    checkButton(now);
    State state = snapshot();
    if (state.manual) {
        Command cmd;
        while (commands && xQueueReceive(commands, &cmd, 0) == pdTRUE) {
            if (cmd.epoch != state.modeEpoch) continue;
            switch (cmd.actuator) {
                case Actuator::Fan: outputs.fan = cmd.value; break;
                case Actuator::Pump: outputs.pump = cmd.value; break;
                case Actuator::Lamp: outputs.brightness = cmd.value; break;
                case Actuator::Vent: outputs.window = cmd.value; break;
            }
        }
    } else automatic(state.sample, now, irrigation, outputs);
    applyOutputs();
    delay(20);
}
