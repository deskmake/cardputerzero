/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <cstdint>

namespace platform {

struct DeviceStatus {
    bool wifi_present{false};
    bool wifi_connected{false};
    int32_t wifi_strength_percent{-1};
    bool ethernet_present{false};
    bool ethernet_connected{false};
    bool battery_present{false};
    bool battery_charging{false};
    int32_t battery_percent{-1};
    int32_t battery_voltage_mv{-1};
    int32_t battery_current_ma{-1};
    int32_t battery_temp_c{-1};
    int32_t battery_cycle_count{-1};
    int32_t battery_health_percent{-1};
    int32_t cpu_temp_c{-1};
};

DeviceStatus read_device_status();

} // namespace platform
