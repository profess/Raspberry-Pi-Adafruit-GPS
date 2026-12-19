#ifndef NMEA_H
#define NMEA_H

#include <stdbool.h>
#include <stddef.h>

/* A position fix decoded from an RMC sentence ($GPRMC / $GNRMC). */
typedef struct {
    double latitude;     /* decimal degrees, negative = south */
    double longitude;    /* decimal degrees, negative = west  */
    double speed_knots;  /* speed over ground */
    char utc_time[11];   /* hhmmss.sss as sent by the receiver */
    char utc_date[7];    /* ddmmyy */
} gps_fix;

typedef enum {
    NMEA_OK = 0,        /* valid sentence with an active fix; *fix is filled in */
    NMEA_NO_FIX,        /* valid RMC sentence, but the receiver has no fix yet (status V) */
    NMEA_IGNORED,       /* valid sentence of a type we don't decode (GGA, GSV, ...) */
    NMEA_BAD_CHECKSUM,  /* checksum missing or wrong */
    NMEA_MALFORMED      /* not an NMEA sentence or missing fields */
} nmea_result;

/* Verifies the "*hh" checksum of a sentence (with or without trailing \r\n). */
bool nmea_checksum_ok(const char *sentence);

/* Converts NMEA ddmm.mmmm / dddmm.mmmm plus a hemisphere letter to signed decimal degrees. */
bool nmea_to_decimal_degrees(const char *value, char hemisphere, double *out);

/* Parses one NMEA sentence. */
nmea_result nmea_parse_rmc(const char *sentence, gps_fix *fix);

/* Accumulates raw serial bytes and hands out complete lines; sentences that arrive
 * split across several read() calls are reassembled. */
typedef struct {
    char data[512];
    size_t len;
} nmea_line_buffer;

void nmea_buffer_init(nmea_line_buffer *buf);
void nmea_buffer_append(nmea_line_buffer *buf, const char *bytes, size_t n);
/* Copies the next complete line (without \r\n) into out; returns false if none is ready. */
bool nmea_buffer_next_line(nmea_line_buffer *buf, char *out, size_t out_size);

#endif
