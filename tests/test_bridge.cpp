// Host regression checks for Manager's settings, CDS lines and priority rules.
#include "most_session.hpp"
#include "logic_test.hpp"
#include <assert.h>
#include <initializer_list>

namespace {
void writeSample(const char* path, const char* text) {
    FILE* f = fopen(path, "w");
    assert(f && fputs(text, f) >= 0);
    assert(!fclose(f));
}

void testSettings() {
    const char* layouts[] = {"classic", "g-meter", "output", "warm-up", "shift", "m-view"};
    const int dials[] = {sport::Classic, sport::GMeter, sport::Output,
                         sport::Warmup,  sport::Shift,  sport::MView};
    sport::Settings s = sport::diesel();
    for (unsigned i = 0; i < sizeof(layouts) / sizeof(*layouts); ++i) {
        char text[320];
        snprintf(text, sizeof(text),
                 "NBTVALUES1\nlayout=%s\naccent=amber\nbrightness=60\n"
                 "maximum=5500\nred=6000\nresume=off\nmode=display\ntransport=g30-video\npalette=off\nwb_"
                 "layout=nbt\nwa_render=vector\nwa_fit=glass\n",
                 layouts[i]);
        writeSample("settings", text);
        assert(manager::readSettings("settings", s));
        assert(s.layout == dials[i] && s.color == 2 && !s.resume && s.brightness == 60 &&
               s.scale.maximum == 5500 && s.scale.red == 5500);
        assert(manager::readSettings("settings", s, true) && s.layout == dials[i]);
    }
    const char* bad[] = {"NBTVALUES1\nlayout=classic\n", "NBTVALUES1\nlayout=classic\nlayout=m-view\n",
                         "NBTVALUES1\nlayout=unknown\n",
                         ("NBTVALUES1\nlayout=classic\n"
                          "accent=white\nbrightness=80\nmaximum=6500\nred=5000\nresume=on")};
    for (unsigned i = 0; i < sizeof(bad) / sizeof(*bad); ++i) {
        writeSample("settings", bad[i]);
        assert(!manager::readSettings("settings", s));
        assert(s.layout == sport::MView && s.brightness == 60);
    }
    bool selfTest = false;
    const char* old = "NBTVALUES1\nlayout=classic\naccent=white\nbrightness=80\n"
                      "maximum=6500\nred=5000\nresume=on\n";
    writeSample("settings", old);
    assert(!manager::readSettings("settings", s));
    assert(manager::readSettings("settings", s, true, &selfTest) && !selfTest);
    for (const char* mode : {"self-test", "display", "observe", "clear", "invalid",
                             "self-test\nmode=display", "display\nmode=clear"}) {
        char text[320];
        snprintf(text, sizeof(text), "%smode=%s\n", old, mode);
        writeSample("settings", text);
        bool valid = !strcmp(mode, "observe") || !strcmp(mode, "self-test") || !strcmp(mode, "display") ||
                     !strcmp(mode, "clear");
        assert(!manager::readSettings("settings", s)); // only valid as a legacy upgrade snapshot
        sport::Transport output = sport::F30Wa;
        assert(manager::readSettings("settings", s, true, &selfTest, &output) == valid);
        if (valid) assert(output == sport::Auto);
        strcat(text, "transport=f30-6wa\n");
        writeSample("settings", text);
        assert(!manager::readSettings("settings", s));
        assert(manager::readSettings("settings", s, true) == valid);
        if (valid) assert(!s.palette);
        strcat(text, "palette=show\n");
        writeSample("settings", text);
        assert(!manager::readSettings("settings", s));
        assert(manager::readSettings("settings", s, true) == valid);
        strcat(text, "wb_layout=nbt\n");
        writeSample("settings", text);
        assert(!manager::readSettings("settings", s, true));
        strcat(text, "wa_render=vector\n");
        writeSample("settings", text);
        assert(!manager::readSettings("settings", s));
        assert(manager::readSettings("settings", s, true) == valid);
        strcat(text, "wa_fit=glass\n");
        writeSample("settings", text);
        assert(manager::readSettings("settings", s, false, &selfTest, &output) == valid);
        if (valid) assert(output == sport::F30Wa && s.palette);
        strcat(text, "palette=off\n");
        writeSample("settings", text);
        assert(!manager::readSettings("settings", s));
        for (const char* profile : {"video", "6wb-nbt", "6wb-classic", "auto", "6wa-f11", "fake"}) {
            snprintf(text, sizeof(text), "%smode=%s\ntransport=%s\npalette=off\n", old, mode, profile);
            writeSample("settings", text);
            assert(!manager::readSettings("settings", s));
            assert(manager::readSettings("settings", s, true) == (valid && strcmp(profile, "fake")));
        }
        for (const char* profile :
             {"auto", "g30-video", "f30-6wa", "f30-6wb", "f10-6wa", "f10-6wb", "fake"})
            for (const char* layout : {"nbt", "classic", "other"})
                for (const char* render : {"vector", "hybrid", "bitmap", "bad"})
                    for (const char* fit : {"glass", "native", "other"}) {
                        snprintf(
                            text, sizeof(text),
                            "%smode=%s\ntransport=%s\npalette=off\nwb_layout=%s\nwa_render=%s\nwa_fit=%s\n",
                            old, mode, profile, layout, render, fit);
                        writeSample("settings", text);
                        sport::DisplayOptions opt = {};
                        bool observe = false, clear = strcmp(mode, "clear") != 0;
                        bool ok = valid && strcmp(profile, "fake") && strcmp(layout, "other") &&
                                  strcmp(render, "bad") && strcmp(render, "bitmap") && strcmp(fit, "other");
                        assert(manager::readSettings("settings", s, false, &selfTest, &output, &observe,
                                                     &opt, &clear) == ok);
                        if (!ok) continue;
                        assert(clear == !strcmp(mode, "clear"));
                        assert(selfTest == !strcmp(mode, "self-test"));
                        assert(observe == !strcmp(mode, "observe") && !s.palette);
                        assert(opt.waBitmap == (!strcmp(profile, "f30-6wa") && !strcmp(render, "hybrid")));
                        assert(opt.waNative == (!strcmp(profile, "f30-6wa") && !strcmp(fit, "native")));
                        assert(opt.wbBody == (!strcmp(profile, "f30-6wb")   ? sport::F30
                                              : !strcmp(profile, "f10-6wb") ? sport::F10
                                                                            : sport::AnyBody));
                        assert(output == (!strcmp(profile, "auto")        ? sport::Auto
                                          : !strcmp(profile, "g30-video") ? sport::Video
                                          : !strcmp(profile, "f10-6wa")   ? sport::F11Wa
                                          : !strcmp(profile, "f30-6wa")   ? sport::F30Wa
                                          : !strcmp(layout, "nbt")        ? sport::WbNbt
                                                                          : sport::WbClassic));
                    }
        if (valid) assert(selfTest == !strcmp(mode, "self-test"));
    }
    for (const char* key : {"sprint", "afterburner", "gauges", "unknown"}) {
        char text[320];
        snprintf(text, sizeof(text),
                 "NBTVALUES1\nlayout=%s\naccent=white\nbrightness=80\n"
                 "maximum=6500\nred=5000\nresume=on\n",
                 key);
        writeSample("settings", text);
        assert(!manager::readSettings("settings", s));
        assert(!manager::readSettings("settings", s, true));
        strcat(text, "gauges=output\n");
        writeSample("settings", text);
        assert(!manager::readSettings("settings", s));
        assert(manager::readSettings("settings", s, true) == (strcmp(key, "unknown") != 0));
    }
}

void testLiveRenderSettings() {
    // Reuse the same output arguments across Manager writes. A partial write
    // must not request a release or change the selected rendering method.
    sport::Settings settings = sport::diesel();
    sport::DisplayOptions next = {};
    sport::Transport profile = sport::Auto;
    bool clear = false;
    auto update = [&](const char* mode, const char* rendering, bool probe) {
        char text[320];
        snprintf(text, sizeof(text),
                 "NBTVALUES1\nlayout=classic\naccent=white\nbrightness=80\n"
                 "maximum=6500\nred=5000\nresume=on\nmode=%s\ntransport=f30-6wa\n"
                 "palette=off\nwb_layout=nbt\nwa_render=%s",
                 mode, rendering);
        writeSample("settings", text);
        return manager::readSettings("settings", settings, probe, 0, &profile, 0, &next, &clear);
    };
    assert(update("display", "hybrid\nwa_fit=glass\n", false) && profile == sport::F30Wa && next.waBitmap &&
           !next.waNative && !clear);
    assert(!update("clear", "vector\nwa_fit=native", false) && next.waBitmap && !clear);
    assert(!update("clear", "vector\nwa_fit=native\nwa_fit=glass\n", false) && next.waBitmap && !clear);
    assert(update("clear", "hybrid\nwa_fit=native\n", false) && next.waBitmap && next.waNative && clear);
    assert(update("display", "vector\nwa_fit=native\n", false) && !next.waBitmap && next.waNative &&
           !clear);
    assert(update("display", "hybrid\nwa_fit=native\n", false) && next.waBitmap && next.waNative && !clear);
    assert(update("display", "vector\nwa_fit=glass\n", false) && !next.waBitmap && !next.waNative &&
           !clear);
    assert(!update("display", "bitmap\n", false));
    assert(update("display", "bitmap\n", true) && !next.waBitmap && !next.waNative);
    assert(!update("display", "bitmap\nwa_fit=glass\n", true));
    assert(!update("display", "hybrid\n", true));
}

void testTelemetry() {
    using namespace sport;
    const char* bad[] = {"01 {}\n", "18446744073709551616 {}\n", "3 {}\nX\n", "1 {}", "-1 {}\n"};
    for (unsigned i = 0; i < sizeof(bad) / sizeof(*bad); ++i) {
        Reading r;
        uint64_t serial;
        assert(!manager::decode(Rpm, bad[i], strlen(bad[i]), serial, r));
    }
    manager::Telemetry data = {};
    Session session = {};
    assert(!data.observe(session, 0));
    const char* input[] = {"1 {\"RPMSpeed\":1250}\n",
                           "1 {\"gear\":3}\n",
                           "1 {\"guidanceStatus\":0}\n",
                           "1 {\"PDCStatus\":0}\n",
                           "1 {\"temperature\":{\"oil\":67,\"engine\":79}}\n",
                           "1 {\"torque\":-14}\n",
                           "1 {\"acceleration\":{\"lateral\":0.55,\"longitudinal\":-0.09}}\n",
                           "1 {\"speedActual\":0}\n",
                           "1 {\"graphicalContext\":{\"visibleContext\":1013}}\n"};
    for (int i = 0; i < SignalCount; ++i) {
        char path[128];
        snprintf(path, sizeof(path), "nbt-bridge1-cds-%s", property[i]);
        writeSample(path, input[i]);
        data.update(".", Signal(i), 100);
    }
    assert(data.observe(session, 100) && session.priority(Clear) == Clear);
    Frame f = data.snapshot(100, diesel());
    assert(f.rpm == 1250 && f.gear == 3 && f.oil == 67 && f.engine == 79 && f.torque == 0 &&
           f.longitudinal == -9 && f.lateral == 55);
    data.update(".", Rpm, 2900);
    f = data.snapshot(3101, diesel());
    assert(f.engine == 79 && f.oil == 67);
    assert(f.rpm == Missing && f.gear == Missing && f.torque == Missing);
    assert(f.lateral == Missing && f.longitudinal == Missing &&
           data.samples[Speed].get(3101).value == Missing);
    assert(!data.observe(session, 3101));
    writeSample("nbt-bridge1-cds-driving.gear", "2 {\"gear\":2}\n");
    writeSample("nbt-bridge1-cds-sensors.PDCStatus", "2 {\"PDCStatus\":0}\n");
    data.update(".", Gear, 3200);
    data.update(".", Parking, 3200);
    assert(data.observe(session, 3200) && session.priority(Clear) == ParkingView);
    writeSample("nbt-bridge1-cds-navigation.guidanceStatus", "2 {\"guidanceStatus\":1}\n");
    data.update(".", Guidance, 3300);
    assert(data.observe(session, 3300) && session.priority(Clear) == Factory);
    writeSample("nbt-bridge1-cds-navigation.guidanceStatus", "3 {\"guidanceStatus\":0}");
    data.update(".", Guidance, 3400);
    assert(!data.observe(session, 3400) && session.priority(Clear) == Factory);
}

void testMostGate() {
    using namespace sport;
    typedef MostSession M;
    manager::Telemetry data = {};
    auto input = [&](Signal id, const char* text, uint32_t t) {
        char path[128];
        snprintf(path, sizeof(path), "nbt-bridge1-cds-%s", property[id]);
        writeSample(path, text);
        data.update(".", id, t);
    };
    input(Gear, "1 {\"gear\":3}\n", 500);
    input(Speed, "1 {\"speedActual\":0}\n", 500);
    input(Guidance, "1 0\n", 500);
    input(Parking, "1 {\"PDCStatus\":2}\n", 500);
    assert(M::assess(data, 500, Clear, true) == M::Ready);
    assert(M::assess(data, 500, Clear, false) == M::NoRpm);
    input(Rpm, "1 {\"RPMSpeed\":712}\n", 500);
    assert(M::assess(data, 500, Clear, false) == M::Ready);
    Settings chart = diesel();
    chart.palette = true;
    assert(!data.snapshot(500, chart).settings.palette); // video
    manager::Telemetry parked = data;
    parked.mostGears = true;
    assert(parked.snapshot(500, chart).settings.palette);
    assert(!parked.snapshot(3501, chart).settings.palette);
    parked.samples[Speed].data.value = 1;
    assert(!parked.snapshot(500, chart).settings.palette);
    parked.samples[Speed].data.value = 0;
    parked.samples[Gear].data.value = 5;
    assert(!parked.snapshot(500, chart).settings.palette);
    input(Gear, "2 {\"gear\":2}\n", 500);
    assert(M::assess(data, 500, Clear, false) == M::Reverse);
    assert(M::assess(data, 500, Clear, true) == M::OutOfPark);
    input(Gear, "3 {\"gear\":3}\n", 500);
    input(Rpm, "2 {\"RPMSpeed\":-32768}\n", 500);
    assert(M::assess(data, 500, OtherApp, true) == M::Producer);
    assert(M::assess(data, 500, Uncertain, true) == M::UnknownOwner);
    input(Parking, "2 {\"PDCStatus\":3}\n", 500);
    assert(M::assess(data, 500, Clear, true) == M::InvalidParking);
    input(Parking, "3 {\"PDCStatus\":0}\n", 500);
    assert(M::assess(data, 500, Clear, false) == M::NoRpm);
    input(Rpm, "3 {\"RPMSpeed\":700}\n", 500);
    assert(M::assess(data, 500, Clear, false) == M::Ready);
    input(Context, "1 {\"graphicalContext\":{\"visibleContext\":692}}\n", 500);
    assert(M::assess(data, 500, Clear, true) == M::Camera);
    input(Context, "2 {\"graphicalContext\":{\"visibleContext\":1013}}\n}\n", 500);
    assert(data.camera);
    input(Context, "3 {\"graphicalContext\":{\"visibleContext\":1013,\"listIndex\":-1}}\n", 500);
    assert(!data.camera);
    input(Context, "4 {\"graphicalContext\":{\"widgetType\":\"RearCamera\",\"visibleContext\":45}}\n", 500);
    assert(data.camera);
    input(Context, "5 {\"graphicalContext\":{\"visibleContext\":1023}}\n", 500);
    assert(data.camera);
    input(Context, "6 {\"graphicalContext\":{\"visibleContext\":1171,\"focusIndex\":0}}\n", 500);
    assert(!data.camera);
    input(Guidance, "2 0x\n", 500);
    assert(M::assess(data, 500, Clear, true) == M::NoGuidance);
    input(Guidance, "3 1\n", 500);
    assert(M::assess(data, 500, Clear, true) == M::Navigation);
    input(Guidance, "4 {\"guidanceStatus\":0}\n", 500);
    input(Speed, "2 {\"speedActual\":0}", 600);
    assert(M::assess(data, 600, Clear, true) == M::NoSpeed);
    assert(data.samples[Speed].unreadable);
    input(Parking, "4 {\"PDCStatus\":1}\n", 500);
    assert(M::assess(data, 600, Clear, true) == M::ParkingActive);
    input(Parking, "5 {\"PDCStatus\":0}\n", 500);
    input(Speed, "1 {\"speedActual\":0}\n", 800);
    assert(data.samples[Speed].changed == 500 && data.samples[Speed].get(3501).value == Missing);
    assert(!unlink("nbt-bridge1-cds-driving.speedActual"));
    data.update(".", Speed, 900);
    assert(data.samples[Speed].absent && M::assess(data, 900, Clear, true) == M::NoSpeed);
    input(Speed, "3 {\"speedActual\":1}\n", 500);
    assert(M::assess(data, 900, Clear, true) == M::Moving);
    M gate = {};
    assert(gate.check(M::ParkingActive, 3000, 3000, false, false) == M::Wait);
    assert(gate.check(M::Ready, 3500, 3500, false, false) == M::Wait);
    assert(gate.check(M::Ready, 4000, 4000, false, false) == M::Proceed);
    assert(gate.check(M::NoGuidance, 46000, 46000, true, true) == M::Wait);
    assert(gate.check(M::Ready, 46500, 46500, true, true) == M::Wait);
    assert(gate.check(M::Ready, 47000, 47000, true, true) == M::Proceed && !gate.holding);
    assert(gate.check(M::NoSpeed, 48000, 48000, true, false) == M::End);
    for (auto cause : {M::Navigation, M::Producer, M::OutOfPark, M::Moving}) {
        gate = M();
        assert(gate.check(M::NoGear, 6000, 6000, true, true) == M::Wait);
        assert(gate.check(cause, 6100, 6100, true, true) == M::End);
    }
    gate = M();
    assert(gate.check(M::NoGear, 15000, 15000, false, true) == M::End);
    const uint32_t t = 0xffffff00u;
    assert(gate.check(M::NoSpeed, t, 6000, true, true) == M::Wait);
    assert(gate.check(M::Ready, t + 4700, 10700, true, true) == M::Wait);
    assert(gate.check(M::NoRpm, t + 5000, 11000, true, true) == M::End);
    data.mostGears = true;
    for (int gear = 0; gear <= 15; ++gear) {
        char record[64];
        snprintf(record, sizeof(record), "%d {\"gear\":%d}\n", gear + 10, gear);
        input(Gear, record, 1000);
        input(Speed, "21 {\"speedActual\":0}\n", 1000);
        const bool drive = gear >= 4 && gear <= 14;
        const bool stopped = drive || gear == 1 || gear == 3;
        assert((M::assess(data, 1000, Clear, true) == M::Ready) == (gear == 3));
        assert((M::assess(data, 1000, Clear, false) == M::Ready) == stopped);
        assert(mostGearAllowed(gear, false) == stopped);
        assert(mostGearAllowed(gear, true) == (gear == 3));
        input(Speed, "22 {\"speedActual\":65}\n", 1000);
        assert((M::assess(data, 1000, Clear, false) == M::Ready) == drive);
        assert(M::assess(data, 1000, Clear, true) != M::Ready);
        if (drive) {
            Frame f = data.snapshot(1000, diesel());
            assert(f.gear == gear);
            assert(mostGearLetter(gear) == (gear >= 5 && gear <= 12 ? '1' + gear - 5 : 'D'));
            assert(M::assess(data, 1000, OtherApp, false) == M::Producer);
            assert(M::assess(data, 1000, Uncertain, false) == M::UnknownOwner);
        }
    }
    input(Gear, "26 {\"gear\":8}\n", 1000);
    input(Speed, "23 {\"speedActual\":65535}\n", 1000);
    assert(M::assess(data, 1000, Clear, false) == M::NoSpeed);
    input(Speed, "24 {\"speedActual\":42}\n", 1000);
    input(Parking, "6 {\"PDCStatus\":1}\n", 1000);
    assert(M::assess(data, 1000, Clear, false) == M::ParkingActive);
    input(Parking, "7 {\"PDCStatus\":2}\n", 1000);
    input(Guidance, "5 1\n", 1000);
    assert(M::assess(data, 1000, Clear, false) == M::Navigation);
    input(Guidance, "6 0\n", 1000);
    input(Context, "7 {\"graphicalContext\":{\"visibleContext\":1023}}\n", 1000);
    assert(M::assess(data, 1000, Clear, false) == M::Camera);
    for (auto cause : {M::Camera, M::ParkingActive, M::Reverse}) {
        gate = M();
        assert(gate.check(cause, 3200, 3200, true, false) == M::End);
        assert(gate.check(cause, 3200, 3200, true, true, true) == M::End);
        assert(gate.check(cause, 3200, 3200, true, true) == M::Wait);
        assert(gate.check(cause, 49000, 49000, true, true) == M::Wait);
        assert(gate.check(M::Ready, 49100, 49100, true, true) == M::Wait);
        assert(gate.check(M::Ready, 49599, 49599, true, true) == M::Wait);
        assert(gate.check(M::Ready, 49600, 49600, true, true) == M::Proceed);
        assert(gate.check(cause, 49700, 49700, true, true) == M::Wait);
        assert(gate.check(M::Navigation, 49800, 49800, true, true) == M::End);
    }
    puts("PASS MOST display in Drive, parked self-test, reverse, camera, parking, gaps and takeover");
}

void testTemperatureHold() {
    using namespace sport;
    const char* path = "nbt-bridge1-cds-engine.temperature";
    manager::Telemetry data = {};
    Settings warm = diesel();
    warm.layout = Warmup;
    const auto sample = [&](uint32_t t, const char* text) {
        writeSample(path, text);
        data.update(".", Temperature, t);
    };
    const auto expect = [&](uint32_t t, int engine, int oil) {
        Frame frame = data.snapshot(t, warm);
        assert(frame.engine == engine && frame.oil == oil);
    };
    // A previous launch's shared file is not a new reading.
    writeSample(path, "1 {\"temperature\":{\"engine\":98,\"oil\":90}}\n");
    data.prime(".", 100);
    data.update(".", Temperature, 2200);
    expect(2200, Missing, Missing);
    sample(3000, "2 {\"temperature\":{\"engine\":79,\"oil\":67}}\n");
    sample(4000, "3 {\"temperature\":{\"engine\":255,\"oil\":68}}\n");
    expect(4000, 79, 68);
    sample(8000, "4 {\"temperature\":{\"oil\":69}}\n");
    sample(10000, "5 {\"error\":401}\n");
    sample(11000, "6 {\"temperature\":{\"engine\":103");
    assert(!unlink(path));
    data.update(".", Temperature, 12000);
    expect(12000, 79, 69);
    expect(33000, 79, 69);
    expect(33001, Missing, 69);
    sample(34000, "7 {\"temperature\":{\"engine\":0}}\n");
    expect(34000, 0, 69);
    expect(38001, 0, Missing);
    // A new sequence can confirm an unchanged value. Polling it cannot.
    sample(40000, "8 {\"temperature\":{\"oil\":-5,\"engine\":0}}\n");
    data.update(".", Temperature, 69999);
    expect(70000, 0, -5);
    expect(70001, Missing, Missing);
    sample(70002, "9 {\"temperature\":{\"engine\":84,\"oil\":88}}\n");
    expect(70002, 84, 88);
    const uint32_t beforeWrap = 0xfffffff0u;
    sample(beforeWrap, "10 {\"temperature\":{\"engine\":83,\"oil\":92}}\n");
    expect(beforeWrap + 30000u, 83, 92);
    expect(beforeWrap + 30001u, Missing, Missing);
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2 || chdir(argv[1])) return 2;
    assert(logicTest());
    testSettings();
    testLiveRenderSettings();
    testTelemetry();
    testMostGate();
    testTemperatureHold();
    puts("PASS Manager settings, six layouts, CDS parsing, independent temperature hold and handoff");
}
