#include "ui_screen_custom.h"
#include "ui_theme.h"
#include "boards/board_config.h"

namespace esperdu::ui {

lv_obj_t* ScreenCustom::create() {
    scr_ = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(scr_, col(kColBlack), 0);
    lv_obj_set_style_bg_opa(scr_, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr_, LV_OBJ_FLAG_SCROLLABLE);

    status_bar_.create(scr_);

    lbl_title_ = lv_label_create(scr_);
    lv_label_set_text(lbl_title_, "ECRAN PERSO");
    lv_obj_set_style_text_font(lbl_title_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_title_, col(kColCyan), 0);
    lv_obj_set_pos(lbl_title_, 14, 48);

    container_ = lv_obj_create(scr_);
    lv_obj_set_size(container_, DISPLAY_WIDTH, DISPLAY_HEIGHT - 70);
    lv_obj_set_pos(container_, 0, 70);
    lv_obj_set_style_bg_color(container_, col(kColBlack), 0);
    lv_obj_set_style_border_width(container_, 0, 0);
    lv_obj_set_style_pad_all(container_, 0, 0);
    lv_obj_clear_flag(container_, LV_OBJ_FLAG_SCROLLABLE);

    rebuildLayout();
    return scr_;
}

void ScreenCustom::setPageIndex(size_t page_idx) {
    page_idx_ = page_idx;
}

void ScreenCustom::rebuildLayout() {
    if (!container_) return;
    lv_obj_clean(container_);

    const auto& cfg = g_custom_screens.page(page_idx_);
    lv_label_set_text(lbl_title_, cfg.title);

    const int pad = 10;
    const int avail_w = DISPLAY_WIDTH - pad * 3;
    const int col_w = avail_w / 2;
    const int avail_h = DISPLAY_HEIGHT - 70 - pad;

    auto makeSlot = [&](size_t idx, int x, int y, int w, int h, bool hero) {
        lv_obj_t* card = lv_obj_create(container_);
        styleDarkCard(card, 14);
        lv_obj_set_size(card, w, h);
        lv_obj_set_pos(card, x, y);

        lbl_hdr_[idx] = lv_label_create(card);
        lv_label_set_text(lbl_hdr_[idx], "---");
        lv_obj_set_style_text_font(lbl_hdr_[idx], &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lbl_hdr_[idx], col(kColTextMuted), 0);
        lv_obj_align(lbl_hdr_[idx], LV_ALIGN_TOP_MID, 0, 0);

        lbl_val_[idx] = lv_label_create(card);
        lv_label_set_text(lbl_val_[idx], "--");
        lv_obj_set_style_text_font(lbl_val_[idx],
            hero ? &lv_font_montserrat_48 : &lv_font_montserrat_36, 0);
        lv_obj_set_style_text_color(lbl_val_[idx], col(kColTextMain), 0);
        lv_obj_align(lbl_val_[idx], LV_ALIGN_CENTER, 0, 2);

        lbl_unit_[idx] = lv_label_create(card);
        lv_label_set_text(lbl_unit_[idx], "");
        lv_obj_set_style_text_font(lbl_unit_[idx], &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lbl_unit_[idx], col(kColTextMuted), 0);
        lv_obj_align(lbl_unit_[idx], LV_ALIGN_BOTTOM_MID, 0, 0);
    };

    if (cfg.layout == CustomLayout::GRID_2X2) {
        active_slots_ = 4;
        const int row_h = (avail_h - pad * 2) / 2;
        for (size_t i = 0; i < 4; ++i) {
            const int x = pad + static_cast<int>(i % 2) * (col_w + pad);
            const int y = static_cast<int>(i / 2) * (row_h + pad);
            makeSlot(i, x, y, col_w, row_h, false);
        }
    } else if (cfg.layout == CustomLayout::GRID_2X3) {
        active_slots_ = 6;
        const int row_h = (avail_h - pad * 3) / 3;
        for (size_t i = 0; i < 6; ++i) {
            const int x = pad + static_cast<int>(i % 2) * (col_w + pad);
            const int y = static_cast<int>(i / 2) * (row_h + pad);
            makeSlot(i, x, y, col_w, row_h, false);
        }
    } else {
        // HERO_1_PLUS_4: 1 huge full-width top card + 2x2 grid below
        active_slots_ = 5;
        const int hero_h = 166;
        const int rem_h = avail_h - hero_h - pad * 3;
        const int row_h = rem_h / 2;
        makeSlot(0, pad, 0, DISPLAY_WIDTH - pad * 2, hero_h, true);
        for (size_t i = 0; i < 4; ++i) {
            const int x = pad + static_cast<int>(i % 2) * (col_w + pad);
            const int y = hero_h + pad + static_cast<int>(i / 2) * (row_h + pad);
            makeSlot(i + 1, x, y, col_w, row_h, false);
        }
    }

    built_rev_ = g_custom_screens.revision();
    built_page_idx_ = page_idx_;
}

void ScreenCustom::update(const TelemetrySnapshot& snap) {
    if (!scr_) return;
    status_bar_.update(snap);

    if (built_rev_ != g_custom_screens.revision() || built_page_idx_ != page_idx_) {
        rebuildLayout();
    }

    const auto& cfg = g_custom_screens.page(page_idx_);
    for (size_t i = 0; i < active_slots_ && i < kMaxFieldsPerPage; ++i) {
        const FormattedMetric m = formatDataField(cfg.fields[i], snap);
        lv_label_set_text(lbl_hdr_[i], m.label);
        lv_label_set_text(lbl_val_[i], m.value);
        lv_obj_set_style_text_color(lbl_val_[i], col(m.accent_hex), 0);
        lv_label_set_text(lbl_unit_[i], m.unit);
    }
}

} // namespace esperdu::ui
