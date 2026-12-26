#pragma once

#include "page.h"

using namespace std;

namespace OMC
{

// Sends of the selected channel to Main L/R and Sub
class PageMain : public Page
{
        using enum MP_ID;

    private:

        Canvas canvas;
        MeterBar meters[4] = {{24, 34, 30, 264}, {92, 34, 30, 264}, {126, 34, 30, 264}, {194, 34, 30, 264}}; // channel, main L, main R, sub

    public:

        PageMain(PageBaseParameter* pagebasepar) : Page(pagebasepar)
        {
            prevPage = X32_PAGE::SENDS;
            tabLayer0 = objects.maintab;
            tabIndex0 = 5;
            noLedOnRack = true;
        }

        void OnInit() override
        {
            canvas.Attach(objects.main_meters, [this](Canvas& c)
                {
                c.Text(4, 10, 70, "Channel", UiColor::Dim(), LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_12);
                c.Text(80, 10, 88, "Main L/R", UiColor::Dim(), LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_12);
                c.Text(180, 10, 58, "Sub", UiColor::Dim(), LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_12);
                for (int db = -60; db <= 0; db += 10)
                {
                    const int y = meters[0].y + meters[0].h - meters[0].DbToPixel(db);
                    c.Text(56, y - 6, 28, String(db), UiColor::Dim(), LV_TEXT_ALIGN_CENTER);
                    c.Text(158, y - 6, 28, String(db), UiColor::Dim(), LV_TEXT_ALIGN_CENTER);
                }
                for (const MeterBar& meter : meters) { meter.Draw(c); } });
        }

        void OnShow() override
        {
            UpdateBinding();
        }

        void OnChange(bool force_update) override
        {
            const uint chanIndex = config->GetUint(SELECTED_CHANNEL);

            if (config->HasParameterChanged(SELECTED_CHANNEL))
            {
                UpdateBinding();
            }

            if (force_update || config->HasParametersChanged({CHANNEL_VOLUME, CHANNEL_PANORAMA, CHANNEL_SEND_LR, CHANNEL_SEND_SUB, CHANNEL_VOLUME_SUB, CHANNEL_STEREOLINK}, chanIndex))
            {
                SetHidden(objects.main_lr_state, !HasMainSends(chanIndex));
                SetHidden(objects.main_card_sub, !HasMainSends(chanIndex) && !HasLink(chanIndex));
                for (lv_obj_t* obj : {objects.main_sub_state, objects.main_sub_volume, objects.main_sub_bar})
                {
                    SetHidden(obj, !HasMainSends(chanIndex));
                }
                SetLabelTextIfChanged(objects.main_sub_title, HasLink(chanIndex) ? "Matrix pair" : "Sub / Mono");
                SetHidden(objects.main_link, !HasLink(chanIndex));
                SetHidden(objects.main_pan, !HasPan(chanIndex));
                SetHidden(objects.main_pan_bar, !HasPan(chanIndex));

                ShowState(objects.main_lr_state, config->GetBool(CHANNEL_SEND_LR, chanIndex));
                ShowState(objects.main_sub_state, config->GetBool(CHANNEL_SEND_SUB, chanIndex));
                SetIndicator(objects.main_link, config->GetBool(CHANNEL_STEREOLINK, chanIndex));
                SetLabelTextIfChanged(objects.main_volume, config->GetParameter(CHANNEL_VOLUME)->GetFormatedValue(chanIndex).c_str());
                SetLabelTextIfChanged(objects.main_sub_volume, config->GetParameter(CHANNEL_VOLUME_SUB)->GetFormatedValue(chanIndex).c_str());
                SetLabelTextIfChanged(objects.main_pan, GetDisplayValue(config->GetParameter(CHANNEL_PANORAMA), chanIndex).c_str());
                lv_bar_set_value(objects.main_volume_bar, config->GetFloat(CHANNEL_VOLUME, chanIndex), LV_ANIM_OFF);
                lv_bar_set_value(objects.main_sub_bar, config->GetFloat(CHANNEL_VOLUME_SUB, chanIndex), LV_ANIM_OFF);
                lv_bar_set_value(objects.main_pan_bar, config->GetFloat(CHANNEL_PANORAMA, chanIndex), LV_ANIM_OFF);
            }
        }

        void OnUpdateMeters() override
        {
            meters[0].Set(canvas, config->GetFloat(CHANNEL_METER_DECAYED_POST_GAIN, config->GetUint(SELECTED_CHANNEL)));
            meters[1].Set(canvas, config->GetFloat(MAIN_L_METER_DECAYED_POST_GAIN));
            meters[2].Set(canvas, config->GetFloat(MAIN_R_METER_DECAYED_POST_GAIN));
            meters[3].Set(canvas, config->GetFloat(SUB_METER_DECAYED_POST_GAIN));
        }

    private:

        bool HasMainSends(uint chanIndex) { return chanIndex < (uint)X32_VCHANNEL_BLOCK::MATRIX; }
        bool HasLink(uint chanIndex) { return helper->IsInChannelBlock(chanIndex, X32_VCHANNEL_BLOCK::MATRIX); }
        bool HasPan(uint chanIndex) { return HasMainSends(chanIndex) || HasLink(chanIndex) || chanIndex == (uint)X32_VCHANNEL_BLOCK::MAIN; }

        void ShowState(lv_obj_t* label, bool on)
        {
            SetLabelTextIfChanged(label, on ? "ON" : "OFF");
            SetIndicator(label, on);
        }

        void UpdateBinding()
        {
            const uint chanIndex = config->GetUint(SELECTED_CHANNEL);

            if (AreEncodersOccupied())
            {
                return;
            }
            ResetEncoderBinding();

            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_1, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_VOLUME);
            if (HasPan(chanIndex))
            {
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_2, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_PANORAMA);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_2, MixerparameterAction::RESET_SELECTED_CHANNEL, CHANNEL_PANORAMA);
            }
            if (HasLink(chanIndex))
            {
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_3, MixerparameterAction::TOGGLE_SELECTED_CHANNEL, CHANNEL_STEREOLINK);
            }
            if (HasMainSends(chanIndex))
            {
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, MixerparameterAction::TOGGLE_SELECTED_CHANNEL, CHANNEL_SEND_LR);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_3, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_VOLUME_SUB);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_3, MixerparameterAction::TOGGLE_SELECTED_CHANNEL, CHANNEL_SEND_SUB);
            }
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_5, MixerparameterAction::TOGGLE_SELECTED_CHANNEL, CHANNEL_SOLO);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_6, MixerparameterAction::TOGGLE_SELECTED_CHANNEL, CHANNEL_MUTE);
        }
};

}
