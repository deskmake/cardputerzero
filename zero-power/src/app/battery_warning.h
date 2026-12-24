/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

namespace app {

// Tracks which low-battery threshold has already been announced while discharging.
// stage: 0 = none, 1 = 20% announced, 2 = 10% announced.
struct BatteryWarnState {
    int stage{0};
};

// Returns the threshold to announce now (20 or 10), or 0 when nothing to say.
inline int battery_warn_update(int percent, bool charging, BatteryWarnState& state) {
    if (percent < 0) {
        return 0;
    }
    if (charging || percent > 25) {
        state.stage = 0;
        return 0;
    }
    if (state.stage < 2 && percent <= 10) {
        state.stage = 2;
        return 10;
    }
    if (state.stage < 1 && percent <= 20) {
        state.stage = 1;
        return 20;
    }
    return 0;
}

} // namespace app
