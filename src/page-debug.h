#pragma once

#include "page.h"

using namespace std;

namespace OMC
{

class PageDebug: public Page
{
    public:

        PageDebug(PageBaseParameter* pagebasepar) : Page(pagebasepar) {
            prevPage = X32_PAGE::ABOUT;
            nextPage = X32_PAGE::PROTOTYPEGUI;
            tabIndex0 = 16;
        }

        void OnShow() override
        {
            if (AreEncodersOccupied()) { return; }
            ResetEncoderBinding();
            SetEncoder(0, "Header", "DSP load");
            BindToggle(0, DEBUG_HEADER, 0);
            SetEncoder(1, "ArtNet", "DMX");
            BindToggle(1, DMX_ARTNET_ENABLE, 0);
            BindEncoder(5, DEBUG_VALUE, 0);
        }

        void OnUpdateMeters() override
        {
            char text[400];
            snprintf(text, sizeof(text),
                "DSP1\nLoad: %.0f %%\nVersion: v%.2f\nAudio glitches: %.0f\n\nDSP2\nLoad: %.1f %%\nVersion: v%.2f\nAudio glitches: %.0f\nFree heap: %.0f words",
                (double)((state->dspLoad[0] * 100) / DSP1_100_PERCENT_CYCLES), (double)state->dspVersion[0], (double)state->dspAudioGlitchCounter[0],
                (double)state->dspLoad[1], (double)state->dspVersion[1], (double)state->dspAudioGlitchCounter[1], (double)state->dspFreeHeapWords[1]);
            SetLabelTextIfChanged(objects.setup_debug_label, text);
        }
};

}
