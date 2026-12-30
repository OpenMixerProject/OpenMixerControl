#pragma once

#include "page.h"
#include "routing-names.h"

using namespace std;

namespace OMC
{

// Effects of DSP2
//   Left/Right -> slot 1-8
//   Up/Down    -> next/previous row of parameters, the row is directly connected to the encoders 2-6
//   Encoder 1  -> select an effect, it's installed after pressing the button
class PageEffects : public Page
{
        using enum MP_ID;

    private:

        static constexpr uint COLUMNS = MAX_DISPLAY_ENCODER - 1; // encoder 1 selects the effect
        static constexpr uint ROWS = 4;                          // visible rows

        RoutingNames names;
        vector<LVGLParameterCell> parameterCells;
        uint selectedFx = 0;
        uint row = 0;
        uint firstRow = 0; // of the visible rows
        int selectedType = 0; // not installed yet, if it differs from the current effect

    public:

        PageEffects(PageBaseParameter* pagebasepar) : Page(pagebasepar), names(pagebasepar->config)
        {
            tabLayer0 = objects.maintab;
            tabIndex0 = 10;
        }

        void OnInit() override
        {
            lv_obj_t* parent = lv_obj_get_parent(objects.fx_1);
            const uint firstCell = lv_obj_get_index(objects.fx_1);
            for (uint i = 0; i < COLUMNS * ROWS; i++)
            {
                parameterCells.push_back(LVGLParameterCell(lv_obj_get_child(parent, firstCell + i)));
            }
        }

        void OnShow() override
        {
            selectedType = GetType(selectedFx);
            UpdateBinding();
        }

        vector<String> GetTabs(uint& activeTab) override
        {
            vector<String> titles;
            for (uint i = 0; i < MAX_FX_SLOTS; i++)
            {
                titles.push_back(String(i + 1) + " " + GetTypeName(GetType(i)));
            }
            activeTab = selectedFx;
            return titles;
        }

        void OnChange(bool force_update) override
        {
            uint slot = selectedFx;
            if (config->HasParameterChanged(DISPLAY_LEFT))
            {
                slot = (slot + MAX_FX_SLOTS - 1) % MAX_FX_SLOTS;
            }
            if (config->HasParameterChanged(DISPLAY_RIGHT))
            {
                slot = (slot + 1) % MAX_FX_SLOTS;
            }
            if (slot != selectedFx || config->HasParameterChanged(FX_TYPE))
            {
                if (slot != selectedFx || config->HasParameterChanged(FX_TYPE, slot))
                {
                    selectedFx = slot;
                    selectedType = GetType(slot);
                    row = 0;
                    UpdateBinding();
                }
                UpdateTabs();
                force_update = true;
            }

            if (ChangeLayer(row, GetRowCount()))
            {
                UpdateBinding();
                force_update = true;
            }

            bool changed = force_update || config->HasParametersChanged({ROUTING_DSP_OUTPUT, ROUTING_DSP_INPUT, CHANNEL_INSERT_SOURCE, CHANNEL_NAME});
            for (uint i = 0; !changed && i < GetParameterCount(); i++)
            {
                changed = config->HasParameterChanged(GetParameterId(i), selectedFx);
            }
            if (changed)
            {
                UpdateView();
            }
        }

        void OnChangeCustomEncoder(SurfaceElementId surface_element_id, int amount) override
        {
            if (surface_element_id != SurfaceElementId::DISPLAY_ENCODER_1)
            {
                return;
            }
            const int count = (int)FX_TYPE::__ELEMENT_COUNTER_DO_NOT_MOVE;
            selectedType = ((selectedType + amount) % count + count) % count;
            if (selectedType == (int)FX_TYPE::TRUEEQ)
            {
                selectedType += amount < 0 ? -1 : 1;
            }
            UpdateTypeEncoder();
        }

        void OnChangeCustomButton(SurfaceElementId surface_element_id) override
        {
            if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_1)
            {
                if (selectedType != GetType(selectedFx) && GetBlockingSlot() < 0)
                {
                    config->Set(FX_TYPE, selectedType, selectedFx);
                }
                return;
            }

            // room calibration plays a loud noise
            for (uint i = 0; i < COLUMNS; i++)
            {
                if (surface_element_id != config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_2, i) || GetParameterId(row * COLUMNS + i) != FX_ROOMCAL_PERFORMCALIBRATION)
                {
                    continue;
                }
                if (config->GetBool(FX_ROOMCAL_PERFORMCALIBRATION, selectedFx) || Confirm(i + 1))
                {
                    config->Toggle(FX_ROOMCAL_PERFORMCALIBRATION, selectedFx);
                }
            }
        }

    private:

        int GetType(uint slot) { return config->GetUint(FX_TYPE, slot); }
        String GetTypeName(int type) { return type == (int)FX_TYPE::NONE ? String("Empty") : config->GetParameter(FX_TYPE)->GetOptionName(type); }
        uint GetParameterCount() { return max(0, config->GetFxParameterCountFromType((enum FX_TYPE)GetType(selectedFx))); }
        MP_ID GetParameterId(uint index) { return index < GetParameterCount() ? config->GetFxParameterFromType((enum FX_TYPE)GetType(selectedFx), index) : NONE; }
        uint GetRowCount() { return max(1u, (GetParameterCount() + COLUMNS - 1) / COLUMNS); }

        // DSP2 supports only one instance of these effects, see audioFxChangeSlot(). Returns the slot that is using it or -1
        int GetBlockingSlot()
        {
            const enum FX_TYPE type = (enum FX_TYPE)selectedType;
            if (type != FX_TYPE::REVERB && type != FX_TYPE::DEFEEDBACK && type != FX_TYPE::SURROUNDUPMIXER)
            {
                return -1;
            }
            for (uint slot = 0; slot < MAX_FX_SLOTS; slot++)
            {
                if (slot != selectedFx && GetType(slot) == selectedType)
                {
                    return slot;
                }
            }
            return -1;
        }

        // both channels of a slot follow one after the other
        static bool IsOutputOfSlot(uint value, uint output) { return value == output || value == output + 1; }

        void UpdateTypeEncoder()
        {
            const bool changed = selectedType != GetType(selectedFx);
            const int blocked = changed ? GetBlockingSlot() : -1;
            SetCustomEncoder(0, changed ? "Effect (new)" : "Effect", GetTypeName(selectedType));
            SetCustomButton(0, blocked >= 0 ? String("used in FX ") + String(blocked + 1) : String("Install"), changed && blocked < 0);
        }

        void UpdateBinding()
        {
            SetHint("", row, GetRowCount());
            if (AreEncodersOccupied())
            {
                return;
            }
            ResetEncoderBinding();
            UpdateTypeEncoder();
            for (uint i = 0; i < COLUMNS; i++)
            {
                const MP_ID id = GetParameterId(row * COLUMNS + i);
                if (id == NONE)
                {
                    continue;
                }
                if (id == FX_ROOMCAL_PERFORMCALIBRATION)
                {
                    UpdateCalibration(i + 1);
                    continue;
                }
                config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_2, i), MixerparameterAction::CHANGE, id, selectedFx);
                if (config->GetParameter(id)->GetType() == MP_VALUE_TYPE::BOOL)
                {
                    config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_2, i), MixerparameterAction::TOGGLE, id, selectedFx);
                }
                else
                {
                    config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_2, i), MixerparameterAction::RESET, id, selectedFx);
                }
            }
        }

        void UpdateCalibration(uint encoder)
        {
            const bool active = config->GetBool(FX_ROOMCAL_PERFORMCALIBRATION, selectedFx);
            SetCustomEncoder(encoder, "Loud noise!", active ? "running" : "Ready");
            SetCustomButton(encoder, active ? "Stop" : "Calibrate", active);
        }

        void UpdateView()
        {
            // the selected row has to be visible
            if (row < firstRow)
            {
                firstRow = row;
            }
            if (row >= firstRow + ROWS)
            {
                firstRow = row - ROWS + 1;
            }
            firstRow = min(firstRow, GetRowCount() > ROWS ? GetRowCount() - ROWS : 0);

            for (uint i = 0; i < parameterCells.size(); i++)
            {
                const uint index = firstRow * COLUMNS + i;
                const MP_ID id = GetParameterId(index);
                if (id == NONE)
                {
                    parameterCells[i].Hide();
                    continue;
                }
                parameterCells[i].Set(config->GetParameter(id), selectedFx);
                parameterCells[i].SetActive(index / COLUMNS == row);
                if (id == FX_ROOMCAL_PERFORMCALIBRATION && index / COLUMNS == row)
                {
                    UpdateCalibration(index % COLUMNS + 1);
                }
            }

            SetLabelTextIfChanged(objects.fx_slot, (String("FX ") + String(selectedFx + 1)).c_str());
            SetValueTextIfChanged(objects.fx_type, GetTypeName(GetType(selectedFx)));

            String inputs;
            for (uint side = 0; side < 2; side++)
            {
                inputs += String(side ? "\nR: " : "L: ") + names.SourceName(ROUTING_STAGE::DSP_OUTPUT, config->GetUint(ROUTING_DSP_OUTPUT, DSP_OUTPUT_IDX_FXSEND + selectedFx * 2 + side));
            }
            SetLabelTextIfChanged(objects.fx_inputs, inputs.c_str());

            // slots 1-4 are connected to the FX-returns, slots 5-8 are used as insert
            const uint output = selectedFx < 4 ? DSP_BUF_IDX_DSP2_FXRET + selectedFx * 2 : DSP_BUF_IDX_DSP2_FXINS + (selectedFx - 4) * 2;
            vector<String> users;
            if (selectedFx < 4)
            {
                for (uint side = 0; side < 2; side++)
                {
                    users.push_back(config->GetString(CHANNEL_NAME, (uint)X32_VCHANNEL_BLOCK::FXRET + selectedFx * 2 + side));
                }
            }
            for (uint i = 0; i < MAX_VCHANNELS; i++)
            {
                if (IsOutputOfSlot(config->GetUint(CHANNEL_INSERT_SOURCE, i), output))
                {
                    users.push_back(String("Ins. ") + config->GetString(CHANNEL_NAME, i));
                }
            }
            for (ROUTING_STAGE stage : {ROUTING_STAGE::DSP_INPUT, ROUTING_STAGE::DSP_OUTPUT})
            {
                for (uint i = 0; i < config->GetParameter(names.Parameter(stage))->GetInstances(); i++)
                {
                    if (IsOutputOfSlot(config->GetUint(names.Parameter(stage), i), output))
                    {
                        users.push_back(names.TargetName(stage, i));
                    }
                }
            }
            String text;
            for (uint i = 0; i < users.size() && i < 7; i++)
            {
                text += (i == 6 ? String("...") : users[i]) + "\n";
            }
            SetLabelTextIfChanged(objects.fx_outputs, users.empty() ? "not connected" : text.c_str());

            UpdateTypeEncoder();
        }
};

}
