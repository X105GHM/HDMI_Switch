#include "infrared/receiver.hpp"
#include "infrared/config.hpp"

#include <cstdio>
#include <atomic>
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

namespace infrared::receiver
{
    namespace
    {
        struct Edge
        {
            std::int64_t time;
            int level;
        };
        QueueHandle_t edges;
        std::atomic_bool overflow;
        static_assert(std::atomic_bool::is_always_lock_free);

        void on_edge(void *)
        {
            const Edge edge{esp_timer_get_time(), gpio_get_level(config::receiver)};
            BaseType_t wake = pdFALSE;
            if (xQueueSendFromISR(edges, &edge, &wake) != pdTRUE)
                overflow.store(true, std::memory_order_relaxed);
            if (wake)
                portYIELD_FROM_ISR();
        }

        void print_frame(const Frame &frame)
        {
            ESP_LOGI("receiver", "GPIO%d: %u durations, valid=%d", static_cast<int>(config::receiver), static_cast<unsigned>(frame.count), frame.valid());
            for (std::size_t offset = 0; offset < frame.count; offset += 16)
            {
                char line[160]{};
                std::size_t used = 0;
                for (auto i = offset; i < frame.count && i < offset + 16; ++i)
                    used += std::snprintf(line + used, sizeof(line) - used, "%c%u ", i % 2 == 0 ? '+' : '-', frame.durations[i]);
                ESP_LOGI("receiver", "%s", line);
            }
        }
    }

    void start()
    {
        edges = xQueueCreate(512, sizeof(Edge));
        ESP_ERROR_CHECK(edges ? ESP_OK : ESP_ERR_NO_MEM);
        gpio_config_t input{};
        input.pin_bit_mask = 1ULL << config::receiver;
        input.mode = GPIO_MODE_INPUT;
        input.pull_up_en = GPIO_PULLUP_ENABLE;
        input.intr_type = GPIO_INTR_ANYEDGE;
        ESP_ERROR_CHECK(gpio_config(&input));
        ESP_ERROR_CHECK(gpio_intr_disable(config::receiver));
        const auto result = gpio_install_isr_service(0);
        ESP_ERROR_CHECK(result == ESP_ERR_INVALID_STATE ? ESP_OK : result);
        ESP_ERROR_CHECK(gpio_isr_handler_add(config::receiver, on_edge, nullptr));
        ESP_ERROR_CHECK(gpio_intr_disable(config::receiver));
    }

    esp_err_t capture(Frame &frame, unsigned timeout_ms)
    {
        xQueueReset(edges);
        overflow = false;
        frame.count = 0;
        bool recording = false;
        Edge previous{};
        unsigned edge_count = 0;
        const auto deadline = esp_timer_get_time() + timeout_ms * 1000LL;
        ESP_LOGI("receiver", "Listening on GPIO%d for %u ms, idle=%d", static_cast<int>(config::receiver), timeout_ms, gpio_get_level(config::receiver));
        ESP_ERROR_CHECK(gpio_intr_enable(config::receiver));
        esp_err_t result = ESP_ERR_TIMEOUT;
        while (esp_timer_get_time() < deadline)
        {
            Edge edge;
            if (xQueueReceive(edges, &edge, 1) == pdTRUE)
            {
                ++edge_count;
                if (!recording)
                {
                    if (edge.level != 0)
                        continue;
                    previous = edge;
                    recording = true;
                    continue;
                }
                const auto duration = edge.time - previous.time;
                if (previous.level == 1 && duration >= 12'000)
                {
                    if (frame.valid())
                    {
                        result = ESP_OK;
                        break;
                    }
                    frame.count = 0;
                    recording = edge.level == 0;
                    previous = edge;
                    continue;
                }
                if (edge.level == previous.level || duration <= 0 || duration >= 12'000 || frame.count == frame.durations.size())
                {
                    result = ESP_ERR_INVALID_RESPONSE;
                    break;
                }
                frame.durations[frame.count++] = static_cast<std::uint16_t>(duration);
                previous = edge;
            }
            else if (recording && previous.level == 1 &&
                     esp_timer_get_time() - previous.time >= 12'000)
            {
                if (frame.valid())
                {
                    result = ESP_OK;
                    break;
                }
                frame.count = 0;
                recording = false;
            }
        }
        ESP_ERROR_CHECK(gpio_intr_disable(config::receiver));
        const bool lost_edges = overflow.load(std::memory_order_relaxed);
        if (lost_edges)
            result = ESP_ERR_INVALID_RESPONSE;
        if (result == ESP_ERR_TIMEOUT && edge_count)
            result = ESP_ERR_INVALID_RESPONSE;
        ESP_LOGI("receiver", "Edges=%u overflow=%d result=%s", edge_count, lost_edges, esp_err_to_name(result));
        print_frame(frame);
        return result;
    }
}
