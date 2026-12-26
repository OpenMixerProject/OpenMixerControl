#pragma once

#include "page.h"

using namespace std;

namespace OMC
{

// Monitor, oscillators and settings of the console. Up/Down selects the row that is connected to the encoders
class PageSetup : public Page
{
        using enum MP_ID;

    private:

        static constexpr uint LAYERS = 2;

        struct sFunction
        {
                MP_ID id;
                uint index;
        };
        const vector<sFunction> functions[LAYERS] = {
            {{MONITOR_VOLUME, 0}, {SOLO_TAPPOINT, 0}, {OSC_FREQUENCY, 0}, {OSC_LEVEL, 0}, {OSC_FREQUENCY, 1}, {OSC_LEVEL, 1}},
            {{LED_BRIGHTNESS, 0}, {CHANNEL_LCD_MODE, 0}, {LCD_CONTRAST, 0}}};

        LVGLParameterCell setupCells[LAYERS][MAX_DISPLAY_ENCODER];
        uint layer = 0;

    public:

        PageSetup(PageBaseParameter* pagebasepar) : Page(pagebasepar)
        {
            nextPage = X32_PAGE::SETUP_CARD;
            tabLayer0 = objects.maintab;
            tabIndex0 = 12;
        }

        void OnInit() override
        {
            lv_obj_t* widgets[LAYERS][MAX_DISPLAY_ENCODER] = {
                {objects.setup_1, objects.setup_2, objects.setup_3, objects.setup_4, objects.setup_5, objects.setup_6},
                {objects.setup_7, objects.setup_8, objects.setup_9, objects.setup_10, objects.setup_11, objects.setup_12}};
            for (uint l = 0; l < LAYERS; l++)
            {
                for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
                {
                    setupCells[l][i] = LVGLParameterCell(widgets[l][i]);
                }
            }
        }

        void OnShow() override
        {
            UpdateBinding();
        }

        void OnChange(bool force_update) override
        {
            if (ChangeLayer(layer, LAYERS))
            {
                UpdateBinding();
                force_update = true;
            }

            for (uint l = 0; l < LAYERS; l++)
            {
                for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
                {
                    LVGLParameterCell& cell = setupCells[l][i];
                    if (i >= functions[l].size())
                    {
                        cell.Hide();
                        continue;
                    }
                    const sFunction& function = functions[l][i];
                    if (!force_update && !config->HasParameterChanged(function.id, function.index))
                    {
                        continue;
                    }
                    cell.Set(config->GetParameter(function.id), function.index);
                    if (config->GetParameter(function.id)->GetInstances() > 1)
                    {
                        SetLabelTextIfChanged(lv_obj_get_child(cell.Widget, 0), (config->GetParameter(function.id)->GetName() + " " + String(function.index + 1)).c_str());
                    }
                    cell.SetActive(l == layer);
                }
            }

            if (force_update || config->HasParametersChanged({IP_ADDRESS, AES50A_DEVICE_NAME, AES50B_DEVICE_NAME, SAMPLERATE}))
            {
                String text = String("IP address: ") + config->GetString(IP_ADDRESS);
                text += String("\nSamplerate: ") + String(config->GetUint(SAMPLERATE)) + " Hz";
                text += String("\nAES50 A: ") + config->GetString(AES50A_DEVICE_NAME);
                text += String("\nAES50 B: ") + config->GetString(AES50B_DEVICE_NAME);
                SetLabelTextIfChanged(objects.setup_versioninfotext, text.c_str());
            }
        }

    private:

        void UpdateBinding()
        {
            SetHint(layer == 0 ? "Monitor" : "Console", layer, LAYERS);
            if (AreEncodersOccupied())
            {
                return;
            }
            ResetEncoderBinding();
            for (uint i = 0; i < functions[layer].size(); i++)
            {
                config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_1, i), MixerparameterAction::CHANGE, functions[layer][i].id, functions[layer][i].index);
                config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, i), MixerparameterAction::RESET, functions[layer][i].id, functions[layer][i].index);
            }
        }
};

}
