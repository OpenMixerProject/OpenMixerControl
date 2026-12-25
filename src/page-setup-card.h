#pragma once

#include "page.h"

using namespace std;

namespace OMC
{

// Settings and state of the expansion-card.
// TODO: the transport-functions of the X-Live (play, record, select a session, format) are available in card.cpp, but
// there are no Mixerparameters for them. So they can not be used by the pages.
class PageSetupCard: public Page
{
    using enum MP_ID;

    private:

        const vector<MP_ID> ids = { CARD_AUDIO_SOURCE, CARD_NUMBER_OF_CHANNELS, CARD_SDCARD };
        vector<LVGLParameterCell> cardCells;

    public:

        PageSetupCard(PageBaseParameter* pagebasepar) : Page(pagebasepar)
        {
            prevPage = X32_PAGE::SETUP;
            nextPage = X32_PAGE::SETUP_SURFACE;
            tabIndex0 = 13;
        }

        void OnInit() override
        {
            cardCells = { LVGLParameterCell(objects.card_1), LVGLParameterCell(objects.card_2), LVGLParameterCell(objects.card_3) };
        }

        void OnShow() override
        {
            if (AreEncodersOccupied()) { return; }
            ResetEncoderBinding();
            for (uint i = 0; i < ids.size(); i++) { BindEncoder(i, ids[i], 0); }
        }

        void OnChange(bool force_update) override
        {
            for (uint i = 0; i < ids.size(); i++)
            {
                if (!force_update && !config->HasParameterChanged(ids[i])) { continue; }
                cardCells[i].Set(config->GetParameter(ids[i]), 0);
                cardCells[i].SetActive(true);
            }

            if (!force_update && !config->HasParametersChanged({CARD_TYPE, CARD_AUDIO_SOURCE, CARD_NUMBER_OF_CHANNELS, CARD_SDCARD, CARD_SDCARD_STATE, CARD_SDCARD_TOTAL_SPACE, CARD_SDCARD_REMAINING_SPACE}))
            {
                return;
            }

            SetLabelTextIfChanged(objects.setup_card_detected, (GetDisplayValue(config->GetParameter(CARD_TYPE), 0) + "\n" +
                config->GetParameter(CARD_NUMBER_OF_CHANNELS)->GetFormatedValue()).c_str());
            lv_image_set_offset_x(objects.setup_card_sdusb, (int)config->GetUint(CARD_AUDIO_SOURCE) * -lv_obj_get_width(objects.setup_card_sdusb));

            // icons: 0 = no card, 1 = card 1, 4 = card 2
            const uint card = min(config->GetUint(CARD_SDCARD), (uint)CARD_SDCARDS - 1);
            const bool present = config->GetUint(CARD_SDCARD_STATE, card) != (uint)CARD_STATE::REMOVED;
            lv_image_set_offset_x(objects.setup_card_sdcard, (present ? 1 + (int)card * 3 : 0) * -lv_obj_get_width(objects.setup_card_sdcard));

            String text;
            for (uint i = 0; i < CARD_SDCARDS; i++)
            {
                if (i > 0) { text += "\n"; }
                text += String("Card ") + String(i + 1) + ": " + config->GetParameter(CARD_SDCARD_STATE)->GetFormatedValue(i);
                if (config->GetUint(CARD_SDCARD_TOTAL_SPACE, i) > 0)
                {
                    text += String(", ") + config->GetParameter(CARD_SDCARD_REMAINING_SPACE)->GetFormatedValue(i) + " of " + config->GetParameter(CARD_SDCARD_TOTAL_SPACE)->GetFormatedValue(i) + " free";
                }
            }
            SetLabelTextIfChanged(objects.setup_card_sdinfo, text.c_str());
        }
};

}
