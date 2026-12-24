#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include "operator_interface.h"

/* PC reference backend: seed material comes from the operating system CSPRNG. */
int32_t OP_trng(void *buffer, int size)
{
    unsigned char *out = (unsigned char *)buffer;
    size_t done = 0;
    int fd;
    if (size < 0 || (buffer == NULL && size != 0)) return OP_FAILURE;
    if (size == 0) return OP_SUCCESS;
    fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0) return OP_FAILURE;
    while (done < (size_t)size) {
        ssize_t n = read(fd, out + done, (size_t)size - done);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            close(fd);
            memset(out, 0, (size_t)size);
            return OP_FAILURE;
        }
        done += (size_t)n;
    }
    close(fd);
    return OP_SUCCESS;
}
