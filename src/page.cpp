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

// Titles of the tabs. Pages of the same group belong together and are selected with Left/Right
struct sPageTitle
{
        X32_PAGE page;
        const char* title;
        uint group;
};
static constexpr sPageTitle PAGE_TITLES[] = {
    {X32_PAGE::HOME, "Home", 0},
    {X32_PAGE::CONFIG, "Config", 0},
    {X32_PAGE::GATE, "Gate", 0},
    {X32_PAGE::COMPRESSOR, "Dynamics", 0},
    {X32_PAGE::EQ, "EQ", 0},
    {X32_PAGE::SENDS, "Sends", 0},
    {X32_PAGE::MAIN, "Main", 0},
    {X32_PAGE::METERS, "Meters", 1},
    {X32_PAGE::RTA, "Analyzer", 1},
    {X32_PAGE::ROUTING, "Overview", 2},
    {X32_PAGE::ROUTING_FPGA, "FPGA", 2},
    {X32_PAGE::ROUTING_DSP1, "DSP In", 2},
    {X32_PAGE::ROUTING_DSP2, "DSP Out", 2},
    {X32_PAGE::SETUP, "Setup", 3},
    {X32_PAGE::SETUP_CARD, "Card", 3},
    {X32_PAGE::SETUP_SURFACE, "Surface", 3},
    {X32_PAGE::ABOUT, "About", 3},
    {X32_PAGE::DEBUG, "Debug", 3},
    {X32_PAGE::PROTOTYPEGUI, "Prototype", 3},
};

static constexpr uint32_t CONFIRM_TIME_MS = 4000;

Page::Page(PageBaseParameter* pagebasepar) : X32Base(pagebasepar)
{
    helper->DEBUG_GUI(DEBUGLEVEL_NORMAL, "Page::Page()");
    surface = pagebasepar->surface;
}

void Page::Init()
{
    helper->DEBUG_GUI(DEBUGLEVEL_NORMAL, "Page::Init()");

    // build list of lvgl encoder widgets for easy enumeration
    lvgl_encoder_widgets[SurfaceElementId::DISPLAY_ENCODER_1] = new LVGLEncoderWidget(objects.widget1__label, objects.widget1__value, objects.widget1__slider, objects.widget1__label_buttonpress);
    lvgl_encoder_widgets[SurfaceElementId::DISPLAY_ENCODER_2] = new LVGLEncoderWidget(objects.widget2__label, objects.widget2__value, objects.widget2__slider, objects.widget2__label_buttonpress);
    lvgl_encoder_widgets[SurfaceElementId::DISPLAY_ENCODER_3] = new LVGLEncoderWidget(objects.widget3__label, objects.widget3__value, objects.widget3__slider, objects.widget3__label_buttonpress);
    lvgl_encoder_widgets[SurfaceElementId::DISPLAY_ENCODER_4] = new LVGLEncoderWidget(objects.widget4__label, objects.widget4__value, objects.widget4__slider, objects.widget4__label_buttonpress);
    lvgl_encoder_widgets[SurfaceElementId::DISPLAY_ENCODER_5] = new LVGLEncoderWidget(objects.widget5__label, objects.widget5__value, objects.widget5__slider, objects.widget5__label_buttonpress);
    lvgl_encoder_widgets[SurfaceElementId::DISPLAY_ENCODER_6] = new LVGLEncoderWidget(objects.widget6__label, objects.widget6__value, objects.widget6__slider, objects.widget6__label_buttonpress);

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

    // open tab on Layer0
    if (tabLayer0 != nullptr)
    {
        lv_tabview_set_active(tabLayer0, tabIndex0, LV_ANIM_OFF);
    }

    // open tab on Layer1
    if (tabLayer1 != nullptr)
    {
        lv_tabview_set_active(tabLayer1, tabIndex1, LV_ANIM_OFF);
    }

    confirmEncoder = SurfaceElementId::NONE;
    SetHint("");
    UpdateTabs();
    ResetEncoderBinding();

    // show page and trigger a complete update
    OnShow();
    Change(true);
}

void Page::ResetEncoderBinding()
{
    // Reset Surfacebinding of Display Encoders
    config->SurfaceUnbind(SurfaceElementId::DISPLAY_ENCODER_1);
    config->SurfaceUnbind(SurfaceElementId::DISPLAY_ENCODER_2);
    config->SurfaceUnbind(SurfaceElementId::DISPLAY_ENCODER_3);
    config->SurfaceUnbind(SurfaceElementId::DISPLAY_ENCODER_4);
    config->SurfaceUnbind(SurfaceElementId::DISPLAY_ENCODER_5);
    config->SurfaceUnbind(SurfaceElementId::DISPLAY_ENCODER_6);

    config->SurfaceUnbind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1);
    config->SurfaceUnbind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_2);
    config->SurfaceUnbind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_3);
    config->SurfaceUnbind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_4);
    config->SurfaceUnbind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_5);
    config->SurfaceUnbind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_6);
}

vector<String> Page::GetTabs(uint& activeTab)
{
    vector<String> titles;
    const X32_PAGE activePage = (X32_PAGE)config->GetUint(ACTIVE_PAGE);
    const sPageTitle* active = std::ranges::find(PAGE_TITLES, activePage, &sPageTitle::page);
    if (active == std::end(PAGE_TITLES))
    {
        return titles;
    }

    for (const sPageTitle& entry : PAGE_TITLES)
    {
        if (entry.group != active->group)
        {
            continue;
        }
        if (entry.page == activePage)
        {
            activeTab = titles.size();
        }
        titles.push_back(entry.title);
    }
    return titles;
}

void Page::UpdateTabs()
{
    lv_obj_t* tabs[] = {objects.tab_1, objects.tab_2, objects.tab_3, objects.tab_4, objects.tab_5, objects.tab_6, objects.tab_7, objects.tab_8};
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

void Page::SetHint(String text, uint layer, uint layerCount)
{
    if (layerCount > 1)
    {
        if (text.length() > 0)
        {
            text += "   ";
        }
        text += String(LV_SYMBOL_UP) + LV_SYMBOL_DOWN + " " + String(layer + 1) + "/" + String(layerCount);
    }
    SetLabelTextIfChanged(objects.page_hint, text.c_str());
}

bool Page::ChangeLayer(uint& layer, uint layerCount)
{
    if (config->HasParameterChanged(DISPLAY_UP) && layer > 0)
    {
        layer--;
        return true;
    }
    if (config->HasParameterChanged(DISPLAY_DOWN) && layer + 1 < layerCount)
    {
        layer++;
        return true;
    }
    return false;
}

// SurfaceBindCustom() triggers a sync of the surface, so only call it if there is something new
void Page::BindCustom(SurfaceElementId surface_element_id, String label)
{
    SurfaceBindingParameter* binding = config->GetSurfaceBinding(surface_element_id);
    if (binding == 0 || binding->mp_action != MixerparameterAction::CUSTOM || binding->custom_label != label)
    {
        config->SurfaceBindCustom(surface_element_id, label);
    }
}

void Page::SetCustomEncoder(uint encoder, String name, String value, int percent)
{
    if (AreEncodersOccupied())
    {
        return;
    }

    custom_encoder[encoder].value = value;
    custom_encoder[encoder].percent = percent;
    BindCustom(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_1, encoder), name);
}

void Page::SetCustomButton(uint encoder, String text, bool highlight)
{
    if (AreEncodersOccupied())
    {
        return;
    }

    custom_encoder[encoder].buttonHighlight = highlight;
    BindCustom(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, encoder), text);
}

bool Page::Confirm(SurfaceElementId encoder)
{
    if (confirmEncoder == encoder)
    {
        confirmEncoder = SurfaceElementId::NONE;
        return true;
    }
    confirmEncoder = encoder;
    confirmTime = lv_tick_get();
    return false;
}

void Page::CancelConfirm()
{
    if (confirmEncoder == SurfaceElementId::NONE)
    {
        return;
    }

    confirmEncoder = SurfaceElementId::NONE;
    OnConfirmTimeout();
    SyncEncoderWidgets(false);
}

void Page::Change(bool syncAll)
{
    helper->DEBUG_GUI(DEBUGLEVEL_TRACE, "Page::Change()");

    if (initDone)
    {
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

        syncAll |= config->HasParameterChanged(SELECTED_CHANNEL);
        OnChange(syncAll);

        // Mute Groups
        if (config->HasParameterChanged(DISPLAY_MUTE_GROUP))
        {
            if (config->GetBool(DISPLAY_MUTE_GROUP))
            {
                // Show Display Encoders
                lv_obj_set_flag(objects.display_encoder_sliders, LV_OBJ_FLAG_HIDDEN, false);

                // Bind Encoder Widgets to Mute Groups

                // on Page Config -> edit mute group assignment
                if (config->GetUint(ACTIVE_PAGE) == (uint)X32_PAGE::CONFIG)
                {
                    for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
                    {
                        custom_encoder[i].value = "Assign";
                        custom_encoder[i].percent = -1;
                        config->SurfaceBindCustom(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_1, i), String("Mute group ") + String(i + 1));
                        config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, i),
                            MixerparameterAction::TOGGLE_SELECTED_CHANNEL, config->MpCalcId(MUTE_GROUP_1, i));
                    }
                }
                // on all other pages -> toggle mute group
                else
                {
                    for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
                    {
                        custom_encoder[i].value = "On / Off";
                        custom_encoder[i].percent = -1;
                        config->SurfaceBindCustom(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_1, i), String("Mute group ") + String(i + 1));
                        config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, i),
                            MixerparameterAction::TOGGLE, config->MpCalcId(MUTE_GROUP_1_MUTE, i));
                    }
                }

                // force reload of Encoder Widgets
                syncAll = true;
            }
            else
            {
                // rebind Encoder Widgets of page
                ResetEncoderBinding();
                OnShow();
                OnChange(true);
            }
        }

        if (!config->GetBool(DISPLAY_MUTE_GROUP))
        {
            // hide encoders if wanted
            lv_obj_set_flag(objects.display_encoder_sliders, LV_OBJ_FLAG_HIDDEN, hideEncoders);
        }

        SyncEncoderWidgets(syncAll);
    }
}

void Page::ChangeCustomButton(SurfaceElementId surface_element_id)
{
    // another button cancels the question
    if (confirmEncoder != SurfaceElementId::NONE && confirmEncoder != surface_element_id)
    {
        CancelConfirm();
    }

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
    if (initDone)
    {
        if (confirmEncoder != SurfaceElementId::NONE && lv_tick_elaps(confirmTime) > CONFIRM_TIME_MS)
        {
            CancelConfirm();
        }

        OnUpdateMeters();
    }
}

X32_PAGE Page::GetNextPage()
{
    return nextPage;
}

X32_PAGE Page::GetPrevPage()
{
    return prevPage;
}

void Page::SyncEncoderWidgets(bool force)
{
    if (hideEncoders && !config->GetBool(DISPLAY_MUTE_GROUP))
    {
        return;
    }

    SyncEncoderWidget(SurfaceElementId::DISPLAY_ENCODER_1, SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, force);
    SyncEncoderWidget(SurfaceElementId::DISPLAY_ENCODER_2, SurfaceElementId::DISPLAY_ENCODER_BUTTON_2, force);
    SyncEncoderWidget(SurfaceElementId::DISPLAY_ENCODER_3, SurfaceElementId::DISPLAY_ENCODER_BUTTON_3, force);
    SyncEncoderWidget(SurfaceElementId::DISPLAY_ENCODER_4, SurfaceElementId::DISPLAY_ENCODER_BUTTON_4, force);
    SyncEncoderWidget(SurfaceElementId::DISPLAY_ENCODER_5, SurfaceElementId::DISPLAY_ENCODER_BUTTON_5, force);
    SyncEncoderWidget(SurfaceElementId::DISPLAY_ENCODER_6, SurfaceElementId::DISPLAY_ENCODER_BUTTON_6, force);
}

String Page::GetEncoderName(Mixerparameter* parameter, uint index, MixerparameterAction action)
{
    // the name of the selected channel is part of the header, but these encoders are changing another one
    if (action == MixerparameterAction::CHANGE && parameter->BelongsToChannel())
    {
        const String channel = config->GetString(CHANNEL_NAME, index);
        return parameter->GetId() == CHANNEL_VOLUME ? channel : channel + " " + parameter->GetName();
    }
    if (parameter->GetId() == ROUTING_DSP_OUTPUT && index == DSP_OUTPUT_IDX_RTA)
    {
        return "Analyzer source";
    }
    if (parameter->GetId() == OSC_FREQUENCY || parameter->GetId() == OSC_LEVEL)
    {
        return parameter->GetName() + " " + String(index + 1);
    }
    return parameter->GetLabel(index);
}

void Page::SyncEncoderWidget(SurfaceElementId elementIdEncoder, SurfaceElementId elementIdButton, bool force)
{
    uint encoder = (uint)elementIdEncoder - (uint)SurfaceElementId::DISPLAY_ENCODER_1;
    SurfaceBindingParameter* surface_binding_encoder = config->GetSurfaceBinding(elementIdEncoder);
    SurfaceBindingParameter* surface_binding_button = config->GetSurfaceBinding(elementIdButton);
    LVGLEncoderWidget* lvgl_encoder_widget = lvgl_encoder_widgets[elementIdEncoder];

    // if Surface binding or a channel name in GetEncoderName() has changed -> refresh all
    if (config->HasSurfaceBindingChanged(elementIdEncoder) || config->HasSurfaceBindingChanged(elementIdButton) || config->HasParameterChanged(CHANNEL_NAME))
    {
        force = true;
    }

    // encoder is not bound
    if (surface_binding_encoder == 0 || surface_binding_encoder->mp_action == MixerparameterAction::NONE)
    {
        ClearEncoder(lvgl_encoder_widget);
    }
    else
    {
        // Custom Display Encoder -> show the texts that were set by the page
        if (surface_binding_encoder->mp_action == MixerparameterAction::CUSTOM)
        {
            // set label
            SetLabelTextIfChanged(lvgl_encoder_widget->Label, surface_binding_encoder->custom_label.c_str());

            SetValueTextIfChanged(lvgl_encoder_widget->Value, custom_encoder[encoder].value);

            // Hide or Show Slider
            SetHidden(lvgl_encoder_widget->Slider, custom_encoder[encoder].percent < 0);
            if (custom_encoder[encoder].percent >= 0)
            {
                lv_slider_set_value(lvgl_encoder_widget->Slider, custom_encoder[encoder].percent, LV_ANIM_OFF);
            }
        }
        else
        {
            uint index = config->ParameterCalcIndex(surface_binding_encoder);
            MP_ID id = config->ParameterCalcId(surface_binding_encoder);

            if (config->HasParameterChanged(id, index) || force)
            {
                if (id == MP_ID::NONE)
                {
                    ClearEncoder(lvgl_encoder_widget);
                }
                else
                {
                    Mixerparameter* parameter = config->GetParameter(id);

                    SetLabelTextIfChanged(lvgl_encoder_widget->Label, GetEncoderName(parameter, index, surface_binding_encoder->mp_action).c_str());
                    SetValueTextIfChanged(lvgl_encoder_widget->Value, GetDisplayValue(parameter, index));

                    // Hide or Show Slider
                    if (parameter->GetHideEncoderSlider())
                    {
                        lv_obj_set_flag(lvgl_encoder_widget->Slider, LV_OBJ_FLAG_HIDDEN, true);
                    }
                    else
                    {
                        lv_obj_set_flag(lvgl_encoder_widget->Slider, LV_OBJ_FLAG_HIDDEN, false);
                        lv_slider_set_value(lvgl_encoder_widget->Slider, parameter->GetPercent(index), LV_ANIM_OFF);
                    }
                }
            }
        }
    }

    // button is not bound
    if (surface_binding_button == 0 || surface_binding_button->mp_action == MixerparameterAction::NONE)
    {
        ClearEncoderButton(lvgl_encoder_widget);
    }
    // Custom Button -> show the text that was set by the page
    else if (surface_binding_button->mp_action == MixerparameterAction::CUSTOM)
    {
        if (confirmEncoder == elementIdEncoder)
        {
            SetEncoderButton(lvgl_encoder_widget, "Press again!", true, true);
        }
        else
        {
            SetEncoderButton(lvgl_encoder_widget, surface_binding_button->custom_label, custom_encoder[encoder].buttonHighlight, false);
        }
    }
    else
    {
        MP_ID id = config->ParameterCalcId(surface_binding_button);
        uint index = config->ParameterCalcIndex(surface_binding_button);

        if (config->HasParameterChanged(id, index) || force)
        {
            if (id == MP_ID::NONE)
            {
                ClearEncoderButton(lvgl_encoder_widget);
            }
            else
            {
                MixerparameterAction action = surface_binding_button->mp_action;
                Mixerparameter* parameter_button = config->GetParameter(id);
                String text;
                bool highlight = false;

                // Button Text
                if (action == MixerparameterAction::RESET ||
                    action == MixerparameterAction::RESET_SELECTED_CHANNEL)
                {
                    text = parameter_button->GetResetLabel(index);
                    text.replace("<C>", "Center");
                }
                else
                {
                    text = parameter_button->GetName();
                    highlight = parameter_button->GetBool(index);
                }

                // Button Highlight, active mutes are red
                bool isMute = id == CHANNEL_MUTE || (id >= MUTE_GROUP_1_MUTE && id <= config->MpCalcId(MUTE_GROUP_1_MUTE, MUTE_GROUPS - 1));
                SetEncoderButton(lvgl_encoder_widget, text, highlight, isMute);
            }
        }
    }
}

void Page::ClearEncoder(LVGLEncoderWidget* binding)
{
    SetLabelTextIfChanged(binding->Label, "");
    SetLabelTextIfChanged(binding->Value, "");
    lv_obj_set_flag(binding->Slider, LV_OBJ_FLAG_HIDDEN, true);
}

void Page::ClearEncoderButton(LVGLEncoderWidget* binding)
{
    SetEncoderButton(binding, "", false, false);
}

void Page::SetEncoderButton(LVGLEncoderWidget* binding, String text, bool highlight, bool warning)
{
    SetHidden(binding->ButtonLabel, text.length() == 0);
    SetLabelTextIfChanged(binding->ButtonLabel, text.c_str());
    SetIndicator(binding->ButtonLabel, highlight, warning);
}

}
