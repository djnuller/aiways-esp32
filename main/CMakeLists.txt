idf_component_register(SRCS "search.c" "carrier.c" "main.c" "config.c" "status.c" EMBED_TXTFILES "status.html" INCLUDE_DIRS "."
    REQUIRES mbedtls esp_app_format esp_http_server esp_driver_gpio esp_timer lwip esp_wifi esp_netif esp_event esp_partition nvs_flash iot_usbh_modem iot_usbh_cdc iot_eth modem_at usb cmake_utilities)
