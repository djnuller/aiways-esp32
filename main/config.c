#include "config.h"
#include <string.h>

typedef struct {
    bool ssid, password, apn, channel, clients;
} seen_fields_t;

bool valid_apn(const char *value)
{
    const char *allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-";
    return !strcmp(value, AUTOMATIC_APN) ||
           (strlen(value) <= 100 && value[strspn(value, allowed)] == 0);
}

static bool set_field(hotspot_config_t *cfg, seen_fields_t *seen, const char *key,
                      const char *value)
{
    size_t length = strlen(value);
    if (length && (value[0] == ' ' || value[length - 1] == ' ')) {
        return false;
    }

    if (strcmp(key, "ssid") == 0) {
        if (seen->ssid || !length || length >= sizeof(cfg->ssid)) {
            return false;
        }
        for (size_t i = 0; i < length; i++) {
            if ((unsigned char)value[i] < 32 || value[i] == 127) {
                return false;
            }
        }
        memcpy(cfg->ssid, value, length + 1);
        seen->ssid = true;
    } else if (strcmp(key, "password") == 0) {
        if (seen->password || length < 8 || length >= sizeof(cfg->password)) {
            return false;
        }
        for (size_t i = 0; i < length; i++) {
            if (value[i] < 32 || value[i] > 126) {
                return false;
            }
        }
        memcpy(cfg->password, value, length + 1);
        seen->password = true;
    } else if (strcmp(key, "apn") == 0) {
        if (seen->apn || !valid_apn(value)) {
            return false;
        }
        memcpy(cfg->apn, value, length + 1);
        seen->apn = true;
    } else if (strcmp(key, "channel") == 0) {
        if (seen->channel) {
            return false;
        }
        if (strcmp(value, "1") == 0) {
            cfg->channel = 1;
        } else if (strcmp(value, "6") == 0) {
            cfg->channel = 6;
        } else if (strcmp(value, "11") == 0) {
            cfg->channel = 11;
        } else {
            return false;
        }
        seen->channel = true;
    } else if (strcmp(key, "clients") == 0) {
        if (seen->clients || length != 1 || *value < '1' || *value > '4') {
            return false;
        }
        cfg->clients = *value - '0';
        seen->clients = true;
    } else {
        return false;
    }
    return true;
}

bool parse_config(const unsigned char *raw, size_t size, hotspot_config_t *out)
{
    // Erased flash (0xff) marks the end of the file. Reject embedded NULs.
    char text[CONFIG_LIMIT + 1];
    size_t length = 0;
    while (length < size && raw[length] != 0xff) {
        if (length == CONFIG_LIMIT || raw[length] == 0) {
            return false;
        }
        text[length] = raw[length];
        length++;
    }
    text[length] = '\0';

    *out = (hotspot_config_t){.channel = 6, .clients = 4};
    seen_fields_t seen = {0};
    char *next = text;
    if (length >= 3 && memcmp(text, "\xef\xbb\xbf", 3) == 0) {
        next += 3; // UTF-8 BOM
    }

    while (*next) {
        char *line = next;
        next += strcspn(line, "\r\n");
        if (*next) {
            *next++ = '\0';
        }
        if (!*line || *line == '#') {
            continue;
        }

        // Only the first '=' separates the key. Passwords may contain '='.
        char *separator = strchr(line, '=');
        if (!separator) {
            return false;
        }
        *separator = '\0';
        if (!set_field(out, &seen, line, separator + 1)) {
            return false;
        }
    }
    return seen.ssid && seen.password;
}
