#include "nmea.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#define MAX_FIELDS 20

static int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    c = (char)toupper((unsigned char)c);
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool nmea_checksum_ok(const char *sentence) {
    if (sentence == NULL || sentence[0] != '$') return false;
    unsigned char sum = 0;
    const char *p = sentence + 1;
    while (*p && *p != '*') sum ^= (unsigned char)*p++;
    if (*p != '*') return false;
    int hi = hex_value(p[1]), lo = p[1] ? hex_value(p[2]) : -1;
    if (hi < 0 || lo < 0) return false;
    return sum == (unsigned char)(hi * 16 + lo);
}

bool nmea_to_decimal_degrees(const char *value, char hemisphere, double *out) {
    if (value == NULL || *value == '\0') return false;
    const char *dot = strchr(value, '.');
    size_t int_len = dot ? (size_t)(dot - value) : strlen(value);
    if (int_len < 3) return false;  /* need at least d + mm */
    for (size_t i = 0; i < int_len; i++) {
        if (!isdigit((unsigned char)value[i])) return false;
    }
    /* The last two integer digits are whole minutes; everything before them is degrees. */
    size_t deg_len = int_len - 2;
    char deg_str[4] = {0};
    if (deg_len > 3) return false;
    memcpy(deg_str, value, deg_len);
    char *end = NULL;
    double minutes = strtod(value + deg_len, &end);
    if (end == value + deg_len || minutes >= 60.0) return false;

    double degrees = atoi(deg_str) + minutes / 60.0;
    switch (hemisphere) {
        case 'N': case 'E': break;
        case 'S': case 'W': degrees = -degrees; break;
        default: return false;
    }
    *out = degrees;
    return true;
}

/* Splits "$GNRMC,a,b,,c*hh" into fields in place (empty fields preserved). */
static int split_fields(char *s, char *fields[], int max_fields) {
    char *star = strchr(s, '*');
    if (star) *star = '\0';
    int n = 0;
    char *p = s;
    while (n < max_fields) {
        fields[n++] = p;
        char *comma = strchr(p, ',');
        if (!comma) break;
        *comma = '\0';
        p = comma + 1;
    }
    return n;
}

nmea_result nmea_parse_rmc(const char *sentence, gps_fix *fix) {
    if (sentence == NULL || sentence[0] != '$') return NMEA_MALFORMED;
    if (!nmea_checksum_ok(sentence)) return NMEA_BAD_CHECKSUM;

    char copy[128];
    size_t len = strcspn(sentence, "\r\n");
    if (len >= sizeof copy) return NMEA_MALFORMED;
    memcpy(copy, sentence, len);
    copy[len] = '\0';

    char *f[MAX_FIELDS];
    int n = split_fields(copy, f, MAX_FIELDS);
    /* Talker ID (GP = GPS, GN = multi-constellation, GL, GA, ...) followed by "RMC". */
    if (strlen(f[0]) != 6 || strcmp(f[0] + 3, "RMC") != 0) return NMEA_IGNORED;
    /* $xxRMC,time,status,lat,N/S,lon,E/W,speed,course,date,... */
    if (n < 10) return NMEA_MALFORMED;
    if (strcmp(f[2], "A") != 0) return NMEA_NO_FIX;

    gps_fix out = {0};
    if (!nmea_to_decimal_degrees(f[3], f[4][0], &out.latitude) ||
        !nmea_to_decimal_degrees(f[5], f[6][0], &out.longitude)) {
        return NMEA_MALFORMED;
    }
    out.speed_knots = f[7][0] ? strtod(f[7], NULL) : 0.0;
    strncpy(out.utc_time, f[1], sizeof out.utc_time - 1);
    strncpy(out.utc_date, f[9], sizeof out.utc_date - 1);
    *fix = out;
    return NMEA_OK;
}

void nmea_buffer_init(nmea_line_buffer *buf) {
    buf->len = 0;
}

void nmea_buffer_append(nmea_line_buffer *buf, const char *bytes, size_t n) {
    if (n >= sizeof buf->data) {  /* keep only the newest bytes */
        bytes += n - (sizeof buf->data - 1);
        n = sizeof buf->data - 1;
    }
    if (buf->len + n >= sizeof buf->data) {
        /* No line ending in a full buffer means garbage; drop the oldest bytes. */
        size_t drop = buf->len + n - (sizeof buf->data - 1);
        memmove(buf->data, buf->data + drop, buf->len - drop);
        buf->len -= drop;
    }
    memcpy(buf->data + buf->len, bytes, n);
    buf->len += n;
}

bool nmea_buffer_next_line(nmea_line_buffer *buf, char *out, size_t out_size) {
    char *nl = memchr(buf->data, '\n', buf->len);
    if (nl == NULL) return false;
    size_t line_len = (size_t)(nl - buf->data);
    size_t copy_len = line_len;
    if (copy_len > 0 && buf->data[copy_len - 1] == '\r') copy_len--;
    if (copy_len >= out_size) copy_len = out_size - 1;
    memcpy(out, buf->data, copy_len);
    out[copy_len] = '\0';

    size_t consumed = line_len + 1;
    memmove(buf->data, buf->data + consumed, buf->len - consumed);
    buf->len -= consumed;
    return true;
}
