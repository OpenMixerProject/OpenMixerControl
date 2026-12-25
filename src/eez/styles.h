#ifndef EEZ_LVGL_UI_STYLES_H
#define EEZ_LVGL_UI_STYLES_H

#include <../../../lib_ext/lvgl/lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

// Style: tabview_nopad
lv_style_t *get_style_tabview_nopad_MAIN_DEFAULT();
void add_style_tabview_nopad(lv_obj_t *obj);
void remove_style_tabview_nopad(lv_obj_t *obj);

// Style: tab_nopad
lv_style_t *get_style_tab_nopad_MAIN_DEFAULT();
void add_style_tab_nopad(lv_obj_t *obj);
void remove_style_tab_nopad(lv_obj_t *obj);

// Style: slider_fader
lv_style_t *get_style_slider_fader_KNOB_DEFAULT();
lv_style_t *get_style_slider_fader_INDICATOR_DEFAULT();
lv_style_t *get_style_slider_fader_MAIN_DEFAULT();
void add_style_slider_fader(lv_obj_t *obj);
void remove_style_slider_fader(lv_obj_t *obj);

// Style: slider_fader_solo
lv_style_t *get_style_slider_fader_solo_MAIN_DEFAULT();
lv_style_t *get_style_slider_fader_solo_INDICATOR_DEFAULT();
lv_style_t *get_style_slider_fader_solo_KNOB_DEFAULT();
void add_style_slider_fader_solo(lv_obj_t *obj);
void remove_style_slider_fader_solo(lv_obj_t *obj);

// Style: slider_fader_mute
lv_style_t *get_style_slider_fader_mute_KNOB_DEFAULT();
lv_style_t *get_style_slider_fader_mute_INDICATOR_DEFAULT();
lv_style_t *get_style_slider_fader_mute_MAIN_DEFAULT();
void add_style_slider_fader_mute(lv_obj_t *obj);
void remove_style_slider_fader_mute(lv_obj_t *obj);

// Style: slider_config
lv_style_t *get_style_slider_config_KNOB_DEFAULT();
lv_style_t *get_style_slider_config_INDICATOR_DEFAULT();
lv_style_t *get_style_slider_config_MAIN_DEFAULT();
void add_style_slider_config(lv_obj_t *obj);
void remove_style_slider_config(lv_obj_t *obj);

// Style: label_bg_yellow
lv_style_t *get_style_label_bg_yellow_MAIN_DEFAULT();
void add_style_label_bg_yellow(lv_obj_t *obj);
void remove_style_label_bg_yellow(lv_obj_t *obj);

// Style: roller_standard
lv_style_t *get_style_roller_standard_MAIN_DEFAULT();
lv_style_t *get_style_roller_standard_MAIN_DISABLED();
lv_style_t *get_style_roller_standard_SELECTED_DEFAULT();
lv_style_t *get_style_roller_standard_SELECTED_DISABLED();
void add_style_roller_standard(lv_obj_t *obj);
void remove_style_roller_standard(lv_obj_t *obj);

// Style: ui_card
lv_style_t *get_style_ui_card_MAIN_DEFAULT();
lv_style_t *get_style_ui_card_MAIN_CHECKED();
void add_style_ui_card(lv_obj_t *obj);
void remove_style_ui_card(lv_obj_t *obj);

// Style: ui_flat
lv_style_t *get_style_ui_flat_MAIN_DEFAULT();
void add_style_ui_flat(lv_obj_t *obj);
void remove_style_ui_flat(lv_obj_t *obj);

// Style: ui_canvas
lv_style_t *get_style_ui_canvas_MAIN_DEFAULT();
void add_style_ui_canvas(lv_obj_t *obj);
void remove_style_ui_canvas(lv_obj_t *obj);

// Style: ui_cell
lv_style_t *get_style_ui_cell_MAIN_DEFAULT();
lv_style_t *get_style_ui_cell_MAIN_CHECKED();
lv_style_t *get_style_ui_cell_MAIN_USER_1();
void add_style_ui_cell(lv_obj_t *obj);
void remove_style_ui_cell(lv_obj_t *obj);

// Style: ui_encoder
lv_style_t *get_style_ui_encoder_MAIN_DEFAULT();
void add_style_ui_encoder(lv_obj_t *obj);
void remove_style_ui_encoder(lv_obj_t *obj);

// Style: ui_name
lv_style_t *get_style_ui_name_MAIN_DEFAULT();
lv_style_t *get_style_ui_name_MAIN_CHECKED();
void add_style_ui_name(lv_obj_t *obj);
void remove_style_ui_name(lv_obj_t *obj);

// Style: ui_value
lv_style_t *get_style_ui_value_MAIN_DEFAULT();
lv_style_t *get_style_ui_value_MAIN_CHECKED();
void add_style_ui_value(lv_obj_t *obj);
void remove_style_ui_value(lv_obj_t *obj);

// Style: ui_big
lv_style_t *get_style_ui_big_MAIN_DEFAULT();
void add_style_ui_big(lv_obj_t *obj);
void remove_style_ui_big(lv_obj_t *obj);

// Style: ui_title
lv_style_t *get_style_ui_title_MAIN_DEFAULT();
void add_style_ui_title(lv_obj_t *obj);
void remove_style_ui_title(lv_obj_t *obj);

// Style: ui_pill
lv_style_t *get_style_ui_pill_MAIN_DEFAULT();
lv_style_t *get_style_ui_pill_MAIN_CHECKED();
lv_style_t *get_style_ui_pill_MAIN_USER_1();
void add_style_ui_pill(lv_obj_t *obj);
void remove_style_ui_pill(lv_obj_t *obj);

// Style: ui_tab
lv_style_t *get_style_ui_tab_MAIN_DEFAULT();
lv_style_t *get_style_ui_tab_MAIN_CHECKED();
void add_style_ui_tab(lv_obj_t *obj);
void remove_style_ui_tab(lv_obj_t *obj);

// Style: ui_chip
lv_style_t *get_style_ui_chip_MAIN_DEFAULT();
lv_style_t *get_style_ui_chip_MAIN_CHECKED();
lv_style_t *get_style_ui_chip_MAIN_USER_1();
void add_style_ui_chip(lv_obj_t *obj);
void remove_style_ui_chip(lv_obj_t *obj);

// Style: ui_bar
lv_style_t *get_style_ui_bar_MAIN_DEFAULT();
lv_style_t *get_style_ui_bar_INDICATOR_DEFAULT();
void add_style_ui_bar(lv_obj_t *obj);
void remove_style_ui_bar(lv_obj_t *obj);

#ifdef __cplusplus
}
#endif

#endif /*EEZ_LVGL_UI_STYLES_H*/