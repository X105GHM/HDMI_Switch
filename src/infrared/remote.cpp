#include "infrared/remote.hpp"
#include "infrared/config.hpp"
#include "infrared/codes.hpp"
#include "infrared/frame.hpp"

#include <algorithm>
#include <mutex>
#include <span>
#include "infrared/receiver.hpp"
#include "driver/rmt_tx.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs.h"

namespace infrared
{
    namespace
    {
        constexpr char tag[] = "infrared";
        constexpr std::array keys{"pc_v1", "fire_tv_v1"};
        constexpr auto index(Input input) { return static_cast<std::size_t>(input); }

        struct Job
        {
            Action action;
            Input input;
        };

        QueueHandle_t jobs;
        rmt_channel_handle_t tx;
        rmt_encoder_handle_t encoder;
        nvs_handle_t storage;
        std::array<Frame, 2> frames{codes::pc, codes::fire_tv};
        Frame::Playback playback;
        Status state;
        std::mutex state_mutex;

        esp_err_t learn(Input input)
        {
            Frame candidate;
            ESP_RETURN_ON_ERROR(receiver::capture(candidate, 12'000), tag, "IR capture");
            const auto i = index(input);
            ESP_RETURN_ON_ERROR(nvs_set_blob(storage, keys[i], candidate.durations.data(), candidate.count * sizeof(std::uint16_t)), tag, "NVS write");
            ESP_RETURN_ON_ERROR(nvs_commit(storage), tag, "NVS commit");
            frames[i] = candidate;
            return ESP_OK;
        }

        esp_err_t send(Input input)
        {
            const auto symbols = frames[index(input)].encode(playback);
            if (symbols.empty())
                return ESP_ERR_INVALID_STATE;
            const rmt_transmit_config_t config{};
            ESP_RETURN_ON_ERROR(rmt_transmit(tx, encoder, symbols.data(), symbols.size_bytes(), &config), tag, "TX start");
            return rmt_tx_wait_all_done(tx, -1);
        }

        void worker(void *)
        {
            Job job;
            while (xQueueReceive(jobs, &job, portMAX_DELAY) == pdTRUE)
            {
                const bool learning = job.action == Action::learn;
                Frame scanned;
                const auto result = job.action == Action::scan
                    ? receiver::capture(scanned, 30'000)
                    : learning ? learn(job.input) : send(job.input);
                std::lock_guard lock(state_mutex);
                state.busy = false;
                if (result == ESP_OK)
                {
                    if (learning) state.learned[index(job.input)] = true;
                    state.message = job.action == Action::scan ? "IR-Pulszug erfasst. Pulszeiten im seriellen Monitor." : learning ? "Taste gespeichert." : "IR-Befehl gesendet.";
                }
                else
                {
                    ESP_LOGW(tag, "%s", esp_err_to_name(result));
                    if (result == ESP_ERR_TIMEOUT)
                        state.message = "Kein IR-Pulszug erkannt. Empfängeranschluss und Fernbedienung prüfen.";
                    else if (result == ESP_ERR_INVALID_RESPONSE)
                        state.message = "IR-Pulse empfangen, aber kein gültiger Tastencode. Taste erneut kurz drücken.";
                    else
                        state.message = "Fehler. Details im seriellen Monitor.";
                }
            }
        }
    }

    void start()
    {
        jobs = xQueueCreate(1, sizeof(Job));
        ESP_ERROR_CHECK(jobs ? ESP_OK : ESP_ERR_NO_MEM);
        ESP_ERROR_CHECK(nvs_open("hdmi_ir", NVS_READWRITE, &storage));
        for (std::size_t i = 0; i < frames.size(); ++i)
        {
            state.learned[i] = true;
            Frame saved;
            auto bytes = sizeof(saved.durations);
            auto err = nvs_get_blob(storage, keys[i], saved.durations.data(), &bytes);
            if (err == ESP_ERR_NVS_NOT_FOUND)
                continue;
            saved.count = bytes / sizeof(std::uint16_t);
            if (err == ESP_OK && bytes % 2 == 0 && saved.valid())
                frames[i] = saved;
            else
                ESP_LOGW(tag, "Ungültiger Speicherinhalt für %s", keys[i]);
        }
        receiver::start();
        rmt_tx_channel_config_t out{};
        out.gpio_num = config::transmitter;
        out.clk_src = RMT_CLK_SRC_DEFAULT;
        out.resolution_hz = 1'000'000;
        out.mem_block_symbols = 48;
        out.trans_queue_depth = 1;
        ESP_ERROR_CHECK(rmt_new_tx_channel(&out, &tx));
        const rmt_carrier_config_t carrier{.frequency_hz = config::carrier_hz, .duty_cycle = 0.33f};
        ESP_ERROR_CHECK(rmt_apply_carrier(tx, &carrier));
        const rmt_copy_encoder_config_t copy{};
        ESP_ERROR_CHECK(rmt_new_copy_encoder(&copy, &encoder));
        ESP_ERROR_CHECK(rmt_enable(tx));
        ESP_ERROR_CHECK(xTaskCreatePinnedToCore(worker, "ir_worker", 4096, nullptr, 5, nullptr, xPortGetCoreID()) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    }

    Result submit(Action action, Input input)
    {
        std::lock_guard lock(state_mutex);
        if (state.busy)
            return Result::busy;
        if (action == Action::send && !state.learned[index(input)])
            return Result::missing;
        const Job job{action, input};
        if (xQueueSend(jobs, &job, 0) != pdTRUE)
            return Result::busy;
        state.busy = true;
        state.message = action == Action::scan ? "IR-Scan aktiv. Jetzt Fernbedienung dr?cken." : action == Action::send ? "Sende …" : input == Input::pc ? "Jetzt Taste 1 der UGREEN-Fernbedienung kurz drücken."
                                                                                : "Jetzt Taste 3 der UGREEN-Fernbedienung kurz drücken.";
        return Result::accepted;
    }

    Status status()
    {
        std::lock_guard lock(state_mutex);
        return state;
    }
}
