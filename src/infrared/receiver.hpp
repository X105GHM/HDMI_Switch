#pragma once

#include "esp_err.h"
#include "infrared/frame.hpp"

namespace infrared::receiver
{
    void start();
    esp_err_t capture(Frame &frame, unsigned timeout_ms);
}
