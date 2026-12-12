#undef NDEBUG
#include <assert.h>
#include <unistd.h>

#include "nanomodbus.h"

// Force a short read on demand without depending on packet timing.
static size_t chunk_size = 100;
static unsigned read_calls;

static ssize_t read_chunk(int fd, void* buf, size_t count) {
    read_calls++;
    return read(fd, buf, count < chunk_size ? count : chunk_size);
}

#define read read_chunk
#include "platform.h"
#undef read

int main(void) {
    int pair[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
    uint8_t data[100], buf[100];
    for (size_t i = 0; i < sizeof(data); i++)
        data[i] = (uint8_t) i;

    // A complete, buffered block needs only one read.
    assert(write(pair[0], data, sizeof(data)) == sizeof(data));
    assert(read_fd_linux(buf, sizeof(buf), 1000, &pair[1]) == sizeof(buf));
    assert(read_calls == 1);
    assert(memcmp(data, buf, sizeof(buf)) == 0);

    // Reassemble 3 + 3 + 1 bytes without consuming the following block.
    chunk_size = 3;
    assert(write(pair[0], data, 12) == 12);
    assert(read_fd_linux(buf, 7, -1, &pair[1]) == 7);
    assert(memcmp(data, buf, 7) == 0);

    // Zero timeout permits one non-blocking read. A finite timeout returns partial progress.
    assert(read_fd_linux(buf, 5, 0, &pair[1]) == 3);
    assert(memcmp(data + 7, buf, 3) == 0);
    assert(read_fd_linux(buf, 5, 20, &pair[1]) == 2);
    assert(memcmp(data + 10, buf, 2) == 0);
    assert(read_fd_linux(buf, 1, 0, &pair[1]) == 0);

    close(pair[0]);
    assert(read_fd_linux(buf, 1, 1000, &pair[1]) < 0);
    close(pair[1]);
    return 0;
}
