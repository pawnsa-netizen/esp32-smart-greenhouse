#pragma once
#include <cmath>
#include <cstdint>

struct Sample {
    float temperature = NAN, humidity = NAN, water = NAN;
    int soil = 0, light = 0;
    unsigned sequence = 0;
};

struct Outputs {
    bool fan = false, pump = false;
    int brightness = 0, window = 0;
};

inline const char* tankStatus(float water) {
    if (!std::isfinite(water)) return "Water sensor unavailable";
    return water < 5 ? "Low Water" : "Running";
}

class Irrigation {
    bool active = false;
    uint32_t started = 0;
    unsigned lastSequence = 0;
public:
    bool update(const Sample& s, uint32_t now) {
        if (!(s.water > 10) || !s.sequence) {
            active = false;
        } else if (active) {
            if (now - started >= 10000U) {
                active = false;
                lastSequence = s.sequence;
            }
        } else if (s.soil < 30 && s.sequence != lastSequence) {
            active = true;
            started = now;
            lastSequence = s.sequence;
        }
        return active;
    }
};

inline void automatic(const Sample& s, uint32_t now, Irrigation& irrigation, Outputs& out) {
    if (!s.sequence) return;
    out.fan = s.temperature > 30 || s.humidity > 70;
    out.window = s.temperature > 30 && s.humidity > 50 ? 90 : 0;
    if (s.light < 50) out.brightness = 100;
    if (s.light > 70) out.brightness = 0;
    out.pump = irrigation.update(s, now);
}
