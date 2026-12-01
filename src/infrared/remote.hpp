#pragma once

#include <array>
#include <cstdint>

namespace infrared
{
    enum class Input : std::uint8_t
    {
        pc,
        fire_tv
    };
    enum class Action
    {
        learn,
        send,
        scan
    };
    enum class Result
    {
        accepted,
        busy,
        missing
    };
    struct Status
    {
        std::array<bool, 2> learned{};
        bool busy{};
        const char *message{"Bereit."};
    };
    void start();
    Result submit(Action action, Input input);
    Status status();
}
