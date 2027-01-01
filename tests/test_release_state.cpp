#include "release_state.hpp"
#include <assert.h>
#include <string>

namespace {
const char marker[] = "6wa-hybrid.pending";

void disabled(sport::ReleaseState& state) {
    assert(!state.pending());
    state.mark();
    assert(!state.pending());
    state.reset();
}
} // namespace

int main() {
    char tmp[] = "release-state.XXXXXX", cwd[1024];
    assert(mkdtemp(tmp) && !chdir(tmp) && getcwd(cwd, sizeof(cwd)));
    const std::string root(cwd);
    sport::ReleaseState state;
    assert(!unsetenv("NBT_DATA_DIR"));
    disabled(state);
    assert(!setenv("NBT_DATA_DIR", ".", 1));
    disabled(state);
    assert(!setenv("NBT_DATA_DIR", std::string(1200, '/').c_str(), 1));
    disabled(state);
    assert(!setenv("NBT_DATA_DIR", cwd, 1));
    assert(!state.pending());
    state.mark();
    struct stat st;
    assert(state.pending() && !lstat(marker, &st) && S_ISREG(st.st_mode) && !st.st_size &&
           !(st.st_mode & 0077));
    const ino_t inode = st.st_ino;
    sport::ReleaseState next;
    assert(next.pending());
    next.mark();
    assert(!lstat(marker, &st) && st.st_ino == inode);
    next.reset();
    assert(!state.pending());
    next.reset();

    // Neither marking nor resetting can replace an unrelated file or follow a link.
    assert(!symlink("missing", marker));
    disabled(state);
    assert(!lstat(marker, &st) && S_ISLNK(st.st_mode) && lstat("missing", &st) && !unlink(marker));
    int fd = open(marker, O_CREAT | O_EXCL | O_WRONLY, 0600);
    assert(fd >= 0 && write(fd, "x", 1) == 1 && !close(fd));
    disabled(state);
    assert(!lstat(marker, &st) && st.st_size == 1 && !unlink(marker));
    state.mark();
    assert(!link(marker, "second"));
    disabled(state);
    assert(!lstat(marker, &st) && st.st_nlink == 2 && !unlink("second"));
    assert(!symlink(".", "alias"));
    assert(!setenv("NBT_DATA_DIR", (root + "/alias").c_str(), 1));
    disabled(state);
    assert(!lstat(marker, &st) && !unlink(marker));
    disabled(state);
    assert(lstat(marker, &st) && !unlink("alias"));
    assert(!chdir("..") && !rmdir(tmp));
    puts("PASS Hybrid release warning persistence, disabled state and file conflicts");
}
