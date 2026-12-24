/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "status_popup.h"

#include "asset_manager.h"
#include "base_viewmodel.h"
#include "bindings.h"
#include "theme.h"

namespace view::widgets {

StatusPopup::StatusPopup(lv_obj_t* parent,
                         viewmodel::BaseViewModel& view_model,
                         app::AssetManager& assets)
    : BaseWidgets(parent), view_model_(view_model), assets_(assets) {}

void StatusPopup::build() {
    if (core_obj_ || !parent_) {
        return;
    }

    core_obj_ = lv_obj_create(parent_);
    lv_obj_remove_style_all(core_obj_);
    lv_obj_set_size(core_obj_, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(core_obj_, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(core_obj_, LV_OPA_50, 0);
    lv_obj_add_flag(core_obj_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(core_obj_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(core_obj_, backdrop_clicked_cb, LV_EVENT_CLICKED, this);

    panel_ = lv_obj_create(core_obj_);
    lv_obj_remove_style_all(panel_);
    lv_obj_set_size(panel_, 300, 166);
    lv_obj_center(panel_);
    lv_obj_set_style_radius(panel_, 6, 0);
    lv_obj_set_style_bg_opa(panel_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(panel_, 1, 0);
    lv_obj_set_style_shadow_width(panel_, 14, 0);
    lv_obj_set_style_shadow_opa(panel_, LV_OPA_20, 0);
    lv_obj_set_style_pad_all(panel_, 0, 0);
    lv_obj_clear_flag(panel_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_CLICKABLE);

    title_ = lv_label_create(panel_);
    lv_label_set_text(title_, "현재 상태");
    auto* title_font = assets_.load_standard_font(13);
    lv_obj_set_style_text_font(title_, title_font ? title_font : &lv_font_montserrat_14, 0);
    lv_obj_align(title_, LV_ALIGN_TOP_LEFT, 12, 5);

    battery_bar_ = lv_bar_create(panel_);
    lv_obj_set_size(battery_bar_, 76, 8);
    lv_bar_set_range(battery_bar_, 0, 100);
    lv_obj_align(battery_bar_, LV_ALIGN_TOP_RIGHT, -12, 13);
    reactive::bind_bar_value(battery_bar_, view_model_.battery_percent_subject());

    auto* rows = lv_obj_create(panel_);
    lv_obj_remove_style_all(rows);
    lv_obj_set_size(rows, 272, 138);
    lv_obj_align(rows, LV_ALIGN_TOP_MID, 0, 26);
    lv_obj_set_flex_flow(rows, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(rows, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(rows, 0, 0);
    lv_obj_clear_flag(rows, LV_OBJ_FLAG_SCROLLABLE);

    auto* row_font = assets_.load_standard_font(11, app::StandardFontWeight::Regular);
    for (size_t i = 0; i < rows_.size(); ++i) {
        rows_[i] = lv_label_create(rows);
        lv_obj_set_style_text_font(rows_[i], row_font ? row_font : &lv_font_montserrat_12, 0);
        lv_obj_set_width(rows_[i], LV_PCT(100));
    }

    reactive::bind_label_text(rows_[0], view_model_.profile_line_subject(), nullptr);
    reactive::bind_label_text(rows_[1], view_model_.status_line_subject(), nullptr);
    reactive::bind_label_text(rows_[2], view_model_.source_battery_line_subject(), nullptr);
    reactive::bind_label_text(rows_[3], view_model_.battery_detail_subject(), nullptr);
    reactive::bind_label_text(rows_[4], view_model_.battery_health_subject(), nullptr);
    reactive::bind_label_text(rows_[5], view_model_.thermal_line_subject(), nullptr);
    reactive::bind_label_text(rows_[6], view_model_.wifi_line_subject(), nullptr);
    reactive::bind_label_text(rows_[7], view_model_.screen_line_subject(), nullptr);

    lv_subject_add_observer_obj(view_model_.dark_mode_subject(),
                                theme_observer_cb,
                                core_obj_,
                                this);
    apply_theme();
    hide();
}

void StatusPopup::show() {
    if (!core_obj_) {
        build();
    }
    if (!core_obj_) {
        return;
    }
    apply_theme();
    lv_obj_move_foreground(core_obj_);
    lv_obj_remove_flag(core_obj_, LV_OBJ_FLAG_HIDDEN);
}

void StatusPopup::hide() {
    if (core_obj_ && lv_obj_is_valid(core_obj_)) {
        lv_obj_add_flag(core_obj_, LV_OBJ_FLAG_HIDDEN);
    }
}

bool StatusPopup::visible() const {
    return core_obj_ && lv_obj_is_valid(core_obj_) &&
           !lv_obj_has_flag(core_obj_, LV_OBJ_FLAG_HIDDEN);
}

void StatusPopup::apply_theme() {
    if (!panel_) {
        return;
    }
    const auto colors = view::palette(view_model_.is_dark_mode());
    lv_obj_set_style_bg_color(panel_, colors.surface, 0);
    lv_obj_set_style_border_color(panel_, colors.border, 0);
    lv_obj_set_style_shadow_color(panel_, lv_color_black(), 0);
    lv_obj_set_style_text_color(title_, colors.text, 0);
    for (auto* label : rows_) {
        if (label) {
            lv_obj_set_style_text_color(label, colors.text, 0);
        }
    }
    if (battery_bar_) {
        lv_obj_set_style_bg_color(battery_bar_, colors.border, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(battery_bar_, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_bg_color(battery_bar_, colors.primary, LV_PART_INDICATOR);
        lv_obj_set_style_bg_opa(battery_bar_, LV_OPA_COVER, LV_PART_INDICATOR);
    }
}

void StatusPopup::backdrop_clicked_cb(lv_event_t* event) {
    auto* popup = static_cast<StatusPopup*>(lv_event_get_user_data(event));
    if (popup && lv_event_get_target(event) == popup->core_obj_) {
        popup->hide();
    }
}

void StatusPopup::theme_observer_cb(lv_observer_t* observer, lv_subject_t*) {
    auto* popup = static_cast<StatusPopup*>(lv_observer_get_user_data(observer));
    if (popup) {
        popup->apply_theme();
    }
}

} // namespace view::widgets
