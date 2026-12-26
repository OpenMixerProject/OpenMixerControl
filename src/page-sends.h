#pragma once

#include "page.h"
using namespace std;

namespace OMC
{

class PageSends : public Page
{
        using enum MP_ID;

    private:

        uint bankingSends = 0;

    public:
        PageSends(PageBaseParameter* pagebasepar) : Page(pagebasepar)
        {
            prevPage = X32_PAGE::EQ;
            nextPage = X32_PAGE::MAIN;
            tabLayer0 = objects.maintab;
            tabIndex0 = 0;
            tabLayer1 = objects.hometab;
            tabIndex1 = 5;
            noLedOnRack = true;
        }

        void OnShow()
        {
            //config->SurfaceBindCustom(SurfaceElementId::DISPLAY_ENCODER_1, String(LV_SYMBOL_REFRESH));
            UpdateBinding();
        }

        /*
        void OnChangeCustomEncoder(SurfaceElementId surface_element_id, int amount) override
        {
            switch (surface_element_id)
            {
                case SurfaceElementId::DISPLAY_ENCODER_1:

                    bankingSends = helper->CheckBoundaries(bankingSends, amount, 0, 7);

                    UpdateBinding();
                    break;
                default:
                    break;
            }
        }
        */

        void OnChange(bool force_update) override
        {
            uint lastBank = GetSendCount() / 2;
            if (lastBank > 0)
            {
                lastBank--;
            }

            if (config->HasParameterChanged(DISPLAY_UP))
            {
                bankingSends = helper->CheckBoundaries(bankingSends, -1, 0, lastBank);
                UpdateBinding();
            }
            if (config->HasParameterChanged(DISPLAY_DOWN))
            {
                bankingSends = helper->CheckBoundaries(bankingSends, 1, 0, lastBank);
                UpdateBinding();
            }
            if (config->HasParameterChanged(SELECTED_CHANNEL))
            {
                bankingSends = min(bankingSends, lastBank);
                UpdateBinding();
            }
        }

        // channels: 16 Mixbusses, Mixbusses, Main L/R and Sub: 6 matrices
        uint GetSendCount()
        {
            uint chanIndex = config->GetUint(SELECTED_CHANNEL);

            if (chanIndex < (uint)X32_VCHANNEL_BLOCK::BUS)
            {
                return BUS_SENDS;
            }
            if (helper->IsInChannelBlock(chanIndex, X32_VCHANNEL_BLOCK::BUS) ||
                helper->IsInChannelBlock(chanIndex, X32_VCHANNEL_BLOCK::MAIN) ||
                helper->IsInChannelBlock(chanIndex, X32_VCHANNEL_BLOCK::MAINSUB))
            {
                return MAX_MATRIX;
            }
            return 0;
        }

        void UpdateBinding()
        {
            if (AreEncodersOccupied())
            {
                return;
            }

            ResetEncoderBinding();

            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_1, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_INSERT_SOURCE);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, MixerparameterAction::RESET_SELECTED_CHANNEL, CHANNEL_INSERT_SOURCE);

            if (GetSendCount() == 0)
            {
                lv_label_set_text(objects.current_channel_sends_info, "Not available for this channel");
                return;
            }

            lv_label_set_text(objects.current_channel_sends_info, (String("more Sends with Up/Down (") + String((bankingSends * 2) + 1) + String("/") + String((bankingSends * 2) + 2) + String(" from ") + String(GetSendCount()) + ")").c_str());

            for (uint i = 0; i < 2; i++)
            {
                MP_ID sendId = config->MpCalcId(CHANNEL_BUS_SEND01, bankingSends * 2 + i);
                MP_ID tapPointId = config->MpCalcId(CHANNEL_BUS_SEND01_TAPPOINT, bankingSends * 2 + i);

                config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_2, i * 2), MixerparameterAction::CHANGE_SELECTED_CHANNEL, sendId);
                config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_2, i * 2), MixerparameterAction::RESET_SELECTED_CHANNEL, sendId);
                config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_3, i * 2), MixerparameterAction::CHANGE_SELECTED_CHANNEL, tapPointId);
                config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_3, i * 2), MixerparameterAction::RESET_SELECTED_CHANNEL, tapPointId);
            }
        }
};

}
