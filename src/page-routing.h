#pragma once

#include "page.h"
#include "routing-names.h"

using namespace std;

namespace OMC
{

// Summary of all connections and presets
class PageRouting : public Page
{
        using enum MP_ID;

    private:

        RoutingNames names;
        vector<LVGLParameterCell> presetCells;

        static constexpr const char* PRESETS[MAX_DISPLAY_ENCODER][2] = {
            {"Everything", "Demo config"},
            {"XLR 1-32 to", "Channel 1-32"},
            {"Card 1-32 to", "Channel 1-32"},
            {"XLR 1-32 to", "AES50 A 1-32"},
            {"Card 1-32 to", "AES50 A 1-32"},
            {"AES50 A 1-32 to", "Channel 1-32"}};

    public:

        PageRouting(PageBaseParameter* pagebasepar) : Page(pagebasepar), names(pagebasepar->config)
        {
            prevPage = X32_PAGE::NONE;
            nextPage = X32_PAGE::ROUTING_FPGA;
            tabLayer0 = objects.maintab;
            tabIndex0 = 8;
        }

        void OnInit() override
        {
            lv_obj_t* widgets[] = {objects.preset_1, objects.preset_2, objects.preset_3, objects.preset_4, objects.preset_5, objects.preset_6};
            for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
            {
                presetCells.push_back(LVGLParameterCell(widgets[i]));
                presetCells[i].Set(PRESETS[i][0], PRESETS[i][1]);
            }
        }

        void OnShow() override
        {
            if (AreEncodersOccupied())
            {
                return;
            }
            ResetEncoderBinding();
            for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
            {
                SetCustomButton(i, "Load preset");
            }
        }

        void OnChange(bool force_update) override
        {
            if (!force_update && !config->HasParametersChanged(MP_CAT::ROUTING))
            {
                return;
            }

            const vector<sRoutingGroup>& fpga = names.Targets(ROUTING_STAGE::FPGA);
            String text = String("DSP In   ") + names.Summary(ROUTING_STAGE::FPGA, fpga[0], 5) + "\n\n";
            for (const sRoutingGroup& group : names.Targets(ROUTING_STAGE::DSP_INPUT))
            {
                text += String(group.name) + "   " + names.Summary(ROUTING_STAGE::DSP_INPUT, group, 4) + "\n\n";
            }
            SetLabelTextIfChanged(objects.routing_summary_1, text.c_str());

            text = "";
            for (uint i = 1; i < fpga.size(); i++)
            {
                text += String(fpga[i].name) + "   " + names.Summary(ROUTING_STAGE::FPGA, fpga[i], 2) + "\n";
            }
            for (const sRoutingGroup& group : names.Targets(ROUTING_STAGE::DSP_OUTPUT))
            {
                text += String(group.name) + "   " + names.Summary(ROUTING_STAGE::DSP_OUTPUT, group, 2) + "\n";
            }
            SetLabelTextIfChanged(objects.routing_summary_2, text.c_str());
        }

        void OnConfirmTimeout() override
        {
            for (LVGLParameterCell& cell : presetCells)
            {
                cell.SetActive(false);
            }
        }

        void OnChangeCustomButton(SurfaceElementId surface_element_id) override
        {
            // presets are changing many connections, so they have to be confirmed
            const uint preset = (uint)surface_element_id - (uint)SurfaceElementId::DISPLAY_ENCODER_BUTTON_1;
            if (preset >= MAX_DISPLAY_ENCODER)
            {
                return;
            }
            const bool confirmed = Confirm(surface_element_id);
            presetCells[preset].SetActive(!confirmed);
            if (!confirmed)
            {
                return;
            }

            switch (surface_element_id)
            {
                case SurfaceElementId::DISPLAY_ENCODER_BUTTON_1:
                    // Demo Config
                    /*
                        FPGA-Routing
                        ================================================
                        Possible Sources:
                            XLR 1-32
                            Card 1-32
                            Aux 1-8
                            DSP 1-40
                            AES50A 1-48
                            AES50B 1-48

                        Possible Sinks:
                            XLR1-16
                            UltraNet 1-16
                            Card 1-32
                            Aux 1-8 (7/8 is Monitor Out)
                            DSP 1-40
                            AES50A 1-48
                            AES50B 1-48

                        Demo Configuration:
                            XLR 1-16            <- DSP-Output 1-16
                            UltraNet-Output     <- XLR-Input 1-16
                            Card 1-32           <- XLR-Input 1-32
                            Aux 1-8             <- Aux 1-8
                            DSP 1-32            <- XLR-Input 1-32
                            DSP 33-40           <- not used
                            AES50A Output 1-16  <- DSP-Output 1-8
                            AES50A Output 33-48 <- XLR-Input 1-16 (UltraNet)
                            AES50B Output 1-16  <- DSP-Output 1-8
                            AES50B Output 33-48 <- XLR-Input 1-16 (UltraNet)
                    */


                    // FPGA-Routing
                    // ================================================

                    // XLR-Out 1-16 <- DSP-Out 1-16
                    for (uint i = 0; i < 16; i++)
                    {
                        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_DSP_RETURN + i, FPGA_OUTPUT_IDX_XLR - 1 + i);
                    }

                    // UltraNet 1-16 <- XLR-Input 1-16
                    for (uint i = 0; i < 16; i++)
                    {
                        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_XLR + i, FPGA_OUTPUT_IDX_ULTRANET - 1 + i);
                    }

                    // Card 1-32 <- XLR-Input 1-32
                    for (uint i = 0; i < 32; i++)
                    {
                        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_XLR + i, FPGA_OUTPUT_IDX_CARD - 1 + i);
                    }

                    // Aux-Out 1-6 <- Aux-In 1-6
                    for (uint i = 0; i < 6; i++)
                    {
                        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_AUX + i, FPGA_OUTPUT_IDX_AUX - 1 + i);
                    }

                    // DSP-In 1-32 <- XLR-Input 1-32
                    for (uint i = 0; i < 32; i++)
                    {
                        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_XLR + i, FPGA_OUTPUT_IDX_DSP - 1 + i);
                    }

                    // AES50A-Out 1-8 <- DSP-Out 1-8
                    for (uint i = 0; i < 8; i++)
                    {
                        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_DSP_RETURN + i, FPGA_OUTPUT_IDX_AES50A - 1 + i);
                    }
                    // AES50A-Out 9-16 <- DSP-Out 1-8
                    for (uint i = 0; i < 8; i++)
                    {
                        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_DSP_RETURN + i, FPGA_OUTPUT_IDX_AES50A - 1 + i + 8);
                    }
                    // AES50A-Out 33-48 <- XLR-Input 1-16 (UltraNet)
                    for (uint i = 0; i < 16; i++)
                    {
                        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_XLR + i, FPGA_OUTPUT_IDX_AES50A - 1 + i + 32);
                    }

                    // AES50B-Out 1-8 <- DSP-Out 1-8
                    for (uint i = 0; i < 8; i++)
                    {
                        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_DSP_RETURN + i, FPGA_OUTPUT_IDX_AES50B - 1 + i);
                    }
                    // AES50B-Out 9-16 <- DSP-Out 1-8
                    for (uint i = 0; i < 8; i++)
                    {
                        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_DSP_RETURN + i, FPGA_OUTPUT_IDX_AES50B - 1 + i + 8);
                    }
                    // AES50B-Out 33-48 <- XLR-Input 1-16 (UltraNet)
                    for (uint i = 0; i < 16; i++)
                    {
                        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_XLR + i, FPGA_OUTPUT_IDX_AES50B - 1 + i + 32);
                    }


                    /*
                        DSP-Internal-Routing
                        ================================================
                        Possible Sources:
                            DSP1-Inputs 1-40
                            DSP2-FX-Returns 1-8
                            Mixbus 1-16
                            DSP2-FX-Inserts 1-8
                            Main L/R/S
                            Matrix 1-6
                            DSP2-AUX-Returns 1-8 (Linux L/R, Surround C, Surround L/R, Subwoofer, Oscillator 1, Oscillator 2)
                            Monitor L/R
                            Talkback

                        Possible Sinks:
                            DSP-Outputs 1-40
                            FX-Send 1-16
                            Linux Audio L/R
                            AES/EBU L/R
                            Unused 5-7
                            RTA-Input

                        Demo Configuration:
                            Channel-In 1-40     <- DSP1-Inputs 1-40
                            Channel-Out 1-40    <- Main L/R
                            FX-Send 1-8         <- Mixbus 9-16
                            Linux Audio L/R     <- Main L/R
                            AES/EBU L/R         <- Main L/R

                    */
                    // DSP-Input-Routing
                    // ================================================

                    // Channel-In 1-32 <- DSP1-Inputs 1-32
                    for (uint i = 0; i < 32; i++)
                    {
                        config->Set(ROUTING_DSP_INPUT, DSP_BUF_IDX_DSPCHANNEL + i, DSP_INPUT_IDX_CHANNEL + i);
                        config->Set(ROUTING_DSP_INPUT_TAPPOINT, int(DSP_TAP::INPUT), DSP_INPUT_IDX_CHANNEL + i);
                    }
                    // Channel-In 33-40 <- DSP1-Inputs 33-40
                    for (uint i = 0; i < 8; i++)
                    {
                        config->Set(ROUTING_DSP_INPUT, DSP_BUF_IDX_AUX + i, DSP_INPUT_IDX_AUX + i);
                        config->Set(ROUTING_DSP_INPUT_TAPPOINT, int(DSP_TAP::INPUT), DSP_INPUT_IDX_AUX + i);
                    }

                    // DSP-Output-Routing
                    // ================================================

                    // Channel-Out 1-32 <- Main L/R
                    for (uint i = 0; i < 32; i++)
                    {
                        config->Set(ROUTING_DSP_OUTPUT, DSP_BUF_IDX_MAINLEFT + (i % 2), DSP_OUTPUT_IDX_CHANNEL + i);
                        config->Set(ROUTING_DSP_OUTPUT_TAPPOINT, int(DSP_TAP::POST_FADER), DSP_OUTPUT_IDX_CHANNEL + i);
                    }
                    // Channel-Out 33-38 <- Main L/R
                    for (uint i = 0; i < 8; i++)
                    {
                        config->Set(ROUTING_DSP_OUTPUT, DSP_BUF_IDX_MAINLEFT + (i % 2), DSP_OUTPUT_IDX_AUX + i);
                        config->Set(ROUTING_DSP_OUTPUT_TAPPOINT, int(DSP_TAP::POST_FADER), DSP_OUTPUT_IDX_AUX + i);
                    }
                    // Channel-Out 39-40 <- Monitor L/R
                    for (uint i = 0; i < 2; i++)
                    {
                        config->Set(ROUTING_DSP_OUTPUT, DSP_BUF_IDX_MONLEFT + (i % 2), DSP_OUTPUT_IDX_AUX + i + 6);
                        config->Set(ROUTING_DSP_OUTPUT_TAPPOINT, int(DSP_TAP::POST_FADER), DSP_OUTPUT_IDX_AUX + i + 6);
                    }
                    // FX-Send 1-8 <- Mixbus 9-16
                    for (uint i = 0; i < 8; i++)
                    {
                        config->Set(ROUTING_DSP_OUTPUT, DSP_BUF_IDX_MIXBUS + i + 8, DSP_OUTPUT_IDX_FXSEND + i);
                        config->Set(ROUTING_DSP_OUTPUT_TAPPOINT, int(DSP_TAP::INPUT), DSP_OUTPUT_IDX_FXSEND + i);
                    }

                    // Install Effects
                    // ================================================
                    config->Set(FX_TYPE, int(FX_TYPE::REVERB), 0);
                    config->Set(FX_TYPE, int(FX_TYPE::CHORUS), 1);
                    config->Set(FX_TYPE, int(FX_TYPE::DELAY), 2);
                    config->Set(FX_TYPE, int(FX_TYPE::TRANSIENTSHAPER), 3);
                    config->Set(FX_TYPE, int(FX_TYPE::NONE), 4);
                    config->Set(FX_TYPE, int(FX_TYPE::NONE), 5);
                    config->Set(FX_TYPE, int(FX_TYPE::NONE), 6);
                    config->Set(FX_TYPE, int(FX_TYPE::NONE), 7);

                    // Configure Effects
                    // ================================================
                    config->Set(FX_REVERB_ROOMSIZE, 80.0, 0); // fx-slot 1
                    config->Set(FX_REVERB_DRY, 0.0, 0); // fx-slot 1
                    config->Set(FX_REVERB_WET, 1.0, 0); // fx-slot 1
                    config->Set(FX_CHORUS_MIX, 1.0, 1); // fx-slot 2

                    // Set Mixbus-Sends for Channels 1 -> MixBus 9/10, 11/12, 13/14, 15/16 to 0dBfs
                    // ================================================
                    for (int i = 0; i < 8; i++)
                    {
                        config->Set((MP_ID)(int(CHANNEL_BUS_SEND09) + i), 0.0, 0);
                        config->Set((MP_ID)(int(CHANNEL_BUS_SEND09_TAPPOINT) + i), int(DSP_TAP::INPUT), 0);
                        config->Set(CHANNEL_VOLUME, VOLUME_MIN, 56 + i); // set volume of MixBus 9-16 to -120dBfs
                    }

                    // FX-Return to 0dBfs and Pan to L/R
                    // ===============================================
                    for (int i = 0; i < 8; i++)
                    {
                        config->Set(CHANNEL_VOLUME, 0.0, 40 + i);
                    }
                    for (int i = 0; i < 4; i++)
                    {
                        config->Set(CHANNEL_PANORAMA, -100.0, 40 + (i * 2)); // to left
                        config->Set(CHANNEL_PANORAMA, 100.0, 41 + (i * 2)); // to right
                    }

                    break;
                case SurfaceElementId::DISPLAY_ENCODER_BUTTON_2:
                    // XLR 1 - 32 to Channel 1 - 32
                    for (uint i = 0; i < 32; i++)
                    {
                        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_XLR + i, FPGA_OUTPUT_IDX_DSP - 1 + i);
                    }
                    break;
                case SurfaceElementId::DISPLAY_ENCODER_BUTTON_3:
                    // CARD 1 - 32 to Channel 1 - 32
                    for (uint i = 0; i < 32; i++)
                    {
                        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_CARD + i, FPGA_OUTPUT_IDX_DSP - 1 + i);
                    }
                    break;
                case SurfaceElementId::DISPLAY_ENCODER_BUTTON_4:
                    // XLR 1 - 32 to AES50 1 - 32
                    for (uint i = 0; i < 32; i++)
                    {
                        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_XLR + i, FPGA_OUTPUT_IDX_AES50A - 1 + i);
                    }
                    break;
                case SurfaceElementId::DISPLAY_ENCODER_BUTTON_5:
                    // CARD 1 - 32 to AES50 1 - 32
                    for (uint i = 0; i < 32; i++)
                    {
                        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_CARD + i, FPGA_OUTPUT_IDX_AES50A - 1 + i);
                    }
                    break;
                case SurfaceElementId::DISPLAY_ENCODER_BUTTON_6:
                    // AES50 1 - 32 to Channel 1 - 32
                    for (uint i = 0; i < 32; i++)
                    {
                        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_AES50A + i, FPGA_OUTPUT_IDX_DSP - 1 + i);
                    }
                    break;
                default:
                    break;
            }
        }
};

}
