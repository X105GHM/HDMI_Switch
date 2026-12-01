#pragma once

#include "hal/gpio_types.h"

namespace infrared::config 
{
    inline constexpr auto receiver = GPIO_NUM_8;
    inline constexpr auto transmitter = GPIO_NUM_6;
    inline constexpr unsigned carrier_hz = 38'000;
}
