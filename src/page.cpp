/*
    ____                  __   ______ ___  
   / __ \                 \ \ / /___ \__ \ 
  | |  | |_ __   ___ _ __  \ V /  __) | ) |
  | |  | | '_ \ / _ \ '_ \  > <  |__ < / / 
  | |__| | |_) |  __/ | | |/ . \ ___) / /_ 
   \____/| .__/ \___|_| |_/_/ \_\____/____|
         | |                               
         |_|                               
  
  OpenX32 - The OpenSource Operating System for the Behringer X32 Audio Mixing Console
  Copyright 2025 OpenMixerProject
  https://github.com/OpenMixerProject/OpenX32
  
  This program is free software; you can redistribute it and/or
  modify it under the terms of the GNU General Public License
  version 3 as published by the Free Software Foundation.
  
  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
  GNU General Public License for more details.
*/

#include "page.h"

namespace OMC
{

// Pages that belong together, selected with Left/Right
struct sPageTitle { X32_PAGE page; const char* title; uint group; };
static constexpr sPageTitle PAGE_TITLES[] = {
    { X32_PAGE::HOME, "Home", 0 },
    { X32_PAGE::CONFIG, "Config", 0 },
    { X32_PAGE::GATE, "Gate", 0 },
    { X32_PAGE::COMPRESSOR, "Dynamics", 0 },
    { X32_PAGE::EQ, "EQ", 0 },
    { X32_PAGE::SENDS, "Sends", 0 },
    { X32_PAGE::MAIN, "Main", 0 },
    { X32_PAGE::METERS, "Meters", 1 },
    { X32_PAGE::RTA, "Analyzer", 1 },
    { X32_PAGE::ROUTING, "Overview", 2 },
    { X32_PAGE::ROUTING_FPGA, "FPGA", 2 },
    { X32_PAGE::ROUTING_DSP1, "DSP In", 2 },
    { X32_PAGE::ROUTING_DSP2, "DSP Out", 2 },
    { X32_PAGE::SETUP, "Setup", 3 },
    { X32_PAGE::SETUP_CARD, "Card", 3 },
    { X32_PAGE::SETUP_SURFACE, "Surface", 3 },
    { X32_PAGE::ABOUT, "About", 3 },
    { X32_PAGE::DEBUG, "Debug", 3 },
    { X32_PAGE::PROTOTYPEGUI, "Prototype", 3 },
    { X32_PAGE::SCENES, "Scenes", 4 },
};

static constexpr uint32_t CONFIRM_TIME_MS = 4000;

Page::Page(PageBaseParameter* pagebasepar) : X32Base(pagebasepar)
{
    helper->DEBUG_GUI(DEBUGLEVEL_NORMAL, "Page::Page()");
    surface = pagebasepar->surface;
    tabLayer0 = objects.maintab;
}

void Page::Init()
{
    helper->DEBUG_GUI(DEBUGLEVEL_NORMAL, "Page::Init()");

    // build list of lvgl encoder widgets for easy enumeration
    lv_obj_t* widgets[MAX_DISPLAY_ENCODER] = { objects.widget1, objects.widget2, objects.widget3, objects.widget4, objects.widget5, objects.widget6 };
    for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
    {
        lvgl_encoder_widgets[EncoderId(i)] = new LVGLEncoderWidget(widgets[i]);
    }

    OnInit();

    initDone = true;
}

void Page::Show()
{
    helper->DEBUG_GUI(DEBUGLEVEL_NORMAL, "Page::Show()");

    // Turn off Utility
    if (config->GetBool(DISPLAY_UTILITY))
    {
        config->Set(DISPLAY_UTILITY, false);
    }

    // Turn off Mute Group Assign Mode
    if (config->GetBool(DISPLAY_MUTE_GROUP))
    {
        config->Set(DISPLAY_MUTE_GROUP, false);
    }

    lv_tabview_set_active(tabLayer0, tabIndex0, LV_ANIM_OFF);

    confirmEncoder = -1;
    SetHint("");
    UpdateTabs();
    ResetEncoderBinding();

    // show page and trigger a complete update
    OnShow();
    Change(true);
}

vector<String> Page::GetTabs(uint& activeTab)
{
    vector<String> titles;
    activeTab = 0;

    const X32_PAGE activePage = (X32_PAGE)config->GetUint(ACTIVE_PAGE);
    for (const sPageTitle& active : PAGE_TITLES)
    {
        if (active.page != activePage) { continue; }
        for (const sPageTitle& entry : PAGE_TITLES)
        {
            if (entry.group != active.group) { continue; }
            if (entry.page == activePage) { activeTab = titles.size(); }
            titles.push_back(entry.title);
        }
    }
    return titles;
}

void Page::UpdateTabs()
{
    lv_obj_t* tabs[] = { objects.tab_1, objects.tab_2, objects.tab_3, objects.tab_4, objects.tab_5, objects.tab_6, objects.tab_7, objects.tab_8 };
    uint activeTab = 0;
    const vector<String> titles = GetTabs(activeTab);
    for (uint i = 0; i < std::size(tabs); i++)
    {
        SetHidden(tabs[i], i >= titles.size());
        if (i < titles.size())
        {
            SetLabelTextIfChanged(tabs[i], titles[i].c_str());
            lv_obj_set_state(tabs[i], LV_STATE_CHECKED, i == activeTab);
        }
    }
}

void Page::SetHint(const String& text, uint layer, uint layerCount)
{
    String hint = text;
    if (layerCount > 1)
    {
        if (hint.length() > 0) { hint += "   "; }
        hint += String(LV_SYMBOL_UP) + LV_SYMBOL_DOWN + " " + String(layer + 1) + "/" + String(layerCount);
    }
    SetLabelTextIfChanged(objects.page_hint, hint.c_str());
}

bool Page::ChangeLayer(uint& layer, uint layerCount)
{
    const uint before = layer;
    if (config->HasParameterChanged(DISPLAY_UP) && layer > 0) { layer--; }
    if (config->HasParameterChanged(DISPLAY_DOWN) && layer + 1 < layerCount) { layer++; }
    return layer != before;
}

void Page::ResetEncoderBinding()
{
    // Reset Surfacebinding of Display Encoders
    for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
    {
        config->SurfaceUnbind(EncoderId(i));
        config->SurfaceUnbind(ButtonId(i));
    }
}

void Page::SetEncoder(uint encoder, const String& name, const String& value, int percent)
{
    if (AreEncodersOccupied())
    {
        return; 
    }

    cells[encoder].name = name;
    cells[encoder].value = value;
    cells[encoder].percent = percent;

    SurfaceBindingParameter* binding = config->GetSurfaceBinding(EncoderId(encoder));

    if (binding == nullptr || binding->mp_action != MixerparameterAction::CUSTOM)
    {
        config->SurfaceBindCustom(EncoderId(encoder), name);
    }
}

void Page::SetButton(uint encoder, const String& text, bool highlight)
{
    cells[encoder].button = text;
    cells[encoder].highlight = highlight;

    if (AreEncodersOccupied()) { return; }
    SurfaceBindingParameter* binding = config->GetSurfaceBinding(ButtonId(encoder));
    if (binding == nullptr || binding->mp_action != MixerparameterAction::CUSTOM)
    {
        config->SurfaceBindCustom(ButtonId(encoder), text);
    }
}

bool Page::Confirm(uint encoder)
{
    if (IsConfirming(encoder))
    {
        confirmEncoder = -1;
        return true;
    }
    confirmEncoder = encoder;
    confirmTime = lv_tick_get();
    return false;
}

void Page::CancelConfirm()
{
    if (confirmEncoder < 0) { return; }
    confirmEncoder = -1;
    OnConfirmTimeout();
    SyncEncoderWidgets(false);
}

void Page::BindMuteGroups()
{
    // on Page Config -> edit assignment of the channel, on all other pages -> toggle mute group
    const bool assign = config->GetUint(ACTIVE_PAGE) == (uint)X32_PAGE::CONFIG;
    for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
    {
        cells[i].name = String("Mute group ") + String(i + 1);
        cells[i].value = assign ? "Assign" : "On / Off";
        cells[i].percent = -1;
        config->SurfaceBindCustom(EncoderId(i), cells[i].name);
        if (assign) { BindToggleSelected(i, config->MpCalcId(MUTE_GROUP_1, i)); }
        else { BindToggle(i, config->MpCalcId(MUTE_GROUP_1_MUTE, i), 0); }
    }
}

void Page::Change(bool syncAll)
{
    helper->DEBUG_GUI(DEBUGLEVEL_TRACE, "Page::Change()");

    if (!initDone) { return; }

    // Go to next page
    if (config->HasParameterChanged(DISPLAY_RIGHT) && this->GetNextPage() != X32_PAGE::NONE)
    {
        config->SetParameterUnchanged(DISPLAY_RIGHT);
        config->Set(ACTIVE_PAGE, (uint)(this->GetNextPage()));
    }

    // Go to previous page
    if (config->HasParameterChanged(DISPLAY_LEFT) && this->GetPrevPage() != X32_PAGE::NONE)
    {
        config->SetParameterUnchanged(DISPLAY_LEFT);
        config->Set(ACTIVE_PAGE, (uint)(this->GetPrevPage()));
    }

    // Mute Groups and Utility are using the same encoders
    if (config->HasParameterChanged(DISPLAY_UTILITY) && config->GetBool(DISPLAY_UTILITY))
    {
        if (!hasUtility)
        {
            config->Set(DISPLAY_UTILITY, false);
        }
        else if (config->GetBool(DISPLAY_MUTE_GROUP))
        {
            config->Set(DISPLAY_MUTE_GROUP, false);
        }
    }

    syncAll |= config->HasParameterChanged(SELECTED_CHANNEL);

    OnChange(syncAll);

    if (config->HasParameterChanged(DISPLAY_MUTE_GROUP))
    {
        ResetEncoderBinding();
        if (config->GetBool(DISPLAY_MUTE_GROUP))
        {
            BindMuteGroups();
        }
        else
        {
            // rebind Encoder Widgets of page
            OnShow();
            OnChange(true);
        }
        syncAll = true;
    }

    if (hasUtility && config->HasParameterChanged(DISPLAY_UTILITY))
    {
        OnUtility(config->GetBool(DISPLAY_UTILITY));
        syncAll = true;
    }

    // hide encoders if wanted
    SetHidden(objects.display_encoder_sliders, hideEncoders && !config->GetBool(DISPLAY_MUTE_GROUP));

    SyncEncoderWidgets(syncAll);
}

void Page::ChangeCustomButton(SurfaceElementId surface_element_id)
{
    // another button cancels the question
    if (confirmEncoder >= 0 && ButtonId(confirmEncoder) != surface_element_id) { CancelConfirm(); }

    OnChangeCustomButton(surface_element_id);
    SyncEncoderWidgets(false);
}

void Page::ChangeCustomEncoder(SurfaceElementId surface_element_id, int amount)
{
    CancelConfirm();
    OnChangeCustomEncoder(surface_element_id, amount);
    SyncEncoderWidgets(false);
}

void Page::UpdateMeters()
{
    if (!initDone) { return; }

    if (confirmEncoder >= 0 && lv_tick_elaps(confirmTime) > CONFIRM_TIME_MS) { CancelConfirm(); }
    OnUpdateMeters();
}

X32_PAGE Page::GetNextPage() {
    return nextPage;
}

X32_PAGE Page::GetPrevPage() {
    return prevPage;
}

void Page::SyncEncoderWidgets(bool force)
{
    if (hideEncoders && !config->GetBool(DISPLAY_MUTE_GROUP)) {
        return;
    }
    for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
    {
        SyncEncoderWidget(i, force);
    }
}

String Page::GetEncoderName(Mixerparameter* parameter, uint index, MixerparameterAction action)
{
    // the name of the selected channel is part of the header, but these encoders are changing another one
    if (action == MixerparameterAction::CHANGE && parameter->BelongsToChannel())
    {
        const String channel = config->GetString(CHANNEL_NAME, index);
        return parameter->GetId() == CHANNEL_VOLUME ? channel : channel + " " + parameter->GetName();
    }
    if (parameter->GetId() == ROUTING_DSP_OUTPUT && index == DSP_OUTPUT_IDX_RTA) { return "Analyzer source"; }
    if (parameter->GetId() == OSC_FREQUENCY || parameter->GetId() == OSC_LEVEL) { return parameter->GetName() + " " + String(index + 1); }
    return parameter->GetName();
}

void Page::SyncEncoderWidget(uint encoder, bool force)
{
    const SurfaceElementId encoderId = EncoderId(encoder);
    const SurfaceElementId buttonId = ButtonId(encoder);
    LVGLEncoderWidget* widget = lvgl_encoder_widgets[encoderId];

    // if Surface binding has changed -> refresh all
    force |= config->HasSurfaceBindingChanged(encoderId) || config->HasSurfaceBindingChanged(buttonId) || config->HasParameterChanged(CHANNEL_NAME);

    // ---- encoder
    SurfaceBindingParameter* binding = config->GetSurfaceBinding(encoderId);
    MP_ID id = NONE;
    uint index = 0;
    const bool custom = binding != nullptr && binding->mp_action == MixerparameterAction::CUSTOM;
    if (binding != nullptr && binding->mp_action != MixerparameterAction::NONE && !custom)
    {
        id = config->ParameterCalcId(binding);
        index = config->ParameterCalcIndex(binding);
    }

    String name;
    String value;
    int percent = -1;
    bool update = true;
    if (custom)
    {
        name = cells[encoder].name;
        value = cells[encoder].value;
        percent = cells[encoder].percent;

        // TODO
        // transfer encoderbinding to Flex3 -> Utility on Bank Bus
        if (config->IsModelX32FullOrCompactOrProducerOrM32OrM32R() && hasUtility)
        {
            surface->SetChannelstripBindingFromDisplayEncoder(encoder, MixerparameterAction::NONE, NONE, 0);
        }
    }
    else if (id != NONE)
    {
        update = force || config->HasParameterChanged(id, index);
        if (update)
        {
            Mixerparameter* parameter = config->GetParameter(id);
            name = GetEncoderName(parameter, index, binding->mp_action);
            value = GetDisplayValue(parameter, index);
            percent = parameter->GetHideEncoderSlider() ? -1 : (int)parameter->GetPercent(index);

            // transfer encoderbinding to Flex3 -> Utility on Bank Bus
            if (config->IsModelX32FullOrCompactOrProducerOrM32OrM32R() && hasUtility)
            {
                surface->SetChannelstripBindingFromDisplayEncoder(encoder, binding->mp_action, id, index);
            }
        }
    }

    if (update)
    {
        SetLabelTextIfChanged(widget->Label, name.c_str());
        SetValueTextIfChanged(widget->Value, value);
        SetHidden(widget->Slider, percent < 0);
        if (percent >= 0) { lv_bar_set_value(widget->Slider, percent, LV_ANIM_OFF); }
    }

    // ---- button
    binding = config->GetSurfaceBinding(buttonId);
    String text;
    bool highlight = false;
    bool warning = false;
    if (binding != nullptr && binding->mp_action == MixerparameterAction::CUSTOM)
    {
        text = cells[encoder].button;
        highlight = cells[encoder].highlight;
        if (IsConfirming(encoder))
        {
            text = "Press again!";
            highlight = warning = true;
        }
    }
    else if (binding != nullptr && binding->mp_action != MixerparameterAction::NONE)
    {
        id = config->ParameterCalcId(binding);
        index = config->ParameterCalcIndex(binding);
        if (id != NONE)
        {
            if (!force && !config->HasParameterChanged(id, index)) { return; }

            Mixerparameter* parameter = config->GetParameter(id);
            if (binding->mp_action == MixerparameterAction::RESET || binding->mp_action == MixerparameterAction::RESET_SELECTED_CHANNEL)
            {
                text = parameter->GetResetLabel(index);
                text.replace("<C>", "Center");
            }
            else
            {
                text = parameter->GetName();
                highlight = parameter->GetBool(index);
                warning = id == CHANNEL_MUTE || (id >= MUTE_GROUP_1_MUTE && id <= config->MpCalcId(MUTE_GROUP_1_MUTE, MUTE_GROUPS - 1));
            }
        }
    }
    SetHidden(widget->ButtonLabel, text.length() == 0);
    SetLabelTextIfChanged(widget->ButtonLabel, text.c_str());
    SetIndicator(widget->ButtonLabel, highlight, warning);
}

}
