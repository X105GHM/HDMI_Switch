#include "infrared/frame.hpp"
#include <algorithm>

namespace infrared
{
    bool Frame::valid() const
    {
        return count >= 11 && count <= durations.size() && count % 2 == 1 && std::ranges::all_of(std::span(durations).first(count),
        [](auto us) { return us > 0 && us < 12'000; });
    }

    bool Frame::decode(std::span<const rmt_symbol_word_t> symbols)
    {
        count = 0;
        const auto finish = [this]
        {
            // The RX end marker can follow a recorded idle space.
            if (count && count % 2 == 0)
                --count;
            return valid();
        };
        for (auto symbol : symbols)
        {
            for (bool second : {false, true})
            {
                const auto length = second ? symbol.duration1 : symbol.duration0;
                const bool mark = second ? symbol.level1 : symbol.level0;
                if (!length)
                    return finish();
                if (!mark && count == 0)
                    continue;
                if (!mark && length >= 12'000)
                    return finish();
                if (count == durations.size() || mark != (count % 2 == 0))
                    return false;
                durations[count++] = length;
            }
        }
        return finish();
    }

    std::span<const rmt_symbol_word_t> Frame::encode(Playback &playback) const
    {
        if (!valid())
            return {};
        for (std::size_t i = 0; i < count; i += 2)
        {
            auto &symbol = playback[i / 2];
            symbol.level0 = 1;
            symbol.duration0 = durations[i];
            symbol.level1 = 0;
            symbol.duration1 = i + 1 < count ? durations[i + 1] : 1;
        }
        return std::span(playback).first((count + 1) / 2);
    }
}
