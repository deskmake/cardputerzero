/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "app.h"

#include "application_config.h"
#include "asset_manager.h"
#include "battery_warning.h"
#include "help_popup.h"
#include "status_popup.h"
#include "logger.h"
#include "linux_input.h"
#include "screenshot_service.h"
#include "screen_manager.h"
#include "base_viewmodel.h"
#include "theme.h"
#include "toast.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>

#if USE_DESKTOP
#include "desktop_simulator_frame.h"
#endif

#if !USE_DESKTOP
#if APP_USE_DRM
#include "src/drivers/display/drm/lv_linux_drm.h"
#else
#include "src/drivers/display/fb/lv_linux_fbdev.h"
#endif
#endif

#ifndef APP_FRAMEBUFFER_DEVICE
#define APP_FRAMEBUFFER_DEVICE "/dev/fb0"
#endif

#ifndef APP_DRM_DEVICE
#define APP_DRM_DEVICE "/dev/dri/card0"
#endif

#ifndef APP_DRM_CONNECTOR_ID
#define APP_DRM_CONNECTOR_ID -1
#endif

#ifndef APP_CONFIG_FILE
#define APP_CONFIG_FILE "zero-power-app.conf"
#endif

namespace app {
namespace {

constexpr uint32_t kPowerRefreshIntervalMs = 2000;
constexpr std::array<int, 4> kBrightnessPresets = {100, 70, 50, 30};

void quit_requested_observer(lv_observer_t* observer, lv_subject_t* subject) {
    auto* running = static_cast<bool*>(lv_observer_get_user_data(observer));
    if (running && lv_subject_get_int(subject)) {
        *running = false;
    }
}

void power_refresh_timer_cb(lv_timer_t* timer) {
    auto* view_model = static_cast<viewmodel::BaseViewModel*>(lv_timer_get_user_data(timer));
    if (view_model) {
        view_model->refresh_light();
    }
}

struct SettingsPersistence {
    std::string config_path;
    viewmodel::BaseViewModel* view_model;
};

std::string writable_config_path() {
#if USE_DESKTOP
    return APP_CONFIG_FILE;
#else
    if (const char* xdg_config_home = std::getenv("XDG_CONFIG_HOME")) {
        const std::filesystem::path root(xdg_config_home);
        if (!root.empty() && root.is_absolute()) {
            return (root / "zero-power-app" / "zero-power-app.conf").string();
        }
    }
    if (const char* home = std::getenv("HOME")) {
        const std::filesystem::path root(home);
        if (!root.empty() && root.is_absolute()) {
            return (root / ".config" / "zero-power-app" / "zero-power-app.conf").string();
        }
    }
    return APP_CONFIG_FILE;
#endif
}

void persist_settings_observer(lv_observer_t* observer, lv_subject_t* subject) {
    LV_UNUSED(subject);
    auto* persistence = static_cast<SettingsPersistence*>(lv_observer_get_user_data(observer));
    if (!persistence || !persistence->view_model) {
        return;
    }
    ApplicationConfig config;
    config.dark_mode = persistence->view_model->is_dark_mode();
    config.dim_after_sec = persistence->view_model->dim_after_sec();
    config.dim_brightness = persistence->view_model->dim_brightness();
    config.screen_off_sec = persistence->view_model->screen_off_sec();
    config.keep_on_charging = persistence->view_model->keep_on_charging();
    std::string error;
    if (save_application_config(persistence->config_path, config, error)) {
        LOG_INFO("saved config: {} (dark_mode={} dim_after={} dim_brightness={} screen_off_after={} keep_on_charging={})",
                 persistence->config_path,
                 config.dark_mode ? "yes" : "no",
                 config.dim_after_sec,
                 config.dim_brightness,
                 config.screen_off_sec,
                 config.keep_on_charging ? "yes" : "no");
    } else {
        LOG_WARN("failed to save config {}: {}", persistence->config_path, error);
    }
}

class ShortcutController {
public:
    ShortcutController(viewmodel::BaseViewModel& view_model, AssetManager& assets)
        : view_model_(view_model),
          toast_(std::make_unique<view::widgets::Toast>(lv_layer_top(), view_model, assets)),
          help_popup_(std::make_unique<view::widgets::HelpPopup>(lv_layer_top(), view_model, assets)),
          status_popup_(std::make_unique<view::widgets::StatusPopup>(lv_layer_top(), view_model, assets)) {
        toast_->build();
        help_popup_->build();
        status_popup_->build();
        last_activity_ms_ = lv_tick_get();
        idle_timer_ = lv_timer_create(idle_check_cb, 1000, this);
        platform::set_global_key_listener(global_key_listener, this);
        platform::set_key_release_listener(key_release_listener, this);
    }

    ~ShortcutController() {
        if (idle_timer_) {
            lv_timer_delete(idle_timer_);
            idle_timer_ = nullptr;
        }
        platform::clear_key_release_listener(key_release_listener, this);
        platform::clear_global_key_listener(global_key_listener, this);
    }

private:
    bool handle_key(uint32_t key, bool long_pressed) {
        last_activity_ms_ = lv_tick_get();
        if (lv_subject_get_int(view_model_.screen_on_subject()) == 0) {
            view_model_.toggle_screen();      // wake the screen; swallow this key
            restore_brightness();             // undo the idle dim if it was dimmed
            return true;
        }
        restore_brightness();
        if (key == platform::kKeyPrintScreen) {
            if (!long_pressed) {
                const auto result = platform::screenshot::capture_active_screen();
                if (result.success) {
                    LOG_INFO("screenshot saved: {}", result.path);
                    toast_->show_highlighted("저장됨 ",
                                             result.path,
                                             "",
                                             view::widgets::ToastTone::Success,
                                             5200,
                                             true);
                }
                else {
                    LOG_WARN("screenshot failed: {}", result.error);
                    toast_->show("스크린샷 실패: " + result.error,
                                 view::widgets::ToastTone::Error,
                                 3200);
                }
            }
            return true;
        }

        if (key == platform::kKeyHelp) {
            if (!long_pressed) {
                toast_->hide();
                if (help_popup_->visible()) {
                    help_popup_->hide();
                }
                else {
                    help_popup_->show(view_model_.current_page());
                }
            }
            return true;
        }

        if (status_popup_->visible()) {
            if ((key == LV_KEY_ESC || key == '9') && !long_pressed) {
                status_popup_->hide();
            }
            return true;
        }

        if (help_popup_->visible()) {
            if (key == LV_KEY_ESC && !long_pressed) {
                help_popup_->hide();
            }
            return true;
        }

        if (key == '9') {
            if (!long_pressed) {
                view_model_.refresh_power();
                status_popup_->show();
                LOG_INFO("status popup shown");
            }
            return true;
        }

        if (key == '0') {
            if (!long_pressed) {
                cycle_brightness();
            }
            return true;
        }

        if (key == '1') {
            if (!long_pressed && view_model_.current_page() == model::AppPage::Settings) {
                view_model_.toggle_keep_on_charging();
            }
            return true;
        }

        if (key != LV_KEY_ESC) {
            return false;
        }

        if (long_pressed) {
            if (exit_key_pressed_ == key && exit_armed_) {
                toast_->hide();
                view_model_.request_quit();
            }
        }
        else {
            exit_key_pressed_ = key;
            exit_armed_ = true;
            toast_->show_persistent_highlighted("ESC ",
                                                "길게",
                                                " 눌러 종료",
                                                view::widgets::ToastTone::Warning);
        }
        return true;
    }

    void cycle_brightness() {
        const int cur = platform::read_brightness();
        int next = kBrightnessPresets.front();
        for (int preset : kBrightnessPresets) {
            if (preset < cur) {
                next = preset;
                break;
            }
        }
        platform::set_brightness(next);
    }

    void restore_brightness() {
        if (!dimmed_) {
            return;
        }
        platform::set_brightness(pre_dim_brightness_);
        dimmed_ = false;
    }

    void check_battery_warning() {
        if (lv_subject_get_int(view_model_.screen_on_subject()) == 0) {
            return;
        }
        const int percent = lv_subject_get_int(view_model_.battery_percent_subject());
        const int threshold = battery_warn_update(percent, view_model_.battery_charging(), warn_state_);
        if (threshold <= 0) {
            return;
        }
        char text[64];
        std::snprintf(text, sizeof(text), "배터리 %d%% 이하 — 충전하세요", threshold);
        LOG_INFO("battery warning: {}% (threshold {}%)", percent, threshold);
        toast_->show(text, view::widgets::ToastTone::Warning, 4000);
    }

    static void idle_check_cb(lv_timer_t* timer) {
        auto* self = static_cast<ShortcutController*>(lv_timer_get_user_data(timer));
        if (!self) {
            return;
        }
        self->check_battery_warning();
        if (lv_subject_get_int(self->view_model_.screen_on_subject()) == 0) {
            return;
        }
        if (self->view_model_.keep_on_charging() && self->view_model_.battery_charging()) {
            // charging with "keep on" enabled: no idle dim/off, restore if dimmed
            self->restore_brightness();
            self->last_activity_ms_ = lv_tick_get();
            return;
        }
        const uint32_t elapsed = lv_tick_elaps(self->last_activity_ms_);
        const int dim_after = self->view_model_.dim_after_sec();
        const int off_after = self->view_model_.screen_off_sec();

        if (dim_after > 0 && !self->dimmed_ &&
            elapsed >= static_cast<uint32_t>(dim_after) * 1000u) {
            const int current = platform::read_brightness();
            const int level = self->view_model_.dim_brightness();
            self->pre_dim_brightness_ = current;
            if (current > level) {
                platform::set_brightness(level);
            }
            self->dimmed_ = true;
        }

        if (off_after > 0 && elapsed >= static_cast<uint32_t>(off_after) * 1000u) {
            self->view_model_.toggle_screen();
            // dimmed_ stays true so the wake key restores the pre-dim brightness
        }
    }

    void handle_release(uint32_t key) {
        if (key != exit_key_pressed_) {
            return;
        }

        if (exit_armed_) {
            toast_->hide();
        }
        exit_key_pressed_ = 0;
        exit_armed_ = false;
    }

    static bool global_key_listener(uint32_t key,
                                    const char*,
                                    bool long_pressed,
                                    void* user_data) {
        auto* controller = static_cast<ShortcutController*>(user_data);
        return controller && controller->handle_key(key, long_pressed);
    }

    static void key_release_listener(uint32_t key, const char*, void* user_data) {
        auto* controller = static_cast<ShortcutController*>(user_data);
        if (controller) {
            controller->handle_release(key);
        }
    }

    viewmodel::BaseViewModel& view_model_;
    std::unique_ptr<view::widgets::Toast> toast_;
    std::unique_ptr<view::widgets::HelpPopup> help_popup_;
    std::unique_ptr<view::widgets::StatusPopup> status_popup_;
    lv_timer_t* idle_timer_{nullptr};
    uint32_t last_activity_ms_{0};
    uint32_t exit_key_pressed_{0};
    bool exit_armed_{false};
    bool dimmed_{false};
    int pre_dim_brightness_{0};
    BatteryWarnState warn_state_{};
};

#if !USE_DESKTOP
lv_display_t* init_device_display() {
#if APP_USE_DRM
    auto* display = lv_linux_drm_create();
    if (!display) {
        return nullptr;
    }

    if (lv_linux_drm_set_file(display, APP_DRM_DEVICE, APP_DRM_CONNECTOR_ID) != LV_RESULT_OK) {
        lv_display_delete(display);
        return nullptr;
    }

    platform::init_key_input(display);
    return display;
#else
    auto* display = lv_linux_fbdev_create();
    if (!display) {
        return nullptr;
    }

    if (lv_linux_fbdev_set_file(display, APP_FRAMEBUFFER_DEVICE) != LV_RESULT_OK) {
        lv_display_delete(display);
        return nullptr;
    }

    platform::init_key_input(display);
    return display;
#endif
}
#endif

} // namespace

int Application::run() {
    logger::Logger::init();
    logger::Logger::set_tag("zero-power");

    lv_init();

    // LVGL 9.5's lv_delay_ms() busy-waits unless a delay callback is
    // registered. The fbdev/DRM drivers only set the tick callback, so install
    // a real sleep here; the desktop simulator replaces it with SDL_Delay.
    lv_delay_set_cb([](uint32_t ms) {
        std::this_thread::sleep_for(std::chrono::milliseconds(ms));
    });

    AssetManager assets;
    for (const auto& root : assets.roots()) {
        LOG_INFO("asset root: {}", root.string());
    }

    viewmodel::BaseViewModel view_model;
    const std::string user_config_path = writable_config_path();
    std::string loaded_config_path = APP_CONFIG_FILE;
    if (user_config_path != APP_CONFIG_FILE) {
        std::error_code filesystem_error;
        if (std::filesystem::is_regular_file(user_config_path, filesystem_error)) {
            loaded_config_path = user_config_path;
        }
    }

    ApplicationConfig config;
    std::string config_error;
    if (load_application_config(loaded_config_path, config, config_error)) {
        view_model.set_dark_mode(config.dark_mode);
        view_model.set_idle_settings(config.dim_after_sec,
                                     config.dim_brightness,
                                     config.screen_off_sec);
        view_model.set_keep_on_charging(config.keep_on_charging);
        LOG_INFO("loaded config: {} (dark_mode={} dim_after={} dim_brightness={} screen_off_after={} keep_on_charging={})",
                 loaded_config_path,
                 config.dark_mode ? "yes" : "no",
                 config.dim_after_sec,
                 config.dim_brightness,
                 config.screen_off_sec,
                 config.keep_on_charging ? "yes" : "no");
    } else {
        LOG_WARN("failed to load config {}: {}; using defaults", loaded_config_path, config_error);
    }

#if USE_DESKTOP
    DesktopSimulatorFrame simulator_frame(assets);
    auto* display = simulator_frame.display();
#else
    auto* display = init_device_display();
#endif
    if (!display) {
        LOG_ERROR("failed to initialize display");
        return 1;
    }

    auto* standard_font = assets.load_standard_font(14);
    view::apply_lvgl_theme(display,
                           view_model.is_dark_mode(),
                           standard_font ? standard_font : LV_FONT_DEFAULT);

#if USE_DESKTOP
    simulator_frame.bind_dark_mode(view_model.dark_mode_subject());
#endif

    ScreenManager screen_manager(view_model, assets);
    screen_manager.start();
    ShortcutController shortcuts(view_model, assets);

    // One full status read at startup, then a cheap sysfs-only refresh on a
    // 2 s timer so the popen-based probes (iw / vcgencmd) stay off the loop.
    view_model.refresh_power();
    lv_timer_t* power_refresh_timer =
        lv_timer_create(power_refresh_timer_cb, kPowerRefreshIntervalMs, &view_model);

    SettingsPersistence settings_persistence{user_config_path, &view_model};
    auto* dark_mode_observer = lv_subject_add_observer(view_model.dark_mode_subject(),
                                                        persist_settings_observer,
                                                        &settings_persistence);
    auto* dim_after_observer = lv_subject_add_observer(view_model.dim_after_subject(),
                                                        persist_settings_observer,
                                                        &settings_persistence);
    auto* dim_brightness_observer = lv_subject_add_observer(view_model.dim_brightness_subject(),
                                                             persist_settings_observer,
                                                             &settings_persistence);
    auto* screen_off_observer = lv_subject_add_observer(view_model.screen_off_after_subject(),
                                                         persist_settings_observer,
                                                         &settings_persistence);
    auto* keep_on_observer = lv_subject_add_observer(view_model.keep_on_charging_subject(),
                                                      persist_settings_observer,
                                                      &settings_persistence);

    bool running = true;
    auto* quit_observer = lv_subject_add_observer(view_model.quit_requested_subject(),
                                                  quit_requested_observer,
                                                  &running);

    LOG_INFO("LVGL app started at {}x{}", lv_display_get_horizontal_resolution(display),
             lv_display_get_vertical_resolution(display));
    while (running
#if USE_DESKTOP
           && simulator_frame.process_events()
#endif
    ) {
        // Sleep until the next LVGL timer is due, clamped to 1..5 ms so input
        // latency stays the same while an idle loop no longer spins a core.
        uint32_t time_until_next = lv_timer_handler();
        if (time_until_next == LV_NO_TIMER_READY) {
            time_until_next = 5;
        }
        lv_delay_ms(std::clamp<uint32_t>(time_until_next, 1, 5));
    }

    if (power_refresh_timer) {
        lv_timer_delete(power_refresh_timer);
        power_refresh_timer = nullptr;
    }
    if (quit_observer) {
        lv_observer_remove(quit_observer);
    }
    if (dark_mode_observer) {
        lv_observer_remove(dark_mode_observer);
    }
    if (dim_after_observer) {
        lv_observer_remove(dim_after_observer);
    }
    if (dim_brightness_observer) {
        lv_observer_remove(dim_brightness_observer);
    }
    if (screen_off_observer) {
        lv_observer_remove(screen_off_observer);
    }
    if (keep_on_observer) {
        lv_observer_remove(keep_on_observer);
    }

    return 0;
}

} // namespace app