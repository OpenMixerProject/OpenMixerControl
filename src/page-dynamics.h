#pragma once

#include "page-dynamics-base.h"

using namespace std;

namespace OMC
{

class PageDynamics : public PageDynamicsBase
{
        using enum MP_ID;

    public:
        PageDynamics(PageBaseParameter* pagebasepar) : PageDynamicsBase(pagebasepar,
                                                           X32_PAGE::COMPRESSOR, CHANNEL_COMPRESSOR_ENABLE, CHANNEL_DYNAMICS_GAINREDUCTION,
                                                           {CHANNEL_DYNAMICS_TRESHOLD, CHANNEL_DYNAMICS_RATIO, CHANNEL_DYNAMICS_MAKEUP, CHANNEL_DYNAMICS_ATTACK, CHANNEL_DYNAMICS_HOLD, CHANNEL_DYNAMICS_RELEASE,
                                                               CHANNEL_DYNAMICS_KNEE, CHANNEL_DYNAMICS_MIX, CHANNEL_DYNAMICS_MODE},
                                                           -60.0f)
        {
            prevPage = X32_PAGE::GATE;
            nextPage = X32_PAGE::EQ;
        }

    protected:
        bool IsAvailable(uint chanIndex) override
        {
            return helper->HasDynamics(chanIndex);
        }

        void BindEncoders() override
        {
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_1, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_DYNAMICS_TRESHOLD);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, MixerparameterAction::TOGGLE_SELECTED_CHANNEL, CHANNEL_COMPRESSOR_ENABLE);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_2, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_DYNAMICS_RATIO);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_3, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_DYNAMICS_MAKEUP);

            if (layer == 0)
            {
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_4, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_DYNAMICS_ATTACK);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_5, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_DYNAMICS_HOLD);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_6, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_DYNAMICS_RELEASE);
            }
            else
            {
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_4, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_DYNAMICS_KNEE);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_5, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_DYNAMICS_MIX);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_5, MixerparameterAction::RESET_SELECTED_CHANNEL, CHANNEL_DYNAMICS_MIX);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_6, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_DYNAMICS_MODE);
            }
        }

        sCurve GetCurve(uint chanIndex) override
        {
            // same values as in DSP1::SendCompressor()
            float ratio = max(config->GetFloat(CHANNEL_DYNAMICS_RATIO, chanIndex), 1.0f);
            float mix = config->GetFloat(CHANNEL_DYNAMICS_MIX, chanIndex);
            bool expander = ((DYNAMICS_MODE)config->GetUint(CHANNEL_DYNAMICS_MODE, chanIndex) == DYNAMICS_MODE::EXPANDER);

            sCurve curve;
            curve.threshold = config->GetFloat(CHANNEL_DYNAMICS_TRESHOLD, chanIndex);
            curve.direction = expander ? -1.0f : 1.0f;
            curve.slope = expander ? (ratio - 1.0f) : (1.0f - 1.0f / ratio);
            curve.knee = config->GetFloat(CHANNEL_DYNAMICS_KNEE, chanIndex) * DYNAMICS_KNEE_DB_PER_STEP;
            curve.wet = mix * powf(10.0f, config->GetFloat(CHANNEL_DYNAMICS_MAKEUP, chanIndex) / 20.0f);
            curve.dry = 1.0f - mix;
            return curve;
        }
};

}
