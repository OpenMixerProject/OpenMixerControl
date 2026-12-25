#pragma once

#include "page-dynamics-base.h"

using namespace std;

namespace OMC
{

class PageDynamics: public PageDynamicsBase {
    using enum MP_ID;

    public:
        PageDynamics(PageBaseParameter* pagebasepar) : PageDynamicsBase(pagebasepar, CHANNEL_COMPRESSOR_ENABLE, CHANNEL_DYNAMICS_GAINREDUCTION,
            {CHANNEL_DYNAMICS_TRESHOLD, CHANNEL_DYNAMICS_RATIO, CHANNEL_DYNAMICS_MAKEUP, CHANNEL_DYNAMICS_ATTACK, CHANNEL_DYNAMICS_HOLD, CHANNEL_DYNAMICS_RELEASE,
             CHANNEL_DYNAMICS_KNEE, CHANNEL_DYNAMICS_MIX, CHANNEL_DYNAMICS_MODE}, -60.0f)
        {
            prevPage = X32_PAGE::GATE;
            nextPage = X32_PAGE::EQ;
        }

    protected:

        X32_PAGE GetPage() override { return X32_PAGE::COMPRESSOR; }

        bool IsAvailable(uint chanIndex) override
        {
            return helper->HasDynamics(chanIndex);
        }

        vector<MP_ID> GetLayer(uint layerIndex) override
        {
            if (layerIndex == 0)
            {
                return {CHANNEL_DYNAMICS_TRESHOLD, CHANNEL_DYNAMICS_RATIO, CHANNEL_DYNAMICS_MAKEUP, CHANNEL_DYNAMICS_ATTACK, CHANNEL_DYNAMICS_HOLD, CHANNEL_DYNAMICS_RELEASE};
            }
            return {CHANNEL_DYNAMICS_TRESHOLD, CHANNEL_DYNAMICS_RATIO, CHANNEL_DYNAMICS_MAKEUP, CHANNEL_DYNAMICS_KNEE, CHANNEL_DYNAMICS_MIX, CHANNEL_DYNAMICS_MODE};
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
