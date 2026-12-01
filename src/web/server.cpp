#include "web/server.hpp"
#include "infrared/remote.hpp"

#include <cstdio>
#include "esp_http_server.h"

namespace web
{
    namespace
    {
        esp_err_t status(httpd_req_t *request)
        {
            const auto state = infrared::status();
            const auto boolean = [](bool value)
            { return value ? "true" : "false"; };
            char json[384];
            std::snprintf(json, sizeof(json), R"({"pc":%s,"fireTv":%s,"busy":%s,"message":"%s"})", boolean(state.learned[0]), boolean(state.learned[1]), boolean(state.busy), state.message);
            httpd_resp_set_hdr(request, "Cache-Control", "no-store");
            httpd_resp_set_type(request, "application/json");
            return httpd_resp_sendstr(request, json);
        }

        using infrared::Action;
        using infrared::Input;
        template <Action action, Input input>
        esp_err_t command(httpd_req_t *request)
        {
            const auto result = infrared::submit(action, input);
            httpd_resp_set_type(request, "text/plain; charset=utf-8");
            if (result == infrared::Result::accepted)
            {
                httpd_resp_set_status(request, "202 Accepted");
                return httpd_resp_sendstr(request, "Angenommen");
            }
            httpd_resp_set_status(request, "409 Conflict");
            return httpd_resp_sendstr(request, result == infrared::Result::busy ? "IR beschäftigt." : "Bitte zuerst einlernen.");
        }
    }

    void start()
    {
        httpd_config_t config = HTTPD_DEFAULT_CONFIG();
        httpd_handle_t server{};
        ESP_ERROR_CHECK(httpd_start(&server, &config));
        const httpd_uri_t routes[]{
            {"/api/status", HTTP_GET, status},
            {"/api/ir/scan", HTTP_POST, command<Action::scan, Input::pc>},
            {"/api/pc/learn", HTTP_POST, command<Action::learn, Input::pc>},
            {"/api/pc/send", HTTP_POST, command<Action::send, Input::pc>},
            {"/api/fire-tv/learn", HTTP_POST, command<Action::learn, Input::fire_tv>},
            {"/api/fire-tv/send", HTTP_POST, command<Action::send, Input::fire_tv>},
        };
        for (const auto &route : routes)
            ESP_ERROR_CHECK(httpd_register_uri_handler(server, &route));
    }
}
