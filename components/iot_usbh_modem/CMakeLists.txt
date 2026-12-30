# Modified for Aiways: declare registry dependencies explicitly for an offline component build.

idf_component_register(SRC_DIRS "src"
                    INCLUDE_DIRS "include"
                    PRIV_INCLUDE_DIRS "private_include"
                    REQUIRES driver iot_usbh_cdc iot_eth modem_at
                    PRIV_REQUIRES esp_event)

include(package_manager)
cu_pkg_define_version(${CMAKE_CURRENT_LIST_DIR})
