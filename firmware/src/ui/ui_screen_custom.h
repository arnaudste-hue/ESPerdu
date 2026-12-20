#pragma once

#include <lvgl.h>
#include "../core/telemetry.h"
#include "../core/custom_screens.h"
#include "ui_status_bar.h"

namespace esperdu::ui {

class ScreenCustom {
public:
    lv_obj_t* create();
    void setPageIndex(size_t page_idx);
    size_t pageIndex() const { return page_idx_; }
    void update(const TelemetrySnapshot& snap);

private:
    void rebuildLayout();

    lv_obj_t* scr_ = nullptr;
    StatusBar status_bar_{};
    lv_obj_t* container_ = nullptr;
    lv_obj_t* lbl_title_ = nullptr;

    lv_obj_t* lbl_hdr_[kMaxFieldsPerPage] = {};
    lv_obj_t* lbl_val_[kMaxFieldsPerPage] = {};
    lv_obj_t* lbl_unit_[kMaxFieldsPerPage] = {};

    size_t page_idx_ = 0;
    size_t active_slots_ = 0;
    uint32_t built_rev_ = 0;
    size_t built_page_idx_ = 99;
};

} // namespace esperdu::ui
