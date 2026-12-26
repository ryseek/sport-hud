// Host tests for the shared controller policy and passive producer signals.
#include "producers.hpp"
#include <assert.h>
#include <initializer_list>
#include <stdlib.h>

namespace {
using namespace sport;
void writeState(const char* path, unsigned mode, unsigned begin, unsigned end, unsigned size = 224,
                unsigned version = 1) {
    uint32_t words[56] = {};
    words[0] = 0x43504847;
    words[1] = (mode << 16) | version;
    words[2] = begin;
    words[3] = 400;
    words[55] = end;
    FILE* f = fopen(path, "wb");
    assert(f && fwrite(words, 1, size, f) == size && !fclose(f));
}

void producers() {
    char path[] = "producer-XXXXXX";
    int fd = mkstemp(path);
    assert(fd >= 0);
    close(fd);
    ProducerWatch watch = {};
    assert(watch.carPlay(path) == Uncertain);
    assert(!unlink(path) && watch.carPlay(path) == Clear);
    writeState(path, 1, 2, 2);
    assert(watch.carPlay(path) == CarPlay);
    writeState(path, 0, 3, 2);
    assert(watch.carPlay(path) == Uncertain);
    assert(!unlink(path) && watch.carPlay(path) == Uncertain);
    writeState(path, 2, 3, 3);
    assert(watch.carPlay(path) == Factory);
    writeState(path, 0, 4, 4, 220);
    assert(watch.carPlay(path) == Uncertain);
    writeState(path, 0, 4, 4, 224, 2);
    assert(watch.carPlay(path) == Uncertain);
    writeState(path, 3, 4, 4);
    assert(watch.carPlay(path) == Uncertain);
    writeState(path, 0, 0, 0);
    assert(watch.carPlay(path) == Uncertain);
    writeState(path, 0, 5, 5);
    assert(watch.carPlay(path) == Clear);
    assert(!unlink(path));
}

void handoffs() {
    Session s = {};
    s.start(0, true);
    for (Intervention reason : {CarPlay, Factory, OtherApp, Uncertain}) {
        assert(relinquishOnly(reason));
        s.observe(Gear, 2);
        assert(s.priority(reason) == reason);
        s.update(reason, 1000);
        assert(!s.ready(100000));
    }
    s.observe(Guidance, 1);
    s.observe(Guidance, Missing);
    assert(s.priority(Clear) == Factory);
    s.observe(Guidance, 0);
    assert(s.priority(Clear) == ParkingView);
    s.observe(Gear, 3);
    s.update(DataGap, 101000);
    s.update(Clear, 102000);
    s.update(AndroidMap, 103700);
    s.update(Clear, 104000);
    assert(!s.ready(105799) && s.ready(105800));
    assert(!relinquishOnly(Clear) && !relinquishOnly(ParkingView));
    for (int rc : {0, 1, 22, 23, 130}) assert(handoffExit(rc));
    for (int rc : {-1, 3, 96, 143}) assert(!handoffExit(rc));
    s.start(0, false);
    s.update(CarPlay, 1000);
    s.update(Clear, 4000);
    assert(!s.ready(6000));
}

void faults() {
    Session s = {};
    for (int rc : {1, 20, 21, 22, 25, 26, 27, 91, 94, 97, 98}) {
        s.start(0, false);
        assert(!s.retry(rc, 0));
        s.start(0, true);
        uint32_t t = 0xfffffc00;
        for (unsigned ms : {2000, 4000, 8000, 16000, 30000}) {
            assert(s.retry(rc, t) && !s.ready(t + ms - 1) && s.ready(t + ms));
            t += ms;
        }
        if (rc == SelectHud) {
            for (int i = 0; i < 10; ++i) {
                assert(s.retry(rc, t) && s.retries == 5 && !s.waitForStart);
                assert(!s.ready(t + 29999) && s.ready(t + 30000));
                t += 30000;
            }
            assert(!s.retry(LinkFailed, t) && !s.requested);
        } else {
            assert(!s.retry(rc, t) && !s.requested);
        }
    }
    for (int rc : {-1, 0, 3, 23, 24, 28, 29, 30, 90, 92, 93, 95, 96, 130, 143}) {
        s.start(0, true);
        s.engine(0, 3, 100);
        assert(!s.retry(rc, 2000) && !s.requested);
        s.engine(700, 3, 3000);
        s.engine(720, 3, 5000);
        assert(!s.ready(6000));
    }
    s.start(0, true);
    assert(s.retry(20, 1000) && s.retry(20, 3000));
    s.update(Factory, 3100);
    s.update(Clear, 3300);
    assert(!s.ready(6999) && s.ready(7000));
}

void continuousHudWait() {
    Session s = {};
    s.start(0, true);
    s.engine(0, 3, 1000);
    uint32_t t = 0xffffe000u;
    for (int i = 0; i < 6; ++i) {
        assert(s.retry(SelectHud, t));
        t = s.readyAt;
    }
    assert(!s.waitForStart && s.ready(t));
    s.update(Factory, t);
    assert(!s.ready(t + 60000));
    s.update(Clear, t + 60000);
    assert(!s.ready(t + 61799) && s.ready(t + 61800));
    assert(s.retry(SelectHud, t + 61800));
    Session failed = s;
    assert(!failed.retry(CleanupFailed, failed.readyAt) && !failed.requested);
    s.automatic = false;
    s.update(Clear, t + 62000);
    assert(!s.requested && !s.ready(t + 92000));
}

void ignition() {
    Session s = {};
    s.start(0, true);
    s.engine(0, 3, 1000);
    uint32_t t = 2000;
    for (int rc : {98, 94, 97, 20, 1, 98}) {
        assert(s.retry(rc, t));
        t = s.readyAt;
    }
    assert(s.waitForStart && !s.ready(t + 120000));
    s.engine(500, 3, t + 120000);
    s.engine(Missing, 3, t + 120500);
    s.engine(750, 3, t + 121000);
    assert(s.waitForStart);
    s.update(CarPlay, t + 121500);
    s.engine(740, 3, t + 122000);
    assert(!s.waitForStart && !s.retries && !s.ready(t + 126000));
    s.update(Clear, t + 127000);
    assert(!s.ready(t + 128799) && s.ready(t + 128800));
    // Stop/start and a healthy session never trigger another refresh.
    assert(s.retry(1, t + 130000));
    s.engine(0, 3, t + 130100);
    s.engine(700, 3, t + 131000);
    s.engine(700, 3, t + 132000);
    assert(s.retries == 1 && s.ready(t + 132000));
    s.start(0, true);
    s.engine(0, 3, 1000);
    s.engine(700, 3, 3000);
    s.engine(710, 3, 4000);
    assert(s.ready(4000) && s.readyAt == 800);
}
} // namespace

int main() {
    producers();
    handoffs();
    faults();
    continuousHudWait();
    ignition();
    puts("PASS producer state, overlapping handoffs, retry policy and parked engine start");
}
