#pragma once
#include "page.h"
#include "osc-client.h"

using namespace std;

namespace OMC
{

class PageDebug : public Page
{
    private:

        OscClient* osc_client;

    public:
        PageDebug(PageBaseParameter* pagebasepar) : Page(pagebasepar)
        {
            prevPage = X32_PAGE::ABOUT;
            nextPage = X32_PAGE::PROTOTYPEGUI;
            tabLayer0 = objects.maintab;
            tabIndex0 = 16;

            osc_client = new OscClient(pagebasepar);
        }

        void OnShow() override
        {
            if (AreEncodersOccupied())
            {
                return;
            }
            SetCustomEncoder(0, "Header", "DSP load"); // just the title
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, MixerparameterAction::TOGGLE, DEBUG_HEADER);
            SetCustomEncoder(1, "ArtNet", "DMX"); // just the title
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_2, MixerparameterAction::TOGGLE, DMX_ARTNET_ENABLE);
            //config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_3, MixerparameterAction::CHANGE, DMX_ARTNET_OFFSET);
            //config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_3, MixerparameterAction::TOGGLE, DMX_ARTNET_ON_FADERS);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_6, MixerparameterAction::CHANGE, DEBUG_VALUE);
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
