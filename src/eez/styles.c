#include "styles.h"
#include "images.h"
#include "fonts.h"

#include "ui.h"
#include "screens.h"

//
// Style: tabview_nopad
//

void init_style_tabview_nopad_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_pad_bottom(style, 0);
    lv_style_set_pad_left(style, 0);
    lv_style_set_pad_right(style, 0);
    lv_style_set_pad_row(style, 0);
    lv_style_set_pad_column(style, 0);
    lv_style_set_pad_top(style, 0);
};

lv_style_t *get_style_tabview_nopad_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_tabview_nopad_MAIN_DEFAULT(style);
    }
    return style;
};

void add_style_tabview_nopad(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_tabview_nopad_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

void remove_style_tabview_nopad(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_tabview_nopad_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

//
// Style: tab_nopad
//

void init_style_tab_nopad_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_pad_bottom(style, 0);
    lv_style_set_pad_left(style, 0);
    lv_style_set_pad_right(style, 0);
    lv_style_set_pad_row(style, 0);
    lv_style_set_pad_column(style, 0);
    lv_style_set_pad_top(style, 0);
};

lv_style_t *get_style_tab_nopad_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_tab_nopad_MAIN_DEFAULT(style);
    }
    return style;
};

void add_style_tab_nopad(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_tab_nopad_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

void remove_style_tab_nopad(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_tab_nopad_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

//
// Style: slider_fader
//

void init_style_slider_fader_KNOB_DEFAULT(lv_style_t *style) {
    lv_style_set_radius(style, 0);
    lv_style_set_bg_color(style, lv_color_hex(0x838383));
};

lv_style_t *get_style_slider_fader_KNOB_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_slider_fader_KNOB_DEFAULT(style);
    }
    return style;
};

void init_style_slider_fader_INDICATOR_DEFAULT(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0xffffff));
    lv_style_set_bg_opa(style, 51);
};

lv_style_t *get_style_slider_fader_INDICATOR_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_slider_fader_INDICATOR_DEFAULT(style);
    }
    return style;
};

void init_style_slider_fader_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0xffffff));
};

lv_style_t *get_style_slider_fader_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_slider_fader_MAIN_DEFAULT(style);
    }
    return style;
};

void add_style_slider_fader(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_slider_fader_KNOB_DEFAULT(), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_slider_fader_INDICATOR_DEFAULT(), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_slider_fader_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

void remove_style_slider_fader(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_slider_fader_KNOB_DEFAULT(), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_slider_fader_INDICATOR_DEFAULT(), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_slider_fader_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

//
// Style: slider_fader_solo
//

void init_style_slider_fader_solo_MAIN_DEFAULT(lv_style_t *style) {
    init_style_slider_fader_MAIN_DEFAULT(style);
    
    lv_style_set_bg_color(style, lv_color_hex(0xffff00));
    lv_style_set_bg_opa(style, 255);
};

lv_style_t *get_style_slider_fader_solo_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_slider_fader_solo_MAIN_DEFAULT(style);
    }
    return style;
};

void init_style_slider_fader_solo_INDICATOR_DEFAULT(lv_style_t *style) {
    init_style_slider_fader_INDICATOR_DEFAULT(style);
    
    lv_style_set_bg_color(style, lv_color_hex(0xffff00));
    lv_style_set_bg_opa(style, 51);
};

lv_style_t *get_style_slider_fader_solo_INDICATOR_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_slider_fader_solo_INDICATOR_DEFAULT(style);
    }
    return style;
};

void init_style_slider_fader_solo_KNOB_DEFAULT(lv_style_t *style) {
    init_style_slider_fader_KNOB_DEFAULT(style);
    
    lv_style_set_radius(style, 0);
    lv_style_set_bg_color(style, lv_color_hex(0x838383));
};

lv_style_t *get_style_slider_fader_solo_KNOB_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_slider_fader_solo_KNOB_DEFAULT(style);
    }
    return style;
};

void add_style_slider_fader_solo(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_slider_fader_solo_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_slider_fader_solo_INDICATOR_DEFAULT(), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_slider_fader_solo_KNOB_DEFAULT(), LV_PART_KNOB | LV_STATE_DEFAULT);
};

void remove_style_slider_fader_solo(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_slider_fader_solo_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_slider_fader_solo_INDICATOR_DEFAULT(), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_slider_fader_solo_KNOB_DEFAULT(), LV_PART_KNOB | LV_STATE_DEFAULT);
};

//
// Style: slider_fader_mute
//

void init_style_slider_fader_mute_KNOB_DEFAULT(lv_style_t *style) {
    init_style_slider_fader_KNOB_DEFAULT(style);
    
    lv_style_set_bg_color(style, lv_color_hex(0xff0000));
    lv_style_set_radius(style, 0);
};

lv_style_t *get_style_slider_fader_mute_KNOB_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_slider_fader_mute_KNOB_DEFAULT(style);
    }
    return style;
};

void init_style_slider_fader_mute_INDICATOR_DEFAULT(lv_style_t *style) {
    init_style_slider_fader_INDICATOR_DEFAULT(style);
    
    lv_style_set_bg_color(style, lv_color_hex(0xffffff));
    lv_style_set_bg_opa(style, 51);
};

lv_style_t *get_style_slider_fader_mute_INDICATOR_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_slider_fader_mute_INDICATOR_DEFAULT(style);
    }
    return style;
};

void init_style_slider_fader_mute_MAIN_DEFAULT(lv_style_t *style) {
    init_style_slider_fader_MAIN_DEFAULT(style);
    
    lv_style_set_bg_color(style, lv_color_hex(0xffffff));
};

lv_style_t *get_style_slider_fader_mute_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_slider_fader_mute_MAIN_DEFAULT(style);
    }
    return style;
};

void add_style_slider_fader_mute(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_slider_fader_mute_KNOB_DEFAULT(), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_slider_fader_mute_INDICATOR_DEFAULT(), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_slider_fader_mute_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

void remove_style_slider_fader_mute(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_slider_fader_mute_KNOB_DEFAULT(), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_slider_fader_mute_INDICATOR_DEFAULT(), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_slider_fader_mute_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

//
// Style: slider_config
//

void init_style_slider_config_KNOB_DEFAULT(lv_style_t *style) {
    init_style_slider_fader_KNOB_DEFAULT(style);
    
    lv_style_set_pad_left(style, 0);
    lv_style_set_pad_right(style, 0);
    lv_style_set_radius(style, 0);
    lv_style_set_bg_color(style, lv_color_hex(0x838383));
};

lv_style_t *get_style_slider_config_KNOB_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_slider_config_KNOB_DEFAULT(style);
    }
    return style;
};

void init_style_slider_config_INDICATOR_DEFAULT(lv_style_t *style) {
    init_style_slider_fader_INDICATOR_DEFAULT(style);
    
    lv_style_set_bg_opa(style, 255);
    lv_style_set_bg_color(style, lv_color_hex(0xffff00));
    lv_style_set_radius(style, 0);
};

lv_style_t *get_style_slider_config_INDICATOR_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_slider_config_INDICATOR_DEFAULT(style);
    }
    return style;
};

void init_style_slider_config_MAIN_DEFAULT(lv_style_t *style) {
    init_style_slider_fader_MAIN_DEFAULT(style);
    
    lv_style_set_bg_color(style, lv_color_hex(0xffffff));
    lv_style_set_bg_opa(style, 100);
    lv_style_set_radius(style, 0);
};

lv_style_t *get_style_slider_config_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_slider_config_MAIN_DEFAULT(style);
    }
    return style;
};

void add_style_slider_config(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_slider_config_KNOB_DEFAULT(), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_slider_config_INDICATOR_DEFAULT(), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_slider_config_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

void remove_style_slider_config(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_slider_config_KNOB_DEFAULT(), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_slider_config_INDICATOR_DEFAULT(), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_slider_config_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

//
// Style: label_bg_yellow
//

void init_style_label_bg_yellow_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0xffff00));
    lv_style_set_bg_opa(style, 255);
    lv_style_set_text_color(style, lv_color_hex(0x000000));
};

lv_style_t *get_style_label_bg_yellow_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_label_bg_yellow_MAIN_DEFAULT(style);
    }
    return style;
};

void add_style_label_bg_yellow(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_label_bg_yellow_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

void remove_style_label_bg_yellow(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_label_bg_yellow_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

//
// Style: roller_standard
//

void init_style_roller_standard_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_pad_top(style, 0);
    lv_style_set_pad_bottom(style, 0);
    lv_style_set_pad_left(style, 0);
    lv_style_set_pad_right(style, 0);
    lv_style_set_radius(style, 6);
    lv_style_set_border_width(style, 1);
    lv_style_set_border_color(style, lv_color_hex(0x2d343c));
    lv_style_set_bg_color(style, lv_color_hex(0x1b2026));
    lv_style_set_bg_opa(style, 255);
    lv_style_set_text_color(style, lv_color_hex(0x97a1ac));
    lv_style_set_text_font(style, &lv_font_montserrat_12);
    lv_style_set_text_line_space(style, 10);
};

lv_style_t *get_style_roller_standard_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_roller_standard_MAIN_DEFAULT(style);
    }
    return style;
};

void init_style_roller_standard_MAIN_DISABLED(lv_style_t *style) {
    lv_style_set_bg_opa(style, 0);
    lv_style_set_text_opa(style, 0);
};

lv_style_t *get_style_roller_standard_MAIN_DISABLED() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_roller_standard_MAIN_DISABLED(style);
    }
    return style;
};

void init_style_roller_standard_SELECTED_DEFAULT(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0xf0a020));
    lv_style_set_bg_opa(style, 255);
    lv_style_set_text_color(style, lv_color_hex(0x101010));
    lv_style_set_text_font(style, &lv_font_montserrat_12);
};

lv_style_t *get_style_roller_standard_SELECTED_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_roller_standard_SELECTED_DEFAULT(style);
    }
    return style;
};

void init_style_roller_standard_SELECTED_DISABLED(lv_style_t *style) {
    lv_style_set_bg_opa(style, 0);
};

lv_style_t *get_style_roller_standard_SELECTED_DISABLED() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_roller_standard_SELECTED_DISABLED(style);
    }
    return style;
};

void add_style_roller_standard(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_roller_standard_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_roller_standard_MAIN_DISABLED(), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_add_style(obj, get_style_roller_standard_SELECTED_DEFAULT(), LV_PART_SELECTED | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_roller_standard_SELECTED_DISABLED(), LV_PART_SELECTED | LV_STATE_DISABLED);
};

void remove_style_roller_standard(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_roller_standard_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_roller_standard_MAIN_DISABLED(), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_remove_style(obj, get_style_roller_standard_SELECTED_DEFAULT(), LV_PART_SELECTED | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_roller_standard_SELECTED_DISABLED(), LV_PART_SELECTED | LV_STATE_DISABLED);
};

//
// Style: ui_card
//

void init_style_ui_card_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0x1b2026));
    lv_style_set_bg_opa(style, 255);
    lv_style_set_border_color(style, lv_color_hex(0x2d343c));
    lv_style_set_border_width(style, 1);
    lv_style_set_radius(style, 6);
    lv_style_set_pad_top(style, 0);
    lv_style_set_pad_bottom(style, 0);
    lv_style_set_pad_left(style, 0);
    lv_style_set_pad_right(style, 0);
};

lv_style_t *get_style_ui_card_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_card_MAIN_DEFAULT(style);
    }
    return style;
};

void init_style_ui_card_MAIN_CHECKED(lv_style_t *style) {
    lv_style_set_border_color(style, lv_color_hex(0xf0a020));
    lv_style_set_bg_color(style, lv_color_hex(0x2a2519));
};

lv_style_t *get_style_ui_card_MAIN_CHECKED() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_card_MAIN_CHECKED(style);
    }
    return style;
};

void add_style_ui_card(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_ui_card_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_ui_card_MAIN_CHECKED(), LV_PART_MAIN | LV_STATE_CHECKED);
};

void remove_style_ui_card(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_ui_card_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_ui_card_MAIN_CHECKED(), LV_PART_MAIN | LV_STATE_CHECKED);
};

//
// Style: ui_flat
//

void init_style_ui_flat_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_border_width(style, 0);
    lv_style_set_radius(style, 0);
    lv_style_set_pad_top(style, 0);
    lv_style_set_pad_bottom(style, 0);
    lv_style_set_pad_left(style, 0);
    lv_style_set_pad_right(style, 0);
    lv_style_set_bg_color(style, lv_color_hex(0x101317));
    lv_style_set_bg_opa(style, 255);
};

lv_style_t *get_style_ui_flat_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_flat_MAIN_DEFAULT(style);
    }
    return style;
};

void add_style_ui_flat(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_ui_flat_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

void remove_style_ui_flat(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_ui_flat_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

//
// Style: ui_canvas
//

void init_style_ui_canvas_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0x0c0e10));
    lv_style_set_bg_opa(style, 255);
    lv_style_set_border_color(style, lv_color_hex(0x2d343c));
    lv_style_set_border_width(style, 1);
    lv_style_set_radius(style, 0);
    lv_style_set_pad_top(style, 0);
    lv_style_set_pad_bottom(style, 0);
    lv_style_set_pad_left(style, 0);
    lv_style_set_pad_right(style, 0);
};

lv_style_t *get_style_ui_canvas_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_canvas_MAIN_DEFAULT(style);
    }
    return style;
};

void add_style_ui_canvas(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_ui_canvas_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

void remove_style_ui_canvas(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_ui_canvas_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

//
// Style: ui_cell
//

void init_style_ui_cell_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0x1b2026));
    lv_style_set_bg_opa(style, 255);
    lv_style_set_border_color(style, lv_color_hex(0x2d343c));
    lv_style_set_border_width(style, 1);
    lv_style_set_radius(style, 6);
    lv_style_set_pad_top(style, 0);
    lv_style_set_pad_bottom(style, 0);
    lv_style_set_pad_left(style, 0);
    lv_style_set_pad_right(style, 0);
};

lv_style_t *get_style_ui_cell_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_cell_MAIN_DEFAULT(style);
    }
    return style;
};

void init_style_ui_cell_MAIN_CHECKED(lv_style_t *style) {
    lv_style_set_border_color(style, lv_color_hex(0xf0a020));
    lv_style_set_bg_color(style, lv_color_hex(0x2a2519));
};

lv_style_t *get_style_ui_cell_MAIN_CHECKED() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_cell_MAIN_CHECKED(style);
    }
    return style;
};

void init_style_ui_cell_MAIN_USER_1(lv_style_t *style) {
    lv_style_set_border_color(style, lv_color_hex(0x38b45a));
    lv_style_set_bg_color(style, lv_color_hex(0x18281d));
};

lv_style_t *get_style_ui_cell_MAIN_USER_1() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_cell_MAIN_USER_1(style);
    }
    return style;
};

void add_style_ui_cell(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_ui_cell_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_ui_cell_MAIN_CHECKED(), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_add_style(obj, get_style_ui_cell_MAIN_USER_1(), LV_PART_MAIN | LV_STATE_USER_1);
};

void remove_style_ui_cell(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_ui_cell_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_ui_cell_MAIN_CHECKED(), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_remove_style(obj, get_style_ui_cell_MAIN_USER_1(), LV_PART_MAIN | LV_STATE_USER_1);
};

//
// Style: ui_encoder
//

void init_style_ui_encoder_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0x1b2026));
    lv_style_set_bg_opa(style, 255);
    lv_style_set_border_color(style, lv_color_hex(0x2d343c));
    lv_style_set_border_width(style, 1);
    lv_style_set_radius(style, 4);
    lv_style_set_pad_top(style, 0);
    lv_style_set_pad_bottom(style, 0);
    lv_style_set_pad_left(style, 0);
    lv_style_set_pad_right(style, 0);
};

lv_style_t *get_style_ui_encoder_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_encoder_MAIN_DEFAULT(style);
    }
    return style;
};

void add_style_ui_encoder(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_ui_encoder_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

void remove_style_ui_encoder(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_ui_encoder_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

//
// Style: ui_name
//

void init_style_ui_name_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_text_color(style, lv_color_hex(0x97a1ac));
    lv_style_set_text_font(style, &lv_font_montserrat_12);
};

lv_style_t *get_style_ui_name_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_name_MAIN_DEFAULT(style);
    }
    return style;
};

void init_style_ui_name_MAIN_CHECKED(lv_style_t *style) {
    lv_style_set_text_color(style, lv_color_hex(0xf0a020));
};

lv_style_t *get_style_ui_name_MAIN_CHECKED() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_name_MAIN_CHECKED(style);
    }
    return style;
};

void add_style_ui_name(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_ui_name_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_ui_name_MAIN_CHECKED(), LV_PART_MAIN | LV_STATE_CHECKED);
};

void remove_style_ui_name(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_ui_name_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_ui_name_MAIN_CHECKED(), LV_PART_MAIN | LV_STATE_CHECKED);
};

//
// Style: ui_value
//

void init_style_ui_value_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_text_color(style, lv_color_hex(0xe9edf1));
    lv_style_set_text_font(style, &lv_font_montserrat_18);
};

lv_style_t *get_style_ui_value_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_value_MAIN_DEFAULT(style);
    }
    return style;
};

void init_style_ui_value_MAIN_CHECKED(lv_style_t *style) {
    lv_style_set_text_color(style, lv_color_hex(0xf0a020));
};

lv_style_t *get_style_ui_value_MAIN_CHECKED() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_value_MAIN_CHECKED(style);
    }
    return style;
};

void add_style_ui_value(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_ui_value_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_ui_value_MAIN_CHECKED(), LV_PART_MAIN | LV_STATE_CHECKED);
};

void remove_style_ui_value(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_ui_value_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_ui_value_MAIN_CHECKED(), LV_PART_MAIN | LV_STATE_CHECKED);
};

//
// Style: ui_big
//

void init_style_ui_big_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_text_color(style, lv_color_hex(0xe9edf1));
    lv_style_set_text_font(style, &lv_font_montserrat_32);
};

lv_style_t *get_style_ui_big_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_big_MAIN_DEFAULT(style);
    }
    return style;
};

void add_style_ui_big(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_ui_big_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

void remove_style_ui_big(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_ui_big_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

//
// Style: ui_title
//

void init_style_ui_title_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_text_color(style, lv_color_hex(0xe9edf1));
    lv_style_set_text_font(style, &lv_font_montserrat_16);
};

lv_style_t *get_style_ui_title_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_title_MAIN_DEFAULT(style);
    }
    return style;
};

void add_style_ui_title(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_ui_title_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

void remove_style_ui_title(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_ui_title_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
};

//
// Style: ui_pill
//

void init_style_ui_pill_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0x2d343c));
    lv_style_set_bg_opa(style, 255);
    lv_style_set_text_color(style, lv_color_hex(0xe9edf1));
    lv_style_set_radius(style, 4);
    lv_style_set_text_align(style, LV_TEXT_ALIGN_CENTER);
    lv_style_set_text_font(style, &lv_font_montserrat_12);
    lv_style_set_pad_top(style, 2);
    lv_style_set_pad_bottom(style, 2);
};

lv_style_t *get_style_ui_pill_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_pill_MAIN_DEFAULT(style);
    }
    return style;
};

void init_style_ui_pill_MAIN_CHECKED(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0xf0a020));
    lv_style_set_text_color(style, lv_color_hex(0x101010));
};

lv_style_t *get_style_ui_pill_MAIN_CHECKED() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_pill_MAIN_CHECKED(style);
    }
    return style;
};

void init_style_ui_pill_MAIN_USER_1(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0xd8403a));
    lv_style_set_text_color(style, lv_color_hex(0xffffff));
};

lv_style_t *get_style_ui_pill_MAIN_USER_1() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_pill_MAIN_USER_1(style);
    }
    return style;
};

void add_style_ui_pill(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_ui_pill_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_ui_pill_MAIN_CHECKED(), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_add_style(obj, get_style_ui_pill_MAIN_USER_1(), LV_PART_MAIN | LV_STATE_USER_1);
};

void remove_style_ui_pill(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_ui_pill_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_ui_pill_MAIN_CHECKED(), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_remove_style(obj, get_style_ui_pill_MAIN_USER_1(), LV_PART_MAIN | LV_STATE_USER_1);
};

//
// Style: ui_tab
//

void init_style_ui_tab_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_text_color(style, lv_color_hex(0x97a1ac));
    lv_style_set_text_font(style, &lv_font_montserrat_14);
    lv_style_set_text_align(style, LV_TEXT_ALIGN_CENTER);
    lv_style_set_radius(style, 4);
    lv_style_set_pad_top(style, 3);
    lv_style_set_pad_bottom(style, 3);
    lv_style_set_bg_color(style, lv_color_hex(0x1b2026));
    lv_style_set_bg_opa(style, 255);
};

lv_style_t *get_style_ui_tab_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_tab_MAIN_DEFAULT(style);
    }
    return style;
};

void init_style_ui_tab_MAIN_CHECKED(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0xf0a020));
    lv_style_set_text_color(style, lv_color_hex(0x101010));
};

lv_style_t *get_style_ui_tab_MAIN_CHECKED() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_tab_MAIN_CHECKED(style);
    }
    return style;
};

void add_style_ui_tab(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_ui_tab_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_ui_tab_MAIN_CHECKED(), LV_PART_MAIN | LV_STATE_CHECKED);
};

void remove_style_ui_tab(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_ui_tab_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_ui_tab_MAIN_CHECKED(), LV_PART_MAIN | LV_STATE_CHECKED);
};

//
// Style: ui_chip
//

void init_style_ui_chip_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0x2d343c));
    lv_style_set_bg_opa(style, 255);
    lv_style_set_text_color(style, lv_color_hex(0x97a1ac));
    lv_style_set_radius(style, 4);
    lv_style_set_text_align(style, LV_TEXT_ALIGN_CENTER);
    lv_style_set_text_font(style, &lv_font_montserrat_14);
    lv_style_set_pad_top(style, 7);
    lv_style_set_pad_bottom(style, 7);
};

lv_style_t *get_style_ui_chip_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_chip_MAIN_DEFAULT(style);
    }
    return style;
};

void init_style_ui_chip_MAIN_CHECKED(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0xf0a020));
    lv_style_set_text_color(style, lv_color_hex(0x101010));
};

lv_style_t *get_style_ui_chip_MAIN_CHECKED() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_chip_MAIN_CHECKED(style);
    }
    return style;
};

void init_style_ui_chip_MAIN_USER_1(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0xd8403a));
    lv_style_set_text_color(style, lv_color_hex(0xffffff));
};

lv_style_t *get_style_ui_chip_MAIN_USER_1() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_chip_MAIN_USER_1(style);
    }
    return style;
};

void add_style_ui_chip(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_ui_chip_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_ui_chip_MAIN_CHECKED(), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_add_style(obj, get_style_ui_chip_MAIN_USER_1(), LV_PART_MAIN | LV_STATE_USER_1);
};

void remove_style_ui_chip(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_ui_chip_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_ui_chip_MAIN_CHECKED(), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_remove_style(obj, get_style_ui_chip_MAIN_USER_1(), LV_PART_MAIN | LV_STATE_USER_1);
};

//
// Style: ui_bar
//

void init_style_ui_bar_MAIN_DEFAULT(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0x2d343c));
    lv_style_set_bg_opa(style, 255);
    lv_style_set_radius(style, 1);
};

lv_style_t *get_style_ui_bar_MAIN_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_bar_MAIN_DEFAULT(style);
    }
    return style;
};

void init_style_ui_bar_INDICATOR_DEFAULT(lv_style_t *style) {
    lv_style_set_bg_color(style, lv_color_hex(0xf0a020));
    lv_style_set_bg_opa(style, 255);
    lv_style_set_radius(style, 1);
};

lv_style_t *get_style_ui_bar_INDICATOR_DEFAULT() {
    static lv_style_t *style;
    if (!style) {
        style = (lv_style_t *)lv_malloc(sizeof(lv_style_t));
        lv_style_init(style);
        init_style_ui_bar_INDICATOR_DEFAULT(style);
    }
    return style;
};

void add_style_ui_bar(lv_obj_t *obj) {
    (void)obj;
    lv_obj_add_style(obj, get_style_ui_bar_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_style(obj, get_style_ui_bar_INDICATOR_DEFAULT(), LV_PART_INDICATOR | LV_STATE_DEFAULT);
};

void remove_style_ui_bar(lv_obj_t *obj) {
    (void)obj;
    lv_obj_remove_style(obj, get_style_ui_bar_MAIN_DEFAULT(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_remove_style(obj, get_style_ui_bar_INDICATOR_DEFAULT(), LV_PART_INDICATOR | LV_STATE_DEFAULT);
};

//
//
//

void add_style(lv_obj_t *obj, int32_t styleIndex) {
    typedef void (*AddStyleFunc)(lv_obj_t *obj);
    static const AddStyleFunc add_style_funcs[] = {
        add_style_tabview_nopad,
        add_style_tab_nopad,
        add_style_slider_fader,
        add_style_slider_fader_solo,
        add_style_slider_fader_mute,
        add_style_slider_config,
        add_style_label_bg_yellow,
        add_style_roller_standard,
        add_style_ui_card,
        add_style_ui_flat,
        add_style_ui_canvas,
        add_style_ui_cell,
        add_style_ui_encoder,
        add_style_ui_name,
        add_style_ui_value,
        add_style_ui_big,
        add_style_ui_title,
        add_style_ui_pill,
        add_style_ui_tab,
        add_style_ui_chip,
        add_style_ui_bar,
    };
    add_style_funcs[styleIndex](obj);
}

void remove_style(lv_obj_t *obj, int32_t styleIndex) {
    typedef void (*RemoveStyleFunc)(lv_obj_t *obj);
    static const RemoveStyleFunc remove_style_funcs[] = {
        remove_style_tabview_nopad,
        remove_style_tab_nopad,
        remove_style_slider_fader,
        remove_style_slider_fader_solo,
        remove_style_slider_fader_mute,
        remove_style_slider_config,
        remove_style_label_bg_yellow,
        remove_style_roller_standard,
        remove_style_ui_card,
        remove_style_ui_flat,
        remove_style_ui_canvas,
        remove_style_ui_cell,
        remove_style_ui_encoder,
        remove_style_ui_name,
        remove_style_ui_value,
        remove_style_ui_big,
        remove_style_ui_title,
        remove_style_ui_pill,
        remove_style_ui_tab,
        remove_style_ui_chip,
        remove_style_ui_bar,
    };
    remove_style_funcs[styleIndex](obj);
}