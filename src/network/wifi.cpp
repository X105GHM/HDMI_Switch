#include "network/wifi.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_wifi.h"

#if __has_include("wifisecrets.hpp")
#include "wifisecrets.hpp"
#elif __has_include("wifi_local.hpp")
#include "wifi_local.hpp"
#else
namespace wifi_local
{
    constexpr std::string_view ssid{}, password{};
}
#endif

namespace network
{
    namespace
    {
        constexpr char tag[] = "wifi";
        // ESP-IDF uses quarter-dBm units. This board connected reliably at 8.5 dBm. 1/4 dB
        constexpr std::int8_t station_tx_power = 34;

        void on_event(void *, esp_event_base_t base, int32_t id, void *data)
        {
            if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP)
            {
                const auto *event = static_cast<ip_event_got_ip_t *>(data);
                ESP_LOGI(tag, "HTTP-Status: http://" IPSTR "/api/status", IP2STR(&event->ip_info.ip));
            }
            else if (base == WIFI_EVENT && (id == WIFI_EVENT_STA_START || id == WIFI_EVENT_STA_DISCONNECTED))
            {
                if (id == WIFI_EVENT_STA_START)
                {
                    ESP_ERROR_CHECK(esp_wifi_set_max_tx_power(station_tx_power));
                }
                else
                {
                    const auto *event = static_cast<wifi_event_sta_disconnected_t *>(data);
                    ESP_LOGW(tag, "WLAN getrennt (Grund %u), verbinde erneut", event->reason);
                }
                ESP_ERROR_CHECK_WITHOUT_ABORT(esp_wifi_connect());
            }
        }

        void start_station()
        {
            auto *netif = esp_netif_create_default_wifi_sta();
            ESP_ERROR_CHECK(netif ? ESP_OK : ESP_ERR_NO_MEM);
            ESP_ERROR_CHECK(esp_netif_set_hostname(netif, "hdmi-switch"));
            ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, nullptr));
            ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, nullptr));
            wifi_config_t config{};
            static_assert(wifi_local::ssid.size() <= sizeof(config.sta.ssid));
            static_assert(wifi_local::password.size() <= sizeof(config.sta.password));
            if constexpr (!wifi_local::ssid.empty())
                std::memcpy(config.sta.ssid, wifi_local::ssid.data(), wifi_local::ssid.size());
            if constexpr (!wifi_local::password.empty())
                std::memcpy(config.sta.password, wifi_local::password.data(), wifi_local::password.size());
            ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
            ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &config));
            ESP_ERROR_CHECK(esp_wifi_start());
        }

        void start_access_point()
        {
            auto *netif = esp_netif_create_default_wifi_ap();
            ESP_ERROR_CHECK(netif ? ESP_OK : ESP_ERR_NO_MEM);
            ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
            std::uint8_t mac[6]{};
            ESP_ERROR_CHECK(esp_wifi_get_mac(WIFI_IF_AP, mac));
            wifi_config_t config{};
            auto *ssid = reinterpret_cast<char *>(config.ap.ssid);
            auto *password = reinterpret_cast<char *>(config.ap.password);
            std::snprintf(ssid, sizeof(config.ap.ssid), "HDMI-Switch-%02X%02X", mac[4], mac[5]);
            std::snprintf(password, sizeof(config.ap.password), "%08lx%08lx", static_cast<unsigned long>(esp_random()), static_cast<unsigned long>(esp_random()));
            config.ap.channel = 1;
            config.ap.authmode = WIFI_AUTH_WPA2_PSK;
            config.ap.max_connection = 4;
            ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &config));
            ESP_ERROR_CHECK(esp_wifi_start());
            esp_netif_ip_info_t info{};
            ESP_ERROR_CHECK(esp_netif_get_ip_info(netif, &info));
            ESP_LOGI(tag, "WLAN: %s  Passwort: %s  HTTP-Status: http://" IPSTR "/api/status", ssid, password, IP2STR(&info.ip));
        }
    }

    void start()
    {
        ESP_ERROR_CHECK(esp_netif_init());
        ESP_ERROR_CHECK(esp_event_loop_create_default());
        const wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
        ESP_ERROR_CHECK(esp_wifi_init(&init));
        ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
        if constexpr (wifi_local::ssid.empty())
            start_access_point();
        else
            start_station();
    }
}
