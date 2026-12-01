#pragma once

#include "infrared/frame.hpp"

namespace infrared::codes
{
    // Captured twice per key from the UGREEN remote on GPIO8.
    // NEC bytes in transmission order: address, inverted address, command, inverted command.
    inline constexpr std::array<std::uint8_t, 4> pc_bytes{0x80, 0x7f, 0x06, 0xf9};
    inline constexpr std::array<std::uint8_t, 4> fire_tv_bytes{0x80, 0x7f, 0x02, 0xfd};

    constexpr Frame nec(const std::array<std::uint8_t, 4> &bytes)
    {
        Frame frame{};
        frame.durations[frame.count++] = 9000;
        frame.durations[frame.count++] = 4500;
        for (auto byte : bytes)
        {
            for (unsigned bit = 0; bit < 8; ++bit)
            {
                frame.durations[frame.count++] = 560;
                frame.durations[frame.count++] = (byte & (1U << bit)) ? 1690 : 560;
            }
        }
        frame.durations[frame.count++] = 560;
        return frame;
    }

    inline constexpr auto pc = nec(pc_bytes);
    inline constexpr auto fire_tv = nec(fire_tv_bytes);
}
