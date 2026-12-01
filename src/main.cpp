#include "infrared/remote.hpp"
#include "network/wifi.hpp"
#include "web/server.hpp"
#include "nvs_flash.h"

extern "C" void app_main()
{
    ESP_ERROR_CHECK(nvs_flash_init());
    infrared::start();
    network::start();
    web::start();
}
