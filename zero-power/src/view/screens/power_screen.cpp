/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "power_screen.h"

#include "asset_manager.h"
#include "bindings.h"

namespace screen {

PowerScreen::PowerScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets)
    : BaseScreen(view_model, assets) {
    init();
}

void PowerScreen::build_content(lv_obj_t* content) {
    auto* group = lv_obj_create(content);
    lv_obj_remove_style_all(group);
    lv_obj_set_size(group, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(group, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(group, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(group, 4, 0);
    lv_obj_clear_flag(group, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_center(group);

    auto* mode_label = lv_label_create(group);
    reactive::bind_label_text(mode_label, view_model().mode_name_subject(), "프로필: %s");
    auto* mode_font = assets().load_standard_font(20);
    lv_obj_set_style_text_font(mode_label, mode_font ? mode_font : &lv_font_montserrat_20, 0);
    reactive::bind_theme(mode_label, view_model().dark_mode_subject(), reactive::ThemeRole::Text);

    auto* status_label = lv_label_create(group);
    reactive::bind_label_text(status_label, view_model().status_line_subject(), nullptr);
    auto* status_font = assets().load_standard_font(14, app::StandardFontWeight::Regular);
    lv_obj_set_style_text_font(status_label, status_font ? status_font : &lv_font_montserrat_14, 0);
    reactive::bind_theme(status_label, view_model().dark_mode_subject(), reactive::ThemeRole::Text);

    auto* source_label = lv_label_create(group);
    reactive::bind_label_text(source_label, view_model().source_line_subject(), nullptr);
    auto* source_font = assets().load_standard_font(14, app::StandardFontWeight::Regular);
    lv_obj_set_style_text_font(source_label, source_font ? source_font : &lv_font_montserrat_14, 0);
    reactive::bind_theme(source_label, view_model().dark_mode_subject(), reactive::ThemeRole::Text);
}

} // namespace screen