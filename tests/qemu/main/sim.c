// Test-only peripheral adapters. Never linked into the shipped image.
// QEMU console carries lines: D (attach), X (wrong ID), U (detach), M<hex> (modem), L<hex>
// (station).
#include "driver/uart.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "iot_usbh_cdc.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>

static esp_netif_t *ap;
static usbh_cdc_device_event_callback_t dev_event;
static void *dev_ctx;
static usbh_cdc_port_event_callbacks_t cbs;
static usbh_cdc_port_handle_t port;
static unsigned char rx[1536];
static size_t available;
static bool held;
bool __wrap_boot_pressed(void) { return held; }

static void text_frame(char type, const void *buf, size_t n)
{
    const char digits[] = "0123456789abcdef";
    const uint8_t *b = buf;
    char *s = malloc(2 * n + 2);
    assert(s);
    s[0] = type;
    for (size_t i = 0; i < n; i++) {
        s[2 * i + 1] = digits[b[i] >> 4];
        s[2 * i + 2] = digits[b[i] & 15];
    }
    s[2 * n + 1] = 0;
    printf("WIRE %s\n", s);
    fflush(stdout);
    free(s);
}

static void connect_device(bool wrong_id)
{
    const usb_device_desc_t dev = {.bLength = 18,
                                   .bDescriptorType = 1,
                                   .idVendor = 0x1e0e,
                                   .idProduct = wrong_id ? 0x1234 : 0x9011};
    const uint8_t cfg[] = {9, 2, 18, 0, 1, 1, 0, 0x80, 50, 9, 4, 5, 0, 0, 255, 0, 0, 0};
    usbh_cdc_device_event_data_t data = {
        .new_dev = {.dev_addr = 1,
                    .device_desc = &dev,
                    .active_config_desc = (const usb_config_desc_t *)cfg,
                    .matched_intf_num = 5}};
    dev_event(CDC_HOST_DEVICE_EVENT_CONNECTED, &data, dev_ctx);
}

static void host_input(void *arg)
{
    static char line[3100];
    size_t i = 0;
    for (;;) {
        uint8_t c;
        if (uart_read_bytes(UART_NUM_0, &c, 1, pdMS_TO_TICKS(40)) != 1) {
            continue;
        }
        if (c == '\r') {
            continue;
        }
        if (c != '\n') {
            assert(i < sizeof(line) - 1);
            line[i++] = c;
            continue;
        }
        line[i] = 0;
        size_t used = i;
        i = 0;
        if (!used) {
            continue;
        }
        if (*line == 'B') {
            held = line[1] == '1';
            puts("Button updated");
            continue;
        }
        if (*line == 'U') {
            usbh_cdc_device_event_data_t data = {0};
            dev_event(CDC_HOST_DEVICE_EVENT_DISCONNECTED, &data, dev_ctx);
            continue;
        }
        if (*line == 'D' || *line == 'X') {
            connect_device(*line == 'X');
            continue;
        }
        size_t n = (used - 1) / 2;
        assert(used == 2 * n + 1 && n <= sizeof(rx));
        for (size_t j = 0; j < n; j++) {
            char byte[] = {line[1 + j * 2], line[2 + j * 2], 0};
            rx[j] = strtoul(byte, NULL, 16);
        }
        if (*line == 'M') {
            assert(port && !available);
            available = n;
            cbs.recv_data(port, cbs.user_data);
            assert(available == 0);
        } else if (*line == 'L') {
            void *buf = malloc(n);
            assert(ap && buf);
            memcpy(buf, rx, n);
            ESP_ERROR_CHECK(esp_netif_receive(ap, buf, n, buf));
        }
    }
}

esp_err_t __wrap_usbh_cdc_driver_install(const usbh_cdc_driver_config_t *cfg)
{
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0, 8192, 0, 0, NULL, 0));
    return xTaskCreate(host_input, "sim", 8192, NULL, 7, NULL) == pdPASS ? ESP_OK : ESP_FAIL;
}

esp_err_t __wrap_usbh_cdc_register_dev_event_cb(const usb_device_match_id_t *id,
                                                usbh_cdc_device_event_callback_t cb, void *ctx)
{
    dev_event = cb;
    dev_ctx = ctx;
    return ESP_OK;
}

esp_err_t __wrap_usbh_cdc_port_open(const usbh_cdc_port_config_t *cfg, usbh_cdc_port_handle_t *out)
{
    assert(cfg->itf_num == 5);
    cbs = cfg->cbs;
    *out = port = (usbh_cdc_port_handle_t)&cbs;
    return ESP_OK;
}

esp_err_t __wrap_usbh_cdc_write_bytes(usbh_cdc_port_handle_t p, const uint8_t *buf, size_t n,
                                      TickType_t ticks)
{
    assert(p == port);
    text_frame('M', buf, n);
    return ESP_OK;
}

esp_err_t __wrap_usbh_cdc_get_rx_buffer_size(usbh_cdc_port_handle_t p, size_t *n)
{
    *n = available;
    return ESP_OK;
}

esp_err_t __wrap_usbh_cdc_read_bytes(usbh_cdc_port_handle_t p, uint8_t *dest, size_t *n,
                                     TickType_t ticks)
{
    assert(*n == available);
    memcpy(dest, rx, available);
    available = 0;
    return ESP_OK;
}

static esp_err_t tx(void *h, void *buf, size_t n, void *pbuf)
{
    text_frame('L', buf, n);
    return ESP_OK;
}

static esp_err_t tx_plain(void *h, void *buf, size_t n) { return tx(h, buf, n, NULL); }
static void release(void *h, void *buf) { free(buf); }
esp_netif_t *__wrap_esp_netif_create_default_wifi_ap(void)
{
    esp_netif_config_t conf = ESP_NETIF_DEFAULT_WIFI_AP();
    esp_netif_driver_ifconfig_t driver = {
        .handle = &ap, .transmit = tx_plain, .transmit_wrap = tx, .driver_free_rx_buffer = release};
    conf.driver = &driver;
    ap = esp_netif_new(&conf);
    assert(ap);
    uint8_t mac[] = {2, 0, 0, 0, 0, 1};
    ESP_ERROR_CHECK(esp_netif_set_mac(ap, mac));
    return ap;
}

esp_err_t __wrap_esp_wifi_init(const wifi_init_config_t *cfg) { return ESP_OK; }
esp_err_t __wrap_esp_wifi_set_mode(wifi_mode_t m)
{
    assert(m == WIFI_MODE_AP);
    return ESP_OK;
}

esp_err_t __wrap_esp_wifi_set_storage(wifi_storage_t s)
{
    assert(s == WIFI_STORAGE_RAM);
    return ESP_OK;
}

esp_err_t __wrap_esp_wifi_set_config(wifi_interface_t iface, wifi_config_t *c)
{
    assert(iface == WIFI_IF_AP && c->ap.authmode == WIFI_AUTH_WPA2_PSK);
    assert(!c->ap.ssid_hidden);
    if (!strcmp((char *)c->ap.ssid, "Aiways-Setup-USB")) {
        assert(strlen((char *)c->ap.password) == 32);
        puts("Locked setup SSID checked");
        return ESP_OK;
    }
    assert(c->ap.ssid_len == 9 && !memcmp(c->ap.ssid, "Simulated", 9));
    assert(!strcmp((char *)c->ap.password, "example-only") && c->ap.channel == 11 &&
           c->ap.max_connection == 3);
    puts("SIM AP settings checked: WPA2, channel 11, 3 clients");
    return ESP_OK;
}

esp_err_t __wrap_esp_wifi_start(void)
{
    esp_netif_action_start(ap, WIFI_EVENT, WIFI_EVENT_AP_START, NULL);
    return esp_event_post(WIFI_EVENT, WIFI_EVENT_AP_START, NULL, 0, portMAX_DELAY);
}
