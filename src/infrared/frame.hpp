#pragma once

#include <array>
#include <cstdint>
#include <span>
#include "hal/rmt_types.h"

namespace infrared
{
    struct Frame
    {
        std::array<std::uint16_t, 255> durations{};
        std::size_t count{};
        bool valid() const;
        bool decode(std::span<const rmt_symbol_word_t> symbols);
        using Playback = std::array<rmt_symbol_word_t, 128>;
        std::span<const rmt_symbol_word_t> encode(Playback &playback) const;
    };
}
