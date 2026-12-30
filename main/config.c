#include "config.h"
#include <string.h>

// The file is stored as raw UTF-8 bytes. Erased flash (0xff) marks its end.
bool parse_config(const unsigned char *raw, size_t size, hotspot_config_t *out)
{
    char buf[CONFIG_LIMIT + 1];
    size_t n = 0;
    memset(out, 0, sizeof(*out));
    out->channel = 6;
    out->clients = 4;
    while (n < size && raw[n] != 0xff) {
        if (n == CONFIG_LIMIT || raw[n] == 0) return false;
        buf[n] = raw[n];
        n++;
    }
    buf[n] = 0;
    char *p = buf;
    if (n >= 3 && !memcmp(buf, "\xef\xbb\xbf", 3)) p += 3;
    unsigned seen = 0;
    while (*p) {
        char *line = p;
        p += strcspn(p, "\r\n");
        if (*p) *p++ = 0;
        if (!*line || *line == '#') continue;
        char *value = strchr(line, '=');
        if (!value) return false;
        *value++ = 0;
        size_t len = strlen(value);
        if (len && (value[0] == ' ' || value[len-1] == ' ')) return false;
        if (!strcmp(line, "ssid")) {
            if ((seen & 1) || !len || len >= sizeof(out->ssid)) return false;
            for (size_t i = 0; i < len; i++)
                if ((unsigned char)value[i] < 32 || value[i] == 127) return false;
            memcpy(out->ssid, value, len);
            seen |= 1;
        } else if (!strcmp(line, "password")) {
            if ((seen & 2) || len < 8 || len >= sizeof(out->password)) return false;
            for (size_t i = 0; i < len; i++)
                if (value[i] < 32 || value[i] > 126) return false;
            memcpy(out->password, value, len);
            seen |= 2;
        } else if (!strcmp(line, "apn")) {
            if ((seen & 4) || len >= sizeof(out->apn) ||
                strspn(value, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") != len) return false;
            memcpy(out->apn, value, len);
            seen |= 4;
        } else if (!strcmp(line, "channel")) {
            if (seen & 8) return false;
            if (!strcmp(value, "1")) out->channel = 1;
            else if (!strcmp(value, "6")) out->channel = 6;
            else if (!strcmp(value, "11")) out->channel = 11;
            else return false;
            seen |= 8;
        } else if (!strcmp(line, "clients")) {
            if ((seen & 16) || len != 1 || *value < '1' || *value > '4') return false;
            out->clients = *value - '0';
            seen |= 16;
        } else return false;
    }
    return (seen & 3) == 3;
}
