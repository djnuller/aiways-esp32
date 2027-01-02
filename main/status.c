#include "status.h"
#include <stdio.h>
#include <string.h>
#include "driver/gpio.h"
#include "esp_app_desc.h"
#include "esp_http_server.h"
#include "esp_system.h"
#include "esp_random.h"
#include "lwip/sockets.h"
#include "nvs.h"

extern const char page[] asm("_binary_status_html_start");

// The modem and network tasks publish only a stage and the last registration sample.
typedef struct {
    const char *step;
    bool failed;
    int signal;
    int clients;
    char network[8];
    const char *carrier;
    char selected[101];
    int attempt, total;
    const char *source;
    bool verified, saved;
} link_status_t;

static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static link_status_t mobile = {.step = "usb", .signal = -1};
static uint32_t boot_id;
static bool writable, restarting;
static char usb_apn[101], active_apn[101];

void status_step(const char *step, int signal)
{
    bool failed = strcmp(step, "failed") == 0;
    bool reset = !strcmp(step, "usb") || !strcmp(step, "sync");
    portENTER_CRITICAL(&lock);
    mobile.failed = failed;
    if (!failed) {
        mobile.step = step;
    }
    if (reset) {
        mobile.network[0] = 0;
        mobile.carrier = mobile.source = NULL;
        mobile.selected[0] = 0;
        mobile.attempt = mobile.total = 0;
        mobile.verified = mobile.saved = false;
    }
    if (reset || signal >= 0) {
        mobile.signal = signal;
    }
    portEXIT_CRITICAL(&lock);
}

// Values are a validated MCC-MNC and names from the local provider list.
void status_carrier(const char *network, const char *name)
{
    portENTER_CRITICAL(&lock);
    strcpy(mobile.network, network);
    mobile.carrier = name;
    mobile.selected[0] = 0;
    portEXIT_CRITICAL(&lock);
}

void status_attempt(int attempt, int total, const char *source, const char *apn)
{
    portENTER_CRITICAL(&lock);
    mobile.attempt = attempt;
    mobile.total = total;
    mobile.source = source;
    strcpy(mobile.selected, apn);
    portEXIT_CRITICAL(&lock);
}

void status_verified(bool saved)
{
    portENTER_CRITICAL(&lock);
    mobile.verified = true;
    mobile.saved = saved;
    portEXIT_CRITICAL(&lock);
}

void status_clients(int change)
{
    portENTER_CRITICAL(&lock);
    mobile.clients += change;
    if (mobile.clients < 0) {
        mobile.clients = 0;
    }
    portEXIT_CRITICAL(&lock);
}

// Keep overrides separate from USB settings. Changing the USB APN invalidates the override.
typedef struct {
    char original[101];
    char replacement[101];
} apn_override_t;

static void load_apn(void)
{
    nvs_handle_t handle;
    if (!writable || nvs_open("aiways", NVS_READWRITE, &handle) != ESP_OK) {
        return;
    }
    apn_override_t saved;
    size_t size = sizeof(saved);
    if (nvs_get_blob(handle, "apn", &saved, &size) == ESP_OK && size == sizeof(saved)) {
        if (!saved.original[100] && !saved.replacement[100] && !strcmp(usb_apn, saved.original) &&
            valid_apn(saved.replacement)) {
            strcpy(active_apn, saved.replacement);
        } else {
            nvs_erase_key(handle, "apn");
            nvs_commit(handle);
        }
    }
    nvs_close(handle);
}

static esp_err_t save_apn(const char *value)
{
    nvs_handle_t handle;
    esp_err_t result = nvs_open("aiways", NVS_READWRITE, &handle);
    if (result != ESP_OK) {
        return result;
    }
    if (!*value || !strcmp(value, usb_apn)) {
        result = nvs_erase_key(handle, "apn");
        if (result == ESP_ERR_NVS_NOT_FOUND) {
            result = ESP_OK;
        }
    } else {
        apn_override_t saved = {0};
        strcpy(saved.original, usb_apn);
        strcpy(saved.replacement, value);
        result = nvs_set_blob(handle, "apn", &saved, sizeof(saved));
    }
    if (result == ESP_OK) {
        result = nvs_commit(handle);
    }
    nvs_close(handle);
    return result;
}

// ESP-IDF 5.5 listens on all addresses. Reject sockets outside the AP before reading HTTP.
static esp_err_t local_client(httpd_handle_t server, int socket)
{
    struct sockaddr_in local, peer;
    socklen_t len = sizeof(local);
    if (getsockname(socket, (struct sockaddr *)&local, &len) ||
        getpeername(socket, (struct sockaddr *)&peer, &len)) {
        return ESP_FAIL;
    }
    uint32_t gateway = ntohl(local.sin_addr.s_addr);
    uint32_t address = ntohl(peer.sin_addr.s_addr);
    return gateway == 0xc0a80401 && address > gateway && address < 0xc0a804ff ? ESP_OK : ESP_FAIL;
}

static bool header_is(httpd_req_t *req, const char *name, const char *expected)
{
    char value[64];
    return httpd_req_get_hdr_value_str(req, name, value, sizeof(value)) == ESP_OK &&
           !strcmp(value, expected);
}

static void reboot_after_release(void *arg)
{
    vTaskDelay(pdMS_TO_TICKS(2000));
    while (boot_pressed()) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    vTaskDelay(pdMS_TO_TICKS(300));
    esp_restart();
}

static esp_err_t update_apn(httpd_req_t *req)
{
    if (!header_is(req, "Origin", "http://192.168.4.1") || !header_is(req, "X-Aiways", "save") ||
        !boot_pressed()) {
        return httpd_resp_send_err(req, HTTPD_403_FORBIDDEN, "Hold BOOT while saving.");
    }
    if (restarting || !writable) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Unavailable");
    }
    char value[101] = {0};
    size_t used = 0;
    if (req->content_len >= sizeof(value)) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "APN too long");
    }
    while (used < req->content_len) {
        int n = httpd_req_recv(req, value + used, req->content_len - used);
        if (n <= 0) {
            return ESP_FAIL;
        }
        used += n;
    }
    if (strlen(value) != used || !valid_apn(value)) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid APN");
    }
    if (!boot_pressed()) {
        return httpd_resp_send_err(req, HTTPD_403_FORBIDDEN, "Hold BOOT");
    }
    if (save_apn(value) != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Save failed");
    }
    restarting = true;
    if (xTaskCreate(reboot_after_release, "restart", 3072, NULL, 4, NULL) != pdPASS) {
        return httpd_resp_sendstr(req, "manual");
    }
    return httpd_resp_sendstr(req, "saved");
}

static esp_err_t serve(httpd_req_t *req)
{
    if (!header_is(req, "Host", "192.168.4.1") && !header_is(req, "Host", "192.168.4.1:80")) {
        return httpd_resp_send_err(req, HTTPD_403_FORBIDDEN, "Use http://192.168.4.1/");
    }
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_hdr(
        req, "Content-Security-Policy",
        "default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src "
        "'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'none'");
    if (req->method == HTTP_POST) {
        return update_apn(req);
    }
    if (!strcmp(req->uri, "/")) {
        return httpd_resp_sendstr(req, page);
    }

    portENTER_CRITICAL(&lock);
    link_status_t state = mobile;
    portEXIT_CRITICAL(&lock);
    // Stage names are constants and both APN sources have a strict ASCII allowlist.
    char json[768];
    int length = snprintf(
        json, sizeof(json),
        "{\"stage\":\"%s\",\"failed\":%d,\"signal\":%d,\"clients\":%d,\"boot\":%lu,"
        "\"network\":\"%s\",\"carrier\":\"%s\",\"selected\":\"%s\",\"checked\":%d,"
        "\"attempt\":%d,\"total\":%d,\"source\":\"%s\",\"verified\":%d,\"saved\":%d,"
        "\"version\":\"%s\",\"apn\":\"%s\",\"usb\":\"%s\",\"writable\":%d,\"restart\":%d}",
        state.step, state.failed, state.signal, state.clients, (unsigned long)boot_id,
        state.network, state.carrier ? state.carrier : "", state.selected, state.carrier != NULL,
        state.attempt, state.total, state.source ? state.source : "", state.verified, state.saved,
        esp_app_get_description()->version, active_apn, usb_apn, writable, restarting);
    if (length < 0 || length >= sizeof(json)) {
        return ESP_FAIL;
    }
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_send(req, json, length);
}

esp_err_t status_start(hotspot_config_t *settings, bool storage_ready)
{
    gpio_config_t button = {.pin_bit_mask = 1ULL << GPIO_NUM_0,
                            .mode = GPIO_MODE_INPUT,
                            .pull_up_en = GPIO_PULLUP_ENABLE};
    boot_id = esp_random();
    writable = storage_ready && gpio_config(&button) == ESP_OK;
    strcpy(usb_apn, settings->apn);
    strcpy(active_apn, usb_apn);
    load_apn();
    strcpy(settings->apn, active_apn);
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.open_fn = local_client;
    config.stack_size = 6144;
    config.lru_purge_enable = true;
    config.max_open_sockets = 4;
    httpd_handle_t server;
    esp_err_t result = httpd_start(&server, &config);
    if (result != ESP_OK) {
        return result;
    }
    const httpd_uri_t routes[] = {{.uri = "/", .method = HTTP_GET, .handler = serve},
                                  {.uri = "/status", .method = HTTP_GET, .handler = serve},
                                  {.uri = "/apn", .method = HTTP_POST, .handler = serve}};
    for (size_t i = 0; i < sizeof(routes) / sizeof(*routes); i++) {
        result = httpd_register_uri_handler(server, &routes[i]);
        if (result != ESP_OK) {
            httpd_stop(server);
            return result;
        }
    }
    return ESP_OK;
}
