set(APP "${REPO_ROOT}/main")
idf_component_register(SRCS "${APP}/search.c" "${APP}/carrier.c" "${APP}/main.c" "${APP}/config.c" "${APP}/status.c" sim.c EMBED_TXTFILES "${APP}/status.html" INCLUDE_DIRS "${APP}"
    REQUIRES mbedtls esp_app_format esp_http_server esp_driver_gpio esp_timer lwip esp_wifi esp_netif esp_event esp_partition nvs_flash iot_usbh_modem iot_usbh_cdc iot_eth modem_at usb cmake_utilities esp_driver_uart)
foreach(symbol usbh_cdc_driver_install usbh_cdc_register_dev_event_cb usbh_cdc_port_open
               usbh_cdc_read_bytes usbh_cdc_write_bytes usbh_cdc_get_rx_buffer_size
               esp_netif_create_default_wifi_ap esp_wifi_init esp_wifi_set_storage
               esp_wifi_set_mode esp_wifi_set_config esp_wifi_start boot_pressed)
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=${symbol}")
endforeach()
