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

#include "mixer.h"

#include "../lib_ext/doctest/doctest/doctest.h"

namespace OMC
{

Mixer::Mixer(X32BaseParameter* basepar) : X32Base(basepar)
{
    fpga = new Fpga(basepar);
    dsp = new DSP1(basepar);
    adda = new Adda(basepar);
    card = new Card(basepar, adda);
}

void Mixer::Init()
{
    helper->DEBUG_X32CTRL(DEBUGLEVEL_NORMAL, "fpga->Init()");
    fpga->Init();

    helper->DEBUG_X32CTRL(DEBUGLEVEL_NORMAL, "dsp->Init()");
    dsp->Init();

    helper->DEBUG_X32CTRL(DEBUGLEVEL_NORMAL, "adda->Init()");
    adda->Init();

    helper->DEBUG_X32CTRL(DEBUGLEVEL_NORMAL, "card->Init()");
    card->Init();
}

// #################################################################################################################################
//
// ########  ######## ########    ###    ##     ## ##       ########
// ##     ## ##       ##         ## ##   ##     ## ##          ##
// ##     ## ##       ##        ##   ##  ##     ## ##          ##
// ##     ## ######   ######   ##     ## ##     ## ##          ##
// ##     ## ##       ##       ######### ##     ## ##          ##
// ##     ## ##       ##       ##     ## ##     ## ##          ##
// ########  ######## ##       ##     ##  #######  ########    ##
//
//
//  ######  ##     ##    ###    ##    ## ##    ## ######## ##       ##          ###    ##    ##  #######  ##     ## ########
// ##    ## ##     ##   ## ##   ###   ## ###   ## ##       ##       ##         ## ##    ##  ##  ##     ## ##     ##    ##
// ##       ##     ##  ##   ##  ####  ## ####  ## ##       ##       ##        ##   ##    ####   ##     ## ##     ##    ##
// ##       ######### ##     ## ## ## ## ## ## ## ######   ##       ##       ##     ##    ##    ##     ## ##     ##    ##
// ##       ##     ## ######### ##  #### ##  #### ##       ##       ##       #########    ##    ##     ## ##     ##    ##
// ##    ## ##     ## ##     ## ##   ### ##   ### ##       ##       ##       ##     ##    ##    ##     ## ##     ##    ##
//  ######  ##     ## ##     ## ##    ## ##    ## ######## ######## ######## ##     ##    ##     #######   #######     ##
//
// #################################################################################################################################


void Mixer::ClearSolo()
{
    if (IsSoloActivated())
    {
        for (int i = 0; i < MAX_VCHANNELS; i++)
        {
            config->Set(MP_ID::CHANNEL_SOLO, 0.0f, i);
        }
    }
}

bool Mixer::IsSoloActivated()
{
    for (uint8_t i = 0; i < MAX_VCHANNELS; i++)
    {
        if (config->GetBool(MP_ID::CHANNEL_SOLO, i))
        {
            return true;
        }
    }
    return false;
}

String Mixer::GetCardModelString()
{
    return adda->GetExpansion();
}

//#########################################
//#
//#  ######  ##    ## ##    ##  ######
//# ##    ##  ##  ##  ###   ## ##    ##
//# ##         ####   ####  ## ##
//#  ######     ##    ## ## ## ##
//#       ##    ##    ##  #### ##
//# ##    ##    ##    ##   ### ##    ##
//#  ######     ##    ##    ##  ######
//#
//#########################################

void Mixer::Sync()
{
    helper->DEBUG_X32CTRL(DEBUGLEVEL_NORMAL, "------------------- mixer->Sync() ----------------");

    if (helper->DEBUG_MIXER(DEBUGLEVEL_NORMAL))
    {
        uint changedParameterCount = 0;
        for (auto const& [parameter_id, indexSet] : *(config->GetChangedParameterList()))
        {
            changedParameterCount += indexSet.size();
        }
        helper->DEBUG_MIXER(DEBUGLEVEL_NORMAL, "syncing %d changed Mixerparameters to hardware", changedParameterCount);
    }

    // DSP2 PROGRAM
    static const char* dsp2Options[] = {"--D2", "--D2b", "--D2c"};
    const bool hasDsps = !state->bodyless && !state->raspi && !config->IsModelAnyWing();
    if (config->HasParameterChanged(DSP2_PROGRAM) && hasDsps && app->count(dsp2Options[config->GetUint(DSP2_PROGRAM)]) == 0)
    {
        helper->Error("DSP2-Program %d: no file given with option %s\n", config->GetUint(DSP2_PROGRAM), dsp2Options[config->GetUint(DSP2_PROGRAM)]);
        config->Set(DSP2_PROGRAM, loadedDsp2Program);
    }
    if (config->HasParameterChanged(DSP2_PROGRAM) && config->GetUint(DSP2_PROGRAM) != loadedDsp2Program)
    {
        loadedDsp2Program = config->GetUint(DSP2_PROGRAM);

        if (hasDsps)
        {
            dsp->spi->CloseConnectionDsps();
            dsp->spi->UploadBitstreamDsps(false, 0, loadedDsp2Program);
            dsp->spi->OpenConnectionDsps();

            // both DSPs are starting with default values -> send everything again
            config->RefreshAll();
        }
    }

    vector<MP_ID> filter;

    // Mute Groups - check if mute group has changed
    for (uint muteGroupIdx = 0; muteGroupIdx < MUTE_GROUPS; muteGroupIdx++)
    {
        filter.push_back(config->MpCalcId(MUTE_GROUP_1_MUTE, muteGroupIdx));
    }
    if (config->HasParametersChanged(filter))
    {
        // loop through all channels
        for (uint chanIndex = 0; chanIndex < MAX_VCHANNELS; chanIndex++)
        {
            // loop through all mute groups
            bool channelIsAMuteGroupMember = false;
            bool muteChannel = false;
            for (uint i = 0; i < MUTE_GROUPS; i++)
            {
                MP_ID muteGroupSwitchId = config->MpCalcId(MUTE_GROUP_1_MUTE, i);
                MP_ID muteGroupId = config->MpCalcId(MUTE_GROUP_1, i);

                // if we are part of the mute group
                if (config->GetBool(muteGroupId, chanIndex))
                {
                    // add to the desired channel mute state according to mute group switch
                    // -> if at least one group is muted, mute the channel
                    muteChannel |= config->GetBool(muteGroupSwitchId);
                    channelIsAMuteGroupMember = true;
                }
            }

            // only change mute is channel is a member
            if (channelIsAMuteGroupMember)
            {
                // and only change, if the mute group state is different than the channel state
                if (muteChannel != config->GetBool(CHANNEL_MUTE, chanIndex))
                {
                    config->Set(CHANNEL_MUTE, muteChannel, chanIndex);
                }
            }
        }
    }

    // linked matrices
    SyncLinkedMatrices();

    // Volume: collect all affected channels, so that each channel will be sent only once
    set<uint> volumeChannels;

    filter = {CHANNEL_GAIN, CHANNEL_VOLUME, CHANNEL_VOLUME_SUB, CHANNEL_MUTE, CHANNEL_PANORAMA, CHANNEL_SEND_LR, CHANNEL_SEND_SUB, CHANNEL_PHASE_INVERT};
    for (uint dcaGroupIdx = 0; dcaGroupIdx < DCA_GROUPS; dcaGroupIdx++)
    {
        // channel was added to or removed from a DCA group
        filter.push_back(config->MpCalcId(DCA_GROUP_1, dcaGroupIdx));
    }
    for (uint changedIndex : config->GetChangedParameterIndexes(filter))
    {
        if (!helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::DCA))
        {
            volumeChannels.insert(changedIndex);
            continue;
        }

        // DCA channel has changed -> resend volume for all channels that are part of this DCA group
        MP_ID dcaGroupId = config->MpCalcId(DCA_GROUP_1, changedIndex - (uint)X32_VCHANNEL_BLOCK::DCA);
        for (uint chanIndex = 0; chanIndex < MAX_VCHANNELS; chanIndex++)
        {
            if (config->GetBool(dcaGroupId, chanIndex))
            {
                volumeChannels.insert(chanIndex);
            }
        }
    }
    if (config->HasParametersChanged({ROUTING_FPGA, ROUTING_DSP_INPUT}))
    {
        // the gain is used as digital trim, if the new source has no preamp
        for (uint chanIndex = 0; chanIndex < MAX_FPGA_TO_DSP1_CHANNELS; chanIndex++)
        {
            volumeChannels.insert(chanIndex);
        }
    }
    if (volumeChannels.contains((uint)X32_VCHANNEL_BLOCK::MAIN))
    {
        // Main L/R and Sub are sent together
        volumeChannels.erase((uint)X32_VCHANNEL_BLOCK::MAINSUB);
    }
    for (uint chanIndex : volumeChannels)
    {
        dsp->SendVolume(chanIndex);
    }

    // Solo
    filter = {CHANNEL_SOLO};
    if (config->HasParametersChanged(filter))
    {
        // first set state of solo (it's needed to activate the solo bus in DSP1)
        config->Set(SOLO_ACTIVE, IsSoloActivated());

        // then set the solo
        vector<uint> changedIndexes = config->GetChangedParameterIndexes(filter);
        for (auto const& changedIndex : changedIndexes)
        {
            if (helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::NORMAL) ||
                helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::AUX) ||
                helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::FXRET) ||
                helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::BUS))
            {
                dsp->SendChannelSolo(changedIndex);
            }
            else if (helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::MATRIX))
            {
                dsp->SendMatrixSolo(changedIndex);
            }
            else if (helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::MAINSUB) ||
                helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::MAIN))
            {
                dsp->SendMainSolo();
            }
        }
    }

    // Monitor
    if (config->HasParameterChanged(MONITOR_VOLUME))
    {
        dsp->SendMonitorVolume();
    }
    if (config->HasParameterChanged(SOLO_TAPPOINT))
    {
        dsp->SendSoloTapPoint();
    }

    // Channel-Insert
    filter = {CHANNEL_INSERT_SOURCE};
    if (config->HasParametersChanged(filter))
    {
        vector<uint> changedIndexes = config->GetChangedParameterIndexes(filter);
        for (auto const& changedIndex : changedIndexes)
        {
            if (helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::NORMAL) ||
                helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::AUX) ||
                helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::FXRET) ||
                helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::BUS))
            {
                // from channel 1 to mixbus 16 the DSP-buffer has some index-counting as OMC
                dsp->SendChannelInsert(changedIndex);
            }
            else if (helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::MATRIX))
            {
                dsp->SendChannelInsertMatrix(changedIndex);
            }
            else if (helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::DCA))
            {
                // no support for DCA within DSP
            }
            else if (helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::MAINSUB))
            {
                dsp->SendChannelInsertSub(changedIndex);
            }
            else if (helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::MAIN))
            {
                dsp->SendChannelInsertMain(changedIndex);
            }
        }
    }

    // Sends
    if (config->HasParametersChanged(MP_CAT::CHANNEL_SENDS) || config->HasParametersChanged({CHANNEL_STEREOLINK, CHANNEL_PANORAMA}))
    {
        set<uint> sendChannels;
        bool matrixChanged[MAX_MATRIX] = {};

        for (uint send = 0; send < BUS_SENDS; send++)
        {
            for (uint changedIndex : config->GetChangedParameterIndexes({config->MpCalcId(CHANNEL_BUS_SEND01, send)}))
            {
                if (changedIndex < (uint)X32_VCHANNEL_BLOCK::BUS)
                {
                    // channel -> Mixbus: all 16 sends of a channel are sent together
                    sendChannels.insert(changedIndex);
                }
                else if (send < MAX_MATRIX)
                {
                    // Mixbus or Main -> Matrix: all sources of a matrix are sent together
                    matrixChanged[send] = true;
                }
            }

            for (uint changedIndex : config->GetChangedParameterIndexes({config->MpCalcId(CHANNEL_BUS_SEND01_TAPPOINT, send)}))
            {
                dsp->SendTapPoint(changedIndex, send);
            }
        }

        // the panorama of a Mixbus is used for linked matrices
        bool busPanoramaChanged = false;
        for (uint changedIndex : config->GetChangedParameterIndexes({CHANNEL_PANORAMA}))
        {
            busPanoramaChanged |= helper->IsInChannelBlock(changedIndex, X32_VCHANNEL_BLOCK::BUS);
        }
        bool linkChanged = config->HasParameterChanged(CHANNEL_STEREOLINK);

        for (uint chanIndex : sendChannels)
        {
            dsp->SendChannelSend(chanIndex);
        }
        for (uint matrix = 0; matrix < MAX_MATRIX; matrix++)
        {
            if (matrixChanged[matrix] || linkChanged || (busPanoramaChanged && dsp->IsMatrixLinked(matrix)))
            {
                dsp->SendMatrixSends(matrix);
            }
            if (linkChanged && ((matrix % 2) == 0))
            {
                dsp->SendMatrixLink(matrix);
            }
        }
    }

    // Routing FPGA
    if (config->HasParameterChanged(ROUTING_FPGA))
    {
        vector<uint> changedIndexes = config->GetChangedParameterIndexes({ROUTING_FPGA});
        for (auto const& changedIndex : changedIndexes)
        {
            fpga->SendRoutingToFpga(changedIndex);
        }
    }

    // Output Delay
    if (config->HasParametersChanged({DELAY_DSP_OUTPUT}))
    {
        vector<uint> changedIndexes = config->GetChangedParameterIndexes({DELAY_DSP_OUTPUT});
        for (auto const& changedIndex : changedIndexes)
        {
            dsp->SetOutputDelay(changedIndex);
        }
    }

    // Input Delay
    if (config->HasParametersChanged({DELAY_DSP_INPUT}))
    {
        vector<uint> changedIndexes = config->GetChangedParameterIndexes({DELAY_DSP_INPUT});
        for (auto const& changedIndex : changedIndexes)
        {
            dsp->SetInputDelay(changedIndex);
        }
    }

    // DSP Routing
    if (config->HasParametersChanged({ROUTING_DSP_OUTPUT, ROUTING_DSP_OUTPUT_TAPPOINT}))
    {
        vector<uint> changedIndexes = config->GetChangedParameterIndexes({ROUTING_DSP_OUTPUT, ROUTING_DSP_OUTPUT_TAPPOINT});
        for (auto const& changedIndex : changedIndexes)
        {
            dsp->SetOutputRouting(changedIndex);
        }
    }

    if (config->HasParametersChanged({ROUTING_DSP_INPUT, ROUTING_DSP_INPUT_TAPPOINT}))
    {
        vector<uint> changedIndexes = config->GetChangedParameterIndexes({ROUTING_DSP_INPUT, ROUTING_DSP_INPUT_TAPPOINT});
        for (auto const& changedIndex : changedIndexes)
        {
            dsp->SetInputRouting(changedIndex);
        }
    }

    // Gate
    for (uint changedIndex : config->GetChangedParameterIndexes({CHANNEL_GATE_ENABLE, CHANNEL_GATE_TRESHOLD, CHANNEL_GATE_RANGE,
             CHANNEL_GATE_ATTACK, CHANNEL_GATE_HOLD, CHANNEL_GATE_RELEASE, CHANNEL_GATE_MODE}))
    {
        dsp->SendGate(changedIndex);
    }
    for (uint changedIndex : config->GetChangedParameterIndexes({CHANNEL_GATE_KEYSOURCE}))
    {
        dsp->SendGateKeySource(changedIndex);
    }

    // Phantom / Gain
    if (config->HasParameterChanged(CHANNEL_PHANTOM) || config->HasParameterChanged(CHANNEL_GAIN))
    {
        vector<uint> changedIndexes = config->GetChangedParameterIndexes({CHANNEL_PHANTOM, CHANNEL_GAIN});
        for (auto const& changedIndex : changedIndexes)
        {
            halSendGain(changedIndex);
        }
    }

    // channels have 4 and busses 6 bands
    if (config->HasParametersChanged({SELECTED_CHANNEL, BANKING_EQ}))
    {
        uint bands = helper->GetEqBandCount(config->GetUint(SELECTED_CHANNEL));
        if (bands > 0 && config->GetUint(BANKING_EQ) >= bands)
        {
            config->Set(BANKING_EQ, bands - 1);
        }
    }

    // Lowcut
    for (uint changedIndex : config->GetChangedParameterIndexes({CHANNEL_LOWCUT_ENABLE, CHANNEL_LOWCUT_FREQ, CHANNEL_LOWCUT_SLOPE}))
    {
        dsp->SendLowcut(changedIndex);
    }

    // EQ
    filter = {CHANNEL_EQ_ENABLE};
    for (uint band = 0; band < MAX_CHAN_EQS; band++)
    {
        filter.push_back(config->MpCalcId(CHANNEL_EQ_TYPE1, band));
        filter.push_back(config->MpCalcId(CHANNEL_EQ_FREQ1, band));
        filter.push_back(config->MpCalcId(CHANNEL_EQ_GAIN1, band));
        filter.push_back(config->MpCalcId(CHANNEL_EQ_Q1, band));
    }
    for (uint changedIndex : config->GetChangedParameterIndexes(filter))
    {
        dsp->SendEQ(changedIndex);
    }

    // Dynamics
    if (config->HasParametersChanged(MP_CAT::CHANNEL_DYNAMICS))
    {
        vector<uint> changedIndexes = config->GetChangedParameterIndexes(MP_CAT::CHANNEL_DYNAMICS);
        for (auto const& changedIndex : changedIndexes)
        {
            dsp->SendCompressor(changedIndex);
        }
    }

    // FX Settings
    if (config->HasParameterChanged(FX_TYPE))
    {
        vector<uint> changedIndexes = config->GetChangedParameterIndexes({FX_TYPE});
        for (auto const& changedIndex : changedIndexes)
        {
            // TODO: Select mode!
            dsp->DSP2_SetFx(changedIndex, (enum FX_TYPE)config->GetUint(FX_TYPE, changedIndex), 2);
        }
    }

    // FX Parameter
    vector<MP_CAT> filter_cat = {
        MP_CAT::FX_PARAMETER_REVERB,
        MP_CAT::FX_PARAMETER_CHORUS,
        MP_CAT::FX_PARAMETER_DELAY,
        MP_CAT::FX_PARAMETER_TRANSIENTSHAPER,
        MP_CAT::FX_PARAMETER_OVERDRIVE,
        MP_CAT::FX_PARAMETER_MULTIBANDCOMPRESOR,
        MP_CAT::FX_PARAMETER_DYNAMICEQ,
        MP_CAT::FX_PARAMETER_DEFEEDBACK,
        MP_CAT::FX_PARAMETER_SURROUNDUPMIXER,
        MP_CAT::FX_PARAMETER_GUITARAMP,
        MP_CAT::FX_PARAMETER_ROOMCAL,
        MP_CAT::FX_PARAMETER_TRUEEQ,
        MP_CAT::FX_PARAMETER_ROOM};
    vector<uint> changedIndexes = config->GetChangedParameterIndexes(filter_cat);
    for (auto const& fxSlot : changedIndexes)
    {
        dsp->DSP2_SendFxParameter(fxSlot);
    }

    // the other programs ignore these messages, but do not know the commands
    if (config->GetUint(DSP2_PROGRAM) == DSP2_PROGRAM_BINAURAL && config->HasParametersChanged(MP_CAT::BINAURAL))
    {
        dsp->DSP2_SendBinaural();
    }

    // The existing DSP2 sender transmits both oscillators together.
    for (uint index : config->GetChangedParameterIndexes({OSC_FREQUENCY, OSC_LEVEL}))
    {
        dsp->DSP2_SetOscillator(index, config->GetFloat(OSC_FREQUENCY, index),
            config->GetFloat(OSC_LEVEL, index));
    }

    // CLEAR SOLO
    if (config->HasParameterChanged(CLEAR_SOLO_COMMAND))
    {
        ClearSolo();
    }

    helper->DEBUG_MIXER(DEBUGLEVEL_NORMAL, "sync done");
}

// Two linked matrices are controlled like a single stereo channel: changes of one matrix are copied to the other one.
// The changelist is frozen during Sync(), so the copied values will be sent to the DSP with the next call.
void Mixer::SyncLinkedMatrices()
{
    struct sCopy
    {
            MP_ID id;
            float value;
            uint index;
    };
    vector<sCopy> copies;

    // idA/indexA and idB/indexB have to be equal: copy the value that was changed last
    auto sync = [&](MP_ID idA, uint indexA, MP_ID idB, uint indexB)
    {
        float valueA = config->GetFloat(idA, indexA);
        float valueB = config->GetFloat(idB, indexB);
        auto known = linkedValues.find({idA, indexA});

        if (valueA != valueB)
        {
            // A has still the last common value -> B was changed
            bool useB = (known != linkedValues.end()) && (known->second == valueA);
            if (useB)
            {
                copies.push_back({idA, valueB, indexA});
                valueA = valueB;
            }
            else
            {
                copies.push_back({idB, valueA, indexB});
            }
        }
        linkedValues[{idA, indexA}] = valueA;
    };

    static const vector<MP_ID> channelIds = []()
    {
        vector<MP_ID> ids = {CHANNEL_VOLUME, CHANNEL_MUTE, CHANNEL_SOLO, CHANNEL_EQ_ENABLE, CHANNEL_COMPRESSOR_ENABLE,
            CHANNEL_DYNAMICS_TRESHOLD, CHANNEL_DYNAMICS_RATIO, CHANNEL_DYNAMICS_MAKEUP, CHANNEL_DYNAMICS_ATTACK, CHANNEL_DYNAMICS_HOLD,
            CHANNEL_DYNAMICS_RELEASE, CHANNEL_DYNAMICS_MODE, CHANNEL_DYNAMICS_KNEE, CHANNEL_DYNAMICS_MIX};
        for (uint i = 0; i < MUTE_GROUPS; i++)
        {
            ids.push_back((MP_ID)((uint)MUTE_GROUP_1 + i));
        }
        for (uint i = 0; i < DCA_GROUPS; i++)
        {
            ids.push_back((MP_ID)((uint)DCA_GROUP_1 + i));
        }
        return ids;
    }();

    for (uint matrix = 0; matrix < MAX_MATRIX; matrix += 2)
    {
        uint first = (uint)X32_VCHANNEL_BLOCK::MATRIX + matrix;
        uint second = first + 1;

        // the link itself can be switched on both matrices
        bool firstChanged = config->HasParameterChanged(CHANNEL_STEREOLINK, first);
        bool secondChanged = config->HasParameterChanged(CHANNEL_STEREOLINK, second);
        if (firstChanged || secondChanged)
        {
            uint source = firstChanged ? first : second;
            uint destination = firstChanged ? second : first;
            float linked = config->GetFloat(CHANNEL_STEREOLINK, source);
            if (config->GetFloat(CHANNEL_STEREOLINK, destination) != linked)
            {
                copies.push_back({CHANNEL_STEREOLINK, linked, destination});
            }

            // a new link starts with the settings of the first matrix
            std::erase_if(linkedValues, [&](auto const& item)
                { return (item.first.second == first || item.first.first == config->MpCalcId(CHANNEL_BUS_SEND01, matrix) ||
                      item.first.first == config->MpCalcId(CHANNEL_BUS_SEND01_TAPPOINT, matrix)); });
        }

        if (!dsp->IsMatrixLinked(matrix))
        {
            continue;
        }

        // sync() does nothing if both values are equal
        for (MP_ID id : channelIds)
        {
            sync(id, first, id, second);
        }
        for (uint band = 0; band < BUS_EQ_BANDS; band++)
        {
            for (MP_ID baseId : {CHANNEL_EQ_TYPE1, CHANNEL_EQ_FREQ1, CHANNEL_EQ_GAIN1, CHANNEL_EQ_Q1})
            {
                MP_ID id = config->MpCalcId(baseId, band);
                sync(id, first, id, second);
            }
        }

        // sends of Mixbusses, Main and Sub
        for (uint chanIndex = (uint)X32_VCHANNEL_BLOCK::BUS; chanIndex <= (uint)X32_VCHANNEL_BLOCK::MAIN; chanIndex++)
        {
            if (helper->IsInChannelBlock(chanIndex, X32_VCHANNEL_BLOCK::BUS) ||
                helper->IsInChannelBlock(chanIndex, X32_VCHANNEL_BLOCK::MAIN) ||
                helper->IsInChannelBlock(chanIndex, X32_VCHANNEL_BLOCK::MAINSUB))
            {
                sync(config->MpCalcId(CHANNEL_BUS_SEND01, matrix), chanIndex, config->MpCalcId(CHANNEL_BUS_SEND01, matrix + 1), chanIndex);
                sync(config->MpCalcId(CHANNEL_BUS_SEND01_TAPPOINT, matrix), chanIndex, config->MpCalcId(CHANNEL_BUS_SEND01_TAPPOINT, matrix + 1), chanIndex);
            }
        }
    }

    for (auto const& copy : copies)
    {
        config->Set(copy.id, copy.value, copy.index);
    }
}

// set the gain of the local XLR head-amp-control
void Mixer::halSendGain(uint8_t dspChannel)
{
    // get the channel-number of the internal DSP-routing
    uint8_t internalDspSourceIndex = config->GetUint(ROUTING_DSP_INPUT, dspChannel);

    // check if we are using an external signal (possibly with gain) or DSP-internal (no gain)
    if ((internalDspSourceIndex >= 1) && (internalDspSourceIndex <= 40))
    {
        // we are connected to one of the DSP-inputs from FPGA

        // check if we are connected to a channel with gain
        uint8_t externalDspSourceIndex = config->GetUint(ROUTING_FPGA, (FPGA_OUTPUT_IDX_DSP - 1) + (internalDspSourceIndex - 1));

        // XLR-input
        if ((externalDspSourceIndex >= FPGA_OUTPUT_IDX_XLR) && (externalDspSourceIndex < (FPGA_OUTPUT_IDX_XLR + 32)))
        {
            // send value to adda-board
            uint8_t boardId = adda->GetXlrInBoardId(externalDspSourceIndex);
            if (boardId < 4)
            {
                uint8_t addaChannel = externalDspSourceIndex;
                while (addaChannel > 8)
                {
                    addaChannel -= 8;
                }
                adda->SetGain(boardId, addaChannel, config->GetFloat(CHANNEL_GAIN, dspChannel), config->GetFloat(CHANNEL_PHANTOM, dspChannel));
            }
        }
        // AES50A input
        else if ((externalDspSourceIndex >= FPGA_OUTPUT_IDX_AES50A) && (externalDspSourceIndex < (FPGA_OUTPUT_IDX_AES50A + 48)))
        {
            uint8_t aes50Channel = externalDspSourceIndex - FPGA_OUTPUT_IDX_AES50A + 1;
            fpga->AES50SetHeadampGain(0, aes50Channel, config->GetFloat(CHANNEL_GAIN, dspChannel));
            fpga->AES50SetPhantomPowerState(0, aes50Channel, config->GetBool(CHANNEL_PHANTOM, dspChannel));
        }
        else if ((externalDspSourceIndex >= FPGA_OUTPUT_IDX_AES50B) && (externalDspSourceIndex < (FPGA_OUTPUT_IDX_AES50B + 48)))
        {
            // AES50B input (never thought that we get this far in the reverse-engineering process, but here we are... :) )
            fpga->AES50SetHeadampGain(1, externalDspSourceIndex - FPGA_OUTPUT_IDX_AES50B + 1, config->GetFloat(CHANNEL_GAIN, dspChannel));
        }
    }
}


// ######## ########  ######  ########  ######
//    ##    ##       ##    ##    ##    ##    ##
//    ##    ##       ##          ##    ##
//    ##    ######    ######     ##     ######
//    ##    ##             ##    ##          ##
//    ##    ##       ##    ##    ##    ##    ##
//    ##    ########  ######     ##     ######

// These tests check the messages for DSP1. The protocol is described in comm.c of OpenAudioDSP (targets/x32/dsp1)
TEST_CASE("Mixer::Sync sends the expected messages to DSP1")
{
    auto testState = std::make_unique<State>();
    testState->bodyless = true;
    auto testHelper = std::make_unique<Helper>();
    auto config = std::make_unique<Config>("X32", testHelper.get(), false);
    auto basepar = std::make_unique<X32BaseParameter>(nullptr, config.get(), testState.get(), testHelper.get());
    auto mixer = std::make_unique<Mixer>(basepar.get());
    mixer->dsp->Init();

    // same order as in OpenMixerControl::Tick10ms()
    auto sync = [&]()
    {
        mixer->dsp->spi->ProcessDspTxQueue(0); // remove old messages
        config->FreezeParameterList();
        mixer->Sync();
        config->SaveResetAndUnfreezeChangedParameterList();
    };
    auto count = [&]()
    { return mixer->dsp->spi->GetDspTxQueueLength(0); };
    auto find = [&](uint8_t classId, uint8_t channel, uint8_t index, uint8_t valueCount)
    {
        const sSpiTxBufferElement* message = mixer->dsp->spi->FindQueuedDspData(0, classId, channel, index);
        REQUIRE(message != nullptr);
        REQUIRE(message->valueCount == valueCount);
        return message;
    };
    auto asUint = [](const sSpiTxBufferElement* message, uint i)
    {
        uint32_t value;
        memcpy(&value, &message->values[i], sizeof(value));
        return value;
    };

    const uint BUS = (uint)X32_VCHANNEL_BLOCK::BUS;
    const uint MATRIX = (uint)X32_VCHANNEL_BLOCK::MATRIX;
    const uint MAIN = (uint)X32_VCHANNEL_BLOCK::MAIN;
    const uint MAINSUB = (uint)X32_VCHANNEL_BLOCK::MAINSUB;
    const uint DCA = (uint)X32_VCHANNEL_BLOCK::DCA;

    config->SaveResetAndUnfreezeChangedParameterList();
    config->SaveResetAndUnfreezeChangedParameterList();

    SUBCASE("everything fits into the queue")
    {
        config->RefreshAll();
        sync();
        CHECK(count() < SPI_TX_BUFFER_SIZE / 2);
    }

    SUBCASE("TrueEQ")
    {
        auto syncDsp2 = [&]()
        {
            mixer->dsp->spi->ProcessDspTxQueue(1);
            sync();
        };
        auto packet = [&]()
        {
            const sSpiTxBufferElement* message = mixer->dsp->spi->FindQueuedDspData(1, 'f', 'c', 2);
            REQUIRE(message != nullptr);
            REQUIRE(message->valueCount == 34);
            return message;
        };
        config->Set(FX_TYPE, (uint)FX_TYPE::TRUEEQ, 2);
        syncDsp2();

        // stereo: one packet with the settings of A
        config->Set(FX_TRUEEQ_MASTER_A, -3.0f, 2);
        config->Set(FX_TRUEEQ_A_BAND1, 4.5f, 2);
        config->Set(FX_TRUEEQ_A_BAND31, -15.0f, 2);
        config->Set(FX_TRUEEQ_B_BAND1, 9.0f, 2);
        syncDsp2();
        CHECK(mixer->dsp->spi->GetDspTxQueueLength(1) == 1);
        CHECK(packet()->values[0] == 0.0f);
        CHECK(packet()->values[2] == -3.0f);
        CHECK(packet()->values[3] == 4.5f);
        CHECK(packet()->values[33] == -15.0f);

        // dual-mono: one packet per channel
        config->Set(FX_TRUEEQ_DUALMONO, true, 2);
        syncDsp2();
        CHECK(mixer->dsp->spi->GetDspTxQueueLength(1) == 2);
        CHECK(packet()->values[0] == 1.0f);
        CHECK(packet()->values[1] == 1.0f); // B is sent last
        CHECK(packet()->values[2] == 0.0f);
        CHECK(packet()->values[3] == 9.0f);
        CHECK(config->GetParameter(FX_TRUEEQ_B_BAND18)->GetName() == String("1 kHz B"));
    }

    SUBCASE("room effect")
    {
        config->Set(FX_TYPE, (uint)FX_TYPE::ROOM, 2);
        config->Set(FX_ROOM_EARLY, -60.0f, 2);
        mixer->dsp->spi->ProcessDspTxQueue(1);
        sync();
        const sSpiTxBufferElement* message = mixer->dsp->spi->FindQueuedDspData(1, 'f', 'c', 2);
        REQUIRE(message != nullptr);
        REQUIRE(message->valueCount == 35);
        // default settings: size 1.0, 5ms predelay, RT60 0.9s
        CHECK(message->values[0] == 1.0f);
        CHECK(message->values[1] == doctest::Approx(240.0f));
        CHECK(message->values[2] == doctest::Approx(0.56f));
        CHECK(message->values[4] == 0.0f); // off
        CHECK(message->values[5] == doctest::Approx(0.251189f));
        CHECK(message->values[7] == doctest::Approx(0.013005f).epsilon(0.001));
        CHECK(message->values[11] == doctest::Approx(0.878967f).epsilon(0.001));
        CHECK(message->values[19] == doctest::Approx(0.867713f).epsilon(0.001));
        CHECK(message->values[34] == doctest::Approx(0.509117f).epsilon(0.001));
    }

    SUBCASE("binaural mixer")
    {
        auto findDsp2 = [&](uint8_t channel, uint8_t index, uint8_t valueCount)
        {
            const sSpiTxBufferElement* message = mixer->dsp->spi->FindQueuedDspData(1, 'b', channel, index);
            REQUIRE(message != nullptr);
            REQUIRE(message->valueCount == valueCount);
            return message;
        };
        auto syncDsp2 = [&]()
        {
            mixer->dsp->spi->ProcessDspTxQueue(1);
            sync();
        };

        // the effects are running
        config->Set(BINAURAL_ENABLE, true, 3);
        syncDsp2();
        CHECK(mixer->dsp->spi->GetDspTxQueueLength(1) == 0);

        config->Set(DSP2_PROGRAM, DSP2_PROGRAM_BINAURAL);
        config->RefreshAll();
        syncDsp2();
        CHECK(mixer->dsp->spi->GetDspTxQueueLength(1) < SPI_TX_BUFFER_SIZE / 2);
        CHECK(findDsp2('v', 0, 16)->values[3] == doctest::Approx(1.0f));
        CHECK(findDsp2('v', 0, 16)->values[4] == 0.0f);
        findDsp2('r', 0, 32);
        CHECK(findDsp2('l', 0, 16)->values[15] == doctest::Approx(1.0f));
        CHECK(findDsp2('h', 0, 2)->values[1] == doctest::Approx(1.2f));
        findDsp2('k', 0, 3);

        // right side: positive for OMC, negative for DSP2
        config->Set(BINAURAL_AZIMUTH, 90.0f, 5);
        config->Set(BINAURAL_AZIMUTH, -30.0f, 6);
        config->Set(BINAURAL_AZIMUTH, 180.0f, 15);
        syncDsp2();
        CHECK(mixer->dsp->spi->GetDspTxQueueLength(1) == 2);
        CHECK(findDsp2('a', 5, 2)->values[0] == -90.0f);
        CHECK(findDsp2('a', 5, 2)->values[1] == 30.0f);
        CHECK(findDsp2('a', 15, 1)->values[0] == -180.0f);

        // other values do not disturb a rotation, the stop restores the position
        config->Set(BINAURAL_ROTATION, 45.0f, 5);
        config->Set(BINAURAL_DISTANCE, 3.0f, 5);
        syncDsp2();
        CHECK(mixer->dsp->spi->GetDspTxQueueLength(1) == 2);
        CHECK(findDsp2('r', 5, 2)->values[0] == -45.0f);
        config->Set(BINAURAL_ROTATION, 0.0f, 5);
        syncDsp2();
        CHECK(findDsp2('a', 5, 1)->values[0] == -90.0f);
        findDsp2('e', 5, 1);
    }

    SUBCASE("EQ: 4 bands for channels")
    {
        config->Set(CHANNEL_EQ_ENABLE, true, 40);
        sync();
        CHECK(count() == 1);
        CHECK(find('e', 40, 'e', 21)->values[20] == 1.0f);
    }

    SUBCASE("EQ: 6 bands for busses")
    {
        config->Set(CHANNEL_EQ_GAIN6, 6.0f, MAIN);
        sync();
        CHECK(count() == 2);
        auto left = find('e', 22, 'b', 31);
        auto right = find('e', 23, 'b', 31);
        CHECK(memcmp(left->values, right->values, 31 * sizeof(float)) == 0);
        CHECK(left->values[0] == doctest::Approx(1.0f)); // band 1 is flat
        CHECK(left->values[21] > 1.0f); // a0 of band 6

        config->Set(CHANNEL_EQ_FREQ1, 200.0f, MAINSUB);
        config->Set(CHANNEL_EQ_FREQ1, 200.0f, MATRIX + 5);
        config->Set(CHANNEL_EQ_FREQ1, 200.0f, BUS);
        config->Set(CHANNEL_EQ_FREQ1, 200.0f, DCA); // has no EQ
        sync();
        CHECK(count() == 3);
        find('e', 24, 'b', 31);
        find('e', 21, 'b', 31);
        find('e', 0, 'b', 31);
    }

    SUBCASE("Lowcut")
    {
        // sum of all coefficients of a highpass-numerator is zero
        for (uint slope = 6; slope <= 24; slope += 6)
        {
            CAPTURE(slope);
            config->Set(CHANNEL_LOWCUT_SLOPE, slope, 3);
            sync();
            CHECK(count() == 1);
            auto message = find('e', 3, 'l', 11);
            CHECK(message->values[10] == 0.0f);
            CHECK((message->values[0] + message->values[2] + message->values[4]) == doctest::Approx(0.0f));
            if (slope <= 12)
            {
                CHECK(message->values[1] == 1.0f); // second section is a passthrough
            }
            else
            {
                CHECK((message->values[1] + message->values[3] + message->values[5]) == doctest::Approx(0.0f));
            }
        }

        // 24 dB/oct: -3 dB at the cutoff-frequency and -24 dB one octave below
        config->Set(CHANNEL_LOWCUT_FREQ, 200.0f, 3);
        sPEQ sections[MAX_LOWCUT_SECTIONS];
        REQUIRE(mixer->dsp->fxmath->CalcChannelLowcut(3, sections) == 2);
        auto response = [&](float f)
        {
            float gain = 0.0f;
            for (auto const& section : sections)
            {
                gain += mixer->dsp->fxmath->CalcFrequencyResponse_PEQ(section.a[0], section.a[1], section.a[2], section.b[1], section.b[2], f, 48000.0f);
            }
            return gain;
        };
        CHECK(response(200.0f) == doctest::Approx(-3.01f).epsilon(0.05));
        CHECK(response(100.0f) == doctest::Approx(-24.1f).epsilon(0.05));
        CHECK(response(5000.0f) == doctest::Approx(0.0f).epsilon(0.05));
    }

    SUBCASE("Gate, Expander and Ducker")
    {
        config->Set(CHANNEL_GATE_ENABLE, true, 31);
        config->Set(CHANNEL_GATE_TRESHOLD, -40.0f, 31);
        config->Set(CHANNEL_GATE_RANGE, 20.0f, 31);
        config->Set(CHANNEL_GATE_ENABLE, true, 32); // Aux has no gate
        sync();
        CHECK(count() == 1);
        auto message = find('g', 31, 0, 7);
        CHECK(message->values[0] == -40.0f);
        CHECK(message->values[1] == -20.0f);
        CHECK(message->values[5] == 1.0f);
        CHECK(message->values[6] == 100.0f);

        config->Set(CHANNEL_GATE_MODE, (uint)GATE_MODE::DUCKER, 31);
        config->Set(CHANNEL_GATE_KEYSOURCE, 7u, 31);
        sync();
        CHECK(find('g', 31, 0, 7)->values[6] == -100.0f);
        CHECK(asUint(find('g', 31, 'k', 1), 0) == 7);
    }

    SUBCASE("Compressor and Expander")
    {
        config->Set(CHANNEL_COMPRESSOR_ENABLE, true, 0);
        config->Set(CHANNEL_DYNAMICS_RATIO, 4.0f, 0);
        config->Set(CHANNEL_DYNAMICS_TRESHOLD, -20.0f, 0);
        config->Set(CHANNEL_DYNAMICS_MIX, 0.25f, 0);
        config->Set(CHANNEL_DYNAMICS_KNEE, 2.0f, 0);
        sync();
        CHECK(count() == 1);
        auto message = find('c', 0, 0, 10);
        CHECK(message->values[0] == -20.0f);
        CHECK(message->values[1] == doctest::Approx(0.75f));
        CHECK(message->values[2] == doctest::Approx(0.25f));
        CHECK(message->values[6] == 1.0f);
        CHECK(message->values[7] == 1.0f);
        CHECK(message->values[8] == 8.0f);
        CHECK(message->values[9] == doctest::Approx(0.75f));

        config->Set(CHANNEL_DYNAMICS_MODE, (uint)DYNAMICS_MODE::EXPANDER, 0);
        config->Set(CHANNEL_COMPRESSOR_ENABLE, true, MAIN);
        config->Set(CHANNEL_COMPRESSOR_ENABLE, true, 40); // FX-Return has no compressor
        sync();
        CHECK(find('c', 0, 0, 10)->values[1] == doctest::Approx(3.0f));
        CHECK(find('c', 0, 0, 10)->values[7] == -1.0f);
        find('c', 22, 'b', 10);
        find('c', 23, 'b', 10);
        CHECK(asUint(find('c', 22, 'l', 1), 0) == 1);
        CHECK(count() == 4);
    }

    SUBCASE("Volume, phase, mute and DCA")
    {
        config->Set(CHANNEL_VOLUME, 0.0f, 5);
        config->Set(CHANNEL_PHASE_INVERT, true, 5);
        sync();
        CHECK(count() == 1);
        CHECK(find('v', 5, 0, 5)->values[0] < 0.0f);
        CHECK(find('v', 5, 0, 5)->values[1] == doctest::Approx(1.0f));

        // add to DCA 2
        config->Set(CHANNEL_VOLUME, -20.0f, DCA + 1);
        config->Set(DCA_GROUP_2, true, 5);
        sync();
        CHECK(count() == 1);
        CHECK(find('v', 5, 0, 5)->values[1] == doctest::Approx(0.1f));

        config->Set(CHANNEL_MUTE, true, DCA + 1);
        sync();
        CHECK(find('v', 5, 0, 5)->values[1] == 0.0f);

        // remove from DCA 2
        config->Set(DCA_GROUP_2, false, 5);
        sync();
        CHECK(find('v', 5, 0, 5)->values[1] == doctest::Approx(1.0f));

        // Main and Sub are sent together
        config->Set(CHANNEL_VOLUME, 0.0f, MAIN);
        config->Set(CHANNEL_VOLUME, 0.0f, MAINSUB);
        sync();
        CHECK(count() == 1);
        CHECK(find('v', 0, 3, 3)->values[2] == doctest::Approx(1.0f));
    }

    SUBCASE("Solo of the sub")
    {
        config->Set(CHANNEL_SOLO, true, MAINSUB);
        sync();
        auto message = find('v', 0, 13, 3);
        CHECK(asUint(message, 0) == 0);
        CHECK(asUint(message, 1) == 1);
        CHECK(asUint(message, 2) == 1);
    }

    SUBCASE("Sends to Mixbus")
    {
        config->Set(CHANNEL_BUS_SEND16, 0.0f, 47);
        config->Set(CHANNEL_BUS_SEND03_TAPPOINT, (uint)DSP_TAP::PRE_FADER, 47);
        sync();
        CHECK(count() == 2);
        auto message = find('s', 47, 0, 16);
        CHECK(message->values[15] == doctest::Approx(1.0f));
        CHECK(message->values[0] == 0.0f); // really off
        CHECK(asUint(find('t', 47, 0, 2), 0) == 2);
        CHECK(asUint(find('t', 47, 0, 2), 1) == 3);
    }

    SUBCASE("Sends to Matrix")
    {
        config->Set(CHANNEL_BUS_SEND03, 0.0f, BUS + 15);
        config->Set(CHANNEL_BUS_SEND03, 0.0f, MAIN);
        config->Set(CHANNEL_BUS_SEND03_TAPPOINT, (uint)DSP_TAP::PRE_FADER, MAIN);
        config->Set(CHANNEL_BUS_SEND03_TAPPOINT, (uint)DSP_TAP::PRE_FADER, BUS + 15);
        sync();
        CHECK(count() == 4);
        auto message = find('m', 2, 0, 19);
        CHECK(message->values[15] == doctest::Approx(1.0f));
        CHECK(message->values[16] == doctest::Approx(0.5f)); // mono
        CHECK(message->values[17] == doctest::Approx(0.5f));
        CHECK(message->values[18] == 0.0f);
        CHECK(asUint(find('t', 15, 1, 2), 0) == 2);
        CHECK(asUint(find('t', 0, 2, 2), 1) == 3);
        CHECK(asUint(find('t', 1, 2, 2), 1) == 3);

        // link Matrix 3 and 4 by using the second one: Matrix 4 gets the settings of Matrix 3
        config->Set(CHANNEL_VOLUME, -10.0f, MATRIX + 2);
        config->Set(CHANNEL_PANORAMA, -50.0f, BUS + 15);
        config->Set(CHANNEL_STEREOLINK, true, MATRIX + 3);
        sync(); // link is copied to Matrix 3
        sync(); // settings are copied to Matrix 4
        CHECK(asUint(find('c', 18, 'l', 1), 0) == 1);
        sync(); // settings are sent
        CHECK(config->GetFloat(CHANNEL_VOLUME, MATRIX + 3) == -10.0f);
        CHECK(config->GetFloat(CHANNEL_BUS_SEND04, MAIN) == 0.0f);
        auto right = find('m', 3, 0, 19);
        CHECK(right->values[15] == doctest::Approx(0.5f)); // panorama of the bus
        CHECK(right->values[16] == 0.0f);
        CHECK(right->values[17] == doctest::Approx(1.0f));
        CHECK(find('v', 3, 2, 1)->values[0] == doctest::Approx(powf(10.0f, -0.5f)));

        // Matrix 3 follows Matrix 4, also if it is changed continuously
        for (float volume = -9.0f; volume <= 0.0f; volume += 1.0f)
        {
            config->Set(CHANNEL_VOLUME, volume, MATRIX + 3);
            sync();
        }
        sync();
        sync();
        CHECK(config->GetFloat(CHANNEL_VOLUME, MATRIX + 2) == 0.0f);
        CHECK(config->GetFloat(CHANNEL_VOLUME, MATRIX + 3) == 0.0f);
        sync();
        CHECK(count() == 0); // no endless copying

        // no link anymore
        config->Set(CHANNEL_STEREOLINK, false, MATRIX + 2);
        sync();
        CHECK(asUint(find('c', 18, 'l', 1), 0) == 0);
        CHECK(find('m', 2, 0, 19)->values[16] == doctest::Approx(0.5f));
        sync();
        CHECK_FALSE(config->GetBool(CHANNEL_STEREOLINK, MATRIX + 3));
    }

    SUBCASE("EQ-bank is limited by the selected channel")
    {
        config->Set(SELECTED_CHANNEL, BUS);
        config->Set(BANKING_EQ, 5u);
        sync();
        CHECK(config->GetUint(BANKING_EQ) == 5);
        config->Set(SELECTED_CHANNEL, 0u);
        sync();
        CHECK(config->GetUint(BANKING_EQ) == 3);
    }

    SUBCASE("Gain and phantom power are sent to the headamps of AES50A")
    {
        config->Set(ROUTING_FPGA, FPGA_INPUT_IDX_AES50A + 47, FPGA_OUTPUT_IDX_DSP - 1 + 4); // DSP-Input 5
        config->Set(ROUTING_DSP_INPUT, DSP_BUF_IDX_DSPCHANNEL + 4, 2); // Channel 3
        sync();
        config->Set(CHANNEL_GAIN, 10.0f, 2);
        config->Set(CHANNEL_PHANTOM, true, 2);
        config->Set(CHANNEL_GAIN, 30.0f, 4); // not connected
        config->Set(ROUTING_DSP_INPUT, DSP_BUF_IDX_OFF, 4);
        sync();
        CHECK(mixer->fpga->AES50GetHeadampValue(0, 48) == (0x80 | 4)); // 8dB, the DSP adds 2dB
        CHECK(find('v', 2, 0, 5)->values[0] == doctest::Approx(powf(10.0f, 2.0f / 20.0f)));

        // every step matches to the digital gain
        for (float gain = CHANNEL_GAIN_MIN; gain <= CHANNEL_GAIN_MAX; gain += 0.5f)
        {
            config->Set(CHANNEL_GAIN, gain, 2);
            config->Set(CHANNEL_PHANTOM, false, 2);
            sync();
            uint8_t step = mixer->fpga->AES50GetHeadampValue(0, 48);
            CHECK(step <= 19);
            const sSpiTxBufferElement* trim = mixer->dsp->spi->FindQueuedDspData(0, 'v', 2, 0);
            if (trim)
            {
                CHECK(20.0f * log10f(trim->values[0]) - 2.0f + step * 2.5f == doctest::Approx(gain).epsilon(0.001));
            }
        }
        for (uint i = 1; i < 48; i++)
        {
            CHECK(mixer->fpga->AES50GetHeadampValue(0, i) == 0);
        }
    }

    SUBCASE("Meters and gain-reduction")
    {
        std::vector<float> values(SPI_DMA_COMMDATA_SIZE, 0.0f);
        const uint first = 3 + CYCLEMAP_SIZE;
        values[first + DSP_BUF_IDX_MATRIX - 1 + 5] = 2147483648.0f; // 0 dBFS
        values[first + DSP_BUF_IDX_MAINRIGHT - 1] = 2147483648.0f;
        values[first + DSP_BUF_IDX_DSP2_FXINS - 1 + 7] = -2147483648.0f;
        values[first + DSP_BUF_IDX_DSP2_AUX - 1] = 2147483648.0f;
        values[first + DSP_BUF_IDX_TALKBACK - 1] = 2147483648.0f;
        uint8_t* gain = (uint8_t*)&values[first + DSP1_METER_CHANNELS];
        memset(gain, 255, DSP1_GAIN_METERS);
        gain[31] = 0; // gate 32
        gain[32] = 128; // compressor 1
        gain[64 + 16 + 5] = 26; // Matrix 6
        gain[64 + 24] = 128; // Sub

        mixer->dsp->callbackDsp1('s', 'u', 0, SPI_DMA_COMMDATA_SIZE, values.data());
        mixer->dsp->UpdateVuMeter(20);
        CHECK(config->GetInt(CHANNEL_METER_DECAYED_POST_GAIN, MATRIX + 5) >= -1);
        CHECK(config->GetInt(CHANNEL_METER_DECAYED_POST_GAIN, MAIN) >= -1);
        CHECK(config->GetInt(CHANNEL_METER_DECAYED_POST_GAIN, MAINSUB) == -120);
        CHECK(config->GetFloat(CHANNEL_GATE_GAINREDUCTION, 31) == 60.0f);
        for (uint i = 0; i < EXTRA_METERS; i++)
        {
            CHECK((testState->extraMeterDecay[i] > 0) == (i == 7 || i == 8 || i == EXTRA_METERS - 1));
        }
        CHECK(config->GetFloat(CHANNEL_DYNAMICS_GAINREDUCTION, 0) == doctest::Approx(6.0f).epsilon(0.01));
        CHECK(config->GetFloat(CHANNEL_DYNAMICS_GAINREDUCTION, MATRIX + 5) == doctest::Approx(19.8f).epsilon(0.01));
        CHECK(config->GetFloat(CHANNEL_DYNAMICS_GAINREDUCTION, MAINSUB) == doctest::Approx(6.0f).epsilon(0.01));
        CHECK(config->GetFloat(CHANNEL_DYNAMICS_GAINREDUCTION, 1) == 0.0f);
    }
}

}
