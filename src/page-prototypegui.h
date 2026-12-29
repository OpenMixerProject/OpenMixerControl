#pragma once
#include "page.h"
using namespace std;

namespace OMC
{

class PagePrototypeGui : public Page
{
    private:

        uint selectedProgram = 0; // not loaded yet, if it differs from DSP2_PROGRAM

        // both DSPs are restarted, so the program is loaded after pressing the button
        void UpdateProgramEncoder()
        {
            const bool changed = selectedProgram != config->GetUint(DSP2_PROGRAM);
            SetCustomEncoder(0, changed ? "DSP2 program (new)" : "DSP2 program", config->GetParameter(DSP2_PROGRAM)->GetOptionName(selectedProgram));
            SetCustomButton(0, changed ? "Load" : "Loaded", changed);
        }

    public:
        PagePrototypeGui(PageBaseParameter* pagebasepar) : Page(pagebasepar)
        {
            prevPage = X32_PAGE::DEBUG;
            tabLayer0 = objects.maintab;
            tabIndex0 = 17;
        }

        void OnShow() override
        {
            selectedProgram = config->GetUint(DSP2_PROGRAM);
            UpdateProgramEncoder();
        }

        void OnChange(bool force_update) override
        {
            if (config->HasParameterChanged(DSP2_PROGRAM))
            {
                selectedProgram = config->GetUint(DSP2_PROGRAM);
                UpdateProgramEncoder();
            }
            if (force_update || config->HasParameterChanged(DSP2_PROGRAM))
            {
                SetLabelTextIfChanged(objects.prototype_debug_label, (String("DSP2 program: ") + config->GetParameter(DSP2_PROGRAM)->GetOptionName(config->GetUint(DSP2_PROGRAM)) + "   (the audio is interrupted while loading)").c_str());
            }
        }


        void OnChangeCustomEncoder(SurfaceElementId surface_element_id, int amount) override
        {
            if (surface_element_id != SurfaceElementId::DISPLAY_ENCODER_1)
            {
                return;
            }
            const int count = (int)config->GetParameter(DSP2_PROGRAM)->GetMax() + 1;
            selectedProgram = (((int)selectedProgram + amount) % count + count) % count;
            UpdateProgramEncoder();
        }

        void OnChangeCustomButton(SurfaceElementId surface_element_id) override
        {
            if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_1 && selectedProgram != config->GetUint(DSP2_PROGRAM))
            {
                config->Set(DSP2_PROGRAM, selectedProgram);
            }
        }
};

}
