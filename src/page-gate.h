#pragma once

#include "page-dynamics-base.h"

using namespace std;

namespace OMC
{

class PageGate: public PageDynamicsBase {
    using enum MP_ID;

    public:
        PageGate(PageBaseParameter* pagebasepar) : PageDynamicsBase(pagebasepar, CHANNEL_GATE_ENABLE, CHANNEL_GATE_GAINREDUCTION,
            {CHANNEL_GATE_TRESHOLD, CHANNEL_GATE_RANGE, CHANNEL_GATE_MODE, CHANNEL_GATE_ATTACK, CHANNEL_GATE_HOLD, CHANNEL_GATE_RELEASE, CHANNEL_GATE_KEYSOURCE}, -80.0f)
        {
            prevPage = X32_PAGE::CONFIG;
            nextPage = X32_PAGE::COMPRESSOR;
        }

    protected:

        X32_PAGE GetPage() override { return X32_PAGE::GATE; }

        bool IsAvailable(uint chanIndex) override
        {
            return helper->HasGate(chanIndex);
        }

        vector<MP_ID> GetLayer(uint layerIndex) override
        {
            if (layerIndex == 0)
            {
                return {CHANNEL_GATE_TRESHOLD, CHANNEL_GATE_RANGE, CHANNEL_GATE_ATTACK, CHANNEL_GATE_HOLD, CHANNEL_GATE_RELEASE, CHANNEL_GATE_MODE};
            }
            return {CHANNEL_GATE_TRESHOLD, CHANNEL_GATE_KEYSOURCE};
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
