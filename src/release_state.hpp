#pragma once
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

namespace sport {
// Advisory only. Another producer can acquire the display between launches.
// The marker never authorizes a MOST operation or identifies an owned picture.
class ReleaseState {
    typedef char Path[1024];

    static bool path(Path& file) {
        const char* dir = getenv("NBT_DATA_DIR");
        if (!dir || dir[0] != '/') return false;
        int n = snprintf(file, sizeof(file), "%s/6wa-hybrid.pending", dir);
        if (n <= 0 || size_t(n) >= sizeof(file)) return false;
        // Manager supplies an absolute app directory. Refuse aliases, including
        // links in the directory path, and never create a missing directory.
        struct stat st = {};
        for (char* part = file + 1; char* slash = strchr(part, '/'); part = slash + 1) {
            *slash = 0;
            if (!*part || !strcmp(part, ".") || !strcmp(part, "..") || lstat(file, &st) ||
                !S_ISDIR(st.st_mode))
                return false;
            *slash = '/';
        }
        return st.st_uid == geteuid() && !(st.st_mode & 0022);
    }

    static bool marker(Path& file) {
        struct stat st;
        return path(file) && !lstat(file, &st) && S_ISREG(st.st_mode) && st.st_uid == geteuid() &&
               st.st_nlink == 1 && st.st_size == 0 && !(st.st_mode & 0077);
    }

  public:
    bool pending() const {
        Path file;
        return marker(file);
    }
    void mark() {
        Path file;
        if (!path(file)) return;
        int flags = O_CREAT | O_EXCL | O_WRONLY;
#ifdef O_NOFOLLOW
        flags |= O_NOFOLLOW;
#endif
        int fd = open(file, flags, 0600);
        if (fd >= 0) close(fd);
    }
    // The controller calls this only after posting and cleanly releasing its
    // own manual Hybrid display. A probe, vector redraw or handoff cannot clear it.
    void reset() {
        Path file;
        if (marker(file)) unlink(file);
    }
};
} // namespace sport
