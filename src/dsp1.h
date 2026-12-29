#pragma once

#include "types.h"
#include "base.h"
#include "spi.h"
#include "fxmath.h"

namespace OMC
{

class DSP1 : X32Base
{

        using enum MP_ID;

    private:
        uint8_t readState = 0;

        float gainByteToDb[256] = {};
        uint8_t gainMeterBytes[DSP1_GAIN_METERS] = {};

        static float DbToLinear(float volumeDb);
        static void InterleaveBiquads(const sPEQ sections[], uint count, float values[]);
        static bool DecayMeter(uint32_t meter, uint32_t* meterDecay, uint8_t coefficientDecay);
        float CalcMissingGain(float targetGainDb);
        float CalcDcaVolume(uint chanIndex);
        float CalcVolume(uint chanIndex);
        float CalcBalanceLeft(uint chanIndex);
        float CalcBalanceRight(uint chanIndex);
        float CalcEnvelopeCoefficient(float timeMs);
        float CalcHoldTicks(float timeMs);
        void ProcessGainMeters(const uint32_t words[]);
        void SendChannelVolume(uint chanIndex);
        void SendMatrixVolume(uint chanIndex);
        void SendMainVolume();

    public:
        sMainChannel MainChannelLR = {};

        sDsp2Oscillator dsp2Oscillator[2] = {{1000.0f, 0.000001f}, {1000.0f, 0.000001f}};

        FxMath* fxmath;
        SPI* spi;

        DSP1(X32BaseParameter* basepar);
        void Init();

        bool ChannelHasAdjustableGain(uint chanIndex);
        bool IsMatrixLinked(uint matrixIndex);

        void SendVolume(uint chanIndex);
        void SendChannelSolo(uint chanIndex);
        void SendChannelInsert(uint chanIndex);
        void SendChannelInsertMatrix(uint chanIndex);
        void SendChannelInsertSub(uint chanIndex);
        void SendChannelInsertMain(uint chanIndex);
        void SendChannelSend(uint chanIndex);
        void SendTapPoint(uint chanIndex, uint sendIndex);
        void SendSoloTapPoint();
        void SendMatrixSends(uint matrixIndex);
        void SendMatrixLink(uint matrixIndex);
        void SendMatrixSolo(uint chanIndex);
        void SendMonitorVolume();
        void SendMainSolo();
        void SendGate(uint chanIndex);
        void SendGateKeySource(uint chanIndex);
        void SendLowcut(uint chanIndex);
        void SendEQ(uint chanIndex);
        void ResetEq(uint chanIndex);
        void SendCompressor(uint chanIndex);

        void SetInputDelay(uint dspChannel);
        void SetOutputDelay(uint dspChannel);
        void SetInputRouting(uint dspChannel);
        void SetOutputRouting(uint dspChannel);
        void UpdateVuMeter(uint8_t intervalMs);

        void DSP2_SetFx(int fxSlot, enum FX_TYPE fxType, int mode);
        void DSP2_SendFxParameter(int fxSlot);
        void DSP2_SetOscillator(uint8_t oscIndex, float frequency, float volumedB);
        void DSP2_SendOscillatorValues();
        void DSP2_SendBinaural();

        void CallbackStateMachine();
        void callbackDsp1(uint8_t classId, uint8_t channel, uint8_t index, uint8_t valueCount, void* values);
        void callbackDsp2(uint8_t classId, uint8_t channel, uint8_t index, uint8_t valueCount, void* values);
};

}
