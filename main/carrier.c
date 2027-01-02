#include <string.h>
#include <strings.h>
#include "carrier.h"
#include "status.h"

// Match the SIM brand, never just the host network shared by several providers.
typedef struct {
    const char *name;
    const char *apn;
} carrier_t;

static const carrier_t danish[] = {
    {"3", "data.tre.dk"},
    {"3 DK", "data.tre.dk"},
    {"Altibox", "internet"},
    {"Altibox Mobil", "internet"},
    {"Call me", "websp"},
    {"Callme", "websp"},
    {"CBB", "internet"},
    {"CBB Mobil", "internet"},
    {"GreenSpeak", "internet"},
    {"Greentel", "websp"},
    {"Lebara", "internet"},
    {"Lebara DK", "internet"},
    {"Lebara Mobile", "internet"},
    {"Lyca Mobile", "data.lycamobile.dk"},
    {"Lycamobile", "data.lycamobile.dk"},
    {"Norlys", "www.internet.mtelia.dk"},
    {"OiSTER", "bredband.oister.dk"},
    {"Relatel", "internet"},
    {"TDC", "internet"},
    {"Telenor", "internet"},
    {"Telenor DK", "internet"},
    {"DK Telenor", "internet"},
    {"Telenor Danmark", "internet"},
    {"Telmore", "internet"},
    {"UnoTel", "internet"},
    {"Waoo", "websp"},
    {"Waoo Mobil", "websp"},
    {"YouSee", "internet"},
    {"YouSee DK", "internet"},
    {"YouSee Mobil", "internet"},

    // Known SIM labels without a confirmed APN. Keep the existing modem profile.
    {"Duka", NULL},
    {"dukaTALE", NULL},
    {"eesy", NULL},
    {"Flexii", NULL},
    {"HALLO", NULL},
    {"Nettalk", NULL},
};

typedef struct {
    char network[8]; // MCC-MNC only. Do not retain location or cell information.
    const carrier_t *carrier;
} detection_t;

static bool read_network(at_handle_t modem, const char *response)
{
    if (strstr(response, "ERROR")) {
        return true;
    }
    if (!strstr(response, "\r\nOK\r\n")) {
        return false;
    }
    const char *start = strstr(response, "+CPSI:");
    if (!start) {
        return true;
    }
    start += strlen("+CPSI:");
    start += strspn(start, " \r\n");
    const char *prefix = "LTE,Online,";
    if (strncmp(start, prefix, strlen(prefix))) {
        return true;
    }
    start += strlen(prefix);
    if (strspn(start, "0123456789") != 3 || start[3] != '-') {
        return true;
    }
    size_t digits = strspn(start + 4, "0123456789");
    if ((digits == 2 || digits == 3) && start[4 + digits] == ',') {
        detection_t *result = modem_at_get_handle_line_ctx(modem);
        memcpy(result->network, start, 4 + digits);
    }
    return true;
}

static bool read_brand(at_handle_t modem, const char *response)
{
    if (strstr(response, "ERROR")) {
        return true;
    }
    if (!strstr(response, "\r\nOK\r\n")) {
        return false;
    }
    const char *start = strstr(response, "+CSPN:");
    if (!start) {
        return true;
    }
    start += strlen("+CSPN:");
    start += strspn(start, " ");
    if (*start != '"') {
        return true;
    }
    start++;
    start += strspn(start, " ");
    size_t length = strcspn(start, "\"\r\n");
    if (start[length] != '"') {
        return true;
    }
    // Padding inside the quotes is common. Keep whole-name matching for resellers.
    while (length && start[length - 1] == ' ') {
        --length;
    }
    for (size_t i = 0; i < sizeof(danish) / sizeof(*danish); ++i) {
        if (strlen(danish[i].name) == length && !strncasecmp(start, danish[i].name, length)) {
            detection_t *result = modem_at_get_handle_line_ctx(modem);
            result->carrier = &danish[i];
            break;
        }
    }
    return true;
}

const char *detect_apn(at_handle_t modem, bool *danish_network)
{
    // Called after home registration, before dial-up, on every new modem session.
    detection_t result = {0};
    if (modem_at_send_command(modem, "AT+CPSI?", 3000, read_network, &result) == ESP_OK &&
        !strncmp(result.network, "238-", 4)) {
        *danish_network = true;
        modem_at_send_command(modem, "AT+CSPN?", 3000, read_brand, &result);
    }
    const carrier_t *match = result.carrier;
    status_carrier(result.network, match ? match->name : "");
    return match ? match->apn : NULL;
}
