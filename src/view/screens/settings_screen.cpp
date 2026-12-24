/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "settings_screen.h"

#include "asset_manager.h"
#include "bindings.h"

namespace screen {

SettingsScreen::SettingsScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets)
    : BaseScreen(view_model, assets) {
    init();
}

void SettingsScreen::build_content(lv_obj_t* content) {
    auto* group = lv_obj_create(content);
    lv_obj_remove_style_all(group);
    lv_obj_set_size(group, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(group, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(group, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(group, 4, 0);
    lv_obj_clear_flag(group, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_center(group);

    auto* dim_label = lv_label_create(group);
    reactive::bind_label_text(dim_label, view_model().dim_line_subject(), nullptr);
    auto* line_font = assets().load_standard_font(16, app::StandardFontWeight::Regular);
    lv_obj_set_style_text_font(dim_label, line_font ? line_font : &lv_font_montserrat_14, 0);
    reactive::bind_theme(dim_label, view_model().dark_mode_subject(), reactive::ThemeRole::Text);

    auto* off_label = lv_label_create(group);
    reactive::bind_label_text(off_label, view_model().screen_off_line_subject(), nullptr);
    lv_obj_set_style_text_font(off_label, line_font ? line_font : &lv_font_montserrat_14, 0);
    reactive::bind_theme(off_label, view_model().dark_mode_subject(), reactive::ThemeRole::Text);

    auto* keep_label = lv_label_create(group);
    reactive::bind_label_text(keep_label, view_model().keep_on_line_subject(), nullptr);
    lv_obj_set_style_text_font(keep_label, line_font ? line_font : &lv_font_montserrat_14, 0);
    reactive::bind_theme(keep_label, view_model().dark_mode_subject(), reactive::ThemeRole::Text);

    auto* hint_label = lv_label_create(group);
    lv_label_set_text(hint_label, "1: 충전 중 유지   4·5·6: 값   7: 다음");
    auto* hint_font = assets().load_standard_font(11, app::StandardFontWeight::Regular);
    lv_obj_set_style_text_font(hint_label, hint_font ? hint_font : &lv_font_montserrat_12, 0);
    reactive::bind_theme(hint_label, view_model().dark_mode_subject(), reactive::ThemeRole::Text);
}

} // namespace screen
