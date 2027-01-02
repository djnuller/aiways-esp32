#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include "search.h"
#include "carrier.h"
#include "config.h"
#include "status.h"
#include "at_3gpp_ts_27_007.h"
#include "esp_random.h"
#include "esp_log.h"
#include "lwip/sockets.h"
#include "mbedtls/sha256.h"
#include "mbedtls/platform_util.h"
#include "nvs.h"

static const char *const profiles[] = {
    "internet",           "websp", "data.tre.dk", "bredband.oister.dk", "www.internet.mtelia.dk",
    "data.lycamobile.dk",
};
#define PROFILE_COUNT (sizeof(profiles) / sizeof(profiles[0]))
#define CACHE_SIZE 4

typedef struct {
    unsigned char tag[16];
    char apn[101];
} saved_apn_t;

typedef struct {
    unsigned char salt[16];
    saved_apn_t entries[CACHE_SIZE];
} history_t;

typedef struct {
    const char *value;
    const char *source;
} candidate_t;

static history_t history;
static struct {
    unsigned char tag[16];
    bool identified;
    bool enabled;
    bool can_restore;
    char original[101];
    candidate_t choices[PROFILE_COUNT + 2];
    unsigned index, count;
} search;

static void load_history(void)
{
    nvs_handle_t handle;
    size_t size = sizeof(history);
    if (nvs_open("aiways", NVS_READONLY, &handle) == ESP_OK) {
        esp_err_t result = nvs_get_blob(handle, "profiles", &history, &size);
        nvs_close(handle);
        if (result == ESP_OK && size == sizeof(history)) {
            return;
        }
    }
    memset(&history, 0, sizeof(history));
    esp_fill_random(history.salt, sizeof(history.salt));
}

// Never publish the SIM serial. Only a board-salted tag is retained.
static bool read_card(at_handle_t modem, const char *response)
{
    if (strstr(response, "ERROR")) {
        return true;
    }
    if (!strstr(response, "\r\nOK\r\n")) {
        return false;
    }
    const char *number = strstr(response, "+ICCID:");
    if (!number) {
        return true;
    }
    number += strlen("+ICCID:");
    number += strspn(number, " ");
    size_t length = strspn(number, "0123456789");
    if ((length == 19 || length == 20) && number[length] == '\r') {
        memcpy(modem_at_get_handle_line_ctx(modem), number, length);
    }
    return true;
}

static const char *lookup(at_handle_t modem)
{
    unsigned char input[36] = {0}, digest[32];
    load_history();
    memcpy(input, history.salt, sizeof(history.salt));
    unsigned char *number = input + sizeof(history.salt);
    esp_err_t result = modem_at_send_command(modem, "AT+CICCID", 3000, read_card, number);
    search.identified =
        result == ESP_OK && number[0] && mbedtls_sha256(input, sizeof(input), digest, 0) == 0;
    mbedtls_platform_zeroize(input, sizeof(input));
    if (!search.identified) {
        return NULL;
    }
    memcpy(search.tag, digest, sizeof(search.tag));
    for (unsigned i = 0; i < CACHE_SIZE; ++i) {
        const saved_apn_t *s = &history.entries[i];
        if (!memcmp(search.tag, s->tag, sizeof(search.tag)) && !s->apn[100] && s->apn[0] &&
            valid_apn(s->apn) && strcmp(s->apn, AUTOMATIC_APN)) {
            return s->apn;
        }
    }
    return NULL;
}

static void add_choice(const char *value, const char *source)
{
    for (unsigned i = 0; i < search.count; ++i) {
        if (!strcasecmp(search.choices[i].value, value)) {
            return;
        }
    }
    search.choices[search.count++] = (candidate_t){value, source};
}

// Only restore a simple, valid IPv4 context. Do not copy arbitrary AT response text.
static void capture_profile(const char *context)
{
    const char *prefix = "+CGDCONT: 1,\"IP\",\"";
    const char *start = strstr(context, prefix);
    if (!start) {
        return;
    }
    start += strlen(prefix);
    const char *end = strchr(start, '"');
    if (!end || end - start > 100) {
        return;
    }
    memcpy(search.original, start, end - start);
    search.can_restore = valid_apn(search.original) && strcmp(search.original, AUTOMATIC_APN);
    if (!search.can_restore) {
        search.original[0] = 0;
    }
}

const char *choose_apn(at_handle_t modem, const char *context, bool retry)
{
    if (!retry) {
        memset(&search, 0, sizeof(search));
        const char *suggestion = detect_apn(modem, &search.enabled);
        if (!search.enabled) {
            return NULL;
        }
        capture_profile(context);
        const char *saved = lookup(modem);
        if (saved) {
            add_choice(saved, "Saved");
        }
        if (suggestion) {
            add_choice(suggestion, "SIM");
        } else if (!saved) {
            add_choice(search.original, "Modem");
        }
        for (unsigned i = 0; i < PROFILE_COUNT; ++i) {
            add_choice(profiles[i], "Fallback");
        }
    } else {
        search.index++;
    }
    candidate_t current = search.choices[search.index];
    bool keep = current.value == search.original;
    status_attempt(search.index + 1, search.count, current.source, keep ? "" : current.value);
    return keep ? NULL : current.value;
}

bool search_enabled(void) { return search.enabled; }

bool more_apns(void) { return search.index + 1 < search.count; }

void restore_profile(at_handle_t modem)
{
    if (search.can_restore) {
        esp_modem_at_pdp_t profile = {.cid = 1, .type = "IP", .apn = search.original};
        if (at_cmd_set_pdp_context(modem, &profile) != ESP_OK) {
            ESP_LOGW("apn", "Could not restore the original modem APN");
        }
    }
}

bool remember_apn(void)
{
    const char *value = search.choices[search.index].value;
    if (!search.identified || !*value) {
        return false;
    }
    unsigned slot = 0;
    while (slot < CACHE_SIZE && memcmp(search.tag, history.entries[slot].tag, sizeof(search.tag))) {
        slot++;
    }
    if (slot < CACHE_SIZE &&
        !strncmp(history.entries[slot].apn, value, sizeof(history.entries[slot].apn))) {
        return true; // Avoid flash writes when the last confirmed APN still works.
    }
    saved_apn_t entry = {0};
    memcpy(entry.tag, search.tag, sizeof(entry.tag));
    strcpy(entry.apn, value);
    if (slot == CACHE_SIZE) {
        slot--;
    }
    memmove(history.entries + 1, history.entries, slot * sizeof(entry));
    history.entries[0] = entry;
    nvs_handle_t handle;
    if (nvs_open("aiways", NVS_READWRITE, &handle) != ESP_OK) {
        return false;
    }
    bool saved = nvs_set_blob(handle, "profiles", &history, sizeof(history)) == ESP_OK &&
                 nvs_commit(handle) == ESP_OK;
    nvs_close(handle);
    return saved;
}

// Complete only the TCP handshake. No DNS, HTTP request or application payload.
static bool reachable(uint32_t address)
{
    int fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd < 0) {
        return false;
    }
    struct sockaddr_in target = {
        .sin_family = AF_INET, .sin_port = htons(443), .sin_addr.s_addr = address};
    bool ok = false;
    if (fcntl(fd, F_SETFL, O_NONBLOCK) == 0) {
        int result = connect(fd, (struct sockaddr *)&target, sizeof(target));
        if (result == 0) {
            ok = true;
        } else if (errno == EINPROGRESS) {
            struct timeval deadline = {.tv_sec = 4};
            fd_set written;
            FD_ZERO(&written);
            FD_SET(fd, &written);
            int error = 0;
            socklen_t size = sizeof(error);
            ok = select(fd + 1, NULL, &written, NULL, &deadline) > 0 &&
                 getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size) == 0 && !error;
        }
    }
    close(fd);
    return ok;
}

bool check_internet(void)
{
    return reachable(inet_addr("1.1.1.1")) || reachable(inet_addr("8.8.8.8"));
}
