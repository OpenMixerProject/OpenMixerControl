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

#include "dsp1.h"

#include "const.h"
#include "defines.h"
#include "helper.h"
#include <cstdint>

namespace OMC
{

DSP1::DSP1(X32BaseParameter* basepar) : X32Base(basepar)
{
    spi = new SPI(basepar);
    if (!state->bodyless && !state->raspi && !config->IsModelAnyWing())
    {
        spi->UploadBitstreamDsps(true); // use CLI to show progress
        spi->OpenConnectionDsps();
    }

    fxmath = new FxMath(basepar);
};

void DSP1::Init()
{
    // calculate the gain-reduction only once, as log10() is very slow on a CPU without FPU
    for (uint i = 1; i < 256; i++)
    {
        gainByteToDb[i] = min(-20.0f * log10f((float)i / 255.0f), GAINREDUCTION_MAX);
    }
    gainByteToDb[0] = GAINREDUCTION_MAX;
    memset(&gainMeterBytes[0], 255, sizeof(gainMeterBytes)); // 255 = no gain-reduction
}

bool DSP1::ChannelHasAdjustableGain(uint chanIndex)
{
    // check if channel has an adjustable gain
    uint dspChannelInputRouting = config->GetUint(ROUTING_DSP_INPUT, chanIndex);
    // check if channel uses external signal from FPGA
    if ((dspChannelInputRouting >= DSP_BUF_IDX_DSPCHANNEL) && (dspChannelInputRouting < (DSP_BUF_IDX_AUX + 8)))
    {
        // this channel gets its input from the FPGA. Now check if it has an adjustable gain
        // dspChannelInputRouting is 1-based while the index of ROUTING_FPGA is 0-based (same calculation as in Mixer::halSendGain())
        uint dspChannelFpgaSource = config->GetUint(ROUTING_FPGA, (FPGA_OUTPUT_IDX_DSP - 1) + (dspChannelInputRouting - DSP_BUF_IDX_DSPCHANNEL));

        if (((dspChannelFpgaSource >= FPGA_INPUT_IDX_XLR) && (dspChannelFpgaSource < FPGA_INPUT_IDX_XLR + 32)) ||
            (dspChannelFpgaSource >= FPGA_INPUT_IDX_AES50A && dspChannelFpgaSource < FPGA_INPUT_IDX_AES50A + 48))
        {
            return true;
        }
    }

    return false;
}

// The preamps support only steps of 2.5dB between -2dB and 45.5dB. Returns the missing gain in dB, that
// has to be added within the DSP
float DSP1::CalcMissingGain(float targetGainDb)
{
    float clampedGainDb = max(-2.0f, min(45.5f, targetGainDb));
    float hardwareGainDb = -2.0f + floorf((clampedGainDb + 2.0f) / 2.5f) * 2.5f;

    return targetGainDb - hardwareGainDb;
}

// converts dB into a linear value. A fader at its lowest position is really off:
// the DSP does not calculate busses if all sends are zero
float DSP1::DbToLinear(float volumeDb)
{
    return (volumeDb <= VOLUME_MIN) ? 0.0f : powf(10.0f, volumeDb / 20.0f);
}

// product of all DCA groups of this channel. A muted DCA mutes all of its members
float DSP1::CalcDcaVolume(uint chanIndex)
{
    float volume_pu = 1.0f;

    for (uint i = 0; i < DCA_GROUPS; i++)
    {
        if (config->GetBool(config->MpCalcId(DCA_GROUP_1, i), chanIndex))
        {
            uint dcaChannelIndex = (uint)X32_VCHANNEL_BLOCK::DCA + i;
            if (config->GetBool(CHANNEL_MUTE, dcaChannelIndex))
            {
                return 0.0f;
            }
            volume_pu *= DbToLinear(config->GetFloat(CHANNEL_VOLUME, dcaChannelIndex));
        }
    }

    return volume_pu;
}

// volume of a channel including mute and all DCA groups as linear value
float DSP1::CalcVolume(uint chanIndex)
{
    if (config->GetBool(CHANNEL_MUTE, chanIndex))
    {
        return 0.0f;
    }

    return DbToLinear(config->GetFloat(CHANNEL_VOLUME, chanIndex)) * CalcDcaVolume(chanIndex);
}

float DSP1::CalcBalanceLeft(uint chanIndex)
{
    return helper->Saturate(100.0f - config->GetFloat(CHANNEL_PANORAMA, chanIndex), 0.0f, 100.0f) / 100.0f;
}

float DSP1::CalcBalanceRight(uint chanIndex)
{
    return helper->Saturate(config->GetFloat(CHANNEL_PANORAMA, chanIndex) + 100.0f, 0.0f, 100.0f) / 100.0f;
}

// sends the volume of any vchannel to the DSP
void DSP1::SendVolume(uint chanIndex)
{
    if (chanIndex < (uint)X32_VCHANNEL_BLOCK::MATRIX)
    {
        SendChannelVolume(chanIndex);
    }
    else if (helper->IsInChannelBlock(chanIndex, X32_VCHANNEL_BLOCK::MATRIX))
    {
        SendMatrixVolume(chanIndex);
    }
    else if (helper->IsInChannelBlock(chanIndex, X32_VCHANNEL_BLOCK::MAIN) ||
        helper->IsInChannelBlock(chanIndex, X32_VCHANNEL_BLOCK::MAINSUB))
    {
        SendMainVolume();
    }
}

// set the general volume of one of the 40 DSP-channels, 8 FX-Returns and all Mixbusses
void DSP1::SendChannelVolume(uint chanIndex)
{
    // The gain is part of the trim at the input of the DSP: so gate, compressor and pre-fader-sends
    // are working with the correct level
    // - preamp: digital gain to increase the resolution of the hardware
    // - no preamp: use the whole gain as trim
    float trimDb = config->GetFloat(CHANNEL_GAIN, chanIndex);
    if (ChannelHasAdjustableGain(chanIndex))
    {
        trimDb = CalcMissingGain(trimDb);
    }

    bool muted = config->GetBool(CHANNEL_MUTE, chanIndex);

    // send volume to DSP via SPI
    float values[5] = {};
    values[0] = powf(10.0f, trimDb / 20.0f); // software trim
    if (config->GetBool(CHANNEL_PHASE_INVERT, chanIndex))
    {
        values[0] = -values[0];
    }
    values[1] = CalcVolume(chanIndex); // volume of this specific channel
    if (!muted && config->GetBool(CHANNEL_SEND_LR, chanIndex))
    {
        values[2] = CalcBalanceLeft(chanIndex);  // 1 .. 1 ..  0
        values[3] = CalcBalanceRight(chanIndex); // 0  .. 1 .. 1
    }
    if (!muted && config->GetBool(CHANNEL_SEND_SUB, chanIndex))
    {
        values[4] = DbToLinear(config->GetFloat(CHANNEL_VOLUME_SUB, chanIndex)) * CalcDcaVolume(chanIndex); // subwoofer
    }

    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendChannelVolume() channelindex %d: Trim %f, Volume LR %f, Balance Left %f, Balance Right %f, Volume Sub %f", chanIndex, (double)values[0], (double)values[1], (double)values[2], (double)values[3], (double)values[4]);

    spi->QueueDspData(0, 'v', chanIndex, 0, 5, &values[0]);
}

void DSP1::SendChannelSolo(uint chanIndex)
{
    uint32_t values[2];

    values[0] = config->GetBool(CHANNEL_SOLO, chanIndex);
    values[1] = config->GetBool(SOLO_ACTIVE);

    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendChannelSolo() channelindex %d: channel solo %u, solo active %u", chanIndex, values[0], values[1]);

    spi->QueueDspData(0, 'v', chanIndex, 10, 2, (float*)&values[0]);
}

void DSP1::SendChannelInsert(uint chanIndex)
{
    uint32_t values[1];

    values[0] = config->GetUint(CHANNEL_INSERT_SOURCE, chanIndex);

    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendChannelInsert() channelindex %d: channel insert source %u", chanIndex, values[0]);

    spi->QueueDspData(0, 'i', chanIndex, 0, 1, (float*)&values[0]);
}

void DSP1::SendChannelInsertMatrix(uint chanIndex)
{
    uint32_t values[1];

    values[0] = config->GetUint(CHANNEL_INSERT_SOURCE, chanIndex);

    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendChannelInsertMatrix() channelindex %d: channel insert source %u", chanIndex, values[0]);

    // there is an offset for the matrix-blocks between OMC and DSP
    spi->QueueDspData(0, 'i', chanIndex + 11, 0, 1, (float*)&values[0]);
}

void DSP1::SendChannelInsertSub(uint chanIndex)
{
    uint32_t values[1];

    values[0] = config->GetUint(CHANNEL_INSERT_SOURCE, chanIndex);

    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendChannelInsertSub() channelindex %d: channel insert source %u", chanIndex, values[0]);

    // compensate the offset of the sub-channel between OMC and DSP
    spi->QueueDspData(0, 'i', chanIndex + 3, 0, 1, (float*)&values[0]);
}

void DSP1::SendChannelInsertMain(uint chanIndex)
{
    uint32_t values[1];

    uint32_t insertSource = config->GetUint(CHANNEL_INSERT_SOURCE, chanIndex);
    uint32_t sourceLeft;
    uint32_t sourceRight;

    if (insertSource == 0)
    {
        // MainLR is connected to the MainLR-Channel directly
        sourceLeft = 0;
        sourceRight = 0;
    }
    else
    {
        // MainLR is connected to the insert-source

        // now we have to check if this is a even or odd channel
        if (insertSource % 2)
        {
            // insert-source is odd -> left channel -> everything is OK
            sourceLeft = insertSource;
            sourceRight = insertSource + 1;
        }
        else
        {
            // insert-source is even -> right channel
            sourceLeft = insertSource - 1;
            sourceRight = insertSource;
        }
    }

    // compensate the offset of the two main-channels between OMC and DSP
    values[0] = sourceLeft;
    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendChannelInsert() channelindex %d: MainLeft channel insert source %u", chanIndex, values[0]);
    spi->QueueDspData(0, 'i', chanIndex - 8, 0, 1, (float*)&values[0]);
    values[0] = sourceRight;
    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendChannelInsert() channelindex %d: MainRight channel insert source %u", chanIndex, values[0]);
    spi->QueueDspData(0, 'i', chanIndex - 7, 0, 1, (float*)&values[0]);
}

// sends of a channel to all 16 Mixbusses
void DSP1::SendChannelSend(uint chanIndex)
{
    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendChannelSend() channelindex %d", chanIndex);

    float values[MAX_BUSSES];
    for (uint8_t i_mixbus = 0; i_mixbus < MAX_BUSSES; i_mixbus++)
    {
        values[i_mixbus] = DbToLinear(config->GetFloat(config->MpCalcId(CHANNEL_BUS_SEND01, i_mixbus), chanIndex));
    }

    spi->QueueDspData(0, 's', chanIndex, 0, MAX_BUSSES, &values[0]);
}

// tappoint of a single send
// - channels:           sendIndex = Mixbus 0..15
// - Mixbus, Main, Sub:  sendIndex = Matrix 0..5
void DSP1::SendTapPoint(uint chanIndex, uint sendIndex)
{
    uint32_t values[2];
    values[0] = sendIndex;
    values[1] = config->GetUint(config->MpCalcId(CHANNEL_BUS_SEND01_TAPPOINT, sendIndex), chanIndex);

    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendTapPoint() channelindex %d: send %u, tappoint %u", chanIndex, values[0], values[1]);

    if (chanIndex < (uint)X32_VCHANNEL_BLOCK::BUS)
    {
        spi->QueueDspData(0, 't', chanIndex, 0, 2, (float*)&values[0]);
        return;
    }

    if (sendIndex >= MAX_MATRIX)
    {
        return;
    }

    if (helper->IsInChannelBlock(chanIndex, X32_VCHANNEL_BLOCK::BUS))
    {
        spi->QueueDspData(0, 't', chanIndex - (uint)X32_VCHANNEL_BLOCK::BUS, 1, 2, (float*)&values[0]);
    }
    else if (helper->IsInChannelBlock(chanIndex, X32_VCHANNEL_BLOCK::MAIN))
    {
        spi->QueueDspData(0, 't', 0, 2, 2, (float*)&values[0]); // Main Left
        spi->QueueDspData(0, 't', 1, 2, 2, (float*)&values[0]); // Main Right
    }
    else if (helper->IsInChannelBlock(chanIndex, X32_VCHANNEL_BLOCK::MAINSUB))
    {
        spi->QueueDspData(0, 't', 2, 2, 2, (float*)&values[0]);
    }
}

// tappoint of the soloed channels, busses and matrices
void DSP1::SendSoloTapPoint()
{
    uint32_t values[3];
    values[0] = min(config->GetUint(SOLO_TAPPOINT), (uint)DSP_TAP::POST_FADER);
    values[1] = values[0];
    values[2] = (uint)DSP_TAP::POST_FADER; // Main L/R is the source of the monitor-bus without any solo

    spi->QueueDspData(0, 't', 0, 3, 3, (float*)&values[0]);
}

bool DSP1::IsMatrixLinked(uint matrixIndex)
{
    return config->GetBool(CHANNEL_STEREOLINK, (uint)X32_VCHANNEL_BLOCK::MATRIX + (matrixIndex & ~1u));
}

// all sources of one matrix: 16 Mixbusses, Main L/R and Sub
// - single matrix: mono-sum of Main L/R
// - linked matrices: the odd matrix gets the left and the even matrix the right signal
void DSP1::SendMatrixSends(uint matrixIndex)
{
    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendMatrixSends() matrix %d", matrixIndex);

    MP_ID sendId = config->MpCalcId(CHANNEL_BUS_SEND01, matrixIndex);
    bool linked = IsMatrixLinked(matrixIndex);
    bool right = (matrixIndex % 2) != 0;

    float values[MAX_BUSSES + 3];
    for (uint bus = 0; bus < MAX_BUSSES; bus++)
    {
        uint chanIndex = (uint)X32_VCHANNEL_BLOCK::BUS + bus;
        values[bus] = DbToLinear(config->GetFloat(sendId, chanIndex));
        if (linked)
        {
            values[bus] *= right ? CalcBalanceRight(chanIndex) : CalcBalanceLeft(chanIndex);
        }
    }

    float volumeMain = DbToLinear(config->GetFloat(sendId, (uint)X32_VCHANNEL_BLOCK::MAIN));
    values[MAX_BUSSES + 0] = linked ? (right ? 0.0f : volumeMain) : (0.5f * volumeMain);
    values[MAX_BUSSES + 1] = linked ? (right ? volumeMain : 0.0f) : (0.5f * volumeMain);
    values[MAX_BUSSES + 2] = DbToLinear(config->GetFloat(sendId, (uint)X32_VCHANNEL_BLOCK::MAINSUB));

    spi->QueueDspData(0, 'm', matrixIndex, 0, MAX_BUSSES + 3, &values[0]);
}

// linked matrices are using the same gain-reduction
void DSP1::SendMatrixLink(uint matrixIndex)
{
    matrixIndex &= ~1u;
    uint32_t value = IsMatrixLinked(matrixIndex) ? 1 : 0;
    spi->QueueDspData(0, 'c', MAX_BUSSES + matrixIndex, 'l', 1, (float*)&value);
}

void DSP1::SendMatrixVolume(uint chanIndex)
{
    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendMatrixVolume() channelindex %d", chanIndex);

    float value = CalcVolume(chanIndex);
    spi->QueueDspData(0, 'v', chanIndex - (uint)X32_VCHANNEL_BLOCK::MATRIX, 2, 1, &value);
}

void DSP1::SendMatrixSolo(uint chanIndex)
{
    uint32_t values[2];

    values[0] = config->GetBool(CHANNEL_SOLO, chanIndex);
    values[1] = config->GetBool(SOLO_ACTIVE);

    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendMatrixSolo() channelindex %d: %u, %u", chanIndex, values[0], values[1]);

    uint matrixChannelIndex = 64;
    spi->QueueDspData(0, 'v', chanIndex - matrixChannelIndex, 12, 2, (float*)&values[0]);
}

void DSP1::SendMonitorVolume()
{
    // send volume to DSP via spi
    float values[1];

    values[0] = DbToLinear(config->GetFloat(MONITOR_VOLUME)); // volume of this specific channel

    spi->QueueDspData(0, 'v', 0, 4, 1, &values[0]);
}

// Main L/R and Sub are transmitted together
void DSP1::SendMainVolume()
{
    const uint mainChannelIndex = (uint)X32_VCHANNEL_BLOCK::MAIN;
    float volumeMain = CalcVolume(mainChannelIndex);

    // send volume to DSP via spi
    float values[3];
    values[0] = volumeMain * CalcBalanceLeft(mainChannelIndex);
    values[1] = volumeMain * CalcBalanceRight(mainChannelIndex);
    values[2] = CalcVolume((uint)X32_VCHANNEL_BLOCK::MAINSUB);

    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendMainVolume() values %f, %f, %f", (double)values[0], (double)values[1], (double)values[2]);

    spi->QueueDspData(0, 'v', 0, 3, 3, &values[0]);
}

// Main L/R and Sub are transmitted together
void DSP1::SendMainSolo()
{
    uint32_t values[3];
    values[0] = config->GetBool(CHANNEL_SOLO, (uint)X32_VCHANNEL_BLOCK::MAIN);
    values[1] = config->GetBool(CHANNEL_SOLO, (uint)X32_VCHANNEL_BLOCK::MAINSUB);
    values[2] = config->GetBool(SOLO_ACTIVE);

    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendMainSolo() main %u, sub %u, solo active %u", values[0], values[1], values[2]);

    spi->QueueDspData(0, 'v', 0, 13, 3, (float*)&values[0]);
}

// Coefficient for the envelopes of gate and compressor (recalculated every sample).
// To get a smooth behaviour, a low-pass with 10%/90% changes within the desired time is used:
// ln(10%) - ln(90%) = -2.197224577, with an additional factor of 1000 to convert ms -> seconds
float DSP1::CalcEnvelopeCoefficient(float timeMs)
{
    return 1.0f - expf(-2197.22457734f / ((float)config->GetUint(SAMPLERATE) * timeMs));
}

// The hold-timer is recalculated for each block of samples
float DSP1::CalcHoldTicks(float timeMs)
{
    return timeMs * (float)config->GetUint(SAMPLERATE) / ((float)DSP_SAMPLES_IN_BUFFER * 1000.0f);
}

void DSP1::SendGate(uint chanIndex)
{
    if (!helper->HasGate(chanIndex))
    {
        return;
    }

    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendGate() channelindex %d", chanIndex);

    float values[7];
    values[0] = config->GetFloat(CHANNEL_GATE_TRESHOLD, chanIndex); // dBFS
    values[1] = -config->GetFloat(CHANNEL_GATE_RANGE, chanIndex); // maximum gain-reduction in dB
    values[2] = CalcEnvelopeCoefficient(config->GetFloat(CHANNEL_GATE_ATTACK, chanIndex));
    values[3] = CalcHoldTicks(config->GetFloat(CHANNEL_GATE_HOLD, chanIndex));
    values[4] = CalcEnvelopeCoefficient(config->GetFloat(CHANNEL_GATE_RELEASE, chanIndex));
    values[5] = config->GetBool(CHANNEL_GATE_ENABLE, chanIndex) ? 1.0f : 0.0f;

    // slope: dB of gain-reduction per dB below the threshold (ducker: negative = above the threshold)
    switch ((GATE_MODE)config->GetUint(CHANNEL_GATE_MODE, chanIndex))
    {
        case GATE_MODE::EXPANDER_2:
            values[6] = 1.0f;
            break;
        case GATE_MODE::EXPANDER_3:
            values[6] = 2.0f;
            break;
        case GATE_MODE::EXPANDER_4:
            values[6] = 3.0f;
            break;
        case GATE_MODE::DUCKER:
            values[6] = -100.0f;
            break;
        case GATE_MODE::GATE:
        default:
            values[6] = 100.0f;
            break;
    }

    spi->QueueDspData(0, 'g', chanIndex, 0, 7, &values[0]);
}

void DSP1::SendGateKeySource(uint chanIndex)
{
    if (!helper->HasGate(chanIndex))
    {
        return;
    }

    uint32_t value = config->GetUint(CHANNEL_GATE_KEYSOURCE, chanIndex); // 0 = own channel
    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendGateKeySource() channelindex %d: %u", chanIndex, value);
    spi->QueueDspData(0, 'g', chanIndex, 'k', 1, (float*)&value);
}

// biquad_trans() calculates two sections at once and needs the coeffs in the following order
// a0 a0 a1 a1 a2 a2 -b1 -b1 -b2 -b2 (section 0/1)
// a0 a0 a1 a1 a2 a2 -b1 -b1 -b2 -b2 (section 2/3)
// ...
void DSP1::InterleaveBiquads(const sPEQ sections[], uint count, float values[])
{
    for (uint i = 0; i < count; i++)
    {
        uint index = (i / 2) * 10 + (i % 2);
        values[index + 0] = sections[i].a[0]; // a0 (zeros)
        values[index + 2] = sections[i].a[1]; // a1 (zeros)
        values[index + 4] = sections[i].a[2]; // a2 (zeros)
        values[index + 6] = -sections[i].b[1]; // -b1 (poles)
        values[index + 8] = -sections[i].b[2]; // -b2 (poles)
    }
}

void DSP1::SendLowcut(uint chanIndex)
{
    if (!helper->HasLowcut(chanIndex))
    {
        return;
    }

    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendLowcut() channelindex %d", chanIndex);

    sPEQ sections[MAX_LOWCUT_SECTIONS];
    fxmath->CalcChannelLowcut(chanIndex, sections);

    float values[(MAX_LOWCUT_SECTIONS * 5) + 1];
    InterleaveBiquads(sections, MAX_LOWCUT_SECTIONS, values);
    values[MAX_LOWCUT_SECTIONS * 5] = config->GetBool(CHANNEL_LOWCUT_ENABLE, chanIndex) ? 1.0f : 0.0f;

    spi->QueueDspData(0, 'e', chanIndex, 'l', (MAX_LOWCUT_SECTIONS * 5) + 1, &values[0]);
}

// 4 bands for the channels or 6 bands for Mixbusses, Matrix, Main L/R and Sub
void DSP1::SendEQ(uint chanIndex)
{
    sPEQ peq[MAX_CHAN_EQS];
    uint bands = fxmath->CalcChannelEq(chanIndex, peq);
    if (bands == 0)
    {
        return;
    }

    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendEQ() channelindex %d, %d bands", chanIndex, bands);

    float values[(MAX_CHAN_EQS * 5) + 1];
    InterleaveBiquads(peq, bands, values);
    values[bands * 5] = config->GetBool(CHANNEL_EQ_ENABLE, chanIndex) ? 1.0f : 0.0f;

    int busIndex = helper->GetDspBusIndex(chanIndex);
    if (busIndex < 0)
    {
        spi->QueueDspData(0, 'e', chanIndex, 'e', (bands * 5) + 1, &values[0]);
        return;
    }

    spi->QueueDspData(0, 'e', busIndex, 'b', (bands * 5) + 1, &values[0]);
    if (chanIndex == (uint)X32_VCHANNEL_BLOCK::MAIN)
    {
        spi->QueueDspData(0, 'e', busIndex + 1, 'b', (bands * 5) + 1, &values[0]); // Main Right
    }
}

// resets the states of the filters
void DSP1::ResetEq(uint chanIndex)
{
    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "ResetEq() channelindex %d", chanIndex);

    float value = 0;
    int busIndex = helper->GetDspBusIndex(chanIndex);
    if (busIndex >= 0)
    {
        spi->QueueDspData(0, 'e', busIndex, 'q', 1, &value);
        if (chanIndex == (uint)X32_VCHANNEL_BLOCK::MAIN)
        {
            spi->QueueDspData(0, 'e', busIndex + 1, 'q', 1, &value); // Main Right
        }
    }
    else if (helper->GetEqBandCount(chanIndex) > 0)
    {
        spi->QueueDspData(0, 'e', chanIndex, 'r', 1, &value);
    }
}

// Compressor/Expander of the channels 1-32, Mixbusses, Matrix, Main L/R and Sub
void DSP1::SendCompressor(uint chanIndex)
{
    if (!helper->HasDynamics(chanIndex))
    {
        return;
    }

    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "SendCompressor() channelindex %d", chanIndex);

    float ratio = max(config->GetFloat(CHANNEL_DYNAMICS_RATIO, chanIndex), 1.0f);
    float mix = config->GetFloat(CHANNEL_DYNAMICS_MIX, chanIndex);
    bool expander = ((DYNAMICS_MODE)config->GetUint(CHANNEL_DYNAMICS_MODE, chanIndex) == DYNAMICS_MODE::EXPANDER);

    float values[10];
    values[0] = config->GetFloat(CHANNEL_DYNAMICS_TRESHOLD, chanIndex); // dBFS
    values[1] = expander ? (ratio - 1.0f) : (1.0f - 1.0f / ratio); // dB gain-reduction per dB below/above the threshold
    values[2] = mix * powf(10.0f, config->GetFloat(CHANNEL_DYNAMICS_MAKEUP, chanIndex) / 20.0f); // wet
    values[3] = CalcEnvelopeCoefficient(config->GetFloat(CHANNEL_DYNAMICS_ATTACK, chanIndex));
    values[4] = CalcHoldTicks(config->GetFloat(CHANNEL_DYNAMICS_HOLD, chanIndex));
    values[5] = CalcEnvelopeCoefficient(config->GetFloat(CHANNEL_DYNAMICS_RELEASE, chanIndex));
    values[6] = config->GetBool(CHANNEL_COMPRESSOR_ENABLE, chanIndex) ? 1.0f : 0.0f;
    values[7] = expander ? -1.0f : 1.0f;
    values[8] = config->GetFloat(CHANNEL_DYNAMICS_KNEE, chanIndex) * DYNAMICS_KNEE_DB_PER_STEP;
    values[9] = 1.0f - mix; // dry

    int busIndex = helper->GetDspBusIndex(chanIndex);
    if (busIndex < 0)
    {
        spi->QueueDspData(0, 'c', chanIndex, 0, 10, &values[0]);
        return;
    }

    spi->QueueDspData(0, 'c', busIndex, 'b', 10, &values[0]);
    if (chanIndex == (uint)X32_VCHANNEL_BLOCK::MAIN)
    {
        // Main Right: same gain-reduction as Main Left to keep the stereo-image
        uint32_t link = 1;
        spi->QueueDspData(0, 'c', busIndex + 1, 'b', 10, &values[0]);
        spi->QueueDspData(0, 'c', busIndex, 'l', 1, (float*)&link);
    }
}

void DSP1::SetInputDelay(uint chanIndex)
{
    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "Hardware: DSP Input Delay for channelindex %d", chanIndex);

    uint32_t values[1];
    values[0] = (config->GetFloat(DELAY_DSP_INPUT, chanIndex) * (float)config->GetUint(SAMPLERATE) * 0.001f);
    spi->QueueDspData(0, 'd', chanIndex, 'i', 1, (float*)&values[0]);
}

void DSP1::SetOutputDelay(uint chanIndex)
{
    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "Hardware: DSP Output Delay for channelindex %d", chanIndex);

    uint32_t values[1];
    values[0] = (config->GetFloat(DELAY_DSP_OUTPUT, chanIndex) * (float)config->GetUint(SAMPLERATE) * 0.001f);
    spi->QueueDspData(0, 'd', chanIndex, 'o', 1, (float*)&values[0]);
}

void DSP1::SetInputRouting(uint chanIndex)
{
    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "Hardware: DSP Input Routing for channelindex %d", chanIndex);

    uint32_t values[2];
    values[0] = config->GetUint(ROUTING_DSP_INPUT, chanIndex);
    values[1] = config->GetUint(ROUTING_DSP_INPUT_TAPPOINT, chanIndex);
    spi->QueueDspData(0, 'r', chanIndex, 0, 2, (float*)&values[0]);
}

void DSP1::SetOutputRouting(uint chanIndex)
{
    helper->DEBUG_DSP1(DEBUGLEVEL_NORMAL, "Hardware: DSP Output Routing for channelindex %d", chanIndex);

    uint32_t values[2];
    values[0] = config->GetUint(ROUTING_DSP_OUTPUT, chanIndex);
    values[1] = config->GetUint(ROUTING_DSP_OUTPUT_TAPPOINT, chanIndex);
    spi->QueueDspData(0, 'r', chanIndex, 1, 2, (float*)&values[0]);
}

//#########################################################################################################################
//
// ########   ######  ########     ###        ######     ###    ##       ##       ########     ###     ######  ##     ##
// ##     ## ##    ## ##     ##  ## ##       ##    ##   ## ##   ##       ##       ##     ##   ## ##   ##    ## ##    ##
// ##     ## ##       ##     ##     ##       ##        ##   ##  ##       ##       ##     ##  ##   ##  ##       ##   ##
// ##     ##  ######  ########      ##       ##       ##     ## ##       ##       ########  ##     ## ##       #####
// ##     ##       ## ##            ##       ##       ######### ##       ##       ##     ## ######### ##       ##   ##
// ##     ## ##    ## ##            ##       ##    ## ##     ## ##       ##       ##     ## ##     ## ##    ## ##    ##
// ########   ######  ##           ####       ######  ##     ## ######## ######## ########  ##     ##  ######  ##     ##
//
//#########################################################################################################################

void DSP1::CallbackStateMachine()
{
    if (state->dsp_disable_readout)
    {
        return;
    }

    float value;

    // each step is called with 10ms delay
    // so we make sure that we have enough time between the individual SPI-transmissions
    // and the DSP has enough time to switch between SPI Core Read and SPI DMA Chain Transmission
    switch (readState)
    {
        case 0:
            // request new data from both DSPs
            value = 0;
            spi->QueueDspData(0, '?', 'u', 0, 1, &value);
            spi->QueueDspData(1, '?', 'u', 0, 1, &value);
            break;
        case 1:
            // read data from both DSPs
            spi->ReadDspData(0, '?', 0, 0);
            spi->ReadDspData(1, '?', 0, 0);

            // process received SPI-Data
            while (spi->HasNextEvent())
            {
                SpiEvent spiEvent = spi->GetNextEvent();

                if (spiEvent.dsp == 0)
                {
                    callbackDsp1(spiEvent.classId, spiEvent.channel, spiEvent.index, spiEvent.valueCount, spiEvent.values);
                }
                else
                {
                    callbackDsp2(spiEvent.classId, spiEvent.channel, spiEvent.index, spiEvent.valueCount, spiEvent.values);
                }
            }

            // update the VU-meters
            UpdateVuMeter(20);
            break;
        default:
            break;
    }

    // write to DSP1 and DSP2 every 20ms, but only when not within a DMA-Read-Cycle
    if (readState != 1)
    {
        spi->ProcessDspTxQueue(0);
        spi->ProcessDspTxQueue(1);
    }

    // increment readState up to 4 and reset to 0 to get 50ms cycles
    readState++;
    if (readState > 1)
    {
        readState = 0;
    }
}

#define gotoxy(x, y) printf("\033[%d;%dH", (y), (x))
bool clearer = true;

void DSP1::callbackDsp1(uint8_t classId, uint8_t channel, uint8_t index, uint8_t valueCount, void* values)
{
    #if DSP1_DEBUG_SHOW_CYCLES
    if (helper->DEBUG_DSP1(DEBUGLEVEL_VERBOSE))
    {
        if (clearer)
        {
            printf("\033[H\033[J");
            clearer = false;
        }

        gotoxy(0, 0);
        printf("\n\n--------------DSP1_CALLBACK----------------\n");
    }
    #endif

    float* floatValues = (float*)values;
    uint32_t* intValues = (uint32_t*)values;

    switch (classId)
    {
        case 's': // status-feedback
            switch (channel)
            {
                case 'u': // Update pack
                    if (valueCount == (SPI_DMA_COMMDATA_SIZE))
                    {
                        // idx  0     = dspVersion
                        // idx  1     = CPU-cycles
                        // idx  2     = Audio Glitch Counter
                        // idx  3..42 = volume 40 DSP-channels
                        // idx 43..50 = volume 8 DSP2 FX-return channels
                        // idx 51..66 = volume 16 MixBusses
                        // idx ...    = volume of the remaining DSP-buffers (DSP_BUF_IDX_xxx - 1)
                        // then gain of 32 gates, 32 compressors and 25 bus-compressors (4 values per word)

                        state->dspVersion[0] = floatValues[0];

                        // we are receiving 16 samples with 20.83us each resulting in 16*20.83us = 333us per interrupt
                        // DSP-Load calculation: number of used CPU-cycles for processing divided by the core-clock-frequency based on the 333us timebase
                        //state->dspLoad[0] = (((float)intValues[1]/264.0f) / (16.0f/0.048f)) * 100.0f;
                        //state->dspAudioGlitchCounter[0] = floatValues[1]; // audio-glitch-counter

                        #if DSP1_DEBUG_SHOW_CYCLES
                        if (helper->DEBUG_DSP1(DEBUGLEVEL_VERBOSE))
                        {
                            printf("Glitch ISR: %f\n", floatValues[1]);
                            printf("Glitch Main: %f\n", floatValues[2]);
                        }
                        #endif

                        uint c = 3;

                        state->dspLoad[0] = intValues[c + 0];
                        state->dspAudioGlitchCounter[0] = intValues[c + 26];

                        #if DSP1_DEBUG_SHOW_CYCLES
                        if (helper->DEBUG_DSP1(DEBUGLEVEL_VERBOSE))
                        {
                            printf("audioProcessData()    %10d\n", intValues[c + 0]);
                            printf("  prepare             %10d\n", intValues[c + 21]);
                            printf("  audioSmoothVolume   %10d\n", intValues[c + 22]);
                            printf("  Data Input          %10d\n", intValues[c + 1]);
                            printf("  InputDelay/Routing  %10d\n", intValues[c + 2]);
                            printf("  Lowcut              %10d\n", intValues[c + 3]);
                            printf("  Noisegate           %10d\n", intValues[c + 4]);
                            printf("  EQ                  %10d\n", intValues[c + 5]);
                            printf("  Dynamics            %10d\n", intValues[c + 6]);
                            printf("  Copy DSP2-Return    %10d\n", intValues[c + 27]);
                            printf("  Channel/Fader       %10d\n", intValues[c + 7]);
                            printf("  Mixbus              %10d\n", intValues[c + 8]);
                            printf("    set zero          %10d\n", intValues[c + 17]);
                            printf("    acc channels      %10d\n", intValues[c + 18]);
                            printf("    write back        %10d\n", intValues[c + 19]);
                            printf("    volume            %10d\n", intValues[c + 20]);
                            printf("  Main-Out            %10d\n", intValues[c + 9]);
                            printf("  EQMain              %10d\n", intValues[c + 10]);
                            printf("  Main Volume         %10d\n", intValues[c + 11]);
                            printf("  Matrix              %10d\n", intValues[c + 12]);
                            printf("  Monitor             %10d\n", intValues[c + 13]);
                            printf("  Routing/OutputDelay %10d\n", intValues[c + 14]);
                            printf("  Copy VU-Data        %10d\n", intValues[c + 15]);
                            printf("NonAudioprocess       %10d\n", intValues[c + 16]);
                            printf("  copy cylcedata      %10d\n", intValues[c + 23]);
                            printf("  process SPI         %10d\n", intValues[c + 24]);
                            printf("\n");
                            printf("SPI Buffer Overflow   %10d\n", intValues[c + 25]);
                            printf("Glitch Audio ISR      %10d\n", intValues[c + 26]);
                        }
                        #endif

                        c = 3 + CYCLEMAP_SIZE;

                        // channels 1-32, Aux, FX-Return and Mixbus have the same order as the vchannels
                        for (uint i = 0; i < (uint)X32_VCHANNEL_BLOCK::MATRIX; i++)
                        {
                            state->rChannel[i].meter = fabsf(floatValues[c + i]); // convert 32-bit audio-value
                        }
                        for (uint i = 0; i < MAX_MATRIX; i++)
                        {
                            state->rChannel[(uint)X32_VCHANNEL_BLOCK::MATRIX + i].meter = fabsf(floatValues[c + DSP_BUF_IDX_MATRIX - 1 + i]);
                        }
                        state->rChannel[(uint)X32_VCHANNEL_BLOCK::MAINSUB].meter = fabsf(floatValues[c + DSP_BUF_IDX_MAINSUB - 1]);

                        MainChannelLR.meter[0] = fabsf(floatValues[c + DSP_BUF_IDX_MAINLEFT - 1]);
                        MainChannelLR.meter[1] = fabsf(floatValues[c + DSP_BUF_IDX_MAINRIGHT - 1]);

                        for (uint i = 0; i < EXTRA_METERS; i++)
                        {
                            const uint source = i < 8 ? DSP_BUF_IDX_DSP2_FXINS + i : DSP_BUF_IDX_DSP2_AUX + i - 8;
                            state->extraMeter[i] = fabsf(floatValues[c + source - 1]);
                        }

                        ProcessGainMeters(&intValues[c + DSP1_METER_CHANNELS]);
                    }
                    #if DSP1_DEBUG_SHOW_CYCLES
                    else if (helper->DEBUG_DSP1(DEBUGLEVEL_VERBOSE))
                    {
                        printf("DSP1 \"u\" -> valuecount is wrong = %d\n", valueCount);
                    }
                    #endif
                    break;
            }
            break;
        default:
            break;
    }
}


// Gain of all gates and compressors: 8 bit per value (255 = no gain-reduction), four values per word
void DSP1::ProcessGainMeters(const uint32_t words[])
{
    const uint firstCompressor = 32;
    const uint firstBus = 64;
    const uint mainLeft = firstBus + MAX_BUSSES + MAX_MATRIX;

    for (uint i = 0; i < DSP1_GAIN_METERS; i++)
    {
        uint8_t gain = (words[i / 4] >> (8 * (i % 4))) & 0xFF;
        if (gain == gainMeterBytes[i])
        {
            continue;
        }
        gainMeterBytes[i] = gain;

        if (i < firstCompressor)
        {
            config->Set(CHANNEL_GATE_GAINREDUCTION, gainByteToDb[gain], i);
        }
        else if (i < firstBus)
        {
            config->Set(CHANNEL_DYNAMICS_GAINREDUCTION, gainByteToDb[gain], i - firstCompressor);
        }
        else if (i < mainLeft)
        {
            config->Set(CHANNEL_DYNAMICS_GAINREDUCTION, gainByteToDb[gain], (uint)X32_VCHANNEL_BLOCK::BUS + (i - firstBus));
        }
        else if (i == mainLeft)
        {
            config->Set(CHANNEL_DYNAMICS_GAINREDUCTION, gainByteToDb[gain], (uint)X32_VCHANNEL_BLOCK::MAIN);
        }
        else if (i == mainLeft + 2)
        {
            config->Set(CHANNEL_DYNAMICS_GAINREDUCTION, gainByteToDb[gain], (uint)X32_VCHANNEL_BLOCK::MAINSUB);
        }
        // Main Right is linked with Main Left
    }
}

// returns true if the value has changed
bool DSP1::DecayMeter(uint32_t meter, uint32_t* meterDecay, uint8_t coefficientDecay)
{
    uint32_t before = *meterDecay;

    if (meter > *meterDecay)
    {
        // current value is above stored decay-value -> copy value immediatly
        *meterDecay = meter;
    }
    else
    {
        // current value is below -> afterglow
        *meterDecay -= (*meterDecay / coefficientDecay);
    }

    return *meterDecay != before;
}

void DSP1::UpdateVuMeter(uint8_t intervalMs)
{
    uint8_t coefficientDecay = 250 / intervalMs; // 50ms * 5 = 250ms

    // only changed values are converted into dB, as most of the channels are silent
    bool changedLeft = DecayMeter(MainChannelLR.meter[0], &MainChannelLR.meterDecay[0], coefficientDecay);
    bool changedRight = DecayMeter(MainChannelLR.meter[1], &MainChannelLR.meterDecay[1], coefficientDecay);
    if (changedLeft || changedRight)
    {
        int left = helper->get_dbfs_from_peak_arm_opt(MainChannelLR.meterDecay[0]);
        int right = helper->get_dbfs_from_peak_arm_opt(MainChannelLR.meterDecay[1]);
        config->Set(MAIN_L_METER_DECAYED_POST_GAIN, left);
        config->Set(MAIN_R_METER_DECAYED_POST_GAIN, right);
        config->Set(CHANNEL_METER_DECAYED_POST_GAIN, max(left, right), (uint)X32_VCHANNEL_BLOCK::MAIN);
    }

    // all channels, Aux, FX-Return, Mixbusses, Matrix and Sub
    for (uint i = 0; i <= (uint)X32_VCHANNEL_BLOCK::MAINSUB; i++)
    {
        if (DecayMeter(state->rChannel[i].meter, &state->rChannel[i].meterDecay, coefficientDecay))
        {
            int value = helper->get_dbfs_from_peak_arm_opt(state->rChannel[i].meterDecay);
            config->Set(CHANNEL_METER_DECAYED_POST_GAIN, value, i);
            if (i == (uint)X32_VCHANNEL_BLOCK::MAINSUB)
            {
                config->Set(SUB_METER_DECAYED_POST_GAIN, value);
            }
        }
    }

    // only converted into dB if somebody is watching, see WebServer::BuildMeters()
    for (uint i = 0; i < EXTRA_METERS; i++)
    {
        DecayMeter(state->extraMeter[i], &state->extraMeterDecay[i], coefficientDecay);
    }
}

//#################################################
//#
//#   ########   ######  ########    #####
//#   ##     ## ##    ## ##     ## ##     ##
//#   ##     ## ##       ##     ##        ##
//#   ##     ##  ######  ########       ##
//#   ##     ##       ## ##          ##
//#   ##     ## ##    ## ##        ##
//#   ########   ######  ##        #########
//#
//#################################################


void DSP1::DSP2_SetFx(int fxSlot, enum FX_TYPE fxType, int mode)
{
    helper->DEBUG_DSP2(DEBUGLEVEL_NORMAL, "DSP2_SetFx() fxslot %d type %d mode %d", fxSlot, int(fxType), mode);

    int values[2];
    values[0] = (int)fxType; // type of the Effect
    values[1] = (int)mode; // mode of the effect (e.g. DualMono or Stereo)
    spi->QueueDspData(1, 'f', 'r', fxSlot, 2, (float*)values);

    DSP2_SendFxParameter(fxSlot);
}

void DSP1::DSP2_SendFxParameter(int slotIdx)
{
    enum FX_TYPE fxType = (enum FX_TYPE)config->GetUint(FX_TYPE, slotIdx);

    if (slotIdx > MAX_FX_SLOTS - 1 || fxType == FX_TYPE::NONE)
    {
        return;
    }

    helper->DEBUG_DSP2(DEBUGLEVEL_NORMAL, "DSP2_SendFxParameter() fxslot %d", slotIdx);

    float values[45]; // MultibandCompressor takes a maximum of 41 float-parameters
    int valueCount;

    float depth[2];
    float delayMs[2];
    float phase[2];
    float freq[4];

    switch (fxType)
    {
        case FX_TYPE::REVERB:
            fxmath->fxCalcParameters_Reverb(&values[0],
                config->GetFloat(config->GetFxParameterFromType(fxType, 0), slotIdx), // roomSizeMs
                config->GetFloat(config->GetFxParameterFromType(fxType, 1), slotIdx), // rt60
                config->GetFloat(config->GetFxParameterFromType(fxType, 2), slotIdx), // lpfFreq
                config->GetFloat(config->GetFxParameterFromType(fxType, 3), slotIdx), // dry
                config->GetFloat(config->GetFxParameterFromType(fxType, 4), slotIdx)  // wet
            );
            valueCount = 6;
            spi->QueueDspData(1, 'f', 'c', slotIdx, valueCount, values);
            break;
        case FX_TYPE::CHORUS:
            depth[0] = config->GetFloat(config->GetFxParameterFromType(fxType, 0), slotIdx);
            delayMs[0] = config->GetFloat(config->GetFxParameterFromType(fxType, 1), slotIdx);
            phase[0] = config->GetFloat(config->GetFxParameterFromType(fxType, 2), slotIdx);
            freq[0] = config->GetFloat(config->GetFxParameterFromType(fxType, 3), slotIdx);
            depth[1] = config->GetFloat(config->GetFxParameterFromType(fxType, 4), slotIdx);
            delayMs[1] = config->GetFloat(config->GetFxParameterFromType(fxType, 5), slotIdx);
            phase[1] = config->GetFloat(config->GetFxParameterFromType(fxType, 6), slotIdx);
            freq[1] = config->GetFloat(config->GetFxParameterFromType(fxType, 7), slotIdx);

            fxmath->fxCalcParameters_Chorus(&values[0], depth, delayMs, phase, freq, config->GetFloat(config->GetFxParameterFromType(fxType, 8), slotIdx));
            valueCount = 9;
            spi->QueueDspData(1, 'f', 'c', slotIdx, valueCount, values);
            break;
        case FX_TYPE::TRANSIENTSHAPER:
            fxmath->fxCalcParameters_TransientShaper(&values[0],
                config->GetFloat(config->GetFxParameterFromType(fxType, 0), slotIdx), // tFastMs
                config->GetFloat(config->GetFxParameterFromType(fxType, 1), slotIdx), // tMediumMs
                config->GetFloat(config->GetFxParameterFromType(fxType, 2), slotIdx), // tSlowMs
                config->GetFloat(config->GetFxParameterFromType(fxType, 3), slotIdx), // attack
                config->GetFloat(config->GetFxParameterFromType(fxType, 4), slotIdx), // sustain
                config->GetFloat(config->GetFxParameterFromType(fxType, 5), slotIdx), // delayMs
                config->GetFloat(config->GetFxParameterFromType(fxType, 6), slotIdx), // stereoLink
                config->GetFloat(config->GetFxParameterFromType(fxType, 7), slotIdx)  // outputGain
            );
            valueCount = 8;
            spi->QueueDspData(1, 'f', 'c', slotIdx, valueCount, values);
            break;
        case FX_TYPE::OVERDRIVE:
            fxmath->fxCalcParameters_Overdrive(&values[0],
                config->GetFloat(config->GetFxParameterFromType(fxType, 0), slotIdx), // preGain
                config->GetFloat(config->GetFxParameterFromType(fxType, 1), slotIdx), // Q
                config->GetFloat(config->GetFxParameterFromType(fxType, 2), slotIdx), // Bias
                config->GetFloat(config->GetFxParameterFromType(fxType, 3), slotIdx), // hpfInputFreq
                config->GetFloat(config->GetFxParameterFromType(fxType, 4), slotIdx), // lpfInputFreq
                config->GetFloat(config->GetFxParameterFromType(fxType, 5), slotIdx)  // lpfOutputFreq
            );
            valueCount = 6;
            spi->QueueDspData(1, 'f', 'c', slotIdx, valueCount, values);
            break;
        case FX_TYPE::DELAY:
            delayMs[0] = config->GetFloat(config->GetFxParameterFromType(fxType, 0), slotIdx);
            delayMs[1] = config->GetFloat(config->GetFxParameterFromType(fxType, 1), slotIdx);
            fxmath->fxCalcParameters_Delay(&values[0], delayMs);
            valueCount = 2;
            spi->QueueDspData(1, 'f', 'c', slotIdx, valueCount, values);
            break;
        case FX_TYPE::MULTIBANDCOMPRESOR: //                       channel  band   threshold  ratio   attack  hold   release   makeup
            // first send parameters for all channels and all bands
            for (int c = 0; c < 2; c++)
            {
                // now prepare the frequencies for both channels
                freq[0] = config->GetFloat(config->GetFxParameterFromType(fxType, 34 * c + 0), slotIdx);
                freq[1] = config->GetFloat(config->GetFxParameterFromType(fxType, 34 * c + 1), slotIdx);
                freq[2] = config->GetFloat(config->GetFxParameterFromType(fxType, 34 * c + 2), slotIdx);
                freq[3] = config->GetFloat(config->GetFxParameterFromType(fxType, 34 * c + 3), slotIdx);
                fxmath->fxCalcParameters_MultibandCompressorFreq(&values[0], c, freq);
                valueCount = 41;
                spi->QueueDspData(1, 'f', 'c', slotIdx, valueCount, values);

                for (int band = 0; band < 5; band++)
                {
                    fxmath->fxCalcParameters_MultibandCompressor(&values[0], c, band,
                        config->GetFloat(config->GetFxParameterFromType(fxType, 34 * c + 4 + band * 6), slotIdx), // threshold
                        config->GetFloat(config->GetFxParameterFromType(fxType, 34 * c + 5 + band * 6), slotIdx), // ratio
                        config->GetFloat(config->GetFxParameterFromType(fxType, 34 * c + 6 + band * 6), slotIdx), // attack
                        config->GetFloat(config->GetFxParameterFromType(fxType, 34 * c + 7 + band * 6), slotIdx), // hold
                        config->GetFloat(config->GetFxParameterFromType(fxType, 34 * c + 8 + band * 6), slotIdx), // release
                        config->GetFloat(config->GetFxParameterFromType(fxType, 34 * c + 9 + band * 6), slotIdx)  // makeup
                    );
                    valueCount = 8;
                    spi->QueueDspData(1, 'f', 'c', slotIdx, valueCount, values);
                }
            }

            break;
        case FX_TYPE::DYNAMICEQ: //                       band type  freq   staticGain  maxDynGain  Q  thresh  ratio  attack  release
            for (int band = 0; band < 3; band++)
            {
                fxmath->fxCalcParameters_DynamicEQ(&values[0], band,
                    config->GetFloat(config->GetFxParameterFromType(fxType, 9 * band + 0), slotIdx), // type
                    config->GetFloat(config->GetFxParameterFromType(fxType, 9 * band + 1), slotIdx), // freq
                    config->GetFloat(config->GetFxParameterFromType(fxType, 9 * band + 2), slotIdx), // staticGain
                    config->GetFloat(config->GetFxParameterFromType(fxType, 9 * band + 3), slotIdx), // maxDynGain
                    config->GetFloat(config->GetFxParameterFromType(fxType, 9 * band + 4), slotIdx), // Q
                    config->GetFloat(config->GetFxParameterFromType(fxType, 9 * band + 5), slotIdx), // threshold
                    config->GetFloat(config->GetFxParameterFromType(fxType, 9 * band + 6), slotIdx), // ratio
                    config->GetFloat(config->GetFxParameterFromType(fxType, 9 * band + 7), slotIdx), // attack
                    config->GetFloat(config->GetFxParameterFromType(fxType, 9 * band + 8), slotIdx)  // release
                );
                valueCount = 11;
                spi->QueueDspData(1, 'f', 'c', slotIdx, valueCount, values);
            }
            break;
        case FX_TYPE::DEFEEDBACK:
            fxmath->fxCalcParameters_DeFeedback(&values[0],
                config->GetFloat(config->GetFxParameterFromType(fxType, 0), slotIdx), // sensitivity
                config->GetFloat(config->GetFxParameterFromType(fxType, 1), slotIdx), // max. depth
                config->GetFloat(config->GetFxParameterFromType(fxType, 2), slotIdx), // notch-bandwidth
                config->GetFloat(config->GetFxParameterFromType(fxType, 3), slotIdx), // number of filters
                config->GetFloat(config->GetFxParameterFromType(fxType, 4), slotIdx), // fixed filters
                config->GetFloat(config->GetFxParameterFromType(fxType, 5), slotIdx), // hold-time
                config->GetFloat(config->GetFxParameterFromType(fxType, 6), slotIdx), // release-rate
                config->GetFloat(config->GetFxParameterFromType(fxType, 7), slotIdx)  // safety-gain
            );
            valueCount = 8;
            spi->QueueDspData(1, 'f', 'c', slotIdx, valueCount, values);
            break;
        case FX_TYPE::SURROUNDUPMIXER:
            fxmath->fxCalcParameters_SurroundUpmixer(&values[0],
                config->GetFloat(config->GetFxParameterFromType(fxType, 0), slotIdx), //
                config->GetFloat(config->GetFxParameterFromType(fxType, 1), slotIdx), //
                config->GetFloat(config->GetFxParameterFromType(fxType, 2), slotIdx), //
                config->GetFloat(config->GetFxParameterFromType(fxType, 3), slotIdx), //
                config->GetFloat(config->GetFxParameterFromType(fxType, 4), slotIdx), //
                config->GetFloat(config->GetFxParameterFromType(fxType, 5), slotIdx), //
                config->GetFloat(config->GetFxParameterFromType(fxType, 6), slotIdx), //
                config->GetFloat(config->GetFxParameterFromType(fxType, 7), slotIdx), //
                config->GetFloat(config->GetFxParameterFromType(fxType, 8), slotIdx), //
                config->GetFloat(config->GetFxParameterFromType(fxType, 9), slotIdx), //
                config->GetFloat(config->GetFxParameterFromType(fxType, 10), slotIdx), //
                config->GetFloat(config->GetFxParameterFromType(fxType, 11), slotIdx), //
                config->GetFloat(config->GetFxParameterFromType(fxType, 12), slotIdx)  //
            );
            valueCount = 13;
            spi->QueueDspData(1, 'f', 'c', slotIdx, valueCount, values);
            break;
        case FX_TYPE::GUITARAMP:
            fxmath->fxCalcParameters_GuitarAmp(&values[0],
                config->GetFloat(config->GetFxParameterFromType(fxType, 0), slotIdx), // PreAmp
                config->GetFloat(config->GetFxParameterFromType(fxType, 1), slotIdx), // Buzz
                config->GetFloat(config->GetFxParameterFromType(fxType, 2), slotIdx), // Punch
                config->GetFloat(config->GetFxParameterFromType(fxType, 3), slotIdx), // Crunch
                config->GetFloat(config->GetFxParameterFromType(fxType, 4), slotIdx), // Drive
                config->GetFloat(config->GetFxParameterFromType(fxType, 5), slotIdx), // Level
                config->GetFloat(config->GetFxParameterFromType(fxType, 6), slotIdx), // Even
                config->GetFloat(config->GetFxParameterFromType(fxType, 7), slotIdx), // Odd
                config->GetBool(config->GetFxParameterFromType(fxType, 8), slotIdx)   // UseCabinet
            );
            valueCount = 11;
            spi->QueueDspData(1, 'f', 'c', slotIdx, valueCount, values);
            break;
        case FX_TYPE::ROOMCAL:
            fxmath->fxCalcParameters_RoomCal(&values[0],
                config->GetFloat(config->GetFxParameterFromType(fxType, 0), slotIdx), // NoOfPEQs
                config->GetBool(config->GetFxParameterFromType(fxType, 1), slotIdx),  // CalibrationActive
                config->GetBool(config->GetFxParameterFromType(fxType, 2), slotIdx),  // ResetParameters
                config->GetFloat(config->GetFxParameterFromType(fxType, 3), slotIdx), // NumberOfMicrophones
                config->GetFloat(config->GetFxParameterFromType(fxType, 4), slotIdx)  // Maximum Frequency
            );
            valueCount = 5;
            spi->QueueDspData(1, 'f', 'c', slotIdx, valueCount, values);
            break;
        case FX_TYPE::TRUEEQ:
            {
                // packet-format: see fxTrueEQ.h of OpenAudioDSP. Stereo uses only the settings of A
                const bool dualMono = config->GetBool(FX_TRUEEQ_DUALMONO, slotIdx);
                for (uint channel = 0; channel < (dualMono ? 2 : 1); channel++)
                {
                    values[0] = dualMono ? 1.0f : 0.0f;
                    values[1] = channel;
                    // master and 31 bands in dB
                    for (uint i = 0; i < 32; i++)
                    {
                        values[2 + i] = config->GetFloat(config->GetFxParameterFromType(fxType, 1 + channel * 32 + i), slotIdx);
                    }
                    valueCount = 34;
                    spi->QueueDspData(1, 'f', 'c', slotIdx, valueCount, values);
                }
            }
            break;
        case FX_TYPE::ROOM:
            fxmath->fxCalcParameters_Room(&values[0],
                config->GetFloat(config->GetFxParameterFromType(fxType, 0), slotIdx),  // size
                config->GetFloat(config->GetFxParameterFromType(fxType, 1), slotIdx),  // rt60Ms
                config->GetFloat(config->GetFxParameterFromType(fxType, 2), slotIdx),  // bass
                config->GetFloat(config->GetFxParameterFromType(fxType, 3), slotIdx),  // high
                config->GetFloat(config->GetFxParameterFromType(fxType, 4), slotIdx),  // predelayMs
                config->GetFloat(config->GetFxParameterFromType(fxType, 5), slotIdx),  // diffusion
                config->GetFloat(config->GetFxParameterFromType(fxType, 6), slotIdx),  // earlyDb
                config->GetFloat(config->GetFxParameterFromType(fxType, 7), slotIdx),  // lateDb
                config->GetFloat(config->GetFxParameterFromType(fxType, 8), slotIdx),  // width
                config->GetFloat(config->GetFxParameterFromType(fxType, 9), slotIdx),  // lowCut
                config->GetFloat(config->GetFxParameterFromType(fxType, 10), slotIdx), // highCut
                config->GetFloat(config->GetFxParameterFromType(fxType, 11), slotIdx)  // dry
            );
            valueCount = 35;
            spi->QueueDspData(1, 'f', 'c', slotIdx, valueCount, values);
            break;
        default:
            break;
    }
}

void DSP1::DSP2_SetOscillator(uint8_t oscIndex, float frequency, float volumedB)
{
    if (oscIndex >= 2)
    {
        return;
    }
    dsp2Oscillator[oscIndex].frequency = frequency;
    dsp2Oscillator[oscIndex].volume = pow(10.0f, volumedB / 20.0f);
    DSP2_SendOscillatorValues();
}

void DSP1::DSP2_SendOscillatorValues()
{
    float values[4];
    values[0] = dsp2Oscillator[0].frequency;
    values[1] = dsp2Oscillator[1].frequency;
    values[2] = dsp2Oscillator[0].volume * 2147483647.0f;
    values[3] = dsp2Oscillator[1].volume * 2147483647.0f;
    spi->QueueDspData(1, 'a', 'o', 0, 4, values);
}

// Sends all changed parameters of the binaural mixer. The commands are described in README.md of the DSP2-software.
// Angles: OMC uses positive values for the right side, DSP2 for the left side
void DSP1::DSP2_SendBinaural()
{
    auto changed = [this](MP_ID id, uint i)
    { return config->HasParameterChanged(id, i); };
    auto gain = [this](MP_ID id, uint i)
    {
        const float volumedB = config->GetFloat(id, i);
        return volumedB > config->GetParameter(id)->GetMin() ? powf(10.0f, volumedB / 20.0f) : 0.0f;
    };

    // neighbouring sources share one message
    auto send = [this](uint8_t channel, uint valuesPerSource, auto isChanged, auto getValue)
    {
        float values[SPI_TX_MAX_WORD_COUNT];
        uint valueCount = 0;
        for (uint i = 0; i < BINAURAL_SOURCES; i++)
        {
            if (!isChanged(i))
            {
                continue;
            }
            for (uint v = 0; v < valuesPerSource; v++)
            {
                values[valueCount++] = getValue(i, v);
            }
            if (i + 1 == BINAURAL_SOURCES || !isChanged(i + 1) || valueCount + valuesPerSource > SPI_TX_MAX_WORD_COUNT)
            {
                spi->QueueDspData(1, 'b', channel, i + 1 - valueCount / valuesPerSource, valueCount, values);
                valueCount = 0;
            }
        }
    };

    send('v', 1, [&](uint i)
        { return changed(BINAURAL_ENABLE, i) || changed(BINAURAL_VOLUME, i); }, [&](uint i, uint)
        { return config->GetBool(BINAURAL_ENABLE, i) ? gain(BINAURAL_VOLUME, i) : 0.0f; });

    auto rotationChanged = [&](uint i)
    { return changed(BINAURAL_ROTATION, i) || changed(BINAURAL_ROTATION_VERTICAL, i); };
    send('r', 2, rotationChanged, [&](uint i, uint v)
        { return v == 0 ? -config->GetFloat(BINAURAL_ROTATION, i) : config->GetFloat(BINAURAL_ROTATION_VERTICAL, i); });

    // DSP2 moves a rotating source on its own. After the stop it returns to the position that is shown by OMC
    auto stopped = [&](uint i)
    { return rotationChanged(i) && config->GetFloat(BINAURAL_ROTATION, i) == 0.0f && config->GetFloat(BINAURAL_ROTATION_VERTICAL, i) == 0.0f; };
    send('a', 1, [&](uint i)
        { return changed(BINAURAL_AZIMUTH, i) || stopped(i); }, [&](uint i, uint)
        { return -config->GetFloat(BINAURAL_AZIMUTH, i); });
    send('e', 1, [&](uint i)
        { return changed(BINAURAL_ELEVATION, i) || stopped(i); }, [&](uint i, uint)
        { return config->GetFloat(BINAURAL_ELEVATION, i); });
    send('l', 1, [&](uint i)
        { return changed(BINAURAL_DISTANCE, i); }, [&](uint i, uint)
        { return config->GetFloat(BINAURAL_DISTANCE, i); });

    if (changed(BINAURAL_MASTER, 0))
    {
        float volume = gain(BINAURAL_MASTER, 0);
        spi->QueueDspData(1, 'b', 'm', 0, 1, &volume);
    }
    if (changed(BINAURAL_REVERB_LEVEL, 0) || changed(BINAURAL_REVERB_TIME, 0))
    {
        float values[2] = {config->GetFloat(BINAURAL_REVERB_LEVEL), config->GetFloat(BINAURAL_REVERB_TIME) / 1000.0f};
        spi->QueueDspData(1, 'b', 'h', 0, 2, values);
    }
    if (changed(BINAURAL_HEAD_YAW, 0) || changed(BINAURAL_HEAD_PITCH, 0) || changed(BINAURAL_HEAD_ROLL, 0))
    {
        float values[3] = {-config->GetFloat(BINAURAL_HEAD_YAW), config->GetFloat(BINAURAL_HEAD_PITCH), config->GetFloat(BINAURAL_HEAD_ROLL)};
        spi->QueueDspData(1, 'b', 'k', 0, 3, values);
    }
}

void DSP1::callbackDsp2(uint8_t classId, uint8_t channel, uint8_t index, uint8_t valueCount, void* values)
{
    float* floatValues = (float*)values;
    uint32_t* intValues = (uint32_t*)values;

    //helper->DEBUG_DSP2(DEBUGLEVEL_TRACE, "Callback - classid=%c channel=%c, index=%d, valueCount=%d", classId, channel, index, valueCount);

    switch (classId)
    {
        case 's': // status-feedback
            switch (channel)
            {
                case 'u': // Update pack
                    if (valueCount == (4 + 64))
                    {
                        state->dspVersion[1] = floatValues[0];
                        state->dspLoad[1] = (((float)intValues[1] / 264.0f) / ((float)DSP_SAMPLES_IN_BUFFER / 0.048f)) * 100.0f;
                        state->dspFreeHeapWords[1] = floatValues[2]; // free heap-space in 32-bit words
                        state->dspAudioGlitchCounter[1] = floatValues[3]; // audio-glitch-counter

                        // direct copy of RTA-data
                        memcpy(&state->rtaData[0], &floatValues[4], sizeof(state->rtaData));
                        /*
                        // optimize the data and convert linear frequency axis to logarithmic axis
                        float attack = 1.0f;  // fast rise
                        float release = 0.75f; // slower decay
                        uint8_t RTA_BINS = 128;
                        uint8_t DISPLAY_BANDS = 64;
                        float* rta_rspectrum = &floatValues[3];

                        // k defines the bowing of the logarithmic curve
                        // a value of around 0.05 to 0.1 should be fine for 64 display-bands
                        const float k = 0.07f;
                        const float denom = expf(k * (float)(DISPLAY_BANDS - 1)) - 1.0f;

                        for (int i = 0; i < DISPLAY_BANDS; i++) {
                            // Step 1: logarithmix map-equation
                            // calculate the Bar-index i to the FFT-Bin-Index
                            float logIndex = (float)(RTA_BINS - 1) * (expf(k * (float)i) - 1.0f) / denom;

                            // security check for all arrays
                            int idxLo = (int)logIndex;
                            if (idxLo < 0) idxLo = 0;
                            int idxHi = idxLo + 1;

                            // limit to the array-borders
                            if (idxHi >= RTA_BINS) {
                                idxHi = RTA_BINS - 1;
                                idxLo = idxHi - 1;
                                if(idxLo < 0) idxLo = 0;
                            }

                            float frac = logIndex - (float)idxLo;

                            // linear interpolation between two Bins
                            float targetVal = rta_rspectrum[idxLo] + frac * (rta_rspectrum[idxHi] - rta_rspectrum[idxLo]);

                            // Step 2: temporal smoothing (Ballistic)
                            if (targetVal > rtaData[i]) {
                                rtaData[i] += attack * (targetVal - rtaData[i]);
                            } else {
                                rtaData[i] += release * (targetVal - rtaData[i]);
                            }
                        }
*/
                    }
                    break;
            }
            break;
        default:
            break;
    }
}

}
