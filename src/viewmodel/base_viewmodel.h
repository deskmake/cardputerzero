/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "subjects.h"
#include "base_model.h"
#include "device_status.h"
#include "power_service.h"

#include "lvgl.h"

namespace viewmodel {

class BaseViewModel {
public:
    BaseViewModel();
    ~BaseViewModel();

    BaseViewModel(const BaseViewModel&) = delete;
    BaseViewModel& operator=(const BaseViewModel&) = delete;

    lv_subject_t* title_subject();
    lv_subject_t* dark_mode_subject();
    lv_subject_t* current_page_subject();
    lv_subject_t* quit_requested_subject();
    lv_subject_t* power_mode_subject();
    lv_subject_t* mode_name_subject();
    lv_subject_t* applied_subject();
    lv_subject_t* status_line_subject();
    lv_subject_t* source_line_subject();
    lv_subject_t* wifi_line_subject();
    lv_subject_t* screen_line_subject();
    lv_subject_t* battery_line_subject();
    lv_subject_t* battery_percent_subject();
    lv_subject_t* screen_on_subject();
    lv_subject_t* dim_after_subject();
    lv_subject_t* dim_brightness_subject();
    lv_subject_t* screen_off_after_subject();
    lv_subject_t* dim_line_subject();
    lv_subject_t* screen_off_line_subject();
    lv_subject_t* profile_line_subject();
    lv_subject_t* source_battery_line_subject();
    lv_subject_t* battery_detail_subject();
    lv_subject_t* battery_health_subject();
    lv_subject_t* thermal_line_subject();
    lv_subject_t* keep_on_charging_subject();
    lv_subject_t* keep_on_line_subject();

    bool battery_charging() const;
    bool keep_on_charging() const;
    void set_keep_on_charging(bool enabled);
    void toggle_keep_on_charging();

    int dim_after_sec() const;
    int dim_brightness() const;
    int screen_off_sec() const;
    void set_idle_settings(int dim_after_sec, int dim_brightness, int screen_off_sec);
    void cycle_dim_after();
    void cycle_dim_brightness();
    void cycle_screen_off_after();

    bool is_dark_mode() const;
    void set_dark_mode(bool enabled);
    void toggle_dark_mode();

    model::AppPage current_page() const;
    void show_power_page();
    void show_detail_page();
    void toggle_page();
    void request_quit();

    // Full refresh: sysfs reads plus popen-based WiFi/screen state, then device status.
    void refresh_power();
    // Cheap sysfs-only refresh (mode/governor/frequency/source/battery); no popen.
    void refresh_light();

    void set_power_mode(platform::PowerMode mode);
    void toggle_wifi_ps();
    void toggle_screen();

private:
    void publish_all();
    void publish_core_lines(const platform::PowerStatus& status,
                            const platform::DeviceStatus& device);
    void publish_wifi_line(int wifi_ps);
    void publish_screen_line(bool screen_on);
    void publish_settings();

    model::BaseModel model_;
    reactive::StringSubject<32> title_subject_;
    reactive::BoolSubject dark_mode_subject_;
    reactive::IntSubject current_page_subject_;
    reactive::IntSubject power_mode_subject_;
    reactive::StringSubject<8> mode_name_subject_;
    reactive::StringSubject<8> applied_subject_;
    reactive::StringSubject<48> status_line_subject_;
    reactive::StringSubject<32> source_line_subject_;
    reactive::StringSubject<28> wifi_line_subject_;
    reactive::StringSubject<24> screen_line_subject_;
    reactive::StringSubject<32> battery_line_subject_;
    reactive::IntSubject battery_percent_subject_;
    reactive::BoolSubject screen_on_subject_;
    reactive::BoolSubject quit_requested_subject_;
    reactive::IntSubject dim_after_subject_;
    reactive::IntSubject dim_brightness_subject_;
    reactive::IntSubject screen_off_after_subject_;
    reactive::StringSubject<40> dim_line_subject_;
    reactive::StringSubject<32> screen_off_line_subject_;
    reactive::StringSubject<40> profile_line_subject_;
    reactive::StringSubject<48> source_battery_line_subject_;
    reactive::StringSubject<48> battery_detail_subject_;
    reactive::StringSubject<48> battery_health_subject_;
    reactive::StringSubject<24> thermal_line_subject_;
    reactive::BoolSubject keep_on_charging_subject_;
    reactive::StringSubject<32> keep_on_line_subject_;
    int dim_after_sec_{10};
    int dim_brightness_{20};
    int screen_off_sec_{30};
    bool battery_charging_{false};
    bool keep_on_charging_{false};

    int wifi_ps_cached_{-1}; // -1 unknown, 0 off, 1 on
};

} // namespace viewmodel