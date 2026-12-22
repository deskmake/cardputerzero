/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "detail_screen.h"

#include "asset_manager.h"
#include "bindings.h"

namespace screen {

DetailScreen::DetailScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets)
    : BaseScreen(view_model, assets) {
    init();
    this->view_model().refresh_power();
}

void DetailScreen::build_content(lv_obj_t* content) {
    auto* group = lv_obj_create(content);
    lv_obj_remove_style_all(group);
    lv_obj_set_size(group, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(group, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(group, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(group, 4, 0);
    lv_obj_clear_flag(group, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_center(group);

    auto* version = lv_label_create(group);
    lv_label_set_text_fmt(version,
                          "LVGL v%d.%d.%d",
                          LVGL_VERSION_MAJOR,
                          LVGL_VERSION_MINOR,
                          LVGL_VERSION_PATCH);
    auto* version_font = assets().load_standard_font(12, app::StandardFontWeight::Regular);
    lv_obj_set_style_text_font(version, version_font ? version_font : &lv_font_montserrat_12, 0);
    reactive::bind_theme(version, view_model().dark_mode_subject(), reactive::ThemeRole::Text);

    auto* battery_label = lv_label_create(group);
    reactive::bind_label_text(battery_label, view_model().battery_line_subject(), nullptr);
    auto* line_font = assets().load_standard_font(14, app::StandardFontWeight::Regular);
    lv_obj_set_style_text_font(battery_label, line_font ? line_font : &lv_font_montserrat_14, 0);
    reactive::bind_theme(battery_label, view_model().dark_mode_subject(), reactive::ThemeRole::Text);

    auto* wifi_label = lv_label_create(group);
    reactive::bind_label_text(wifi_label, view_model().wifi_line_subject(), nullptr);
    auto* wifi_font = assets().load_standard_font(14, app::StandardFontWeight::Regular);
    lv_obj_set_style_text_font(wifi_label, wifi_font ? wifi_font : &lv_font_montserrat_14, 0);
    reactive::bind_theme(wifi_label, view_model().dark_mode_subject(), reactive::ThemeRole::Text);

    auto* screen_label = lv_label_create(group);
    reactive::bind_label_text(screen_label, view_model().screen_line_subject(), nullptr);
    auto* screen_font = assets().load_standard_font(14, app::StandardFontWeight::Regular);
    lv_obj_set_style_text_font(screen_label, screen_font ? screen_font : &lv_font_montserrat_14, 0);
    reactive::bind_theme(screen_label, view_model().dark_mode_subject(), reactive::ThemeRole::Text);
}

} // namespace screen