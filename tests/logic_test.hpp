#pragma once
#include "session.hpp"

namespace {
sport::Reading parse(sport::Signal signal, const char* json) {
    unsigned short text[128];
    size_t i = 0;
    for (; json[i] && i < 127; ++i) text[i] = static_cast<unsigned char>(json[i]);
    text[i] = 0;
    return sport::reading(signal, text);
}
bool logicTest() {
    using namespace sport;
    if (parse(Speed, "{\"speedActual\":0}").value != 0 ||
        parse(Speed, "{\"speedActual\":65535}").value != Missing || outputTorque(-12, 0, 5) != 0 ||
        outputTorque(-12, Missing, 3) != 0 || outputTorque(Missing, 0, 3) != Missing ||
        outputTorque(12, 0, 3) != 12 || outputTorque(-12, 5, 5) != -12 ||
        outputTorque(-12, Missing, 5) != -12)
        return false;
    if (meterOffset(0, 0) || meterOffset(981, 981) != 86 || meterOffset(-981, 981) != -86 ||
        meterOffset(1471, 1471) != 108 || meterOffset(2000, 2000) != 108)
        return false;
    if (parse(Gear, "{\"gear\":8}").value != 8 || parse(Gear, "{\"gear\":4}").value != Missing ||
        parse(Rpm, "{\"error\":401}").value != Missing ||
        parse(Rpm, "{\"RPMSpeed\":65535}").value != Missing ||
        parse(Torque, "{\"torque\":-54}").value != -54 ||
        parse(Acceleration, "{\"acceleration\":{\"lateral\":-0.19,\"longitudinal\":65535.00}}").value !=
            -19)
        return false;
    Reading accel = parse(Acceleration, "{\"acceleration\":{\"longitudinal\":-2.37,\"lateral\":65535.00}}");
    if (accel.value != Missing || accel.second != -237) return false;
    Reading temp = parse(Temperature, "{\"temperature\":{\"oil\":93,\"engine\":255}}");
    if (temp.second != 93 || temp.value != Missing) return false;
    Settings old = parseSettings("6500 4750\n");
    if (old.scale.red != 4750 || old.scale.maximum != 6500 || old.layout != Classic) return false;
    if (parseSettings("6500 4750 8 2 80 1").scale.maximum != 6000 ||
        parseSettings("6500 4750 5 2 80 1").layout != Shift ||
        parseSettings("6500 4750 6 1 60 0").layout != Afterburner ||
        parseSettings("6500 4750 7 0 100 1").layout != MView)
        return false;
    Session s = {};
    s.start(0xfffffe00, true);
    if (s.ready(0) || !s.ready(300)) return false;
    s.observe(Guidance, 1);
    s.update(s.priority(Clear), 500);
    s.observe(Guidance, Missing);
    if (s.priority(Clear) != Factory || s.ready(10000)) return false;
    s.observe(Parking, 1);
    s.observe(Guidance, 0);
    if (s.priority(AndroidMap) != ParkingView) return false;
    s.observe(Parking, 2);
    s.observe(Gear, 2);
    if (s.priority(Clear) != ParkingView) return false;
    s.observe(Gear, 3);
    s.update(s.priority(AndroidMap), 11000);
    if (s.ready(12000)) return false;
    s.update(Clear, 13000);
    if (s.ready(14799) || !s.ready(14800)) return false;
    if (!s.retry(1, 15000) || s.ready(16999) || !s.ready(17000)) return false;
    if (!s.retry(91, 18000) || !s.retry(1, 23000) || !s.retry(1, 33000) ||
        !s.retry(1, 49000) || s.ready(78999) || !s.ready(79000) || s.retry(1, 79000))
        return false;
    s.start(0, true);
    if (s.retry(96, 1000) || s.requested) return false;
    s.start(0, false);
    s.update(Factory, 1000);
    s.update(Clear, 1500);
    return !s.ready(10000);
}
} // namespace
