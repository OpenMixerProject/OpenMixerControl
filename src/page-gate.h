#pragma once

#include "page-dynamics-base.h"

using namespace std;

namespace OMC
{

class PageGate : public PageDynamicsBase
{
        using enum MP_ID;

    public:
        PageGate(PageBaseParameter* pagebasepar) : PageDynamicsBase(pagebasepar,
                                                       {objects.current_channel_gate, objects.current_channel_gate_gr, objects.current_channel_gate_gr_text, objects.current_channel_gate_info},
                                                       CHANNEL_GATE_TRESHOLD, CHANNEL_GATE_GAINREDUCTION,
                                                       {CHANNEL_GATE_TRESHOLD, CHANNEL_GATE_RANGE, CHANNEL_GATE_MODE})
        {
            prevPage = X32_PAGE::CONFIG;
            nextPage = X32_PAGE::COMPRESSOR;
            tabIndex1 = 2;
            colorActive = lv_palette_main(LV_PALETTE_GREEN);
            colorInactive = lv_palette_main(LV_PALETTE_RED);
        }

    protected:
        bool IsAvailable(uint chanIndex) override
        {
            return helper->HasGate(chanIndex);
        }

        void BindEncoders() override
        {
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_1, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_GATE_TRESHOLD);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, MixerparameterAction::TOGGLE_SELECTED_CHANNEL, CHANNEL_GATE_ENABLE);

            if (layer == 0)
            {
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_2, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_GATE_RANGE);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_3, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_GATE_ATTACK);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_4, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_GATE_HOLD);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_5, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_GATE_RELEASE);
            }
            else
            {
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_2, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_GATE_KEYSOURCE);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_2, MixerparameterAction::RESET_SELECTED_CHANNEL, CHANNEL_GATE_KEYSOURCE);
            }
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_6, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_GATE_MODE);
        }

        sCurve GetCurve(uint chanIndex) override
        {
            // slopes are the same as in DSP1::SendGate()
            sCurve curve;
            curve.threshold = config->GetFloat(CHANNEL_GATE_TRESHOLD, chanIndex);
            curve.range = config->GetFloat(CHANNEL_GATE_RANGE, chanIndex);
            curve.direction = -1.0f;
            switch ((GATE_MODE)config->GetUint(CHANNEL_GATE_MODE, chanIndex))
            {
                case GATE_MODE::EXPANDER_2:
                    curve.slope = 1.0f;
                    break;
                case GATE_MODE::EXPANDER_3:
                    curve.slope = 2.0f;
                    break;
                case GATE_MODE::EXPANDER_4:
                    curve.slope = 3.0f;
                    break;
                case GATE_MODE::DUCKER:
                    curve.direction = 1.0f;
                    curve.slope = 100.0f;
                    break;
                default:
                    curve.slope = 100.0f;
                    break;
            }
            return curve;
        }
};

}
