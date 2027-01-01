// Link with Manager's host verifier. Run inside a fresh temporary directory.
#include "nbt/package.h"
#include "nbt/permissions.h"
#include "bridge.hpp"
#include <assert.h>

static void checkUpgrade(const char* oldPackage, const char* publicKey, const nbt_package& update) {
    int input = open(oldPackage, O_RDONLY);
    int key = open(publicKey, O_RDONLY);
    nbt_package old;
    char error[256];
    assert(input >= 0 && key >= 0);
    assert(!nbt_package_verify(input, key, update.app, update.compatibility, &old, error, sizeof(error)));
    assert(!close(input) && !close(key));
    assert(old.sequence < update.sequence);
    bool profiles = nbt_settings_find(&update.settings, "wa_render") >= 0;
    const bool fit = nbt_settings_find(&update.settings, "wa_fit") >= 0;
    assert(fit == (update.sequence >= 23));
    assert(update.settings.count == (fit                     ? 12
                                     : profiles              ? 11
                                     : update.sequence >= 20 ? 9
                                     : update.sequence >= 8  ? 8
                                                             : 7));
    assert(nbt_settings_find(&update.settings, "mode") >= 0);
    assert(nbt_settings_find(&update.settings, "gauges") < 0);
    int layout = nbt_settings_find(&old.settings, "layout");
    int gauge = nbt_settings_find(&old.settings, "gauges");
    int mode = nbt_settings_find(&old.settings, "mode");
    assert(layout >= 0 && (gauge < 0 || mode < 0));
    const bool legacy = gauge >= 0;
    // 1.0.0 had Gauges, 1.0.1 had neither selector and 1.0.2 added Start mode.
    const int selector = legacy ? gauge : mode;
    bool oldProfiles = nbt_settings_find(&old.settings, "wa_render") >= 0;
    const bool oldFit = nbt_settings_find(&old.settings, "wa_fit") >= 0;
    assert(oldFit == (old.sequence >= 23));
    assert(old.settings.count == (oldFit               ? 12
                                  : oldProfiles        ? 11
                                  : old.sequence >= 20 ? 9
                                  : old.sequence >= 8  ? 8
                                  : selector >= 0      ? 7
                                                       : 6));
    const size_t combinations = selector >= 0 ? old.settings.items[selector].choice_count : 1;
    const int dials[] = {sport::Classic, sport::GMeter, sport::Output,
                         sport::Warmup,  sport::Shift,  sport::MView};
    assert(old.settings.items[layout].choice_count == 6);
    unsigned tested = 0;
    for (size_t i = 0; i < old.settings.items[layout].choice_count; ++i) {
        for (size_t j = 0; j < combinations; ++j) {
            nbt_settings saved = old.settings;
            sport::Transport expectedOutput = update.sequence >= 11 ? sport::Auto : sport::Video;
            if (old.sequence >= 8) {
                auto& setting = saved.items[nbt_settings_find(&saved, "transport")];
                size_t index = (i + j) % setting.choice_count;
                strcpy(setting.value, setting.choices[index]);
                if (!profiles)
                    expectedOutput = sport::Transport(index);
                else if (!strcmp(setting.value, "f30-6wa"))
                    expectedOutput = sport::F30Wa;
                else if (!strcmp(setting.value, "g30-video"))
                    expectedOutput = sport::Video;
                else if (!strcmp(setting.value, "f10-6wa"))
                    expectedOutput = sport::F11Wa;
                else if (strstr(setting.value, "-6wb"))
                    expectedOutput = sport::WbNbt;
            }
            // Sequence 23 introduced four rendering/fit combinations. Each
            // profile appears once per start mode across the six layouts.
            const bool hybrid = oldFit && (j & 1);
            const bool native = oldFit && (j & 2);
            const char* rendering = hybrid ? "hybrid" : "vector";
            const char* alignment = native ? "native" : "glass";
            if (oldFit) {
                strcpy(saved.items[nbt_settings_find(&saved, "wa_render")].value, rendering);
                strcpy(saved.items[nbt_settings_find(&saved, "wa_fit")].value, alignment);
            } else if (oldProfiles) {
                // Exercise the retired "bitmap" choice from sequences 21 and 22.
                strcpy(saved.items[nbt_settings_find(&saved, "wa_render")].value, "bitmap");
            }
            const char* name = old.settings.items[layout].choices[i];
            strcpy(saved.items[layout].value, name);
            if (selector >= 0) strcpy(saved.items[selector].value, old.settings.items[selector].choices[j]);
            const bool expectTest = mode >= 0 && !strcmp(saved.items[mode].value, "self-test");
            const bool expectClear = mode >= 0 && !strcmp(saved.items[mode].value, "clear");
            const char* extra =
                "NBTVALUES1\naccent=white\nbrightness=80\nmaximum=6500\nred=4750\nresume=off\n";
            assert(!nbt_settings_values_apply(&saved, extra, strlen(extra)));
            char text[512];
            int n = nbt_settings_values_format(&saved, text, sizeof(text));
            int fd = open("upgrade", O_WRONLY | O_CREAT | O_TRUNC, 0600);
            assert(n > 0 && fd >= 0 && write(fd, text, n) == n && !close(fd));
            sport::Settings s;
            bool selfTest = !expectTest;
            assert(manager::readSettings("upgrade", s, true, &selfTest) && selfTest == expectTest);

            // After a healthy probe the worker applies the stored values to the new declaration.
            nbt_settings live = update.settings;
            assert(!nbt_settings_values_apply(&live, text, n));
            n = nbt_settings_values_format(&live, text, sizeof(text));
            fd = open("upgrade", O_WRONLY | O_TRUNC);
            assert(n > 0 && fd >= 0 && write(fd, text, n) == n && !close(fd));
            selfTest = !expectTest;
            sport::Transport output = sport::F30Wa;
            sport::DisplayOptions display = {};
            bool clear = !expectClear;
            assert(manager::readSettings("upgrade", s, !fit, &selfTest, &output, NULL, &display, &clear));
            assert(!s.palette && clear == expectClear);
            if (fit) {
                assert(!strcmp(live.items[nbt_settings_find(&live, "wa_render")].value, rendering));
                assert(!strcmp(live.items[nbt_settings_find(&live, "wa_fit")].value, alignment));
                assert(display.waBitmap == (expectedOutput == sport::F30Wa && hybrid));
                assert(display.waNative == (expectedOutput == sport::F30Wa && native));
            }
            assert(output == expectedOutput && selfTest == expectTest);
            int expected = !legacy                   ? dials[i]
                           : !strcmp(name, "shift")  ? sport::Shift
                           : !strcmp(name, "m-view") ? sport::MView
                                                     : sport::Classic;
            assert(s.layout == expected && s.color == 1 && s.brightness == 80 && s.scale.maximum == 6500 &&
                   s.scale.red == 4750 && !s.resume);
            ++tested;
        }
    }
    assert(tested == (legacy ? 18 : mode >= 0 ? 6 * combinations : 6));
    printf("PASS %s -> %s with all %u settings combinations\n", old.version, update.version, tested);
}

int main(int argc, char** argv) {
    assert(argc == 3 || argc == 4);
    int input = open(argv[1], O_RDONLY);
    int key = open(argv[2], O_RDONLY);
    assert(input >= 0 && key >= 0);
    nbt_package package;
    char error[256];
    assert(!nbt_package_verify(input, key, "sport-hud", "g30-2111-b28", &package, error, sizeof(error)));
    const bool universal = package.sequence >= 8;
    const bool expectTap = package.sequence >= 6;
    assert(package.bridge.major == 1 && package.bridge.minor == (expectTap ? 21 : 6));
    if (package.sequence >= 12) {
        const char* cds = package.bridge.cds;
        for (int i = 0; i < sport::SignalCount; ++i) {
            size_t n = strlen(sport::property[i]);
            assert(!strncmp(cds, sport::property[i], n));
            cds += n;
            if (i + 1 < sport::SignalCount) assert(*cds++ == ',');
        }
        assert(!*cds);
    }
    const char* tap = package.sequence >= 16 ? "tcp:30502@vlan73,udp:30490@vlan73"
                      : expectTap            ? "tcp:30502@vlan73"
                                             : "";
    assert(!strcmp(package.bridge.tap, tap));
    assert(!strcmp(package.bridge.optional, universal ? "most,tap" : expectTap ? "tap" : ""));
    const char* most = package.bridge.most;
    if (package.sequence >= 17) {
        const char route[] = "rx:52.00.CFF,";
        assert(!strncmp(most, route, sizeof(route) - 1));
        most += sizeof(route) - 1;
    }
    assert(!strcmp(
        most, package.sequence >= 15
                  ? "rx:82.00.*,tx:82.00.204,tx:82.00.20E,tx:82.00.219,tx:82.00.21B,tx:82.00."
                    "21C,tx:82.00.21D,tx:82.00.220,tx:82.00.C04,tx:82.00.C05,tx:82.00.C07,rx:"
                    "82.02.*,tx:82.02.204,tx:82.02.20E,tx:82.02.219,tx:82.02.21B,tx:82.02.21C,"
                    "tx:82.02.21D,tx:82.02.220,tx:82.02.C04,tx:82.02.C05,tx:82.02.C07"
              : package.sequence >= 10 ? "rx:82.00.*,tx:82.00.204,tx:82.00.20E,tx:82.00.219,tx:82.00.21B,"
                                         "tx:82.00.21D,tx:82.00.220,tx:82.00.C04,tx:82.00.C05,tx:82.00.C07,"
                                         "rx:82.02.*,tx:82.02.204,tx:82.02.C04,tx:82.02.C05,tx:82.02.C07"
              : package.sequence >= 9  ? "rx:82.00.*,tx:82.00.204,tx:82.00.C04,tx:82.00.C05,tx:82.00.C07,"
                                         "rx:82.02.*,tx:82.02.204,tx:82.02.C04,tx:82.02.C05,tx:82.02.C07"
              : universal              ? "rx:82.00.*,tx:82.00.204,tx:82.00.C04,tx:82.00.C05"
                                       : ""));
    assert(nbt_permissions(&package.bridge) == (NBT_PERM_CAR_DATA | (expectTap ? NBT_PERM_MOST_READ : 0u) |
                                                (universal ? NBT_PERM_MOST_SEND : 0u)));
    if (argc == 4) checkUpgrade(argv[3], argv[2], package);
    nbt_bridge_provider provider;
    nbt_bridge_version grant;
    nbt_bridge_current(&provider);
    assert(!nbt_bridge_check(&package.bridge, &provider, NULL, &grant, error, sizeof(error)));
    assert(!nbt_bridge_check(&package.bridge, &provider, provider.versions[0].caps, &grant, error,
                             sizeof(error)));
    assert(bool(nbt_bridge_cap_has(grant.caps, "tap")) == expectTap);
    assert(bool(nbt_bridge_cap_has(grant.caps, "most")) == universal);
    printf("Manager bridge %u.%u grants %s\n", grant.major, grant.minor, grant.caps);
    char values[512];
    int n = nbt_settings_values_format(&package.settings, values, sizeof(values));
    int fd = open("settings", O_WRONLY | O_CREAT | O_EXCL, 0600);
    assert(n > 0 && fd >= 0 && write(fd, values, n) == n && !close(fd));
    sport::Settings settings;
    sport::Transport output = sport::F30Wa;
    if (package.sequence >= 20) assert(nbt_settings_find(&package.settings, "palette") == 8);
    if (package.sequence >= 23) {
        assert(package.settings.count == 12 && nbt_settings_find(&package.settings, "wa_fit") == 11);
        assert(!strcmp(package.settings.items[11].value, "glass"));
    }
    assert(manager::readSettings("settings", settings, nbt_settings_find(&package.settings, "wa_fit") < 0,
                                 NULL, &output) &&
           output == (package.sequence >= 11 ? sport::Auto : sport::Video) &&
           settings.layout == sport::Classic && !settings.palette && settings.scale.maximum == 6000 &&
           settings.scale.red == 5000 && settings.resume);
    fd = open("app", O_WRONLY | O_CREAT | O_EXCL, 0700);
    assert(fd >= 0 && !nbt_package_copy_payload(input, &package, fd, NULL, NULL) && !close(fd));
    assert(!nbt_package_copy_assets(input, &package, "assets", NULL, NULL));
    assert(!access("assets/sport-hud", X_OK));
    assert(!close(input) && !close(key));
    puts("PASS Manager settings, executable and asset extraction");
}
