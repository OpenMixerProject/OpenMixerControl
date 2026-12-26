#pragma once

#include "page.h"
#include "routing-names.h"

using namespace std;

namespace OMC
{

// Common parts of the pages "FPGA", "DSP In" and "DSP Out", all are using the same tab of the EEZ-project:
// Select one or several destinations, select a source and press "Assign". The audio is not changed until then.
//   Encoder 1: group of the destinations        Button 1: undo
//   Encoder 2: destination                      Button 2: same source for all selected destinations
//   Encoder 3: number of selected destinations  Button 3: select the whole group or only one destination
//   Encoder 4: group of the sources             Button 4: off
//   Encoder 5: source                           Button 5: assign
//   Encoder 6: tappoint or delay (only DSP)     Button 6: tappoint <-> delay
//   Up/Down:   next/previous row of the destinations
class PageRoutingBase : public Page
{
        using enum MP_ID;

    public:

        PageRoutingBase(PageBaseParameter* pagebasepar, ROUTING_STAGE routingStage) : Page(pagebasepar), stage(routingStage), names(pagebasepar->config)
        {
            tabLayer0 = objects.maintab;
            tabIndex0 = 9;
        }

    protected:

        void OnInit() override
        {
            // the objects of the EEZ-Userwidgets are created one after the other
            lv_obj_t* parent = lv_obj_get_parent(objects.route_1);
            const uint firstTile = lv_obj_get_index(objects.route_1);
            for (uint i = 0; i < TILES; i++)
            {
                tiles.push_back(lv_obj_get_child(parent, firstTile + i));
            }
            groupLabels = {objects.route_group_1, objects.route_group_2, objects.route_group_3, objects.route_group_4, objects.route_group_5, objects.route_group_6, objects.route_group_7};
        }

        void OnShow() override
        {
            FollowSource();
            UpdateBinding();
        }

        void OnChange(bool force_update) override
        {
            const sRoutingGroup& group = Target();
            if (config->HasParameterChanged(DISPLAY_UP))
            {
                MoveTarget(-(int)COLUMNS);
                force_update = true;
            }
            if (config->HasParameterChanged(DISPLAY_DOWN))
            {
                MoveTarget(COLUMNS);
                force_update = true;
            }

            if (force_update || config->HasParametersChanged(MP_CAT::ROUTING) || config->HasParameterChanged(CHANNEL_NAME))
            {
                // changed by another device or the undo
                if (!pending && config->HasParametersChanged({names.Parameter(stage)}, group.first + target))
                {
                    FollowSource();
                }
                UpdateView();
            }
        }

        void OnChangeCustomEncoder(SurfaceElementId surface_element_id, int amount) override
        {
            const vector<sRoutingGroup>& sources = names.Sources(stage);
            if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_1)
            {
                targetGroup = helper->CheckBoundaries(targetGroup, amount, 0, names.Targets(stage).size() - 1);
                target = 0;
                count = 1;
                FollowSource();
            }
            else if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_2)
            {
                MoveTarget(amount);
            }
            else if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_3)
            {
                count = helper->CheckBoundaries(count, amount, 1, Target().count - target);
            }
            else if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_4)
            {
                sourceGroup = helper->CheckBoundaries(sourceGroup, amount, 0, sources.size() - 1);
                source = 0;
                pending = true;
            }
            else if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_5)
            {
                // the next group follows after the last source
                int position = (int)source + amount;
                while (position < 0 && sourceGroup > 0)
                {
                    sourceGroup--;
                    position += sources[sourceGroup].count;
                }
                while (position >= (int)sources[sourceGroup].count && sourceGroup + 1 < sources.size())
                {
                    position -= sources[sourceGroup].count;
                    sourceGroup++;
                }
                source = max(0, min(position, (int)sources[sourceGroup].count - 1));
                pending = true;
            }
            else if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_6)
            {
                // the value of the first destination is used for all
                const MP_ID id = GetExtraParameter();
                if (id == NONE || !HasExtra(target))
                {
                    return;
                }
                config->Change(id, amount, Target().first + target);
                for (uint i = 1; i < count; i++)
                {
                    if (HasExtra(target + i))
                    {
                        config->Set(id, config->GetFloat(id, Target().first + target), Target().first + target + i);
                    }
                }
            }
            UpdateView();
        }

        void OnChangeCustomButton(SurfaceElementId surface_element_id) override
        {
            if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_1)
            {
                Undo();
            }
            else if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_2)
            {
                sameSource = !sameSource;
            }
            else if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_3)
            {
                if (count == 1)
                {
                    target = 0;
                    count = Target().count;
                }
                else
                {
                    count = 1;
                }
            }
            else if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_4)
            {
                Assign(true);
            }
            else if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_5)
            {
                Assign(false);
            }
            else if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_6)
            {
                showDelay = !showDelay;
            }
            UpdateView();
        }

    private:

        static constexpr uint TILES = 48;
        static constexpr uint COLUMNS = 8;
        static constexpr uint UNDO_STEPS = 20;

        struct sChange
        {
                uint index;
                uint value;
        };

        const ROUTING_STAGE stage;
        RoutingNames names;
        vector<lv_obj_t*> tiles;
        vector<lv_obj_t*> groupLabels;

        uint targetGroup = 0;
        uint target = 0;        // first selected destination within the group
        uint count = 1;         // selected destinations
        uint sourceGroup = 0;
        uint source = 0;        // selected source within the group
        bool pending = false;   // a source was selected, but it's not assigned yet
        bool sameSource = false;
        bool showDelay = false;
        vector<vector<sChange>> undoList;

        const sRoutingGroup& Target() { return names.Targets(stage)[targetGroup]; }
        const sRoutingGroup& Source() { return names.Sources(stage)[sourceGroup]; }

        // Tappoint or delay of the DSP
        MP_ID GetExtraParameter()
        {
            switch (stage)
            {
                case ROUTING_STAGE::DSP_INPUT: return showDelay ? DELAY_DSP_INPUT : ROUTING_DSP_INPUT_TAPPOINT;
                case ROUTING_STAGE::DSP_OUTPUT: return showDelay ? DELAY_DSP_OUTPUT : ROUTING_DSP_OUTPUT_TAPPOINT;
                default: return NONE;
            }
        }
        bool HasExtra(uint position) { return Target().first + position < config->GetParameter(GetExtraParameter())->GetInstances(); }

        // source of a selected destination, 0 = there are more destinations than sources
        uint SelectedSource(uint position)
        {
            const uint index = source + (sameSource ? 0 : position);
            return index < Source().count ? Source().first + index : 0;
        }

        void MoveTarget(int amount)
        {
            const uint before = target;
            target = helper->CheckBoundaries(target, amount, 0, Target().count - 1);
            count = min(count, Target().count - target);
            if (target != before)
            {
                FollowSource();
            }
        }

        // shows the current source of the selected destination
        void FollowSource()
        {
            pending = false;
            const uint current = config->GetUint(names.Parameter(stage), Target().first + target);
            const vector<sRoutingGroup>& sources = names.Sources(stage);
            for (uint i = 0; i < sources.size(); i++)
            {
                if (current >= sources[i].first && current < sources[i].first + sources[i].count)
                {
                    sourceGroup = i;
                    source = current - sources[i].first;
                }
            }
        }

        void Assign(bool off)
        {
            const MP_ID id = names.Parameter(stage);
            vector<sChange> changes;
            for (uint i = 0; i < count; i++)
            {
                const uint index = Target().first + target + i;
                const uint value = off ? 0 : SelectedSource(i);
                if ((!off && value == 0) || config->GetUint(id, index) == value)
                {
                    continue;
                }
                changes.push_back({index, config->GetUint(id, index)});
                config->Set(id, value, index);
            }
            if (!changes.empty())
            {
                undoList.push_back(changes);
            }
            if (undoList.size() > UNDO_STEPS)
            {
                undoList.erase(undoList.begin());
            }
            pending = false;
        }

        void Undo()
        {
            if (undoList.empty())
            {
                return;
            }
            for (const sChange& change : undoList.back())
            {
                config->Set(names.Parameter(stage), change.value, change.index);
            }
            undoList.pop_back();
            pending = false;
        }

        void UpdateBinding()
        {
            SetHint(String(LV_SYMBOL_UP) + LV_SYMBOL_DOWN + " Row");
            if (AreEncodersOccupied())
            {
                return;
            }
            ResetEncoderBinding();
            UpdateView();
        }

        void UpdateView()
        {
            const vector<sRoutingGroup>& groups = names.Targets(stage);
            const MP_ID id = names.Parameter(stage);
            const sRoutingGroup& group = Target();

            for (uint i = 0; i < groupLabels.size(); i++)
            {
                SetHidden(groupLabels[i], i >= groups.size());
                if (i < groups.size())
                {
                    SetLabelTextIfChanged(groupLabels[i], groups[i].name);
                }
                SetIndicator(groupLabels[i], i == targetGroup);
            }

            for (uint i = 0; i < TILES; i++)
            {
                SetHidden(tiles[i], i >= group.count);
                if (i >= group.count)
                {
                    continue;
                }

                const uint index = group.first + i;
                const bool selected = i >= target && i < target + count;
                String name = names.TargetName(stage, index);
                uint value = config->GetUint(id, index);
                const bool preview = selected && pending && SelectedSource(i - target) != 0;
                if (stage == ROUTING_STAGE::DSP_INPUT)
                {
                    name += String(" ") + config->GetString(CHANNEL_NAME, index);
                }
                if (preview)
                {
                    value = SelectedSource(i - target);
                }

                SetLabelTextIfChanged(lv_obj_get_child(tiles[i], 0), name.c_str());
                SetLabelTextIfChanged(lv_obj_get_child(tiles[i], 1), names.SourceName(stage, value).c_str());
                lv_obj_set_state(tiles[i], LV_STATE_CHECKED, selected && !preview);
                lv_obj_set_state(tiles[i], LV_STATE_USER_1, preview);
            }

            // text for the selection
            const uint index = group.first + target;
            const uint current = config->GetUint(id, index);
            String selection = names.TargetName(stage, index);
            if (count > 1)
            {
                selection += String(" - ") + names.TargetName(stage, index + count - 1);
            }
            if (pending)
            {
                selection += String("   ") + LV_SYMBOL_LEFT + "   " + names.SourceName(stage, SelectedSource(0)) + (count > 1 && !sameSource ? " ..." : "") + "   (press Assign)";
            }
            else
            {
                selection += String("   ") + LV_SYMBOL_LEFT + "   " + names.SourceName(stage, current);
            }
            SetLabelTextIfChanged(objects.route_selection, selection.c_str());

            String path = names.PathTo(stage, current) + "  " + LV_SYMBOL_RIGHT + "  " + names.TargetName(stage, index);
            if (stage == ROUTING_STAGE::DSP_INPUT)
            {
                path += String(" \"") + config->GetString(CHANNEL_NAME, index) + "\"";
            }
            else if (stage == ROUTING_STAGE::FPGA && index >= FPGA_OUTPUT_IDX_DSP - 1 && index < FPGA_OUTPUT_IDX_AES50A - 1)
            {
                for (uint channel = 0; channel < MAX_FPGA_TO_DSP1_CHANNELS; channel++)
                {
                    if (config->GetUint(ROUTING_DSP_INPUT, channel) == index - (FPGA_OUTPUT_IDX_DSP - 1) + DSP_BUF_IDX_DSPCHANNEL)
                    {
                        path += String("  ") + LV_SYMBOL_RIGHT + "  " + names.TargetName(ROUTING_STAGE::DSP_INPUT, channel);
                    }
                }
            }
            SetLabelTextIfChanged(objects.route_path, path.c_str());

            // encoders
            SetCustomEncoder(0, "Destination group", group.name);
            SetCustomButton(0, undoList.empty() ? "" : "Undo");
            SetCustomEncoder(1, "Destination", names.TargetName(stage, index), group.count > 1 ? target * 100 / (group.count - 1) : -1);
            SetCustomButton(1, "Same source", sameSource);
            SetCustomEncoder(2, "Number", String(count));
            SetCustomButton(2, count == 1 ? "Select all" : "Select one");
            SetCustomEncoder(3, "Source group", Source().name);
            SetCustomButton(3, "Off", current == 0);
            SetCustomEncoder(4, "Source", names.SourceName(stage, Source().first + source), Source().count > 1 ? source * 100 / (Source().count - 1) : -1);
            SetCustomButton(4, "Assign", pending);

            const MP_ID extra = GetExtraParameter();
            if (extra != NONE)
            {
                Mixerparameter* parameter = config->GetParameter(extra);
                if (HasExtra(target))
                {
                    SetCustomEncoder(5, showDelay ? "Delay" : "Tappoint", parameter->GetFormatedValue(index), parameter->GetPercent(index));
                }
                else
                {
                    SetCustomEncoder(5, "Delay", "not available");
                }
                SetCustomButton(5, showDelay ? "Show tappoint" : "Show delay");
            }
        }
};

}
