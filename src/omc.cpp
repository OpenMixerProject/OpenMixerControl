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

#include "omc.h"
#include "base-parameter.h"
#include "helper.h"

namespace OMC
{
    OpenMixerControl::OpenMixerControl(X32BaseParameter* basepar, const WebOptions& webOptions)
    {
        config = basepar->config;
        helper = basepar->helper;

        if (!basepar->config->IsClientMode())
        {
            server = new CtrlServer(basepar);
        }
        client = new CtrlClient(basepar);

        web = new WebServer(basepar, webOptions);
        web->OnButton = [this](SurfaceElementId id, bool pressed) { client->VirtualButton(id, pressed); };
        web->OnEncoder = [this](SurfaceElementId id, int amount) { client->VirtualEncoder(id, amount); };
    }

    void OpenMixerControl::Init()
    {
        if (server) server->Init();
        web->Init();
        client->Init(); // never returns
    }

    void OpenMixerControl::Tick10ms()
    {
        helper->DEBUG_X32CTRL(DEBUGLEVEL_TRACE, "Tick10ms()");

        // Loop: Apply changed Mixerparameters

        //#####################################
        //
        //   Freeze changed parameter list
        //
        config->FreezeParameterList();
        //
        //
        //
        if (server) server->Tick10ms();
        client->Tick10ms();
        web->Tick10ms();
        //
        //
        //   Unfreeze changed parameter list
        //
        config->SaveResetAndUnfreezeChangedParameterList();
        //
        //#####################################
    }

    void OpenMixerControl::Tick50ms()
    {
        helper->DEBUG_X32CTRL(DEBUGLEVEL_TRACE, "Tick50ms()");
        client->Tick50ms();
    }

    void OpenMixerControl::Tick100ms()
    {
        helper->DEBUG_X32CTRL(DEBUGLEVEL_TRACE, "Tick100ms()");
        if (server) server->Tick100ms();
        client->Tick100ms();
    }

    void OpenMixerControl::Tick1000ms()
    {
        helper->DEBUG_X32CTRL(DEBUGLEVEL_TRACE, "Tick1000ms()");
        if (server) server->Tick1000ms();
        client->Tick1000ms();
    }

    void OpenMixerControl::SimulatorButton()
    {
        client->SimulatorButton();
    }
}