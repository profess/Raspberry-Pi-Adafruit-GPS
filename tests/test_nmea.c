/* Host-side unit tests for the NMEA parser: run with `make test` (no Pi needed). */
#include "../nmea.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond)                                                    \
    do {                                                               \
        if (!(cond)) {                                                 \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
            failures++;                                                \
        }                                                              \
    } while (0)

#define CHECK_NEAR(a, b) CHECK(fabs((a) - (b)) < 1e-6)

int main(void) {
    gps_fix fix;

    /* Classic reference sentence: 48°07.038' N, 11°31.000' E */
    CHECK(nmea_parse_rmc("$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A",
                         &fix) == NMEA_OK);
    CHECK_NEAR(fix.latitude, 48.1173);
    CHECK_NEAR(fix.longitude, 11.516666667);
    CHECK_NEAR(fix.speed_knots, 22.4);
    CHECK(strcmp(fix.utc_time, "123519") == 0);
    CHECK(strcmp(fix.utc_date, "230394") == 0);

    /* Southern / western hemispheres give negative coordinates (Rio de Janeiro). */
    CHECK(nmea_parse_rmc("$GNRMC,010203.000,A,2254.0600,S,04312.6000,W,0.02,0.00,191226,,,A*77\r\n",
                         &fix) == NMEA_OK);
    CHECK_NEAR(fix.latitude, -22.901);
    CHECK_NEAR(fix.longitude, -43.21);

    /* No fix yet: status V. */
    CHECK(nmea_parse_rmc("$GPRMC,235947.000,V,,,,,,,191226,,,N*4C", &fix) == NMEA_NO_FIX);

    /* Corrupted data and other sentence types. */
    CHECK(nmea_parse_rmc("$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6B",
                         &fix) == NMEA_BAD_CHECKSUM);
    CHECK(nmea_parse_rmc("$GPRMC,123519,A,4807.038,N,01131.000,E", &fix) == NMEA_BAD_CHECKSUM);
    CHECK(nmea_parse_rmc("$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47",
                         &fix) == NMEA_IGNORED);
    CHECK(nmea_parse_rmc("garbage", &fix) == NMEA_MALFORMED);

    /* Coordinate conversion edge cases. */
    double d;
    CHECK(nmea_to_decimal_degrees("00000.0000", 'E', &d) && d == 0.0);
    CHECK(nmea_to_decimal_degrees("17959.9999", 'W', &d));
    CHECK_NEAR(d, -(179 + 59.9999 / 60.0));
    CHECK(!nmea_to_decimal_degrees("4807.038", 'X', &d));
    CHECK(!nmea_to_decimal_degrees("4875.000", 'N', &d)); /* 75 minutes */
    CHECK(!nmea_to_decimal_degrees("", 'N', &d));

    /* Sentences split across reads are reassembled; \r\n is stripped. */
    nmea_line_buffer buf;
    char line[128];
    nmea_buffer_init(&buf);
    nmea_buffer_append(&buf, "$GPRMC,123519,A,4807.0", 22);
    CHECK(!nmea_buffer_next_line(&buf, line, sizeof line));
    const char *rest = "38,N,01131.000,E,022.4,084.4,230394,003.1,W*6A\r\n$GPGGA,1";
    nmea_buffer_append(&buf, rest, strlen(rest));
    CHECK(nmea_buffer_next_line(&buf, line, sizeof line));
    CHECK(nmea_parse_rmc(line, &fix) == NMEA_OK);
    CHECK(!nmea_buffer_next_line(&buf, line, sizeof line)); /* "$GPGGA,1" still incomplete */

    /* A flood of bytes with no newline doesn't overflow the buffer. */
    char junk[2000];
    memset(junk, 'x', sizeof junk);
    nmea_buffer_append(&buf, junk, sizeof junk);
    nmea_buffer_append(&buf, "\n", 1);
    CHECK(nmea_buffer_next_line(&buf, line, sizeof line));
    CHECK(buf.len == 0);

    if (failures == 0) printf("all NMEA tests passed\n");
    return failures == 0 ? 0 : 1;
}
