#pragma once

#include <string.h>

#include "mixerparameter.h"
#include "../lib_ext/lvgl/lvgl.h"

using namespace std;

namespace OMC
{

// LVGL reallocates the memory, calculates the size and redraws the object on every call, even if the
// text is the same as before. This costs a lot of time if it is done for objects that rarely change.

inline void SetLabelTextIfChanged(lv_obj_t* label, const char* text)
{
    const char* currentText = lv_label_get_text(label);
    if (currentText == nullptr || strcmp(currentText, text) != 0)
    {
        lv_label_set_text(label, text);
    }
}

inline void SetTableCellIfChanged(lv_obj_t* table, uint32_t row, uint32_t col, const char* text)
{
    if (row < lv_table_get_row_count(table) && col < lv_table_get_column_count(table))
    {
        // returns an empty string for unused cells
        const char* currentText = lv_table_get_cell_value(table, row, col);
        if (currentText != nullptr && strcmp(currentText, text) == 0)
        {
            return;
        }
    }
    lv_table_set_cell_value(table, row, col, text);
}

class LVGLEncoderWidget
{
    public:

        // GUI Handles
        lv_obj_t* Label;
        lv_obj_t* Slider;
        lv_obj_t* ButtonLabel;

        LVGLEncoderWidget(lv_obj_t* encoder_label, lv_obj_t* encoder_slider, lv_obj_t* encoder_button_label)
        {
            Label = encoder_label;
            Slider = encoder_slider;
            ButtonLabel = encoder_button_label;
        }
};

}
