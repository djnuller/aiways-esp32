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
#include "config.h"

#define LTE_READY BIT0
#define AP_READY BIT1
#define LTE_LOST BIT2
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

static void link_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_AP_START) {
        xEventGroupSetBits(events, AP_READY);
    } else if (base == IP_EVENT && id == IP_EVENT_PPP_GOT_IP) {
        xEventGroupClearBits(events, LTE_LOST);
        xEventGroupSetBits(events, LTE_READY);
    } else if ((base == IP_EVENT && id == IP_EVENT_PPP_LOST_IP) ||
               (base == IOT_ETH_EVENT && id == IOT_ETH_EVENT_DISCONNECTED)) {
        // USB removal can stop PPP without producing IP_EVENT_PPP_LOST_IP.
        xEventGroupClearBits(events, LTE_READY);
        xEventGroupSetBits(events, LTE_LOST);
    }
}

static esp_netif_dns_info_t get_mobile_dns(esp_netif_t *wan)
{
    esp_netif_dns_info_t dns = {0};
    if (esp_netif_get_dns_info(wan, ESP_NETIF_DNS_MAIN, &dns) != ESP_OK ||
        !dns.ip.u_addr.ip4.addr) {
        dns.ip.type = ESP_IPADDR_TYPE_V4;
        dns.ip.u_addr.ip4.addr = ESP_IP4TOADDR(1, 1, 1, 1);
    }
    return dns;
}

static void start_wifi(const hotspot_config_t *cfg)
{
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));

    wifi_config_t wifi = {0};
    wifi.ap.ssid_len = strlen(cfg->ssid);
    memcpy(wifi.ap.ssid, cfg->ssid, wifi.ap.ssid_len);
    memcpy(wifi.ap.password, cfg->password, strlen(cfg->password));
    wifi.ap.authmode = WIFI_AUTH_WPA2_PSK;
    wifi.ap.channel = cfg->channel;
    wifi.ap.max_connection = cfg->clients;
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_START, link_event, NULL));
    ESP_ERROR_CHECK(esp_wifi_start());
    if (!wait_for(AP_READY, 10000)) {
        esp_restart();
    }
}

static void start_hotspot(const hotspot_config_t *cfg)
{
    esp_netif_t *wan = usbh_modem_get_netif();
    esp_netif_t *ap = esp_netif_create_default_wifi_ap();
    ESP_ERROR_CHECK(esp_netif_set_default_netif(wan));
    esp_netif_dns_info_t dns = get_mobile_dns(wan);
    start_wifi(cfg);

    // Restart DHCP to advertise the mobile DNS server to Wi-Fi clients.
    uint8_t offer_dns = OFFER_DNS;
    ESP_ERROR_CHECK(esp_netif_dhcps_stop(ap));
    ESP_ERROR_CHECK(esp_netif_dhcps_option(ap, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER,
                                           &offer_dns, sizeof(offer_dns)));
    ESP_ERROR_CHECK(esp_netif_set_dns_info(ap, ESP_NETIF_DNS_MAIN, &dns));
    ESP_ERROR_CHECK(esp_netif_dhcps_start(ap));
    ESP_ERROR_CHECK(esp_netif_napt_enable(ap));
    ESP_LOGI(TAG, "Hotspot ready. IPv4 forwarding and NAPT enabled.");
}

static bool read_settings(hotspot_config_t *cfg)
{
    unsigned char raw[CONFIG_LIMIT + 1];
    const esp_partition_t *part =
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, 0x40, "hotspot");
    return part && esp_partition_read(part, 0, raw, sizeof(raw)) == ESP_OK &&
           parse_config(raw, sizeof(raw), cfg);
}

static void start_modem(const hotspot_config_t *cfg)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    events = xEventGroupCreate();
    ESP_ERROR_CHECK(events ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_PPP_GOT_IP, link_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_PPP_LOST_IP, link_event, NULL));
    ESP_ERROR_CHECK(
        esp_event_handler_register(IOT_ETH_EVENT, IOT_ETH_EVENT_DISCONNECTED, link_event, NULL));

    usbh_cdc_driver_config_t usb = {.task_stack_size = 4096,
                                    .task_priority = configMAX_PRIORITIES - 1,
                                    .task_coreid = 0,
                                    .skip_init_usb_host_driver = false};
    ESP_ERROR_CHECK(usbh_cdc_driver_install(&usb));
    usbh_modem_config_t modem = {
        .modem_id_list = devices,
        .at_tx_buffer_size = 512,
        .at_rx_buffer_size = 1024,
        .pdp = {.enable = cfg->apn[0] != 0, .cid = 1, .type = "IP", .apn = cfg->apn}};
    ESP_ERROR_CHECK(usbh_modem_install(&modem));
}

void app_main(void)
{
    hotspot_config_t cfg;
    if (!read_settings(&cfg)) {
        ESP_LOGE(TAG, "Missing or invalid config.txt at 0x300000. Wi-Fi disabled.");
        return;
    }

    start_modem(&cfg);
    ESP_LOGI(TAG, "Waiting for A7670E USB and LTE. Check 4G ON, USB OFF and SIM PIN.");
    if (!wait_for(LTE_READY, 180000)) {
        ESP_LOGW(TAG, "No LTE address after 3 minutes, retrying.");
        esp_restart();
    }

    start_hotspot(&cfg);
    xEventGroupWaitBits(events, LTE_LOST, pdFALSE, pdTRUE, portMAX_DELAY);
    ESP_LOGW(TAG, "LTE link lost, restarting in 5 s.");
    vTaskDelay(pdMS_TO_TICKS(5000));
    esp_restart();
}
