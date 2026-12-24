/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <string>

namespace app {

struct ApplicationConfig {
    bool dark_mode = false;
    int  dim_after_sec = 10;     // idle seconds before dimming; 0 = off
    int  dim_brightness = 20;    // backlight percent while dimmed
    int  screen_off_sec = 30;    // idle seconds before screen off; 0 = off
    bool keep_on_charging = false; // keep screen on while charging (no idle dim/off)
};

bool load_application_config(const std::string& path,
                             ApplicationConfig& config,
                             std::string& error);
bool save_application_config(const std::string& path,
                             const ApplicationConfig& config,
                             std::string& error);

} // namespace app
