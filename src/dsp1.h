#pragma once

#include "types.h"
#include "base.h"
#include "spi.h"
#include "fxmath.h"

namespace OMC
{

class DSP1 : X32Base {

    using enum MP_ID;

    private:
        uint8_t monitorTapPoint = 0;
        uint8_t readState = 0;

    public:
        //srDspChannel rChannel[MAX_EQ_CHANNELS];
        sMainChannel MainChannelLR = {};
        sMainChannel MainChannelSub = {};

        float volumeSpecial = 0.0f;
        float monitorVolume = 0.0f;
        float rtaData[64] = {};
        sDsp2Oscillator dsp2Oscillator[2] = {{1000.0f, 0.000001f}, {1000.0f, 0.000001f}};

        FxMath* fxmath;
        SPI* spi;

        DSP1(X32BaseParameter* basepar);
        void Init();

        bool ChannelHasAdjustableGain(uint chanIndex);
        float CompensateGainAndVolume(float targetGainDb, float targetVolumeDb);

        void SendChannelVolume(uint chanIndex);
        void SendChannelSolo(uint chanIndex);
        void SendChannelInsert(uint chanIndex);
        void SendChannelInsertMatrix(uint chanIndex);
        void SendChannelInsertSub(uint chanIndex);
        void SendChannelInsertMain(uint chanIndex);
        void SendChannelSend(uint chanIndex);
        void SendMatrixVolume(uint chanIndex);
        void SendMatrixSolo(uint chanIndex);
        void SendMonitorVolume();
        void SendMainVolume(uint chanIndex);
        void SendMainSolo();
        void SendGate(uint chanIndex);
        void SendLowcut(uint8_t chan);
        void SendEQ(uint chan);
        void ResetEq(uint8_t chan);
        void SendCompressor(uint8_t chanIndex);

        void SetInputDelay(uint dspChannel);
        void SetOutputDelay(uint dspChannel);
        void SetInputRouting(uint dspChannel);
        void SetOutputRouting(uint dspChannel);
        void ChannelSendTapPoints(uint chanIndex);
        void SetMainSendTapPoints(uint8_t matrixChannel, uint8_t tapPoint);
        String RoutingGetOutputNameByIndex(uint8_t index);
        void UpdateVuMeter(uint8_t intervalMs);
        uint8_t GetPeak(int i, uint8_t steps);

        void DSP2_SetFx(int fxSlot, enum FX_TYPE fxType, int mode);
        void DSP2_SendFxParameter(int fxSlot);
        void DSP2_SetOscillator(uint8_t oscIndex, float frequency, float volumedB);
        void DSP2_SendOscillatorValues();

        void CallbackStateMachine();
        void callbackDsp1(uint8_t classId, uint8_t channel, uint8_t index, uint8_t valueCount, void* values);
        void callbackDsp2(uint8_t classId, uint8_t channel, uint8_t index, uint8_t valueCount, void* values);
};

}
