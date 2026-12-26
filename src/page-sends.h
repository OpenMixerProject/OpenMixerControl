#pragma once

#include "page.h"

using namespace std;

namespace OMC
{

// All sends of the selected channel at once, Up/Down selects the six sends above the encoders.
// Utility changes the encoders from level to tappoint.
class PageSends : public Page
{
        using enum MP_ID;

    private:

        uint bankingSends = 0; // six sends each
        vector<lv_obj_t*> widgets;

    public:

        PageSends(PageBaseParameter* pagebasepar) : Page(pagebasepar)
        {
            prevPage = X32_PAGE::EQ;
            nextPage = X32_PAGE::MAIN;
            tabLayer0 = objects.maintab;
            tabIndex0 = 4;
            noLedOnRack = true;
        }

        void OnInit() override
        {
            widgets = {objects.send_1, objects.send_2, objects.send_3, objects.send_4, objects.send_5, objects.send_6, objects.send_7, objects.send_8,
                objects.send_9, objects.send_10, objects.send_11, objects.send_12, objects.send_13, objects.send_14, objects.send_15, objects.send_16};
        }

        void OnShow() override
        {
            UpdateBinding();
        }

        void OnChange(bool force_update) override
        {
            const uint chanIndex = config->GetUint(SELECTED_CHANNEL);
            const uint sendCount = GetSendCount();

            if (config->HasParameterChanged(SELECTED_CHANNEL))
            {
                bankingSends = min(bankingSends, GetBankCount() - 1);
                UpdateBinding();
            }
            if (config->HasParameterChanged(DISPLAY_UTILITY))
            {
                UpdateBinding();
            }
            if (ChangeLayer(bankingSends, GetBankCount()))
            {
                UpdateBinding();
                force_update = true;
            }

            for (uint i = 0; i < widgets.size(); i++)
            {
                const MP_ID sendId = config->MpCalcId(CHANNEL_BUS_SEND01, i);
                const MP_ID tapPointId = config->MpCalcId(CHANNEL_BUS_SEND01_TAPPOINT, i);
                SetHidden(widgets[i], i >= sendCount);
                if (i >= sendCount || !(force_update || config->HasParametersChanged({sendId, tapPointId}, chanIndex) || config->HasParameterChanged(CHANNEL_NAME, GetDestination(i))))
                {
                    continue;
                }

                // Widgets of the EEZ-Userwidget "ui_send"
                SetLabelTextIfChanged(lv_obj_get_child(widgets[i], 0), config->GetString(CHANNEL_NAME, GetDestination(i)).c_str());
                lv_bar_set_value(lv_obj_get_child(widgets[i], 1), config->GetFloat(sendId, chanIndex), LV_ANIM_OFF);
                const float level = config->GetFloat(sendId, chanIndex);
                SetLabelTextIfChanged(lv_obj_get_child(widgets[i], 2), level <= CHANNEL_VOLUME_MIN ? "Off" : String(level, 1).c_str());
                SetLabelTextIfChanged(lv_obj_get_child(widgets[i], 3), config->GetParameter(tapPointId)->GetFormatedValue(chanIndex).c_str());
                lv_obj_set_state(widgets[i], LV_STATE_CHECKED, i / MAX_DISPLAY_ENCODER == bankingSends);
            }
            SetHidden(objects.sends_info, sendCount > 0);
        }

    private:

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

        uint GetBankCount() { return max(1u, (GetSendCount() + MAX_DISPLAY_ENCODER - 1) / MAX_DISPLAY_ENCODER); }

        // vchannel of the mixbus or matrix
        uint GetDestination(uint send)
        {
            return send + (GetSendCount() == BUS_SENDS ? (uint)X32_VCHANNEL_BLOCK::BUS : (uint)X32_VCHANNEL_BLOCK::MATRIX);
        }

        void UpdateBinding()
        {
            const bool tapPoint = config->GetBool(DISPLAY_UTILITY);
            const uint sendCount = GetSendCount();

            if (sendCount > 0)
            {
                SetHint(tapPoint ? "UTILITY: Level" : "UTILITY: Tappoint", bankingSends, GetBankCount());
            }
            else
            {
                SetHint("");
            }

            if (AreEncodersOccupied())
            {
                return;
            }
            ResetEncoderBinding();
            for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
            {
                const uint send = bankingSends * MAX_DISPLAY_ENCODER + i;
                if (send >= sendCount)
                {
                    break;
                }
                const MP_ID id = config->MpCalcId(tapPoint ? CHANNEL_BUS_SEND01_TAPPOINT : CHANNEL_BUS_SEND01, send);
                config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_1, i), MixerparameterAction::CHANGE_SELECTED_CHANNEL, id);
                config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, i), MixerparameterAction::RESET_SELECTED_CHANNEL, id);
            }
        }
};

}
