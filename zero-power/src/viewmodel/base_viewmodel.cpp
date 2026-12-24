/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "base_viewmodel.h"

#include "device_status.h"

#include <cstdio>

namespace viewmodel {
namespace {

int page_to_int(model::AppPage page) {
    return static_cast<int>(page);
}

constexpr int kDimAfterChoices[] = {0, 5, 10, 20, 30, 60, 120};
constexpr int kDimBrightnessChoices[] = {10, 20, 30, 40, 50};
constexpr int kScreenOffChoices[] = {0, 15, 30, 60, 120, 300};

template <std::size_t N>
int next_choice(int current, const int (&choices)[N]) {
    for (std::size_t i = 0; i < N; ++i) {
        if (choices[i] == current) {
            return choices[(i + 1) % N];
        }
    }
    for (std::size_t i = 0; i < N; ++i) {
        if (choices[i] > current) {
            return choices[i];
        }
    }
    return choices[0];
}

} // namespace

BaseViewModel::BaseViewModel()
    : title_subject_(model_.app_title()),
      dark_mode_subject_(model_.dark_mode()),
      current_page_subject_(page_to_int(model_.current_page())),
      power_mode_subject_(static_cast<int>(platform::PowerMode::Ac)),
      mode_name_subject_(platform::power_mode_name(platform::PowerMode::Ac)),
      screen_on_subject_(true),
      quit_requested_subject_(false),
      dim_after_subject_(10),
      dim_brightness_subject_(20),
      screen_off_after_subject_(30),
      keep_on_charging_subject_(false) {
    publish_settings();
}

BaseViewModel::~BaseViewModel() = default;

lv_subject_t* BaseViewModel::title_subject() {
    return title_subject_.native();
}

lv_subject_t* BaseViewModel::dark_mode_subject() {
    return dark_mode_subject_.native();
}

lv_subject_t* BaseViewModel::current_page_subject() {
    return current_page_subject_.native();
}

lv_subject_t* BaseViewModel::quit_requested_subject() {
    return quit_requested_subject_.native();
}

lv_subject_t* BaseViewModel::power_mode_subject() {
    return power_mode_subject_.native();
}

lv_subject_t* BaseViewModel::mode_name_subject() {
    return mode_name_subject_.native();
}

lv_subject_t* BaseViewModel::applied_subject() {
    return applied_subject_.native();
}

lv_subject_t* BaseViewModel::status_line_subject() {
    return status_line_subject_.native();
}

lv_subject_t* BaseViewModel::source_line_subject() {
    return source_line_subject_.native();
}

lv_subject_t* BaseViewModel::wifi_line_subject() {
    return wifi_line_subject_.native();
}

lv_subject_t* BaseViewModel::screen_line_subject() {
    return screen_line_subject_.native();
}

lv_subject_t* BaseViewModel::battery_line_subject() {
    return battery_line_subject_.native();
}

lv_subject_t* BaseViewModel::battery_percent_subject() {
    return battery_percent_subject_.native();
}

lv_subject_t* BaseViewModel::screen_on_subject() {
    return screen_on_subject_.native();
}

lv_subject_t* BaseViewModel::dim_after_subject() {
    return dim_after_subject_.native();
}

lv_subject_t* BaseViewModel::dim_brightness_subject() {
    return dim_brightness_subject_.native();
}

lv_subject_t* BaseViewModel::screen_off_after_subject() {
    return screen_off_after_subject_.native();
}

lv_subject_t* BaseViewModel::dim_line_subject() {
    return dim_line_subject_.native();
}

lv_subject_t* BaseViewModel::screen_off_line_subject() {
    return screen_off_line_subject_.native();
}

lv_subject_t* BaseViewModel::profile_line_subject() {
    return profile_line_subject_.native();
}

lv_subject_t* BaseViewModel::source_battery_line_subject() {
    return source_battery_line_subject_.native();
}

lv_subject_t* BaseViewModel::battery_detail_subject() {
    return battery_detail_subject_.native();
}

lv_subject_t* BaseViewModel::battery_health_subject() {
    return battery_health_subject_.native();
}

lv_subject_t* BaseViewModel::thermal_line_subject() {
    return thermal_line_subject_.native();
}

lv_subject_t* BaseViewModel::keep_on_charging_subject() {
    return keep_on_charging_subject_.native();
}

lv_subject_t* BaseViewModel::keep_on_line_subject() {
    return keep_on_line_subject_.native();
}

bool BaseViewModel::battery_charging() const {
    return battery_charging_;
}

bool BaseViewModel::keep_on_charging() const {
    return keep_on_charging_;
}

void BaseViewModel::set_keep_on_charging(bool enabled) {
    keep_on_charging_ = enabled;
    publish_settings();
}

void BaseViewModel::toggle_keep_on_charging() {
    keep_on_charging_ = !keep_on_charging_;
    publish_settings();
}

int BaseViewModel::dim_after_sec() const {
    return dim_after_sec_;
}

int BaseViewModel::dim_brightness() const {
    return dim_brightness_;
}

int BaseViewModel::screen_off_sec() const {
    return screen_off_sec_;
}

void BaseViewModel::set_idle_settings(int dim_after_sec, int dim_brightness, int screen_off_sec) {
    dim_after_sec_ = dim_after_sec;
    dim_brightness_ = dim_brightness;
    screen_off_sec_ = screen_off_sec;
    publish_settings();
}

void BaseViewModel::cycle_dim_after() {
    dim_after_sec_ = next_choice(dim_after_sec_, kDimAfterChoices);
    publish_settings();
}

void BaseViewModel::cycle_dim_brightness() {
    dim_brightness_ = next_choice(dim_brightness_, kDimBrightnessChoices);
    publish_settings();
}

void BaseViewModel::cycle_screen_off_after() {
    screen_off_sec_ = next_choice(screen_off_sec_, kScreenOffChoices);
    publish_settings();
}

void BaseViewModel::publish_settings() {
    dim_after_subject_.set(dim_after_sec_);
    dim_brightness_subject_.set(dim_brightness_);
    screen_off_after_subject_.set(screen_off_sec_);
    keep_on_charging_subject_.set(keep_on_charging_);
    keep_on_line_subject_.set(keep_on_charging_ ? "충전 중 유지: 켜짐" : "충전 중 유지: 꺼짐");

    char buffer[40];
    if (dim_after_sec_ > 0) {
        std::snprintf(buffer,
                      sizeof(buffer),
                      "밝기 감소: %d초 후 → %d%%",
                      dim_after_sec_,
                      dim_brightness_);
    }
    else {
        std::snprintf(buffer, sizeof(buffer), "밝기 감소: 꺼짐");
    }
    dim_line_subject_.set(buffer);

    if (screen_off_sec_ > 0) {
        std::snprintf(buffer, sizeof(buffer), "화면 꺼짐: %d초 후", screen_off_sec_);
    }
    else {
        std::snprintf(buffer, sizeof(buffer), "화면 꺼짐: 꺼짐");
    }
    screen_off_line_subject_.set(buffer);
}

bool BaseViewModel::is_dark_mode() const {
    return model_.dark_mode();
}

void BaseViewModel::set_dark_mode(bool enabled) {
    model_.set_dark_mode(enabled);
    publish_all();
}

void BaseViewModel::toggle_dark_mode() {
    model_.toggle_dark_mode();
    publish_all();
}

model::AppPage BaseViewModel::current_page() const {
    return model_.current_page();
}

void BaseViewModel::show_power_page() {
    model_.set_current_page(model::AppPage::Power);
    publish_all();
}

void BaseViewModel::show_detail_page() {
    model_.set_current_page(model::AppPage::Detail);
    publish_all();
}

void BaseViewModel::toggle_page() {
    model_.toggle_page();
    publish_all();
}

void BaseViewModel::request_quit() {
    quit_requested_subject_.set(true);
}

void BaseViewModel::refresh_power() {
    auto status = platform::read_power_status();
    platform::read_wifi_ps(status);
    platform::read_screen_state(status);

    wifi_ps_cached_ = status.wifi_ps;
    const auto device = platform::read_device_status();

    publish_core_lines(status, device);
    publish_wifi_line(status.wifi_ps);
    publish_screen_line(status.screen_on);
}

void BaseViewModel::refresh_light() {
    auto status = platform::read_power_status();
    platform::read_screen_state(status);
    const auto device = platform::read_device_status();
    publish_core_lines(status, device);
    publish_screen_line(status.screen_on);
}

void BaseViewModel::set_power_mode(platform::PowerMode mode) {
    platform::apply_power_mode(mode);
    refresh_power();
}

void BaseViewModel::toggle_wifi_ps() {
    // Currently on -> turn off; off or unknown -> turn on.
    const bool target_on = wifi_ps_cached_ != 1;
    platform::set_wifi_power_save(target_on);
    refresh_power();
}

void BaseViewModel::toggle_screen() {
    const bool screen_on = screen_on_subject_.value();
    platform::set_screen_power(!screen_on);
    refresh_power();
}

void BaseViewModel::publish_all() {
    title_subject_.set(model_.app_title());
    dark_mode_subject_.set(model_.dark_mode());
    current_page_subject_.set(page_to_int(model_.current_page()));
}

void BaseViewModel::publish_core_lines(const platform::PowerStatus& status,
                                       const platform::DeviceStatus& device) {
    power_mode_subject_.set(static_cast<int>(status.mode));
    mode_name_subject_.set(platform::power_mode_name(status.mode));
    applied_subject_.set(status.applied);
    battery_charging_ = device.battery_charging;

    char profile_line[40];
    if (status.applied[0] != '\0') {
        std::snprintf(profile_line,
                      sizeof(profile_line),
                      "프로필: %s (적용 %s)",
                      platform::power_mode_name(status.mode),
                      status.applied);
    }
    else {
        std::snprintf(profile_line,
                      sizeof(profile_line),
                      "프로필: %s",
                      platform::power_mode_name(status.mode));
    }
    profile_line_subject_.set(profile_line);

    char buffer[48];
    std::snprintf(buffer,
                  sizeof(buffer),
                  "%s · %d MHz",
                  status.governor,
                  status.cpu_freq_khz >= 0 ? status.cpu_freq_khz / 1000 : 0);
    status_line_subject_.set(buffer);

    const char* source_short = "확인 불가";
    switch (status.source) {
        case platform::PowerSource::Ac:
            source_short = "AC 연결";
            source_line_subject_.set("전원: AC 연결");
            break;
        case platform::PowerSource::Battery:
            source_short = "배터리 구동";
            source_line_subject_.set("전원: 배터리 구동");
            break;
        case platform::PowerSource::Unknown:
        default:
            source_line_subject_.set("전원: 확인 불가");
            break;
    }

    char battery_text[32];
    if (device.battery_percent >= 0) {
        if (device.battery_charging) {
            std::snprintf(battery_text,
                          sizeof(battery_text),
                          "배터리: %d%% · 충전 중",
                          device.battery_percent);
        }
        else {
            std::snprintf(battery_text, sizeof(battery_text), "배터리: %d%%", device.battery_percent);
        }
        battery_percent_subject_.set(device.battery_percent);
    }
    else {
        std::snprintf(battery_text, sizeof(battery_text), "배터리: 정보 없음");
        battery_percent_subject_.set(0);
    }
    battery_line_subject_.set(battery_text);

    char combined[48];
    std::snprintf(combined, sizeof(combined), "%s · %s", source_short, battery_text);
    source_battery_line_subject_.set(combined);

    if (device.battery_voltage_mv >= 0 || device.battery_current_ma >= 0) {
        char detail[48];
        std::snprintf(detail,
                      sizeof(detail),
                      "전압 %.2fV · 전류 %dmA",
                      device.battery_voltage_mv >= 0 ? device.battery_voltage_mv / 1000.0 : 0.0,
                      device.battery_current_ma);
        battery_detail_subject_.set(detail);
    }
    else {
        battery_detail_subject_.set("전압/전류: 정보 없음");
    }

    if (device.battery_temp_c >= 0) {
        char health[48];
        if (device.battery_cycle_count >= 0 && device.battery_health_percent >= 0) {
            std::snprintf(health,
                          sizeof(health),
                          "배터리 %d°C · 사이클 %d · 건강 %d%%",
                          device.battery_temp_c,
                          device.battery_cycle_count,
                          device.battery_health_percent);
        }
        else {
            std::snprintf(health, sizeof(health), "배터리 %d°C", device.battery_temp_c);
        }
        battery_health_subject_.set(health);
    }
    else {
        battery_health_subject_.set("배터리 온도: 정보 없음");
    }

    if (device.cpu_temp_c >= 0) {
        char thermal[24];
        std::snprintf(thermal, sizeof(thermal), "CPU %d°C", device.cpu_temp_c);
        thermal_line_subject_.set(thermal);
    }
    else {
        thermal_line_subject_.set("CPU 온도: 정보 없음");
    }
}

void BaseViewModel::publish_wifi_line(int wifi_ps) {
    if (wifi_ps == 1) {
        wifi_line_subject_.set("WiFi 절전: 켜짐");
    }
    else if (wifi_ps == 0) {
        wifi_line_subject_.set("WiFi 절전: 꺼짐");
    }
    else {
        wifi_line_subject_.set("WiFi 절전: 모름");
    }
}

void BaseViewModel::publish_screen_line(bool screen_on) {
    screen_line_subject_.set(screen_on ? "화면: 켜짐" : "화면: 꺼짐");
    screen_on_subject_.set(screen_on);
}

} // namespace viewmodel