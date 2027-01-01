#include "ctrl-server.h"

#include "enum.h"
#include "version.h"

#include "external.h" // all external includes

#include "config.h"
#include "helper.h"
#include "state.h"
#include "osc-server.h"
#include "wsm.h"
#include <cstddef>

namespace OMC
{

CtrlServer::CtrlServer(X32BaseParameter* basepar) : X32Base(basepar)
{
    mixer = new Mixer(basepar);
    osc_server = new OscServer(basepar);
    wsm = new WSM(basepar);
}

// ###########################################################################
// #
// #      #### ##    ## #### ########
// #       ##  ###   ##  ##     ##
// #       ##  ####  ##  ##     ##
// #       ##  ## ## ##  ##     ##
// #       ##  ##  ####  ##     ##
// #       ##  ##   ###  ##     ##
// #      #### ##    ## ####    ##
// #
// ###########################################################################

void CtrlServer::Init()
{
    //##################################################################################
    //#
    //# 	Initialize system
    //#
    //##################################################################################

    helper->Log("##############\n");
    helper->Log("### Server ###\n");
    helper->Log("##############\n");

    helper->Log("Init Mixer\n");
    mixer->Init();

    helper->Log("Init OSC Server\n");
    osc_server->SetRecorder(mixer->card);
    osc_server->Init();

    helper->Log("Init WSM\n");
    wsm->Init();


    //############################################################################

    // Just load a default set of FXes
    // TODO: Save and Load
    /*
	// available FX types:
	========================
	NONE = -1,
	REVERB = 0,
	CHORUS = 1,
	TRANSIENTSHAPER = 2,
	OVERDRIVE = 3,
	DELAY = 4,
	MULTIBANDCOMPRESOR = 5,
	DYNAMICEQ = 6
	*/

    if (config->IsModelAnyXM32())
    {
        // mixer->dsp->DSP2_SetFx(0, FX_TYPE::REVERB, 2); // this effect takes lot of DSP-ressources
        // mixer->dsp->DSP2_SetFx(1, FX_TYPE::CHORUS, 2);
        // mixer->dsp->DSP2_SetFx(2, FX_TYPE::DELAY, 2);
        mixer->dsp->DSP2_SetFx(0, FX_TYPE::NONE, 2);
        mixer->dsp->DSP2_SetFx(1, FX_TYPE::NONE, 2);
        mixer->dsp->DSP2_SetFx(2, FX_TYPE::NONE, 2);
        mixer->dsp->DSP2_SetFx(3, FX_TYPE::NONE, 2);
        mixer->dsp->DSP2_SetFx(4, FX_TYPE::NONE, 2);
        mixer->dsp->DSP2_SetFx(5, FX_TYPE::NONE, 2);
        mixer->dsp->DSP2_SetFx(6, FX_TYPE::NONE, 2);
        mixer->dsp->DSP2_SetFx(7, FX_TYPE::NONE, 2);
    }

    //############################################################################

    // unmute ADDA-boards
    helper->Log("Unmute ADDA-Boards\n");
    mixer->adda->SetMuteAll(false);
}

//#####################################################################################################################
//
// ######## #### ##     ## ######## ########
//    ##     ##  ###   ### ##       ##     ##
//    ##     ##  #### #### ##       ##     ##
//    ##     ##  ## ### ## ######   ########
//    ##     ##  ##     ## ##       ##   ##
//    ##     ##  ##     ## ##       ##    ##
//    ##    #### ##     ## ######## ##     ##
//
//#####################################################################################################################

void CtrlServer::Tick10ms()
{
    helper->DEBUG_TIMER(DEBUGLEVEL_TRACE, "10ms");

    // this stateMachine handles the read and write to and from the two DSPs
    mixer->dsp->CallbackStateMachine();

    // read incoming data from adda-boards and expansion-card
    ProcessUartDataAdda();
    mixer->card->Tick10ms();

    // read incoming data from AES50 devices
    ProcessUartDataAES50();

    // communication with OSC-Clients via UDP
    osc_server->UdpHandleCommunication();

    // communication with Sennheiser Media Control Protocol
    UdpHandleCommunication_WSM();

    // sync if any Mixerparameter has changed
    if (config->HasAnyParameterChanged())
    {
        mixer->Sync();
        mixer->card->Sync();
        osc_server->Sync();
    }
}

void CtrlServer::Tick100ms()
{
    //static uint8_t startupCounter = 0;

    helper->DEBUG_TIMER(DEBUGLEVEL_TRACE, "100ms");

    // request data from all known clients
    wsm->RequestDataFromClients();

    // // DSP-Activity Light
    // if (!(state->dsp_disable_activity_light)) {
    //     // toggle the LED on DSP1 and DSP2 to show some activity
    //     uint32_t value = 2;
    // 	mixer->dsp->spi->QueueDspData(0, 'a', 42, 0, 1, (float*)&value);
    //     mixer->dsp->spi->QueueDspData(1, 'a', 42, 0, 1, (float*)&value);
    // }

    // send AES50-data to FPGA
    // DeviceTypeAndProperty every 2 seconds, Headamp-Message every 2 seconds and on changes
    mixer->fpga->AES50Tick();
}

void CtrlServer::Tick1000ms()
{
    // Refresh IP address display periodically (every 5s @ 1000ms tick = 5 ticks)
    // Might be worth updating upon a Linux Networking hook but this was simplest.
    // Combine with the GUI Init and extract into separate function?
    static uint_fast8_t ipRefreshCounter = 0; //only counting to 50 so 16bit not needed, let compiler pick
    ipRefreshCounter++;
    if (ipRefreshCounter >= 5)
    {
        ipRefreshCounter = 0;

        // a changed Mixerparameter triggers a sync of the whole system and an autosave,
        // so only set it if there is something new
        String ipAddress = helper->getIpAddress();
        if (ipAddress != config->GetString(IP_ADDRESS))
        {
            config->Set(IP_ADDRESS, ipAddress);
        }
    }

    // Config Autosave
    helper->DEBUG_X32CTRL(DEBUGLEVEL_TRACE, "autosavewait = %d, usbsavewait = %d", autosavewait, usbsavewait);

    if (autosavewait == 0)
    {
        AutoSave();
        autosavewait = 60; // 60 Seconds -> Autosave every minute

        if (usbsavewait == 0)
        {
            SaveToUsb();
            usbsavewait = 10; // every 10 x 60 seconds -> every 10 minutes
        }
        usbsavewait--;
    }
    autosavewait--;
}

void CtrlServer::AutoSave()
{
    // creating and writing the scene-file blocks the whole system (and wears out the flash)
    // -> do it only if there is something to save
    if (!config->HasUnsavedChanges() || !state->IsRunnigOnRealMixer())
    {
        return;
    }

    helper->DEBUG_X32CTRL(DEBUGLEVEL_NORMAL, "Autosave to Scene 0");

    if (config->Save(0))
    {
        // set last autosave time
        state->autosaveTime = time(NULL);
    }
}

/// @brief Saves the current configuration to the root of the USB-thumbdrive.
void CtrlServer::SaveToUsb()
{
    if (!config->GetBool(USB_AUTOSAVE) || helper->GetUsbDevice() == 0)
    {
        return;
    }

    if (!config->SaveFile(USB_CONFIG_FILE))
    {
        helper->Error("Could not save the configuration to the USB-thumbdrive\n");
    }
}

void CtrlServer::ProcessUartDataAdda()
{
    if (state->bodyless && !state->bodyless_with_surface_and_adda)
    {
        return;
    }

    // read incoming data from adda-boards and expansion-card
    // (several messages can be received at once)
    String newCommand;
    while ((newCommand = mixer->adda->Receive()).length() > 0)
    {
        helper->DEBUG_ADDA(DEBUGLEVEL_TRACE, "Received ADDA command: %s", newCommand.c_str());

        if (newCommand.startsWith("*8") || newCommand.startsWith("*9"))
        {
            // we are receiving an answer from the expansion-card

            // only add to debug-text when not sample-index-update
            if (!newCommand.startsWith("*9N22") && !newCommand.startsWith("*8BE"))
            {
                mixer->debugText += String("\n") + newCommand;
                if (mixer->debugText.length() > 1000)
                {
                    mixer->debugText = "";
                }
                helper->DEBUG_ADDA(DEBUGLEVEL_TRACE, "%s", mixer->debugText.c_str());
            }

            mixer->card->ProcessCommand(newCommand);
        }
    }
}

void CtrlServer::ProcessUartDataAES50()
{
    mixer->fpga->AES50Receive();
}

//#####################################################################################################################
//#####################################################################################################################
//
// 			E V E N T S
//
//#####################################################################################################################
//#####################################################################################################################


// receive data from WSM client
void CtrlServer::UdpHandleCommunication_WSM()
{
    char rxData[500] = {0};
    int bytes_available = 0;
    struct sockaddr_in ClientAddr = {};

    // check for bytes in UDP-buffer
    // int result = ioctl(wsm->UdpHandle, FIONREAD, &bytes_available);
    if (bytes_available > 0)
    {
        //socklen_t wsmClientAddrLen = sizeof(ClientAddr);
        //uint8_t len = recvfrom(wsm->UdpHandle, rxData, bytes_available, MSG_WAITALL, (struct sockaddr *) &ClientAddr, &wsmClientAddrLen);

        String clientIp = inet_ntoa(ClientAddr.sin_addr);
        String message = String(rxData);
        message.replace("\r", "\r\n");

        helper->DEBUG_X32CTRL(DEBUGLEVEL_NORMAL, "Sennheiser Media Control Protocoll (%s): %s", clientIp.c_str(), message.c_str());
    }
}

}
