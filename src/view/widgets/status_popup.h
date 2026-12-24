/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "base_widget.h"
#include "base_viewmodel.h"

#include <array>

namespace app {
class AssetManager;
}

namespace view::widgets {

class StatusPopup : public BaseWidgets {
public:
    StatusPopup(lv_obj_t* parent,
                viewmodel::BaseViewModel& view_model,
                app::AssetManager& assets);

    void build() override;
    void show();
    void hide();
    bool visible() const;

private:
    static void backdrop_clicked_cb(lv_event_t* event);
    static void theme_observer_cb(lv_observer_t* observer, lv_subject_t* subject);
    void apply_theme();

    viewmodel::BaseViewModel& view_model_;
    app::AssetManager& assets_;
    lv_obj_t* panel_{nullptr};
    lv_obj_t* title_{nullptr};
    lv_obj_t* battery_bar_{nullptr};
    std::array<lv_obj_t*, 8> rows_{};
};

} // namespace view::widgets
