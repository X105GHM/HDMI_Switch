idf_component_register(
    SRCS "main.cpp" "infrared/frame.cpp" "infrared/receiver.cpp" "infrared/remote.cpp" "network/wifi.cpp" "web/server.cpp"
    INCLUDE_DIRS "." "../include"
    PRIV_REQUIRES esp_driver_gpio esp_driver_rmt esp_wifi esp_netif esp_event esp_http_server nvs_flash esp_timer
)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_23)
