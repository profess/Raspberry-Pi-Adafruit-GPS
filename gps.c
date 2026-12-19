/*
 * Reads NMEA sentences from the Adafruit Ultimate GPS HAT over the Pi's UART and prints
 * the position whenever the receiver has a fix.
 *
 *   usage: ./gps [serial-device]      (default: /dev/ttyAMA0, the GPIO UART on a Pi 5)
 */
#include "nmea.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>

static volatile sig_atomic_t keep_running = 1;

static void handle_signal(int sig) {
    (void)sig;
    keep_running = 0;
}

/* The Ultimate GPS talks 9600 baud, 8 data bits, no parity, 1 stop bit. */
static int configure_serial(int fd) {
    struct termios tty;
    if (tcgetattr(fd, &tty) != 0) return -1;
    cfmakeraw(&tty);
    cfsetispeed(&tty, B9600);
    cfsetospeed(&tty, B9600);
    tty.c_cflag |= CLOCAL | CREAD;
    tty.c_cflag &= ~CSTOPB;
    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 0;
    return tcsetattr(fd, TCSANOW, &tty);
}

int main(int argc, char **argv) {
    const char *device = argc > 1 ? argv[1] : "/dev/ttyAMA0";

    int fd = open(device, O_RDWR | O_NOCTTY);
    if (fd == -1) {
        fprintf(stderr, "Unable to open %s: %s\n", device, strerror(errno));
        return 1;
    }
    if (configure_serial(fd) != 0) {
        fprintf(stderr, "Unable to configure %s: %s\n", device, strerror(errno));
        close(fd);
        return 1;
    }

    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);
    printf("Reading from %s, waiting for a fix (Ctrl-C to stop)...\n", device);

    nmea_line_buffer buf;
    nmea_buffer_init(&buf);
    char chunk[256], line[256];
    int seconds_without_data = 0;

    while (keep_running) {
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(fd, &fds);
        struct timeval timeout = {1, 0};
        int ready = select(fd + 1, &fds, NULL, NULL, &timeout);
        if (ready < 0) {
            if (errno == EINTR) continue;
            perror("select");
            break;
        }
        if (ready == 0) {
            if (++seconds_without_data % 5 == 0) {
                printf("No data from %s for %d s - is the serial port enabled?\n",
                       device, seconds_without_data);
            }
            continue;
        }
        seconds_without_data = 0;

        ssize_t n = read(fd, chunk, sizeof chunk);
        if (n < 0) {
            if (errno == EINTR || errno == EAGAIN) continue;
            perror("read");
            break;
        }
        nmea_buffer_append(&buf, chunk, (size_t)n);

        while (nmea_buffer_next_line(&buf, line, sizeof line)) {
            gps_fix fix;
            switch (nmea_parse_rmc(line, &fix)) {
                case NMEA_OK:
                    printf("Latitude: %.6f  Longitude: %.6f  Speed: %.1f kn  (UTC %.6s)\n",
                           fix.latitude, fix.longitude, fix.speed_knots, fix.utc_time);
                    fflush(stdout);
                    break;
                case NMEA_NO_FIX:
                    printf("No fix yet, searching for satellites...\n");
                    break;
                default:
                    break;  /* other sentence types, or corrupted data */
            }
        }
    }

    close(fd);
    return 0;
}
