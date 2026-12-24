/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <cstdint>

namespace platform {

enum class PowerMode : int {
    Ac = 0,
    Bat = 1,
    Min = 2,
    Auto = 3,
};

enum class PowerSource : int {
    Unknown = 0,
    Ac = 1,
    Battery = 2,
};

struct PowerStatus {
    PowerMode mode{PowerMode::Ac};
    char governor[20]{};
    int32_t cpu_freq_khz{-1};
    int wifi_ps{-1}; // -1 unknown, 0 off, 1 on
    PowerSource source{PowerSource::Unknown};
    bool screen_on{true};
    bool ok{false};
    char applied[8]{}; // last applied profile ("ac"/"bat") from /etc/zero-power-last
};

// Cheap sysfs-only reads; no popen.
PowerStatus read_power_status();

// Reads WiFi power-save state via `iw` (no sudo needed for reading).
void read_wifi_ps(PowerStatus& status);

// Reads HDMI display power state via vcgencmd.
void read_screen_state(PowerStatus& status);

// Applies a CPU/WiFi power profile through /usr/local/bin/zero-power.
bool apply_power_mode(PowerMode mode);

// Toggles WiFi power save through /usr/local/bin/zero-power.
bool set_wifi_power_save(bool on);

// Toggles screen power through /usr/local/bin/zero-power.
bool set_screen_power(bool on);

// Reads/sets the backlight brightness (0-100).
int  read_brightness();
bool set_brightness(int percent);

const char* power_mode_name(PowerMode mode);

} // namespace platform