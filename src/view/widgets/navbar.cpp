/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "navbar.h"

#include "asset_manager.h"
#include "bindings.h"
#include "linux_input.h"
#include "power_service.h"
#include "theme.h"
#include "ui_const.h"

#include <string>

namespace view::widgets {
namespace {

struct IconSpec {
    std::string text;
    lv_event_cb_t click_cb;
    bool standard_font;
};

constexpr std::array<int32_t, 5> kNavButtonXOffsets = {0, 0, 0, 0, 0};

} // namespace

NavBar::NavBar(lv_obj_t* parent, viewmodel::BaseViewModel& view_model, app::AssetManager& assets)
    : BaseWidgets(parent), view_model_(view_model), assets_(assets) {}

NavBar::~NavBar() {
    for (size_t i = 0; i < icon_buttons_.size(); ++i) {
        if (icon_buttons_[i]) {
            platform::unregister_nav_button(i, icon_buttons_[i]->root());
        }
    }

    if (page_observer_) {
        lv_observer_remove(page_observer_);
        page_observer_ = nullptr;
    }
    if (theme_observer_) {
        lv_observer_remove(theme_observer_);
        theme_observer_ = nullptr;
    }
    if (mode_observer_) {
        lv_observer_remove(mode_observer_);
        mode_observer_ = nullptr;
    }
}

void NavBar::build() {
    if (core_obj_) {
        return;
    }

    core_obj_ = lv_obj_create(parent_);
    lv_obj_remove_style_all(core_obj_);
    lv_obj_set_size(core_obj_, LV_PCT(100), kNavBarHeight);
    lv_obj_align(core_obj_, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_clear_flag(core_obj_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(core_obj_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(core_obj_, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_left(core_obj_, 8, 0);
    lv_obj_set_style_pad_right(core_obj_, 8, 0);
    reactive::bind_theme(core_obj_, view_model_.dark_mode_subject(), reactive::ThemeRole::Bar);

    create_icon_buttons();
    page_observer_ = reactive::observe_obj(core_obj_, view_model_.current_page_subject(), update_icons_cb, this);
    theme_observer_ = reactive::observe_obj(core_obj_, view_model_.dark_mode_subject(), update_icons_cb, this);
    mode_observer_ = reactive::observe_obj(core_obj_, view_model_.power_mode_subject(), update_icons_cb, this);
    update_icon_buttons();
}

void NavBar::create_icon_buttons() {
    const auto light_color = view::palette(false).text;
    const auto dark_color = view::palette(true).text;
    icon_font_ = assets_.load_font("Phosphor-Fill.ttf", 22);

    for (size_t i = 0; i < icon_buttons_.size(); ++i) {
        icon_buttons_[i] = std::make_unique<IconButton>(core_obj_,
                                                        view_model_,
                                                        48,
                                                        24,
                                                        "",
                                                        icon_font_ ? icon_font_ : &lv_font_montserrat_14,
                                                        light_color,
                                                        dark_color,
                                                        nullptr,
                                                        &view_model_,
                                                        true);
        icon_buttons_[i]->build();
        lv_obj_set_style_translate_x(icon_buttons_[i]->root(), kNavButtonXOffsets[i], 0);
        platform::register_nav_button(i, icon_buttons_[i]->root());
    }
}

void NavBar::update_icon_buttons() {
    const auto page = view_model_.current_page();
    const bool is_dark_mode = view_model_.is_dark_mode();
    const char* theme_icon = is_dark_mode ? ICON_SUN : ICON_MOON;
    const int current_mode = lv_subject_get_int(view_model_.power_mode_subject());

    const auto mode_label = [&](const char* name, platform::PowerMode mode) {
        std::string text = name;
        if (current_mode == static_cast<int>(mode)) {
            text = std::string("\u25B6") + name;
        }
        return text;
    };

    /* Power page: AC / BAT / MIN / AUTO profiles, page switch. */
    const std::array<IconSpec, 5> power_icons = {{
        {mode_label("AC", platform::PowerMode::Ac), set_mode_ac_cb, true},
        {mode_label("BAT", platform::PowerMode::Bat), set_mode_bat_cb, true},
        {mode_label("MIN", platform::PowerMode::Min), set_mode_min_cb, true},
        {mode_label("AUTO", platform::PowerMode::Auto), set_mode_auto_cb, true},
        {ICON_SQUARE_ARROW_RIGHT, toggle_page_cb, false},
    }};
    /* Detail page: WiFi power save, theme, screen, page switch, quit. */
    const std::array<IconSpec, 5> detail_icons = {{
        {"WiFi", toggle_wifi_cb, true},
        {theme_icon, toggle_theme_cb, false},
        {"화면", toggle_screen_cb, true},
        {ICON_SQUARE_ARROW_RIGHT, toggle_page_cb, false},
        {ICON_SIGN_OUT, request_quit_cb, false},
    }};
    /* Settings page: dim delay, dim level, screen-off delay, page switch, quit. */
    const std::array<IconSpec, 5> settings_icons = {{
        {"감소", cycle_dim_after_cb, true},
        {"밝기", cycle_dim_brightness_cb, true},
        {"꺼짐", cycle_screen_off_cb, true},
        {ICON_SQUARE_ARROW_RIGHT, toggle_page_cb, false},
        {ICON_SIGN_OUT, request_quit_cb, false},
    }};

    const auto& icons = page == model::AppPage::Power    ? power_icons
                      : page == model::AppPage::Detail   ? detail_icons
                                                         : settings_icons;
    const lv_font_t* standard_font = assets_.load_standard_font(12);

    for (size_t i = 0; i < icon_buttons_.size(); ++i) {
        auto& button = icon_buttons_[i];
        if (!button) {
            continue;
        }

        button->set_text(icons[i].text.c_str());
        button->set_font(icons[i].standard_font
                             ? (standard_font ? standard_font : &lv_font_montserrat_14)
                             : (icon_font_ ? icon_font_ : &lv_font_montserrat_14));
        if (button->root()) {
            lv_obj_remove_event_cb(button->root(), set_mode_ac_cb);
            lv_obj_remove_event_cb(button->root(), set_mode_bat_cb);
            lv_obj_remove_event_cb(button->root(), set_mode_min_cb);
            lv_obj_remove_event_cb(button->root(), set_mode_auto_cb);
            lv_obj_remove_event_cb(button->root(), toggle_wifi_cb);
            lv_obj_remove_event_cb(button->root(), toggle_screen_cb);
            lv_obj_remove_event_cb(button->root(), toggle_theme_cb);
            lv_obj_remove_event_cb(button->root(), toggle_page_cb);
            lv_obj_remove_event_cb(button->root(), cycle_dim_after_cb);
            lv_obj_remove_event_cb(button->root(), cycle_dim_brightness_cb);
            lv_obj_remove_event_cb(button->root(), cycle_screen_off_cb);
            lv_obj_remove_event_cb(button->root(), request_quit_cb);
            if (icons[i].click_cb) {
                lv_obj_add_event_cb(button->root(), icons[i].click_cb, LV_EVENT_CLICKED, &view_model_);
                button->set_enabled(true);
            }
            else {
                button->set_enabled(false);
            }
        }
    }
}

void NavBar::set_mode_ac_cb(lv_event_t* event) {
    auto* view_model = static_cast<viewmodel::BaseViewModel*>(lv_event_get_user_data(event));
    if (view_model) {
        view_model->set_power_mode(platform::PowerMode::Ac);
    }
}

void NavBar::set_mode_bat_cb(lv_event_t* event) {
    auto* view_model = static_cast<viewmodel::BaseViewModel*>(lv_event_get_user_data(event));
    if (view_model) {
        view_model->set_power_mode(platform::PowerMode::Bat);
    }
}

void NavBar::set_mode_min_cb(lv_event_t* event) {
    auto* view_model = static_cast<viewmodel::BaseViewModel*>(lv_event_get_user_data(event));
    if (view_model) {
        view_model->set_power_mode(platform::PowerMode::Min);
    }
}

void NavBar::set_mode_auto_cb(lv_event_t* event) {
    auto* view_model = static_cast<viewmodel::BaseViewModel*>(lv_event_get_user_data(event));
    if (view_model) {
        view_model->set_power_mode(platform::PowerMode::Auto);
    }
}

void NavBar::toggle_wifi_cb(lv_event_t* event) {
    auto* view_model = static_cast<viewmodel::BaseViewModel*>(lv_event_get_user_data(event));
    if (view_model) {
        view_model->toggle_wifi_ps();
    }
}

void NavBar::toggle_screen_cb(lv_event_t* event) {
    auto* view_model = static_cast<viewmodel::BaseViewModel*>(lv_event_get_user_data(event));
    if (view_model) {
        view_model->toggle_screen();
    }
}

void NavBar::toggle_theme_cb(lv_event_t* event) {
    auto* view_model = static_cast<viewmodel::BaseViewModel*>(lv_event_get_user_data(event));
    if (view_model) {
        view_model->toggle_dark_mode();
    }
}

void NavBar::toggle_page_cb(lv_event_t* event) {
    auto* view_model = static_cast<viewmodel::BaseViewModel*>(lv_event_get_user_data(event));
    if (view_model) {
        view_model->toggle_page();
    }
}

void NavBar::request_quit_cb(lv_event_t* event) {
    auto* view_model = static_cast<viewmodel::BaseViewModel*>(lv_event_get_user_data(event));
    if (view_model) {
        view_model->request_quit();
    }
}

void NavBar::cycle_dim_after_cb(lv_event_t* event) {
    auto* view_model = static_cast<viewmodel::BaseViewModel*>(lv_event_get_user_data(event));
    if (view_model) {
        view_model->cycle_dim_after();
    }
}

void NavBar::cycle_dim_brightness_cb(lv_event_t* event) {
    auto* view_model = static_cast<viewmodel::BaseViewModel*>(lv_event_get_user_data(event));
    if (view_model) {
        view_model->cycle_dim_brightness();
    }
}

void NavBar::cycle_screen_off_cb(lv_event_t* event) {
    auto* view_model = static_cast<viewmodel::BaseViewModel*>(lv_event_get_user_data(event));
    if (view_model) {
        view_model->cycle_screen_off_after();
    }
}

void NavBar::update_icons_cb(lv_observer_t* observer, lv_subject_t* subject) {
    LV_UNUSED(subject);

    auto* nav_bar = static_cast<NavBar*>(lv_observer_get_user_data(observer));
    if (nav_bar) {
        nav_bar->update_icon_buttons();
    }
}

} // namespace view::widgets