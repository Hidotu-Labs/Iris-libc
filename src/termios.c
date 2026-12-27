#include <errno.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#ifdef IRIS_SHARED
/* GLIBC_2.42 uses numeric rates. Linux TCGETS still returns encoded bits. */
static const unsigned rates[] = {
    0, 50, 75, 110, 134, 150, 200, 300, 600, 1200, 1800, 2400, 4800,
    9600, 19200, 38400, 0, 57600, 115200, 230400, 460800, 500000, 576000,
    921600, 1000000, 1152000, 1500000, 2000000, 2500000, 3000000, 3500000, 4000000
};

static unsigned rate(unsigned bits)
{
    return rates[(bits & 15) + ((bits & 0x1000) ? 16 : 0)];
}

speed_t cfgetospeed(const struct termios *t) { return t->c_ospeed; }
speed_t cfgetispeed(const struct termios *t) { return t->c_ispeed; }

static int set_rate(struct termios *t, speed_t speed, unsigned shift)
{
    for (unsigned i = 0; i < sizeof rates/sizeof *rates; ++i) {
        if (rates[i] != speed) continue;
        unsigned bits = i < 16 ? i : 0x1000 | (i-16);
        t->c_cflag = (t->c_cflag & ~(0x100fU << shift)) | (bits << shift);
        if (shift) t->c_ispeed = speed;
        else t->c_ospeed = speed;
        return 0;
    }
    errno = EINVAL;
    return -1;
}
int cfsetospeed(struct termios *t, speed_t speed) { return set_rate(t, speed, 0); }
int cfsetispeed(struct termios *t, speed_t speed) { return set_rate(t, speed, 16); }
#endif

int tcgetattr(int file_descriptor, struct termios *settings)
{
    if (settings == NULL) {
        errno = EINVAL;
        return -1;
    }
    if (ioctl(file_descriptor, TCGETS, settings)) return -1;
#ifdef IRIS_SHARED
    for (int i = 19; i < NCCS; ++i) settings->c_cc[i] = 0;
    settings->c_ospeed = rate(settings->c_cflag);
    settings->c_ispeed = rate(settings->c_cflag >> 16);
    if (!(settings->c_cflag & 0x100f0000U)) {
        settings->c_ispeed = settings->c_ospeed;
        settings->c_cflag |= (settings->c_cflag & 0x100fU) << 16;
    }
#endif
    return 0;
}

int tcsetattr(int file_descriptor, int action, const struct termios *settings)
{
    unsigned long request;
    if (settings == NULL) {
        errno = EINVAL;
        return -1;
    }
    switch (action) {
    case TCSANOW: request = TCSETS; break;
    case TCSADRAIN: request = TCSETSW; break;
    case TCSAFLUSH: request = TCSETSF; break;
    default:
        errno = EINVAL;
        return -1;
    }
    return ioctl(file_descriptor, request, (void *)settings);
}

int isatty(int file_descriptor)
{
    if (file_descriptor < 0) {
        errno = EBADF;
        return 0;
    }
    struct termios settings;
    return ioctl(file_descriptor, TCGETS, &settings) == 0;
}
