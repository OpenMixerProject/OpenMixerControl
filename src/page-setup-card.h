#pragma once

#include "page.h"

using namespace std;
using enum MP_ID;

namespace OMC
{

// Expansion-card: source and number of channels, recorder of the X-LIVE. The functions are part of the class Card
class PageSetupCard : public Page
{
    private:

        static constexpr uint LAYERS = 2; // 0 = recorder, 1 = delete and format
        static constexpr uint ROWS = 8;
        static constexpr int SEEK_STEP = 5; // seconds

        lv_obj_t* rows[ROWS] = {};
        uint layer = 0;

    public:

        PageSetupCard(PageBaseParameter* pagebasepar) : Page(pagebasepar)
        {
            prevPage = X32_PAGE::SETUP;
            nextPage = X32_PAGE::SETUP_SURFACE;
            tabLayer0 = objects.maintab;
            tabIndex0 = 13;
        }

        void OnInit() override
        {
            lv_obj_t* widgets[ROWS] = {objects.card_session_1, objects.card_session_2, objects.card_session_3, objects.card_session_4,
                objects.card_session_5, objects.card_session_6, objects.card_session_7, objects.card_session_8};
            std::copy(begin(widgets), end(widgets), rows);
            for (lv_obj_t* row : rows)
            {
                // the row of the EEZ-Userwidget "ui_row" is a bit shorter here
                lv_obj_set_width(lv_obj_get_child(row, 2), 100);
                lv_obj_set_x(lv_obj_get_child(row, 2), 284);
            }
        }

        void OnShow() override
        {
            layer = 0;
            BindLayer();
        }

        void OnChange(bool force_update) override
        {
            if (config->HasParameterChanged(CARD_TYPE))
            {
                layer = 0;
                BindLayer();
                force_update = true;
            }
            if (IsRecorder() && ChangeLayer(layer, LAYERS))
            {
                CancelConfirm();
                BindLayer();
            }

            if (force_update || config->HasParametersChanged({CARD_TYPE, CARD_SESSION, CARD_SESSION_COUNT, CARD_SESSION_NAME, CARD_SDCARD_STATE, CARD_SDCARD, CARD_TRANSPORT}))
            {
                UpdateSessions();
            }
            if (force_update || config->HasParametersChanged({CARD_TYPE, CARD_TRANSPORT, CARD_POSITION, CARD_LENGTH, CARD_SESSION_CHANNELS, CARD_MARKER_COUNT, CARD_MESSAGE}))
            {
                UpdateRecorder();
            }
            if (force_update || config->HasParametersChanged({CARD_TYPE, CARD_SDCARD, CARD_SDCARD_STATE, CARD_SDCARD_TOTAL_SPACE, CARD_SDCARD_REMAINING_SPACE, CARD_NUMBER_OF_CHANNELS, CARD_AUDIO_SOURCE}))
            {
                UpdateCards();
            }
            if (force_update || config->HasParametersChanged({CARD_TYPE, CARD_TRANSPORT, CARD_POSITION, CARD_LENGTH, CARD_SESSION, CARD_SESSION_COUNT, CARD_MARKER_COUNT, CARD_SDCARD, CARD_AUDIO_SOURCE, CARD_NUMBER_OF_CHANNELS}))
            {
                UpdateEncoders();
            }
        }

        void OnChangeCustomEncoder(SurfaceElementId surface_element_id, int amount) override
        {
            if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_5 && IsRecorder())
            {
                config->Set(CARD_AUDIO_SOURCE, amount > 0 ? 1 : 0);
            }
            if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_6 && HasChannels())
            {
                config->Change(CARD_NUMBER_OF_CHANNELS, amount);
            }
            if (!IsRecorder())
            {
                return;
            }

            if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_1 && config->GetUint(CARD_SESSION_COUNT) > 0)
            {
                config->Set(CARD_SESSION, helper->CheckBoundaries(config->GetInt(CARD_SESSION), amount, 0, config->GetInt(CARD_SESSION_COUNT) - 1));
            }
            if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_2 && layer == 0 && config->GetUint(CARD_LENGTH) > 0 && Transport() != CARD_TRANSPORT_STATE::RECORD)
            {
                config->Set(CARD_SEEK, helper->CheckBoundaries(config->GetInt(CARD_POSITION), amount * SEEK_STEP, 0, config->GetInt(CARD_LENGTH)));
            }
            if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_3 && layer == 0)
            {
                Execute(amount > 0 ? CARD_COMMAND_ID::MARKER_NEXT : CARD_COMMAND_ID::MARKER_PREVIOUS);
            }
            if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_4)
            {
                config->Set(CARD_SDCARD, amount > 0 ? 1 : 0);
            }
        }

        void OnChangeCustomButton(SurfaceElementId surface_element_id) override
        {
            if (!IsRecorder())
            {
                return;
            }

            if (layer == 0)
            {
                if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_1)
                {
                    Execute(CARD_COMMAND_ID::PLAY_PAUSE);
                }
                if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_2)
                {
                    Execute(CARD_COMMAND_ID::STOP);
                }
                if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_3)
                {
                    Execute(CARD_COMMAND_ID::MARKER_ADD);
                }
                if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_4)
                {
                    Execute(CARD_COMMAND_ID::RECORD);
                }
            }
            else
            {
                if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_1 && config->GetUint(CARD_SESSION_COUNT) > 0 && Confirm(surface_element_id))
                {
                    Execute(CARD_COMMAND_ID::DELETE_SESSION);
                }
                if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_2)
                {
                    Execute(CARD_COMMAND_ID::RELOAD);
                }
                if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_4 && Confirm(surface_element_id))
                {
                    Execute(CARD_COMMAND_ID::FORMAT);
                }
            }
        }

    private:

        CARD Type() { return (CARD)config->GetUint(CARD_TYPE); }
        CARD_TRANSPORT_STATE Transport() { return (CARD_TRANSPORT_STATE)config->GetUint(CARD_TRANSPORT); }
        bool IsRecorder() { return Type() == CARD::XLIVE; }
        bool HasChannels() { return Type() == CARD::XLIVE || Type() == CARD::XUSB; }

        void Execute(CARD_COMMAND_ID command) { config->Set(CARD_COMMAND, (uint)command); }

        static String FormatTime(uint seconds)
        {
            char text[24];
            snprintf(text, sizeof(text), "%02u:%02u:%02u", seconds / 3600, seconds / 60 % 60, seconds % 60);
            return text;
        }

        void BindLayer()
        {
            if (!IsRecorder())
            {
                SetHint("");
            }
            else
            {
                SetHint(layer == 0 ? "Recorder" : "Delete / Format", layer, LAYERS);
            }

            if (AreEncodersOccupied())
            {
                return;
            }
            ResetEncoderBinding();
            UpdateEncoders();
        }

        void UpdateEncoders()
        {
            if (IsRecorder())
            {
                const uint count = config->GetUint(CARD_SESSION_COUNT), session = config->GetUint(CARD_SESSION);
                const CARD_TRANSPORT_STATE transport = Transport();
                const String sessionText = count == 0 ? String("-") : String(session + 1) + " / " + String(count);
                const int sessionPercent = count > 1 ? session * 100 / (count - 1) : -1;
                SetCustomEncoder(0, "Session", sessionText, sessionPercent);
                SetCustomEncoder(3, "SD card", GetDisplayValue(config->GetParameter(CARD_SDCARD), 0));
                if (layer == 0)
                {
                    const uint length = config->GetUint(CARD_LENGTH), position = config->GetUint(CARD_POSITION);
                    SetCustomEncoder(1, "Position", FormatTime(position), length > 0 ? min(100u, position * 100 / length) : -1);
                    SetCustomEncoder(2, "Marker", String(config->GetUint(CARD_MARKER_COUNT)));
                    SetCustomButton(0, transport == CARD_TRANSPORT_STATE::PLAY ? "Pause" : "Play", transport == CARD_TRANSPORT_STATE::PLAY);
                    SetCustomButton(1, "Stop");
                    SetCustomButton(2, "Add marker");
                    SetCustomButton(3, "Record", transport == CARD_TRANSPORT_STATE::RECORD);
                }
                else
                {
                    SetCustomButton(0, "Delete session");
                    SetCustomButton(1, "Read again");
                    SetCustomButton(3, "Format SD card");
                }
                SetCustomEncoder(4, "Source", GetDisplayValue(config->GetParameter(CARD_AUDIO_SOURCE), 0));
            }
            if (HasChannels())
            {
                SetCustomEncoder(5, "Channels in/out", GetDisplayValue(config->GetParameter(CARD_NUMBER_OF_CHANNELS), 0));
            }
        }

        void UpdateSessions()
        {
            const int count = IsRecorder() ? config->GetInt(CARD_SESSION_COUNT) : 0;
            const int session = config->GetInt(CARD_SESSION);
            const int first = max(0, min(session - (int)ROWS / 2, count - (int)ROWS));
            for (int i = 0; i < (int)ROWS; i++)
            {
                const int entry = first + i;
                SetHidden(rows[i], entry >= count);
                if (entry >= count)
                {
                    continue;
                }
                SetLabelTextIfChanged(lv_obj_get_child(rows[i], 0), String(entry + 1).c_str());
                SetLabelTextIfChanged(lv_obj_get_child(rows[i], 1), config->GetString(CARD_SESSION_NAME, entry).c_str());
                SetLabelTextIfChanged(lv_obj_get_child(rows[i], 2), entry == 0 ? "newest" : "");
                lv_obj_set_state(rows[i], LV_STATE_CHECKED, entry == session && Transport() != CARD_TRANSPORT_STATE::RECORD);
            }

            const uint card = min(config->GetUint(CARD_SDCARD), (uint)CARD_SDCARDS - 1);
            String info;
            if (Type() == CARD::NONE)
            {
                info = "No expansion card found";
            }
            else if (Type() == CARD::XUSB)
            {
                info = "Audio via USB.\nThis card has no recorder.";
            }
            else if (!IsRecorder())
            {
                info = "This card has no settings";
            }
            else if (config->GetUint(CARD_SDCARD_STATE, card) == (uint)CARD_STATE::REMOVED)
            {
                info = String("No SD card in slot ") + String(card + 1);
            }
            else
            {
                info = "No sessions on this SD card";
            }
            SetHidden(objects.card_list_info, count > 0);
            SetLabelTextIfChanged(objects.card_list_info, info.c_str());
        }

        void UpdateRecorder()
        {
            SetHidden(objects.card_recorder, !IsRecorder());
            if (!IsRecorder())
            {
                return;
            }

            static const char* states[] = {"STOP", "PLAY", "PAUSE", "RECORD"};
            const CARD_TRANSPORT_STATE transport = Transport();
            const uint length = config->GetUint(CARD_LENGTH), position = config->GetUint(CARD_POSITION);
            SetLabelTextIfChanged(objects.card_state, states[min((uint)transport, 3u)]);
            SetIndicator(objects.card_state, transport != CARD_TRANSPORT_STATE::STOP, transport == CARD_TRANSPORT_STATE::RECORD);
            SetLabelTextIfChanged(objects.card_message, config->GetString(CARD_MESSAGE).c_str());
            SetLabelTextIfChanged(objects.card_time, FormatTime(position).c_str());
            SetLabelTextIfChanged(objects.card_length, length > 0 ? (String("of ") + FormatTime(length)).c_str() : "");
            const uint channels = config->GetUint(CARD_SESSION_CHANNELS), markers = config->GetUint(CARD_MARKER_COUNT);
            SetLabelTextIfChanged(objects.card_details, length > 0 ? (String(channels) + " ch, " + String(markers) + (markers == 1 ? " marker" : " markers")).c_str() : "");
            const int progress = length > 0 ? min(1000u, position * 1000 / length) : 0;
            if (lv_bar_get_value(objects.card_progress) != progress)
            {
                lv_bar_set_value(objects.card_progress, progress, LV_ANIM_OFF);
            }
        }

        void UpdateCards()
        {
            lv_obj_t* panels[] = {objects.card_sd_1, objects.card_sd_2};
            lv_obj_t* states[] = {objects.card_sd_1_state, objects.card_sd_2_state};
            lv_obj_t* spaces[] = {objects.card_sd_1_space, objects.card_sd_2_space};
            lv_obj_t* times[] = {objects.card_sd_1_time, objects.card_sd_2_time};
            lv_obj_t* bars[] = {objects.card_sd_1_bar, objects.card_sd_2_bar};
            static const uint recordChannels[] = {32, 16, 8, 32, 8, 2};

            for (uint i = 0; i < CARD_SDCARDS; i++)
            {
                SetHidden(panels[i], !IsRecorder());
                if (!IsRecorder())
                {
                    continue;
                }

                const uint cardState = config->GetUint(CARD_SDCARD_STATE, i);
                const uint total = config->GetUint(CARD_SDCARD_TOTAL_SPACE, i), remaining = config->GetUint(CARD_SDCARD_REMAINING_SPACE, i);
                const bool readable = cardState == (uint)CARD_STATE::OK || cardState == (uint)CARD_STATE::WRITE_PROTECTED;
                lv_obj_set_state(panels[i], LV_STATE_CHECKED, i == config->GetUint(CARD_SDCARD));
                SetLabelTextIfChanged(states[i], config->GetParameter(CARD_SDCARD_STATE)->GetFormatedValue(i).c_str());
                SetHidden(bars[i], !readable || total == 0);

                String space, time;
                if (readable)
                {
                    space = String(remaining / 1000.0f, 1) + (total > 0 ? String(" of ") + String(total / 1000.0f, 1) : String("")) + " GB free";
                    // every sample has 32 bit
                    const uint bytesPerSecond = recordChannels[min(config->GetUint(CARD_NUMBER_OF_CHANNELS), 5u)] * 4 * config->GetUint(SAMPLERATE);
                    const uint minutes = (uint64_t)remaining * 1000000 / bytesPerSecond / 60;
                    time = String(minutes / 60) + " h " + String(minutes % 60) + " min to record";
                }
                SetLabelTextIfChanged(spaces[i], space.c_str());
                SetLabelTextIfChanged(times[i], time.c_str());
                const int used = total > remaining ? (uint64_t)(total - remaining) * 100 / total : 0;
                if (lv_bar_get_value(bars[i]) != used)
                {
                    lv_bar_set_value(bars[i], used, LV_ANIM_OFF);
                }
            }

            LVGLParameterCell(objects.card_type).Set("Expansion card", GetDisplayValue(config->GetParameter(CARD_TYPE), 0), -1);
            LVGLParameterCell source(objects.card_source), channels(objects.card_channels);
            source.Set("Audio source", IsRecorder() ? GetDisplayValue(config->GetParameter(CARD_AUDIO_SOURCE), 0) : String("USB"), -1);
            channels.Set("Channels in/out", GetDisplayValue(config->GetParameter(CARD_NUMBER_OF_CHANNELS), 0), -1);
            SetHidden(source.Widget, !HasChannels());
            SetHidden(channels.Widget, !HasChannels());
        }
};

}
