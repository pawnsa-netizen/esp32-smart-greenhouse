// Run from the project root with the command in README.md.
#include "control.h"
#include <cassert>
#include <cstring>
#include <iostream>

int main() {
    Sample s;
    Outputs out;
    Irrigation pump;
    automatic(s, 0, pump, out);
    assert(!out.pump && !out.fan && out.window == 0);

    s.sequence = 1;
    s.temperature = 9.9f;
    s.humidity = 87.5f;
    s.water = 235;
    s.light = 7;
    s.soil = 4;
    automatic(s, 100, pump, out);
    assert(out.fan && out.window == 0 && out.pump && out.brightness == 100);
    automatic(s, 10099, pump, out);
    assert(out.pump);
    automatic(s, 10100, pump, out);
    assert(!out.pump);
    automatic(s, 10120, pump, out);
    assert(!out.pump);

    ++s.sequence;
    s.temperature = 31;
    s.water = 9;
    s.light = 70;
    automatic(s, 15000, pump, out);
    assert(out.window == 90 && out.fan && !out.pump && out.brightness == 100);
    s.light = 71;
    s.temperature = 30;
    s.humidity = 70;
    s.water = 10;
    automatic(s, 15100, pump, out);
    assert(!out.pump && !out.fan && out.window == 0 && out.brightness == 0);

    s.water = 11;
    s.soil = 30;
    s.light = 50;
    automatic(s, 15200, pump, out);
    assert(!out.pump && out.brightness == 0);
    s.soil = 29;
    automatic(s, 15300, pump, out);
    assert(out.pump);
    s.water = NAN;
    automatic(s, 15400, pump, out);
    assert(!out.pump);
    assert(!strcmp(tankStatus(s.water), "Water sensor unavailable"));
    assert(!strcmp(tankStatus(4.9f), "Low Water"));
    assert(!strcmp(tankStatus(5), "Running"));
    std::cout << "Control checks passed\n";
}
