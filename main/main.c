#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "dhcpserver/dhcpserver.h"
#include "esp_partition.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "iot_usbh_modem.h"
#include "iot_eth.h"
#include "esp_netif_ppp.h"
#include "esp_random.h"
#include "driver/gpio.h"
#include "status.h"
#include "config.h"
#include "search.h"

#define LTE_READY BIT0
#define AP_READY BIT1
#define PEER_CLOSED BIT2
#define PPP_STOPPED BIT3
#define PPP_UP BIT4
#define PPP_FAILED BIT5
#define DETACHED BIT6
static bool automatic;
static EventGroupHandle_t events;
static const char *TAG = "hotspot";
static const usb_modem_id_t devices[] = {{.match_id = {USB_DEVICE_ID_MATCH_VID_PID, 0x1e0e, 0x9011},
                                          .modem_itf_num = 5,
                                          .at_itf_num = -1,
                                          .name = "SIMCom A7670E"},
                                         {.match_id = {0}}};

static bool wait_for(EventBits_t flag, uint32_t timeout_ms)
{
    EventBits_t bits =
        xEventGroupWaitBits(events, flag, pdFALSE, pdTRUE, pdMS_TO_TICKS(timeout_ms));
    return (bits & flag) != 0;
}

bool boot_pressed(void) { return gpio_get_level(GPIO_NUM_0) == 0; }

static void modem_progress(const char *step, int signal)
{
    if (!strcmp(step, "usb")) {
        xEventGroupSetBits(events, DETACHED);
    } else if (!strcmp(step, "sync")) {
        xEventGroupClearBits(events, DETACHED);
    } else if (!strcmp(step, "dial")) {
        xEventGroupClearBits(events, PPP_UP | PPP_FAILED);
    } else if (!strcmp(step, "accepted")) {
        xEventGroupSetBits(events, LTE_READY);
        return;
    }
    status_step(step, signal);
    // The old PPP session can take several seconds to close after USB removal.
    // Wait in the modem task only. The AP and the status server remain available.
    if (!strcmp(step, "sync") && !wait_for(PPP_STOPPED, 16000)) {
        ESP_LOGW(TAG, "PPP shutdown timed out");
    }
}

static void link_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT) {
        if (id == WIFI_EVENT_AP_START) {
            xEventGroupSetBits(events, AP_READY);
        }
        if (id == WIFI_EVENT_AP_STACONNECTED) {
            status_clients(1);
        }
        if (id == WIFI_EVENT_AP_STADISCONNECTED) {
            status_clients(-1);
        }
    } else if (base == NETIF_PPP_STATUS && id == NETIF_PPP_ERRORNONE) {
        // GOT_IP may replay a stale address before a reconnect finishes. Wait for PPP success.
        xEventGroupSetBits(events, automatic ? PPP_UP : LTE_READY);
    } else if (base == IP_EVENT && id == IP_EVENT_PPP_LOST_IP) {
        status_step("lost", -1);
        xEventGroupSetBits(events, PEER_CLOSED | PPP_STOPPED | PPP_FAILED);
    } else if (base == IOT_ETH_EVENT && id == IOT_ETH_EVENT_DISCONNECTED) {
        status_step("usb", -1);
    } else if (base == NETIF_PPP_STATUS) {
        if (id == NETIF_PPP_PHASE_INITIALIZE || id == NETIF_PPP_PHASE_ESTABLISH) {
            xEventGroupClearBits(events, PPP_STOPPED);
        }
        if (id == NETIF_PPP_PHASE_DEAD || id == NETIF_PPP_ERRORUSER) {
            xEventGroupSetBits(events, PPP_STOPPED);
        }
        if (id == NETIF_PPP_CONNECT_FAILED ||
            (id > 0 && id < NETIF_PP_PHASE_OFFSET && id != NETIF_PPP_ERRORUSER)) {
            status_step("ppp_error", -1);
            xEventGroupSetBits(events, PPP_FAILED);
        }
    }
}

static esp_netif_dns_info_t get_mobile_dns(esp_netif_t *wan)
{
    esp_netif_dns_info_t dns = {0};
    if (!wan || esp_netif_get_dns_info(wan, ESP_NETIF_DNS_MAIN, &dns) != ESP_OK ||
        !dns.ip.u_addr.ip4.addr) {
        dns.ip.type = ESP_IPADDR_TYPE_V4;
        dns.ip.u_addr.ip4.addr = ESP_IP4TOADDR(1, 1, 1, 1);
    }
    return dns;
}

static void start_wifi(const hotspot_config_t *cfg)
{
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    init.nvs_enable = false;
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));

    wifi_config_t wifi = {0};
    wifi.ap.ssid_len = strlen(cfg->ssid);
    memcpy(wifi.ap.ssid, cfg->ssid, wifi.ap.ssid_len);
    memcpy(wifi.ap.password, cfg->password, strlen(cfg->password));
    wifi.ap.ssid_hidden = 0;
    wifi.ap.authmode = WIFI_AUTH_WPA2_PSK;
    wifi.ap.channel = cfg->channel;
    wifi.ap.max_connection = cfg->clients;
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, link_event, NULL));
    ESP_ERROR_CHECK(esp_wifi_start());
    if (!wait_for(AP_READY, 10000)) {
        esp_restart();
    }
}

static esp_netif_t *start_hotspot(const hotspot_config_t *cfg)
{
    esp_netif_t *ap = esp_netif_create_default_wifi_ap();
    esp_netif_dns_info_t dns = get_mobile_dns(NULL);
    start_wifi(cfg);

    // Restart DHCP to advertise the mobile DNS server to Wi-Fi clients.
    uint8_t offer_dns = OFFER_DNS;
    ESP_ERROR_CHECK(esp_netif_dhcps_stop(ap));
    ESP_ERROR_CHECK(esp_netif_dhcps_option(ap, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER,
                                           &offer_dns, sizeof(offer_dns)));
    ESP_ERROR_CHECK(esp_netif_set_dns_info(ap, ESP_NETIF_DNS_MAIN, &dns));
    ESP_ERROR_CHECK(esp_netif_dhcps_start(ap));
    ESP_LOGI(TAG, "Wi-Fi ready. Waiting for mobile data.");
    return ap;
}

static bool read_settings(hotspot_config_t *cfg)
{
    unsigned char raw[CONFIG_LIMIT + 1];
    const esp_partition_t *part =
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, 0x40, "hotspot");
    return part && esp_partition_read(part, 0, raw, sizeof(raw)) == ESP_OK &&
           parse_config(raw, sizeof(raw), cfg);
}

// Only the modem task waits for a new PPP session. Wi-Fi and HTTP stay available.
static esp_err_t validate_connection(bool dialed)
{
    if (dialed) {
        EventBits_t bits = xEventGroupWaitBits(events, PPP_UP | PPP_FAILED | DETACHED, pdFALSE,
                                               pdFALSE, pdMS_TO_TICKS(35000));
        if ((bits & PPP_UP) && !(bits & (PPP_FAILED | DETACHED))) {
            if (!search_enabled()) {
                return ESP_OK;
            }
            status_step("checking", -1);
            esp_netif_t *wan = usbh_modem_get_netif();
            if (wan && esp_netif_set_default_netif(wan) == ESP_OK && check_internet() &&
                !(xEventGroupGetBits(events) & (PPP_FAILED | DETACHED))) {
                status_verified(remember_apn());
                return ESP_OK;
            }
        }
    }
    if (!search_enabled()) {
        return ESP_ERR_TIMEOUT;
    }
    return more_apns() ? ESP_ERR_NOT_FINISHED : ESP_FAIL;
}

static bool wait_for_shutdown(void)
{
    status_step("switching", -1);
    return wait_for(PPP_STOPPED, 16000);
}

static esp_err_t start_modem(const hotspot_config_t *cfg)
{
    xEventGroupSetBits(events, PPP_STOPPED);
    ESP_ERROR_CHECK(
        esp_event_handler_register(NETIF_PPP_STATUS, ESP_EVENT_ANY_ID, link_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_PPP_LOST_IP, link_event, NULL));
    ESP_ERROR_CHECK(
        esp_event_handler_register(IOT_ETH_EVENT, IOT_ETH_EVENT_DISCONNECTED, link_event, NULL));

    usbh_cdc_driver_config_t usb = {.task_stack_size = 4096,
                                    .task_priority = configMAX_PRIORITIES - 1,
                                    .task_coreid = 0,
                                    .skip_init_usb_host_driver = false};
    esp_err_t result = usbh_cdc_driver_install(&usb);
    if (result != ESP_OK) {
        return result;
    }
    automatic = !strcmp(cfg->apn, AUTOMATIC_APN);
    usbh_modem_config_t modem = {
        .select_apn = automatic ? choose_apn : NULL,
        .validate = automatic ? validate_connection : NULL,
        .wait_for_shutdown = wait_for_shutdown,
        .restore = restore_profile,
        .progress = modem_progress,
        .modem_id_list = devices,
        .at_tx_buffer_size = 512,
        .at_rx_buffer_size = 1024,
        .pdp = {.enable = !automatic && cfg->apn[0] != 0, .cid = 1, .type = "IP", .apn = cfg->apn}};
    return usbh_modem_install(&modem);
}

void app_main(void)
{
    bool storage_ready = nvs_flash_init() == ESP_OK;
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    events = xEventGroupCreate();
    ESP_ERROR_CHECK(events ? ESP_OK : ESP_ERR_NO_MEM);

    hotspot_config_t cfg;
    if (!read_settings(&cfg)) {
        // Signal a bad configuration without exposing an open network or a shared default key.
        ESP_LOGE(TAG, "Missing or invalid config.txt. Use USB to configure the hotspot.");
        cfg = (hotspot_config_t){.ssid = "Aiways-Setup-USB", .channel = 6, .clients = 1};
        snprintf(cfg.password, sizeof(cfg.password), "%08lx%08lx%08lx%08lx",
                 (unsigned long)esp_random(), (unsigned long)esp_random(),
                 (unsigned long)esp_random(), (unsigned long)esp_random());
        start_hotspot(&cfg);
        return;
    }

    esp_netif_t *ap = start_hotspot(&cfg);
    if (status_start(&cfg, storage_ready) == ESP_OK) {
        ESP_LOGI(TAG, "Status page ready at http://192.168.4.1/");
    } else {
        ESP_LOGE(TAG, "Could not start status page");
    }
    if (start_modem(&cfg) != ESP_OK) {
        status_step("driver", -1);
        ESP_LOGE(TAG, "Modem setup failed. Wi-Fi remains available.");
        return;
    }

    ESP_LOGI(TAG, "Waiting for A7670E USB and LTE. Check 4G ON, USB OFF and SIM PIN.");
    bool sharing = false;
    bool retry_allowed = false;
    while (true) {
        EventBits_t bits = xEventGroupWaitBits(events, LTE_READY | PEER_CLOSED, pdTRUE, pdFALSE,
                                               pdMS_TO_TICKS(180000));
        if (bits & PEER_CLOSED) {
            if (retry_allowed) {
                retry_allowed = false;
                ESP_LOGW(TAG, "LTE link lost, retrying modem only.");
                usbh_modem_peer_closed();
            }
        } else if (bits & LTE_READY) {
            retry_allowed = true;
            esp_netif_t *wan = usbh_modem_get_netif();
            esp_netif_dns_info_t dns = get_mobile_dns(wan);
            if (!wan || esp_netif_set_default_netif(wan) != ESP_OK ||
                esp_netif_set_dns_info(ap, ESP_NETIF_DNS_MAIN, &dns) != ESP_OK ||
                (!sharing && esp_netif_napt_enable(ap) != ESP_OK)) {
                status_step("routing", -1);
                continue;
            }
            sharing = true;
            status_step("online", -1);
            ESP_LOGI(TAG, "Hotspot ready. IPv4 forwarding and NAPT enabled.");
        } else if (!sharing) {
            ESP_LOGW(TAG, "No LTE address. Wi-Fi stays on.");
        }
    }
}
