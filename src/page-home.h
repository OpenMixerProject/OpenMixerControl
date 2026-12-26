#pragma once

#include "page.h"

using namespace std;

namespace OMC
{

// Six freely assignable channels, each one directly above its display-encoder
//   Up/Down  -> next/previous six channels
//   Utility  -> select a channel for each strip (encoder), Solo (button)
class PageHome : public Page
{
        using enum MP_ID;

    private:

        // Widgets of the EEZ-Userwidget "ui_strip"
        struct sStrip
        {
                lv_obj_t* widget;
                lv_obj_t* color;
                lv_obj_t* name;
                lv_obj_t* intern;
                lv_obj_t* fader;
                lv_obj_t* value;
                lv_obj_t* mute;
                lv_obj_t* solo;
                Canvas canvas;
                MeterBar meter{6, 6, 16, 210};
        };

        sStrip strips[MAX_DISPLAY_ENCODER];
        uint channelindex[MAX_DISPLAY_ENCODER] = {0, 1, 2, 3, 4, 5};

    public:

        PageHome(PageBaseParameter* pagebasepar) : Page(pagebasepar)
        {
            nextPage = X32_PAGE::CONFIG;
            tabLayer0 = objects.maintab;
            tabIndex0 = 0;
        }

        void OnInit() override
        {
            lv_obj_t* widgets[MAX_DISPLAY_ENCODER] = {objects.home_1, objects.home_2, objects.home_3, objects.home_4, objects.home_5, objects.home_6};
            for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
            {
                sStrip& strip = strips[i];
                strip.widget = widgets[i];
                strip.color = lv_obj_get_child(widgets[i], 0);
                strip.name = lv_obj_get_child(widgets[i], 1);
                strip.intern = lv_obj_get_child(widgets[i], 2);
                strip.canvas.Attach(lv_obj_get_child(widgets[i], 3), [&strip](Canvas& canvas)
                    { strip.meter.Draw(canvas); });
                strip.fader = lv_obj_get_child(widgets[i], 4);
                strip.value = lv_obj_get_child(widgets[i], 5);
                strip.mute = lv_obj_get_child(widgets[i], 6);
                strip.solo = lv_obj_get_child(widgets[i], 7);
            }
        }

        void OnShow() override
        {
            UpdateBinding();
        }

        void EncoderBind_NormalMode()
        {
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_1, MixerparameterAction::CHANGE, CHANNEL_VOLUME, channelindex[0]);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_2, MixerparameterAction::CHANGE, CHANNEL_VOLUME, channelindex[1]);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_3, MixerparameterAction::CHANGE, CHANNEL_VOLUME, channelindex[2]);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_4, MixerparameterAction::CHANGE, CHANNEL_VOLUME, channelindex[3]);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_5, MixerparameterAction::CHANGE, CHANNEL_VOLUME, channelindex[4]);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_6, MixerparameterAction::CHANGE, CHANNEL_VOLUME, channelindex[5]);

            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, MixerparameterAction::TOGGLE, CHANNEL_MUTE, channelindex[0]);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_2, MixerparameterAction::TOGGLE, CHANNEL_MUTE, channelindex[1]);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_3, MixerparameterAction::TOGGLE, CHANNEL_MUTE, channelindex[2]);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_4, MixerparameterAction::TOGGLE, CHANNEL_MUTE, channelindex[3]);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_5, MixerparameterAction::TOGGLE, CHANNEL_MUTE, channelindex[4]);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_6, MixerparameterAction::TOGGLE, CHANNEL_MUTE, channelindex[5]);
        }

        void EncoderBind_EditMode()
        {
            for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
            {
                SetCustomEncoder(i, "Select channel", config->GetString(CHANNEL_NAME_INTERN, channelindex[i]));
                config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, i), MixerparameterAction::TOGGLE, CHANNEL_SOLO, channelindex[i]);
            }
        }

        void OnChange(bool force_update) override
        {
            if (config->HasParameterChanged(DISPLAY_UTILITY))
            {
                UpdateBinding();
            }
            if (config->HasParameterChanged(DISPLAY_UP))
            {
                ShiftChannels(-1);
                force_update = true;
            }
            if (config->HasParameterChanged(DISPLAY_DOWN))
            {
                ShiftChannels(1);
                force_update = true;
            }

            for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
            {
                const uint channel = channelindex[i];
                if (force_update || config->HasParametersChanged({CHANNEL_NAME, CHANNEL_NAME_INTERN, CHANNEL_COLOR, CHANNEL_VOLUME, CHANNEL_MUTE, CHANNEL_SOLO}, channel))
                {
                    sStrip& strip = strips[i];
                    SetLabelTextIfChanged(strip.name, config->GetString(CHANNEL_NAME, channel).c_str());
                    SetLabelTextIfChanged(strip.intern, config->GetString(CHANNEL_NAME_INTERN, channel).c_str());
                    SetLabelTextIfChanged(strip.value, config->GetParameter(CHANNEL_VOLUME)->GetFormatedValue(channel).c_str());
                    lv_obj_set_style_bg_color(strip.color, UiColor::Channel(config->GetUint(CHANNEL_COLOR, channel)), 0);
                    lv_slider_set_value(strip.fader, config->GetFloat(CHANNEL_VOLUME, channel), LV_ANIM_OFF);
                    SetIndicator(strip.mute, config->GetBool(CHANNEL_MUTE, channel), true);
                    SetIndicator(strip.solo, config->GetBool(CHANNEL_SOLO, channel));
                }
                lv_obj_set_state(strips[i].widget, LV_STATE_CHECKED, channel == config->GetUint(SELECTED_CHANNEL));
            }
        }

        void OnChangeCustomEncoder(SurfaceElementId surface_element_id, int amount) override
        {
            const uint strip = (uint)surface_element_id - (uint)SurfaceElementId::DISPLAY_ENCODER_1;
            if (strip >= MAX_DISPLAY_ENCODER)
            {
                return;
            }
            channelindex[strip] = helper->CheckBoundaries(channelindex[strip], amount, 0, MAX_VCHANNELS - 1);
            UpdateBinding();
            OnChange(true);
        }

        void OnUpdateMeters() override
        {
            for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
            {
                strips[i].meter.Set(strips[i].canvas, config->GetFloat(CHANNEL_METER_DECAYED_POST_GAIN, channelindex[i]));
            }
        }

    private:

        // the order of the channels stays as it was selected by the user
        void ShiftChannels(int direction)
        {
            uint lowest = MAX_VCHANNELS, highest = 0;
            for (uint channel : channelindex)
            {
                lowest = min(lowest, channel);
                highest = max(highest, channel);
            }
            const int amount = direction > 0 ? (int)min<uint>(MAX_DISPLAY_ENCODER, MAX_VCHANNELS - 1 - highest) : -(int)min<uint>(MAX_DISPLAY_ENCODER, lowest);
            for (uint& channel : channelindex)
            {
                channel += amount;
            }
            UpdateBinding();
        }

        void UpdateBinding()
        {
            const bool assign = config->GetBool(DISPLAY_UTILITY);
            SetHint(String(LV_SYMBOL_UP) + LV_SYMBOL_DOWN + " Channels   " + (assign ? "UTILITY: back" : "UTILITY: Assign"));

            if (AreEncodersOccupied())
            {
                return;
            }
            ResetEncoderBinding();
            if (assign)
            {
                EncoderBind_EditMode();
            }
            else
            {
                EncoderBind_NormalMode();
            }
        }
};

}
