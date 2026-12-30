idf_component_register(SRCS "main.c" "config.c" INCLUDE_DIRS "."
    REQUIRES lwip esp_wifi esp_netif esp_event esp_partition nvs_flash iot_usbh_modem iot_usbh_cdc iot_eth modem_at usb cmake_utilities)
