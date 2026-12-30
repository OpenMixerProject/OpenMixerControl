#pragma once

#include "base.h"

namespace OMC
{

class FxMath : X32Base
{

    public:

        FxMath(X32BaseParameter* basepar);
        void RecalcFilterCoefficients_PEQ(sPEQ* peq);
        uint CalcChannelEq(uint chanIndex, sPEQ peq[MAX_CHAN_EQS]);
        uint CalcChannelLowcut(uint chanIndex, sPEQ sections[MAX_LOWCUT_SECTIONS]);
        float CalcFrequencyResponse_LC(float f, float fc, float fs);
        float CalcFrequencyResponse_HC(float f, float fc, float fs);
        float CalcFrequencyResponse_PEQ(float a0, float a1, float a2, float b1, float b2, float f, float fs);
        void CalcResponse_PEQ(const sPEQ* peq, float phi, float cosOmega, float sinOmega, float* magnitudeSquared, float* real, float* imag);
        float CalcPhaseResponse_LC(float f, float fc);
        float CalcPhaseResponse_HC(float f, float fc);
        float CalcPhaseResponse_PEQ(float a0, float a1, float a2, float b0, float b1, float b2, float f, float fs);
        void RecalcFilterCoefficients_LR12(sLR12* LR12);
        void RecalcFilterCoefficients_LR24(sLR24* LR24);

        // functions for FX-Rack
        void fxCalcParameters_Reverb(float data[], float roomSizeMs, float rt60, float feedbackLowPassFreq, float dry, float wet);
        void fxCalcParameters_Chorus(float data[], float depth[2], float delayMs[2], float phase[2], float freq[2], float mix);
        void fxCalcParameters_TransientShaper(float data[], float tFastMs, float tMediumMs, float tSlowMs, float attack, float sustain, float delayMs, bool stereoLink, float outputGain);
        void fxCalcParameters_Overdrive(float data[], float preGain, float Q, float bias, float hpfInputFreq, float lpfInputFreq, float lpfOutputFreq);
        void fxCalcParameters_Delay(float data[], float delayMs[2]);
        void fxCalcParameters_MultibandCompressor(float data[], int channel, int band, float threshold, float ratio, float attack, float hold, float release, float makeup);
        void fxCalcParameters_MultibandCompressorFreq(float data[], int channel, float freq[4]);
        void fxCalcParameters_DynamicEQ(float data[], int band, int type, float frequency, float staticGain, float maxDynamicGain, float Q, float threshold, float ratio, float attack, float release);
        void fxCalcParameters_GuitarAmp(float data[], float preAmp, float buzz, float punch, float crunch, float drive, float level, float even, float odd, bool cabinet);
        void fxCalcParameters_DeFeedback(float data[], float sensitiviy, float maxDepth, float notchBandwidth, float numberOfFilters, float fixedFilters, float holdTime, float releaseRate, bool safetyGain);
        void fxCalcParameters_SurroundUpmixer(float data[], float CenterAmount, float FrontWidth, float PrimaryGain, float FrontAmbience, float AntiPhasetoRear, float RearAmbience, float RearDirect, float RearDelay, float DecorrelationGain, float ReverbSend, float RT60, float ReverbRear, float ReverbFront);
        void fxCalcParameters_RoomCal(float data[], int numberOfPEQs, bool performCalibration, bool resetParameters, int numberOfMics, float maximumFrequency);
        void fxCalcParameters_Room(float data[35], float size, float rt60Ms, float bass, float high, float predelayMs, float diffusion, float earlyDb, float lateDb, float width, float lowCut, float highCut, float dry);
};

}
