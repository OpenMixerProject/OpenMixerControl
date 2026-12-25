#pragma once

#include "page.h"

using namespace std;

namespace OMC
{

// Input, name, color and groups of the selected channel. The functions of the encoders are selected with Up/Down,
// the corresponding cells are highlighted.
class PageConfig : public Page
{
    using enum MP_ID;

    private:

        enum LAYER : uint { INPUT, IDENTITY, MUTEGROUPS, DCA_1_6, DCA_7_8, LAYER_COUNT };

        LVGLParameterCell cellInput[MAX_DISPLAY_ENCODER];
        LVGLParameterCell cellIdentity[MAX_DISPLAY_ENCODER];
        lv_obj_t* config_mute_group[MUTE_GROUPS];
        lv_obj_t* config_dca_group[DCA_GROUPS];
        Canvas canvas;
        MeterBar meter{40, 5, 746, 10, true};

        uint layer = INPUT;
        uint cursor = 0; // edited character of the name

    public:

        PageConfig(PageBaseParameter* pagebasepar) : Page(pagebasepar)
        {
            prevPage = X32_PAGE::HOME;
            nextPage = X32_PAGE::GATE;
            tabIndex0 = 1;
            noLedOnRack = true;
            hasUtility = true;
        }

        void OnInit() override
        {
            lv_obj_t* cells1[] = { objects.config_1, objects.config_2, objects.config_3, objects.config_4, objects.config_5, objects.config_6 };
            lv_obj_t* cells2[] = { objects.config_7, objects.config_8, objects.config_9, objects.config_10, objects.config_11, objects.config_12 };
            for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
            {
                cellInput[i] = LVGLParameterCell(cells1[i]);
                cellIdentity[i] = LVGLParameterCell(cells2[i]);
            }

            lv_obj_t* mute[] = { objects.config_mute_group_1, objects.config_mute_group_2, objects.config_mute_group_3,
                objects.config_mute_group_4, objects.config_mute_group_5, objects.config_mute_group_6 };
            std::copy(begin(mute), end(mute), config_mute_group);

            lv_obj_t* dca[] = { objects.config_dca_group_1, objects.config_dca_group_2, objects.config_dca_group_3, objects.config_dca_group_4,
                objects.config_dca_group_5, objects.config_dca_group_6, objects.config_dca_group_7, objects.config_dca_group_8 };
            std::copy(begin(dca), end(dca), config_dca_group);

            canvas.Attach(objects.config_meter, [this](Canvas& c)
            {
                c.Text(4, 5, 34, "Level", UiColor::Dim());
                meter.Draw(c);
                for (int db = -60; db <= 0; db += 6)
                {
                    c.Text(meter.x + meter.DbToPixel(db) - (db == 0 ? 26 : (db == -60 ? 0 : 13)), 16, 26, String(db), UiColor::Dim(), db == 0 ? LV_TEXT_ALIGN_RIGHT : (db == -60 ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_CENTER));
                }
            });
        }

        void OnShow() override
        {
            UpdateBinding();
        }

        // Shortcut to the DCA-groups
        void OnUtility(bool active) override
        {
            if (config->IsModelX32FullOrCompactOrProducerOrM32OrM32R())
            {
                if (active)
                {
                    state->bank_bus_before_utility = config->GetUint(BANKING_BUS);
                    config->Set(BANKING_BUS, (uint)OMCBankId::FLEX3);
                }
                else
                {
                    config->Set(BANKING_BUS, state->bank_bus_before_utility);
                }
            }

            // layer = active ? DCA_1_6 : INPUT;
            // UpdateBinding();
            // OnChange(true);
        }

        void OnChange(bool force_update) override
        {
            const uint channel = config->GetUint(SELECTED_CHANNEL);

            if (config->HasParameterChanged(SELECTED_CHANNEL))
            {
                cursor = 0;
                UpdateBinding();
            }
            if (ChangeLayer(layer, LAYER_COUNT))
            {
                UpdateBinding();
                force_update = true;
            }

            if (force_update || config->HasParametersChanged({CHANNEL_GAIN, CHANNEL_PHANTOM, CHANNEL_PHASE_INVERT, ROUTING_DSP_INPUT, ROUTING_DSP_INPUT_TAPPOINT,
                DELAY_DSP_INPUT, CHANNEL_VOLUME, CHANNEL_MUTE, CHANNEL_SOLO, CHANNEL_PANORAMA, CHANNEL_INSERT_SOURCE, CHANNEL_COLOR, CHANNEL_COLOR_INVERTED, CHANNEL_NAME, CHANNEL_STEREOLINK}, channel))
            {
                UpdateCells(channel);
                if (layer == IDENTITY) { UpdateNameEditor(channel); }
                if (layer == INPUT) { UpdatePhantomButton(channel); }
            }

            for (uint i = 0; i < MUTE_GROUPS; i++)
            {
                if (force_update || config->HasParameterChanged(config->MpCalcId(MUTE_GROUP_1, i), channel))
                {
                    SetIndicator(config_mute_group[i], config->GetBool(config->MpCalcId(MUTE_GROUP_1, i), channel), true);
                }
            }
            for (uint i = 0; i < DCA_GROUPS; i++)
            {
                if (force_update || config->HasParameterChanged(config->MpCalcId(DCA_GROUP_1, i), channel))
                {
                    SetIndicator(config_dca_group[i], config->GetBool(config->MpCalcId(DCA_GROUP_1, i), channel));
                }
            }
        }

        void OnChangeCustomEncoder(SurfaceElementId surface_element_id, int amount) override
        {
            const uint channel = config->GetUint(SELECTED_CHANNEL);
            if (layer != IDENTITY) { return; }

            if (surface_element_id == EncoderId(2))
            {
                cursor = helper->CheckBoundaries(cursor, amount, 0, CHANNEL_NAME_MAX_LENGTH - 1);
            }
            else if (surface_element_id == EncoderId(3))
            {
                // same characters as in the names of the original console
                static const String characters = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_+./&#()";
                String name = PaddedName(channel);
                const int position = max(0, characters.indexOf(name[cursor]));
                const int count = characters.length();
                name.setCharAt(cursor, characters[((position + amount) % count + count) % count]);
                SetName(channel, name);
            }
            UpdateNameEditor(channel);
        }

        void OnChangeCustomButton(SurfaceElementId surface_element_id) override
        {
            const uint channel = config->GetUint(SELECTED_CHANNEL);

            if (layer == INPUT && surface_element_id == ButtonId(0))
            {
                // 48V can damage connected devices, so ask before it is switched on
                if (config->GetBool(CHANNEL_PHANTOM, channel) || Confirm(0))
                {
                    CancelConfirm();
                    config->Toggle(CHANNEL_PHANTOM, channel);
                }
            }
            else if (layer == IDENTITY && surface_element_id == ButtonId(2))
            {
                String name = PaddedName(channel);
                name.remove(cursor, 1);
                SetName(channel, name);
                UpdateNameEditor(channel);
            }
            else if (layer == IDENTITY && surface_element_id == ButtonId(3))
            {
                config->Set(CHANNEL_NAME, config->GetString(CHANNEL_NAME_INTERN, channel), channel);
                cursor = 0;
                UpdateNameEditor(channel);
            }
        }

        void OnUpdateMeters() override
        {
            meter.Set(canvas, config->GetFloat(CHANNEL_METER_DECAYED_POST_GAIN, config->GetUint(SELECTED_CHANNEL)));
        }

    private:

        // functions of the channel, same as in the web interface
        bool HasPreamp(uint channel) { return helper->HasLowcut(channel); }
        bool HasInputRouting(uint channel) { return channel < MAX_FPGA_TO_DSP1_CHANNELS; }
        bool HasPan(uint channel) { return channel < (uint)X32_VCHANNEL_BLOCK::MATRIX + MAX_MATRIX; }
        bool HasLink(uint channel) { return helper->IsInChannelBlock(channel, X32_VCHANNEL_BLOCK::MATRIX); }
        bool HasGroups(uint channel) { return channel < (uint)X32_VCHANNEL_BLOCK::DCA || channel == (uint)X32_VCHANNEL_BLOCK::MAIN; }

        String PaddedName(uint channel)
        {
            String name = config->GetString(CHANNEL_NAME, channel).substring(0, CHANNEL_NAME_MAX_LENGTH);
            while (name.length() < CHANNEL_NAME_MAX_LENGTH) { name += " "; }
            return name;
        }

        void SetName(uint channel, String name)
        {
            while (name.length() > 0 && name[name.length() - 1] == ' ') { name.remove(name.length() - 1, 1); }
            config->Set(CHANNEL_NAME, name, channel);
        }

        void UpdateNameEditor(uint channel)
        {
            const String name = PaddedName(channel);
            SetEncoder(2, "Cursor", name.substring(0, cursor) + "[" + name.substring(cursor, cursor + 1) + "]" + name.substring(cursor + 1));
            SetButton(2, "Delete character");
            SetEncoder(3, "Character", name[cursor] == ' ' ? String("Space") : name.substring(cursor, cursor + 1));
            SetButton(3, "Default name");
        }

        void UpdatePhantomButton(uint channel)
        {
            if (HasPreamp(channel)) { SetButton(0, "48 V", config->GetBool(CHANNEL_PHANTOM, channel)); }
        }

        void UpdateCells(uint channel)
        {
            auto show = [&](LVGLParameterCell& cell, MP_ID id, bool available, const String& suffix = "")
            {
                if (!available) { cell.Hide(); return; }
                Mixerparameter* parameter = config->GetParameter(id);
                cell.Set(parameter->GetName() + suffix, GetDisplayValue(parameter, channel), parameter->GetHideEncoderSlider() ? -1 : (int)parameter->GetPercent(channel));
            };
            show(cellInput[0], CHANNEL_GAIN, HasPreamp(channel), config->GetBool(CHANNEL_PHANTOM, channel) ? "   48 V" : "");
            show(cellInput[1], ROUTING_DSP_INPUT, HasInputRouting(channel), config->GetBool(CHANNEL_PHASE_INVERT, channel) ? "   Phase inv." : "");
            show(cellInput[2], ROUTING_DSP_INPUT_TAPPOINT, HasInputRouting(channel));
            show(cellInput[3], DELAY_DSP_INPUT, HasInputRouting(channel));
            show(cellInput[4], CHANNEL_VOLUME, true, config->GetBool(CHANNEL_MUTE, channel) ? "   MUTE" : "");
            show(cellInput[5], CHANNEL_PANORAMA, HasPan(channel));
            show(cellIdentity[0], CHANNEL_INSERT_SOURCE, HasGroups(channel));
            show(cellIdentity[1], CHANNEL_COLOR, true, config->GetBool(CHANNEL_COLOR_INVERTED, channel) ? "   Inverted" : "");
            cellIdentity[2].Set("Name", config->GetString(CHANNEL_NAME, channel));
            cellIdentity[3].Set("Channel", config->GetString(CHANNEL_NAME_INTERN, channel));
            if (HasLink(channel)) { cellIdentity[4].Set("Stereo link", config->GetBool(CHANNEL_STEREOLINK, channel) ? "On" : "Off"); }
            else { cellIdentity[4].Hide(); }
            cellIdentity[5].Hide();

            for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
            {
                cellInput[i].SetActive(layer == INPUT);
                cellIdentity[i].SetActive(layer == IDENTITY);
            }
        }

        void UpdateBinding()
        {
            const uint channel = config->GetUint(SELECTED_CHANNEL);
            static const char* titles[LAYER_COUNT] = { "Input", "Name and color", "Mute groups", "DCA groups 1-6", "DCA groups 7-8" };
            SetHint(titles[layer], layer, LAYER_COUNT);

            if (AreEncodersOccupied()) { return; }
            ResetEncoderBinding();
            switch (layer)
            {
                case INPUT:
                    if (HasPreamp(channel))
                    {
                        BindEncoderSelected(0, CHANNEL_GAIN);
                        UpdatePhantomButton(channel);
                        BindToggleSelected(1, CHANNEL_PHASE_INVERT);
                    }
                    if (HasInputRouting(channel))
                    {
                        BindEncoderSelected(1, ROUTING_DSP_INPUT);
                        BindEncoderSelected(2, ROUTING_DSP_INPUT_TAPPOINT);
                        BindEncoderSelected(3, DELAY_DSP_INPUT);
                        BindResetSelected(3, DELAY_DSP_INPUT);
                    }
                    BindToggleSelected(2, CHANNEL_SOLO);
                    BindEncoderSelected(4, CHANNEL_VOLUME);
                    BindToggleSelected(4, CHANNEL_MUTE);
                    if (HasPan(channel))
                    {
                        BindEncoderSelected(5, CHANNEL_PANORAMA);
                        BindResetSelected(5, CHANNEL_PANORAMA);
                    }
                    break;

                case IDENTITY:
                    if (HasGroups(channel))
                    {
                        BindEncoderSelected(0, CHANNEL_INSERT_SOURCE);
                        BindResetSelected(0, CHANNEL_INSERT_SOURCE);
                    }
                    BindEncoderSelected(1, CHANNEL_COLOR);
                    BindToggleSelected(1, CHANNEL_COLOR_INVERTED);
                    UpdateNameEditor(channel);
                    if (HasLink(channel)) { BindToggleSelected(4, CHANNEL_STEREOLINK); }
                    break;

                case MUTEGROUPS:
                    for (uint i = 0; HasGroups(channel) && i < MUTE_GROUPS; i++)
                    {
                        SetEncoder(i, "Mute group", String(i + 1));
                        BindToggleSelected(i, config->MpCalcId(MUTE_GROUP_1, i));
                    }
                    break;

                default:
                    for (uint i = 0; HasGroups(channel) && i < MAX_DISPLAY_ENCODER; i++)
                    {
                        const uint group = i + (layer == DCA_7_8 ? MAX_DISPLAY_ENCODER : 0);
                        if (group >= DCA_GROUPS) { break; }
                        SetEncoder(i, "DCA group", String(group + 1));
                        BindToggleSelected(i, config->MpCalcId(DCA_GROUP_1, group));
                    }
                    break;
            }
        }
};

}
