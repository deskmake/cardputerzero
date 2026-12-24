/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "power_service.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#ifndef APP_ZERO_POWER_MODE_FILE
#define APP_ZERO_POWER_MODE_FILE "/etc/zero-power-mode"
#endif

#ifndef APP_ZERO_POWER_CLI
#define APP_ZERO_POWER_CLI "/usr/local/bin/zero-power"
#endif

#ifndef APP_ZERO_POWER_LAST_FILE
#define APP_ZERO_POWER_LAST_FILE "/etc/zero-power-last"
#endif

#ifndef APP_CPU_FREQ_ROOT
#define APP_CPU_FREQ_ROOT "/sys/devices/system/cpu/cpu0/cpufreq"
#endif

#ifndef APP_NETWORK_CLASS_ROOT
#define APP_NETWORK_CLASS_ROOT "/sys/class/net"
#endif

#ifndef APP_POWER_SUPPLY_ROOT
#define APP_POWER_SUPPLY_ROOT "/sys/class/power_supply"
#endif

namespace platform {
namespace {

std::string trim(std::string value) {
    const auto not_space = [](unsigned char ch) { return std::isspace(ch) == 0; };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(), value.end());
    return value;
}

bool read_text_file(const std::filesystem::path& path, std::string& value) {
    std::ifstream file(path);
    if (!file) {
        return false;
    }
    std::getline(file, value);
    value = trim(value);
    return true;
}

int32_t read_int_file(const std::filesystem::path& path, int32_t fallback = -1) {
    std::ifstream file(path);
    int32_t value = fallback;
    return file >> value ? value : fallback;
}

std::string run_command(const std::string& command) {
    std::string output;
    FILE* pipe = popen(command.c_str(), "r");
    if (!pipe) {
        return output;
    }
    char buffer[256];
    while (std::fgets(buffer, sizeof(buffer), pipe)) {
        output += buffer;
    }
    pclose(pipe);
    return output;
}

std::string find_wireless_interface() {
    const std::filesystem::path root(APP_NETWORK_CLASS_ROOT);
    std::error_code ec;
    if (!std::filesystem::exists(root, ec)) {
        return {};
    }
    for (const auto& entry : std::filesystem::directory_iterator(root, ec)) {
        if (ec) {
            return {};
        }
        if (std::filesystem::exists(entry.path() / "wireless", ec)) {
            return entry.path().filename().string();
        }
    }
    return {};
}

void read_mode(PowerStatus& status) {
    std::string mode;
    if (!read_text_file(APP_ZERO_POWER_MODE_FILE, mode)) {
        status.mode = PowerMode::Ac;
        return;
    }
    std::transform(mode.begin(), mode.end(), mode.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    if (mode == "bat") {
        status.mode = PowerMode::Bat;
    }
    else if (mode == "min") {
        status.mode = PowerMode::Min;
    }
    else if (mode == "auto") {
        status.mode = PowerMode::Auto;
    }
    else {
        status.mode = PowerMode::Ac;
    }
}

void read_applied(PowerStatus& status) {
    std::string last;
    if (!read_text_file(APP_ZERO_POWER_LAST_FILE, last) || last.empty()) {
        return;
    }
    std::transform(last.begin(), last.end(), last.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    std::snprintf(status.applied, sizeof(status.applied), "%s", last.c_str());
}

void read_cpu(PowerStatus& status) {
    const std::filesystem::path root(APP_CPU_FREQ_ROOT);
    std::string governor;
    if (read_text_file(root / "scaling_governor", governor) && !governor.empty()) {
        std::snprintf(status.governor, sizeof(status.governor), "%s", governor.c_str());
        status.ok = true;
    }
    status.cpu_freq_khz = read_int_file(root / "scaling_cur_freq");
}

void read_source(PowerStatus& status) {
    const std::filesystem::path root(APP_POWER_SUPPLY_ROOT);
    std::error_code ec;
    if (!std::filesystem::exists(root, ec)) {
        return;
    }

    bool battery_present = false;
    bool discharging = false;
    for (const auto& entry : std::filesystem::directory_iterator(root, ec)) {
        if (ec) {
            return;
        }
        std::string type;
        if (!read_text_file(entry.path() / "type", type) || type != "Battery") {
            continue;
        }
        battery_present = true;

        std::string battery_state;
        if (read_text_file(entry.path() / "status", battery_state) &&
            battery_state.find("Discharging") != std::string::npos) {
            discharging = true;
        }
        if (read_int_file(entry.path() / "current_now", 0) < 0) {
            discharging = true;
        }
        const int32_t time_to_empty = read_int_file(entry.path() / "time_to_empty_now", -1);
        if (time_to_empty > 0 && time_to_empty < 60000) {
            discharging = true;
        }
        break;
    }

    if (!battery_present) {
        status.source = PowerSource::Unknown;
    }
    else {
        status.source = discharging ? PowerSource::Battery : PowerSource::Ac;
    }
}

} // namespace

const char* power_mode_name(PowerMode mode) {
    switch (mode) {
        case PowerMode::Bat:
            return "BAT";
        case PowerMode::Min:
            return "MIN";
        case PowerMode::Auto:
            return "AUTO";
        case PowerMode::Ac:
        default:
            return "AC";
    }
}

#if USE_DESKTOP

PowerStatus read_power_status() {
    PowerStatus status;
    status.mode = PowerMode::Ac;
    std::snprintf(status.governor, sizeof(status.governor), "schedutil");
    std::snprintf(status.applied, sizeof(status.applied), "ac");
    status.cpu_freq_khz = 1000000;
    status.wifi_ps = 1;
    status.source = PowerSource::Battery;
    status.screen_on = true;
    status.ok = true;
    return status;
}

void read_wifi_ps(PowerStatus& status) {
    status.wifi_ps = 1;
}

void read_screen_state(PowerStatus& status) {
    status.screen_on = true;
}

bool apply_power_mode(PowerMode) {
    return true;
}

bool set_wifi_power_save(bool) {
    return true;
}

bool set_screen_power(bool) {
    return true;
}

int read_brightness() {
    return 50;
}

bool set_brightness(int) {
    return true;
}

#else // !USE_DESKTOP

PowerStatus read_power_status() {
    PowerStatus status;
    read_mode(status);
    read_applied(status);
    read_cpu(status);
    read_source(status);
    return status;
}

void read_wifi_ps(PowerStatus& status) {
    status.wifi_ps = -1;
    const std::string interface_name = find_wireless_interface();
    if (interface_name.empty()) {
        return;
    }

    std::error_code ec;
    const std::filesystem::path sbin_iw("/usr/sbin/iw");
    const std::string iw = std::filesystem::exists(sbin_iw, ec) ? sbin_iw.string() : "iw";
    const std::string output =
        run_command(iw + " dev " + interface_name + " get power_save 2>/dev/null");
    if (output.find("Power save: on") != std::string::npos) {
        status.wifi_ps = 1;
    }
    else if (output.find("Power save: off") != std::string::npos) {
        status.wifi_ps = 0;
    }
}

void read_screen_state(PowerStatus& status) {
    // vcgencmd display_power reports 1 even when the backlight is off on this
    // device, so use the backlight brightness (0 = off) as the source of truth.
    const int32_t brightness = read_int_file("/sys/class/backlight/backlight/brightness", -1);
    if (brightness >= 0) {
        status.screen_on = brightness > 0;
        return;
    }
    const std::string output = run_command("vcgencmd display_power 2>/dev/null");
    if (output.find("display_power=1") != std::string::npos) {
        status.screen_on = true;
    }
    else if (output.find("display_power=0") != std::string::npos) {
        status.screen_on = false;
    }
}

bool apply_power_mode(PowerMode mode) {
    const char* argument = "ac";
    switch (mode) {
        case PowerMode::Bat:
            argument = "bat";
            break;
        case PowerMode::Min:
            argument = "min";
            break;
        case PowerMode::Auto:
            argument = "auto";
            break;
        case PowerMode::Ac:
        default:
            argument = "ac";
            break;
    }
    const std::string command = std::string(APP_ZERO_POWER_CLI) + " " + argument;
    return std::system(command.c_str()) == 0;
}

bool set_wifi_power_save(bool on) {
    const std::string command =
        std::string(APP_ZERO_POWER_CLI) + std::string(" wifips ") + (on ? "on" : "off");
    return std::system(command.c_str()) == 0;
}

bool set_screen_power(bool on) {
    const std::string command =
        std::string(APP_ZERO_POWER_CLI) + std::string(" screen ") + (on ? "on" : "off");
    return std::system(command.c_str()) == 0;
}

int read_brightness() {
    return read_int_file("/sys/class/backlight/backlight/brightness");
}

bool set_brightness(int percent) {
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    const std::string command =
        std::string(APP_ZERO_POWER_CLI) + " bri " + std::to_string(percent);
    return std::system(command.c_str()) == 0;
}

#endif // USE_DESKTOP

} // namespace platform