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

} // namespace

BaseViewModel::BaseViewModel()
    : title_subject_(model_.app_title()),
      dark_mode_subject_(model_.dark_mode()),
      current_page_subject_(page_to_int(model_.current_page())),
      power_mode_subject_(static_cast<int>(platform::PowerMode::Ac)),
      mode_name_subject_(platform::power_mode_name(platform::PowerMode::Ac)),
      screen_on_subject_(true),
      quit_requested_subject_(false) {}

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

lv_subject_t* BaseViewModel::screen_on_subject() {
    return screen_on_subject_.native();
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
    const auto device = platform::read_device_status();
    publish_core_lines(status, device);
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

    char buffer[48];
    std::snprintf(buffer,
                  sizeof(buffer),
                  "%s · %d MHz",
                  status.governor,
                  status.cpu_freq_khz >= 0 ? status.cpu_freq_khz / 1000 : 0);
    status_line_subject_.set(buffer);

    switch (status.source) {
        case platform::PowerSource::Ac:
            source_line_subject_.set("전원: AC 연결");
            break;
        case platform::PowerSource::Battery:
            source_line_subject_.set("전원: 배터리 구동");
            break;
        case platform::PowerSource::Unknown:
        default:
            source_line_subject_.set("전원: 확인 불가");
            break;
    }

    if (device.battery_percent >= 0) {
        char battery[32];
        if (device.battery_charging) {
            std::snprintf(buffer, sizeof(buffer), "배터리: %d%% · 충전 중", device.battery_percent);
            std::snprintf(battery, sizeof(battery), "%s", buffer);
        }
        else {
            std::snprintf(battery, sizeof(battery), "배터리: %d%%", device.battery_percent);
        }
        battery_line_subject_.set(battery);
    }
    else {
        battery_line_subject_.set("배터리: 정보 없음");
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