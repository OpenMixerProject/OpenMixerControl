#pragma once
#include "page.h"
#include "osc-client.h"

using namespace std;

namespace OMC
{

class PageDebug: public Page
{
    private:

        OscClient* osc_client;

    public:
        PageDebug(PageBaseParameter* pagebasepar) : Page(pagebasepar) {
            prevPage = X32_PAGE::ABOUT;
            nextPage = X32_PAGE::PROTOTYPEGUI;
            tabLayer0 = objects.maintab;
            tabIndex0 = 3;
            tabLayer1 = objects.setuptab;
            tabIndex1 = 4;

            osc_client = new OscClient(pagebasepar);
        }

        void OnInit() override
        {            
            
        }

        void OnShow() override 
        {
            config->SurfaceBindCustom(SurfaceElementId::DISPLAY_ENCODER_2, "ArtNET"); // just the title
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_2, MixerparameterAction::TOGGLE, DMX_ARTNET_ENABLE);
            //config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_3, MixerparameterAction::CHANGE, DMX_ARTNET_OFFSET);
            //config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_3, MixerparameterAction::TOGGLE, DMX_ARTNET_ON_FADERS);
            config->SurfaceBindCustom(SurfaceElementId::DISPLAY_ENCODER_5, "Debug Header on/off");
            config->SurfaceBindCustom(SurfaceElementId::DISPLAY_ENCODER_BUTTON_5);

            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_6, MixerparameterAction::CHANGE, DEBUG_VALUE);
        }

        void OnChangeCustomButton(SurfaceElementId surface_element_id) override
        {
            switch (surface_element_id)
            {
                case SurfaceElementId::DISPLAY_ENCODER_BUTTON_5:
                    {
                        //mixer->debugText = ""; 
                        //lv_label_set_text(objects.setup_debug_label, mixer->debugText.c_str());
                        config->Toggle(DEBUG_HEADER);
			        }            
                    break;
                default:
                    break;
            }
        }
};

}