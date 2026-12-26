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

// Long texts get a smaller font, so they fit into the width of an encoder
inline void SetValueTextIfChanged(lv_obj_t* label, const String& text)
{
    const lv_font_t* font = &lv_font_montserrat_18;
    if (text.length() > 16)
    {
        font = &lv_font_montserrat_12;
    }
    else if (text.length() > 12)
    {
        font = &lv_font_montserrat_14;
    }

    if (lv_obj_get_style_text_font(label, LV_PART_MAIN) != font)
    {
        lv_obj_set_style_text_font(label, font, 0);
    }
    SetLabelTextIfChanged(label, text.c_str());
}

inline void SetHidden(lv_obj_t* obj, bool hidden)
{
    if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN) != hidden)
    {
        lv_obj_set_flag(obj, LV_OBJ_FLAG_HIDDEN, hidden);
    }
}

// A label that is used as indicator: normally orange (CHECKED), as warning red (USER_1). See styles ui_pill and ui_chip in the EEZ-project
inline void SetIndicator(lv_obj_t* obj, bool on, bool warning = false)
{
    lv_obj_set_state(obj, LV_STATE_CHECKED, on && !warning);
    lv_obj_set_state(obj, LV_STATE_USER_1, on && warning);
}

// Value of a Mixerparameter as text for the display: short enough for the widgets and with names instead of numbers
inline String GetDisplayValue(Mixerparameter* parameter, uint index)
{
    // same order as X32_COLOR and CARD
    static const char* colors[] = {"Black", "Red", "Green", "Yellow", "Blue", "Pink", "Cyan", "White"};
    static const char* cards[] = {"None", "Unknown", "X-USB", "X-Live", "X-ADAT", "X-MADI"};

    switch (parameter->GetId())
    {
        case MP_ID::CHANNEL_COLOR: return colors[parameter->GetUint(index) % std::size(colors)];
        case MP_ID::CARD_TYPE: return cards[parameter->GetUint(index) % std::size(cards)];
        case MP_ID::CARD_AUDIO_SOURCE: return parameter->GetUint(index) ? "SD card" : "USB";
        case MP_ID::CARD_SDCARD: return String("Card ") + String(parameter->GetUint(index) + 1);
        default: break;
    }

    if (parameter->GetType() == MP_VALUE_TYPE::BOOL)
    {
        return parameter->GetBool(index) ? "On" : "Off";
    }

    String value = parameter->GetFormatedValue(index);
    value.replace("FPGA -> ", "");
    value.replace("DSP2 -> ", "");
    value.replace("<C>", "Center");
    value.trim();
    return value;
}

class LVGLEncoderWidget
{
    public:

        // GUI Handles
        lv_obj_t* Label;
        lv_obj_t* Value;
        lv_obj_t* Slider;
        lv_obj_t* ButtonLabel;

        LVGLEncoderWidget(lv_obj_t* encoder_label, lv_obj_t* encoder_value, lv_obj_t* encoder_slider, lv_obj_t* encoder_button_label)
        {
            Label = encoder_label;
            Value = encoder_value;
            Slider = encoder_slider;
            ButtonLabel = encoder_button_label;
        }
};

// Wrapper for the EEZ-Userwidget "ui_param": name, value and position of one Mixerparameter
class LVGLParameterCell
{
    public:
        lv_obj_t* Widget = nullptr;

        LVGLParameterCell() = default;
        explicit LVGLParameterCell(lv_obj_t* widget) : Widget(widget) {}

        // percent < 0: without bar
        void Set(const String& name, const String& value, int percent = -1)
        {
            SetHidden(Widget, false);
            SetLabelTextIfChanged(lv_obj_get_child(Widget, 0), name.c_str());
            SetValueTextIfChanged(lv_obj_get_child(Widget, 1), value);
            lv_obj_t* bar = lv_obj_get_child(Widget, 2);
            SetHidden(bar, percent < 0);
            if (percent >= 0 && lv_bar_get_value(bar) != percent)
            {
                lv_bar_set_value(bar, percent, LV_ANIM_OFF);
            }
        }

        void Set(Mixerparameter* parameter, uint index)
        {
            Set(parameter->GetName(), GetDisplayValue(parameter, index), GetBarPercent(parameter, index));
        }

        static int GetBarPercent(Mixerparameter* parameter, uint index)
        {
            return parameter->GetHideEncoderSlider() ? -1 : (int)parameter->GetPercent(index);
        }

        void Hide() { SetHidden(Widget, true); }

        // the encoders are connected to this cell
        void SetActive(bool active) { lv_obj_set_state(Widget, LV_STATE_CHECKED, active); }
};

}
