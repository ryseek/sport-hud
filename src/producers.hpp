#pragma once
#include "session.hpp"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>

namespace sport {
// Optional, read-only activity signal published by BMW-iDrive6-CarPlay-HUD.
// v1 layout: https://github.com/ftojke/BMW-iDrive6-CarPlay-HUD/blob/main/src/hg_ipc.h
// Read only the fixed header and trailing sequence. Do not copy route fields.
// The ARM target and the producer both use little-endian integers.
struct ProducerWatch {
    bool awaitingClear;

    Intervention carPlay(const char* path = "/dev/shmem/cphud_hg.state") {
        int flags = O_RDONLY | O_NONBLOCK;
#ifdef O_NOFOLLOW
        flags |= O_NOFOLLOW;
#endif
        int fd = open(path, flags);
        if (fd < 0) return errno == ENOENT && !awaitingClear ? Clear : Uncertain;
        struct stat st;
        uint32_t first[4], second[4], tail;
        const bool ok = !fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size == 224 &&
                        read(fd, first, sizeof(first)) == sizeof(first) &&
                        lseek(fd, 220, SEEK_SET) == 220 && read(fd, &tail, sizeof(tail)) == sizeof(tail) &&
                        lseek(fd, 0, SEEK_SET) == 0 && read(fd, second, sizeof(second)) == sizeof(second) &&
                        !memcmp(first, second, sizeof(first)) && first[0] == 0x43504847 &&
                        (first[1] & 65535) == 1 && tail && first[2] == tail && first[3] > 1 &&
                        first[3] <= 0x7fffffffu;
        close(fd);
        // Missing or torn data cannot release a previously observed takeover.
        if (!ok) return Uncertain;
        const unsigned mode = first[1] >> 16;
        awaitingClear = mode != 0;
        if (!mode) return Clear;
        if (mode == 1) return CarPlay;
        if (mode == 2) return Factory; // CarPlay yielded to factory navigation.
        return Uncertain;
    }

    Intervention poll(bool own) {
        Intervention cp = carPlay();
        if (cp != Clear) return cp;
        // The marker and supervisor lock can be our own during playback.
        if ((!own && (!access("/dev/shmem/nbt-aad-kombi-video.active", F_OK) ||
                      !access("/tmp/idriver-kombi-demo.lock", F_OK))) ||
            !access("/dev/shmem/nbt-aad-kombi-nav.shown", F_OK))
            return OtherApp;
        char name[24];
        long pid;
        FILE* state = fopen("/dev/shmem/nbt-aad-state", "r");
        if (!state) return Clear;
        bool connected = fscanf(state, "%23s %ld", name, &pid) == 2 && !strcmp(name, "connected") &&
                         pid > 1 && pid <= 0x7fffffffL && (!kill(pid, 0) || errno == EPERM);
        fclose(state);
        if (!connected) return Clear;
        FILE* pref = fopen("/var/opt/aa/kombi-video", "r");
        if (!pref) return Clear;
        bool enabled =
            fscanf(pref, "%23s", name) == 1 &&
            (!strcmp(name, "1") || !strcmp(name, "auto") || !strcmp(name, "g30") || !strcmp(name, "j29") ||
             !strcmp(name, "rr-hud") || !strcmp(name, "6wb-hud") || !strcmp(name, "6wb-nbt-hud"));
        fclose(pref);
        return enabled ? AndroidMap : Clear;
    }
};
} // namespace sport
