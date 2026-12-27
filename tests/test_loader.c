#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static _Thread_local volatile int value = 37;
static char maps[65536];

int main(int argc, char **argv)
{
    if (argc != 3 || value++ != 37 || value != 38) return 1;
    int fd = open("/proc/self/maps", O_RDONLY);
    if (fd < 0) return 2;
    size_t used = 0;
    for (;;) {
        ssize_t n = read(fd, maps+used, sizeof maps-1-used);
        if (n < 0 || used == sizeof maps-1) return 3;
        if (!n) break;
        used += n;
    }
    close(fd);
    if (!strstr(maps, argv[1]) || !strstr(maps, argv[2]) || strstr(maps, "ld-linux"))
        return 4;
    for (char *line = strtok(maps, "\n"); line; line = strtok(NULL, "\n"))
        if (strstr(line, "/libc.so") && !strstr(line, argv[2])) return 5;
    puts("Iris loader, libc and initial TLS verified");
    return 0;
}
