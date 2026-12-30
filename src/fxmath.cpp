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

#include "fxmath.h"

namespace OMC
{

FxMath::FxMath(X32BaseParameter* basepar) : X32Base(basepar) {}

void FxMath::RecalcFilterCoefficients_PEQ(sPEQ* peq)
{
    // Online-Calculator: https://www.earlevel.com/main/2021/09/02/biquad-calculator-v3
    // Source: https://www.earlevel.com/main/2012/11/26/biquad-c-source-code
    // Alternative Source: https://gcradix.de/an-introduction-to-biquad-filters (Caution: calculation of Notch-Coefficients is wrong)

    double V = pow(10.0, fabs(peq->gain) / 20.0);
    double K = tan(PI * peq->fc / (float)config->GetUint(MP_ID::SAMPLERATE));
    double K2 = K * K;
    double norm;

    switch (peq->type)
    {
        case 0: // allpass
            norm = 1.0 / (1.0 + K * 1.0 / peq->Q + K2);
            peq->a[0] = (1.0 - K * 1.0 / peq->Q + K2) * norm;
            peq->a[1] = 2.0 * (K2 - 1.0) * norm;
            peq->a[2] = 1.0;
            peq->b[1] = peq->a[1];
            peq->b[2] = peq->a[0];
            break;
        case 1: // peak-filter
            if (peq->gain >= 0)
            {
                norm = 1.0 / (1.0 + 1.0 / peq->Q * K + K2);
                peq->a[0] = (1.0 + V / peq->Q * K + K2) * norm;
                peq->a[1] = 2.0 * (K2 - 1.0) * norm;
                peq->a[2] = (1.0 - V / peq->Q * K + K2) * norm;
                peq->b[1] = peq->a[1];
                peq->b[2] = (1.0 - 1.0 / peq->Q * K + K2) * norm;
            }
            else
            {
                norm = 1.0 / (1.0 + V / peq->Q * K + K2);
                peq->a[0] = (1.0 + 1.0 / peq->Q * K + K2) * norm;
                peq->a[1] = 2.0 * (K2 - 1.0) * norm;
                peq->a[2] = (1.0 - 1.0 / peq->Q * K + K2) * norm;
                peq->b[1] = peq->a[1];
                peq->b[2] = (1.0 - V / peq->Q * K + K2) * norm;
            }
            break;
        case 2: // low-shelf
            if (peq->gain >= 0)
            {    // boost
                norm = 1.0 / (1.0 + sqrt(2.0) * K + K2);
                peq->a[0] = (1.0 + sqrt(2.0 * V) * K + V * K2) * norm;
                peq->a[1] = 2.0 * (V * K2 - 1.0) * norm;
                peq->a[2] = (1.0 - sqrt(2.0 * V) * K + V * K2) * norm;
                peq->b[1] = 2.0 * (K2 - 1.0) * norm;
                peq->b[2] = (1.0 - sqrt(2.0) * K + K2) * norm;
            }
            else
            {    // cut
                norm = 1.0 / (1.0 + sqrt(2.0 * V) * K + V * K2);
                peq->a[0] = (1.0 + sqrt(2.0) * K + K2) * norm;
                peq->a[1] = 2.0 * (K2 - 1.0) * norm;
                peq->a[2] = (1.0 - sqrt(2.0) * K + K2) * norm;
                peq->b[1] = 2.0 * (V * K2 - 1.0) * norm;
                peq->b[2] = (1.0 - sqrt(2.0 * V) * K + V * K2) * norm;
            }
            break;
        case 3: // high-shelf
            if (peq->gain >= 0)
            {    // boost
                norm = 1.0 / (1.0 + sqrt(2.0) * K + K2);
                peq->a[0] = (V + sqrt(2.0 * V) * K + K2) * norm;
                peq->a[1] = 2.0 * (K2 - V) * norm;
                peq->a[2] = (V - sqrt(2.0 * V) * K + K2) * norm;
                peq->b[1] = 2.0 * (K2 - 1.0) * norm;
                peq->b[2] = (1.0 - sqrt(2.0) * K + K2) * norm;
            }
            else
            {    // cut
                norm = 1.0 / (V + sqrt(2.0 * V) * K + K2);
                peq->a[0] = (1.0 + sqrt(2.0) * K + K2) * norm;
                peq->a[1] = 2.0 * (K2 - 1.0) * norm;
                peq->a[2] = (1.0 - sqrt(2.0) * K + K2) * norm;
                peq->b[1] = 2.0 * (K2 - V) * norm;
                peq->b[2] = (V - sqrt(2.0 * V) * K + K2) * norm;
            }
            break;
        case 4: // bandpass
            norm = 1.0 / (1.0 + K / peq->Q + K2);
            peq->a[0] = (K / peq->Q) * norm;
            peq->a[1] = 0;
            peq->a[2] = -peq->a[0];
            peq->b[1] = 2.0 * (K2 - 1.0) * norm;
            peq->b[2] = (1.0 - K / peq->Q + K2) * norm;
            break;
        case 5: // notch
            norm = 1.0 / (1.0 + K / peq->Q + K2);
            peq->a[0] = (1.0 + K2) * norm;
            peq->a[1] = 2.0 * (K2 - 1.0) * norm;
            peq->a[2] = peq->a[0];
            peq->b[1] = peq->a[1];
            peq->b[2] = (1.0 - K / peq->Q + K2) * norm;
            break;
        case 6: // lowpass
            norm = 1.0 / (1.0 + K / peq->Q + K2);
            peq->a[0] = K2 * norm;
            peq->a[1] = 2.0 * peq->a[0];
            peq->a[2] = peq->a[0];
            peq->b[1] = 2.0 * (K2 - 1.0) * norm;
            peq->b[2] = (1.0 - K / peq->Q + K2) * norm;
            break;
        case 7: // highpass
            norm = 1.0 / (1.0 + K / peq->Q + K2);
            peq->a[0] = 1.0 * norm;
            peq->a[1] = -2.0 * peq->a[0];
            peq->a[2] = peq->a[0];
            peq->b[1] = 2.0 * (K2 - 1.0) * norm;
            peq->b[2] = (1.0 - K / peq->Q + K2) * norm;
            break;
    }
}

// Calculates the coefficients of all EQ-bands of a vchannel. Returns the number of bands
uint FxMath::CalcChannelEq(uint chanIndex, sPEQ peq[MAX_CHAN_EQS])
{
    uint bands = helper->GetEqBandCount(chanIndex);

    for (uint i = 0; i < bands; i++)
    {
        peq[i].type = config->GetUint(config->MpCalcId(MP_ID::CHANNEL_EQ_TYPE1, i), chanIndex);
        peq[i].fc = config->GetFloat(config->MpCalcId(MP_ID::CHANNEL_EQ_FREQ1, i), chanIndex);
        peq[i].Q = config->GetFloat(config->MpCalcId(MP_ID::CHANNEL_EQ_Q1, i), chanIndex);
        peq[i].gain = config->GetFloat(config->MpCalcId(MP_ID::CHANNEL_EQ_GAIN1, i), chanIndex);
        RecalcFilterCoefficients_PEQ(&peq[i]);
    }

    return bands;
}

// Calculates the lowcut of a vchannel as two biquads in series (Butterworth, -3dB at the cutoff-frequency).
// Unused sections are set to a passthrough. Returns the number of used sections
uint FxMath::CalcChannelLowcut(uint chanIndex, sPEQ sections[MAX_LOWCUT_SECTIONS])
{
    const double samplerate = config->GetUint(MP_ID::SAMPLERATE);
    // old scene-files can contain 0 Hz
    const double fc = max(20.0f, config->GetFloat(MP_ID::CHANNEL_LOWCUT_FREQ, chanIndex));
    const uint order = min(max(config->GetUint(MP_ID::CHANNEL_LOWCUT_SLOPE, chanIndex) / 6, 1u), 4u);

    for (uint i = 0; i < MAX_LOWCUT_SECTIONS; i++)
    {
        sections[i] = {};
        sections[i].type = (int)EQ_TYPE::LOWCUT;
        sections[i].fc = fc;
        sections[i].a[0] = 1.0f;
        sections[i].b[0] = 1.0f;
    }

    switch (order)
    {
        case 1:
            {
                // Source: https://www.dsprelated.com/showarticle/1769.php
                // output = c * (input + previous_output - previous_input)
                double c = 1.0 / (1.0 + 2.0 * M_PI * fc / samplerate);
                sections[0].a[0] = c;
                sections[0].a[1] = -c;
                sections[0].b[1] = -c;
                return 1;
            }
        case 2:
            sections[0].Q = 0.70710678f;
            RecalcFilterCoefficients_PEQ(&sections[0]);
            return 1;
        case 3:
            {
                // single pole and a biquad with Q = 1
                double K = tan(M_PI * fc / samplerate);
                sections[0].a[0] = 1.0 / (1.0 + K);
                sections[0].a[1] = -1.0 / (1.0 + K);
                sections[0].b[1] = (K - 1.0) / (K + 1.0);
                sections[1].Q = 1.0f;
                RecalcFilterCoefficients_PEQ(&sections[1]);
                return 2;
            }
        default:
            sections[0].Q = 0.54119610f;
            sections[1].Q = 1.30656296f;
            RecalcFilterCoefficients_PEQ(&sections[0]);
            RecalcFilterCoefficients_PEQ(&sections[1]);
            return 2;
    }
}

float FxMath::CalcFrequencyResponse_LC(float f, float fc, float fs)
{
    float numerator = f / fc;
    // amplitude -> 20 * log10(): -3dB at f = fc
    return 20.0f * log10f(numerator / sqrtf(1.0f + numerator * numerator));
}

float FxMath::CalcFrequencyResponse_HC(float f, float fc, float fs)
{
    // amplitude -> 20 * log10(): -3dB at f = fc
    float ratio = f / fc;
    return 20.0f * log10f(1.0f / sqrtf(1.0f + ratio * ratio));
}

float FxMath::CalcFrequencyResponse_PEQ(float a0, float a1, float a2, float b1, float b2, float f, float fs)
{
    float omega = (2.0f * PI * f) / fs;
    float phi = (1.0f - cosf(omega)) * 0.5f;
    float p_phi = phi * phi;

    float num_sum = a0 + a1 + a2;
    float num_term2 = a0 * a1 + 4.0f * a0 * a2 + a1 * a2;
    float num_term3 = a0 * a2;
    float numerator = (num_sum * num_sum) - (4.0f * num_term2 * phi) + (16.0f * num_term3 * p_phi);

    float b0 = 1.0f;
    float den_sum = b0 + b1 + b2;
    float den_term2 = b0 * b1 + 4.0f * b0 * b2 + b1 * b2;
    float den_term3 = b0 * b2;
    float denominator = (den_sum * den_sum) - (4.0f * den_term2 * phi) + (16.0f * den_term3 * p_phi);

    return 10.0f * log10f(numerator / denominator);

    /*
  // this is the condensed form of the above code, but not optimized for speed
	float omega = (2.0f * PI * f)/fs;
	float phi = pow(sin(omega / 2.0f), 2.0f);
	float b0 = 1.0f;

	return ( 10.0f * log10( pow(a0+a1+a2,2.0f) - 4.0f*(a0*a1 + 4.0f*a0*a2 + a1*a2) * phi + 16.0f*a0*a2*pow(phi,2.0f) ) - 10.0f * log10( pow(b0+b1+b2, 2.0f) - 4.0f*(b0*b1 + 4.0f*b0*b2 + b1*b2)*phi + 16.0f*b0*b2*pow(phi, 2.0f) ) );
	//return 20*Math.log((Math.sqrt(square(a0*square(Math.cos(w))-a0*square(Math.sin(w))+a1*Math.cos(w)+a2)+square(2*a0*Math.cos(w)*Math.sin(w)+a1*(Math.sin(w)))) / Math.sqrt(square(square(Math.cos(w))-   square(Math.sin(w))+b1*Math.cos(w)+b2)+square(2*   Math.cos(w)*Math.sin(w)+b1*(Math.sin(w))))))
*/
}

// Frequency response for a single frequency, optimized for several filters in series.
//
// CalcFrequencyResponse_PEQ() and CalcPhaseResponse_PEQ() need log10(), atan2(), sin() and cos() for each filter.
// These functions are very slow on a CPU without FPU. But they are necessary only once per frequency:
//   - sin/cos depend only on the frequency  -> calculated by the caller, identical for all filters
//   - sum of dB-values = product of magnitudes -> one log10() at the end
//   - sum of phases    = product of complex numbers -> one atan2() at the end
//
// phi = sin^2(omega/2), magnitudeSquared, real and imag will be multiplied with the response of this filter
void FxMath::CalcResponse_PEQ(const sPEQ* peq, float phi, float cosOmega, float sinOmega, float* magnitudeSquared, float* real, float* imag)
{
    const float a0 = peq->a[0], a1 = peq->a[1], a2 = peq->a[2];
    const float b1 = peq->b[1], b2 = peq->b[2]; // b0 = 1

  // magnitude: same equation as in CalcFrequencyResponse_PEQ()
    float numSum = a0 + a1 + a2;
    float denSum = 1.0f + b1 + b2;
    float numerator = (numSum * numSum) - 4.0f * phi * ((a0 * a1 + 4.0f * a0 * a2 + a1 * a2) - 4.0f * a0 * a2 * phi);
    float denominator = (denSum * denSum) - 4.0f * phi * ((b1 + 4.0f * b2 + b1 * b2) - 4.0f * b2 * phi);
    *magnitudeSquared *= numerator / denominator;

    // phase: same equation as in CalcPhaseResponse_PEQ()
    float cos2 = cosOmega * cosOmega - sinOmega * sinOmega;
    float sin2 = 2.0f * cosOmega * sinOmega;
    float numReal = a0 + a1 * cosOmega + a2 * cos2;
    float numImag = a1 * sinOmega + a2 * sin2;
    float denReal = 1.0f + b1 * cosOmega + b2 * cos2;
    float denImag = b1 * sinOmega + b2 * sin2;

    // num / den has the same phase as num * conj(den)
    float hReal = numReal * denReal + numImag * denImag;
    float hImag = numImag * denReal - numReal * denImag;

    // we need only the phase, so normalize the value roughly to prevent an underflow of the product
    float scale = fabsf(hReal) + fabsf(hImag);
    if (scale > 0.0f)
    {
        hReal /= scale;
        hImag /= scale;
    }

    float r = *real;
    *real = r * hReal - *imag * hImag;
    *imag = r * hImag + *imag * hReal;
}

float FxMath::CalcPhaseResponse_LC(float f, float fc)
{
    // Phase = arctan(fc / f)
    return atan2f(fc, f);
}
float FxMath::CalcPhaseResponse_HC(float f, float fc)
{
    // Phase = arctan(-f / fc)
    return atan2f(-f, fc);
}

float FxMath::CalcPhaseResponse_PEQ(float a0, float a1, float a2, float b0, float b1, float b2, float f, float fs)
{
    float omega = (2.0f * PI * f) / fs;
    float sin_omega = sinf(omega);
    float cos_omega = cosf(omega);

    float num_real = a0 + a1 * cos_omega + a2 * (cos_omega * cos_omega - sin_omega * sin_omega);
    float num_imag = a1 * sin_omega + 2.0f * a2 * cos_omega * sin_omega;
    float den_real = b0 + b1 * cos_omega + b2 * (cos_omega * cos_omega - sin_omega * sin_omega);
    float den_imag = b1 * sin_omega + 2.0f * b2 * cos_omega * sin_omega;

    return atan2f(num_imag, num_real) - atan2f(den_imag, den_real);
}

void FxMath::RecalcFilterCoefficients_LR12(sLR12* LR12)
{
    double wc = 2.0 * PI * LR12->fc;
    double wc2 = wc * wc;
    double wc22 = 2.0 * wc2;
    double k = wc / tan(PI * (LR12->fc / (float)config->GetUint(MP_ID::SAMPLERATE)));
    double k2 = k * k;
    double k22 = 2.0 * k2;
    double wck2 = 2.0 * wc * k;
    double norm = 1.0 / (k2 + wc2 + wck2);

    if (LR12->isHighpass)
    {
        // coefficients for HighPass-Filter
        LR12->a[0] = k2 * norm;
        LR12->a[1] = -k22 * norm;
        LR12->a[2] = k2 * norm;
    }
    else
    {
        // coefficients for LowPass-Filter
        LR12->a[0] = wc2 * norm;
        LR12->a[1] = wc22 * norm;
        LR12->a[2] = wc2 * norm;
    }

    LR12->b[0] = 0; // we are not using this coefficient but keep it to not confuse with indices
    LR12->b[1] = (-k22 + wc22) * norm;
    LR12->b[2] = (-wck2 + k2 + wc2) * norm;
}

void FxMath::RecalcFilterCoefficients_LR24(sLR24* LR24)
{
    double wc = 2.0 * PI * LR24->fc;
    double wc2 = wc * wc;
    double wc3 = wc2 * wc;
    double wc4 = wc2 * wc2;
    double k = wc / tan(PI * (LR24->fc / (float)config->GetUint(MP_ID::SAMPLERATE)));
    double k2 = k * k;
    double k3 = k2 * k;
    double k4 = k2 * k2;
    double sq_tmp1 = sqrt(2.0) * wc3 * k;
    double sq_tmp2 = sqrt(2.0) * wc * k3;
    double norm = 1.0 / (4.0 * wc2 * k2 + 2.0 * sq_tmp1 + k4 + 2.0 * sq_tmp2 + wc4);

    if (LR24->isHighpass)
    {
        // coefficients for HighPass-Filter
        LR24->a[0] = k4 * norm;
        LR24->a[1] = -4.0 * k4 * norm;
        LR24->a[2] = 6.0 * k4 * norm;
        LR24->a[3] = LR24->a[1];
        LR24->a[4] = LR24->a[0];
    }
    else
    {
        // coefficients for LowPass-Filter
        LR24->a[0] = wc4 * norm;
        LR24->a[1] = 4.0 * wc4 * norm;
        LR24->a[2] = 6.0 * wc4 * norm;
        LR24->a[3] = LR24->a[1];
        LR24->a[4] = LR24->a[0];
    }

    LR24->b[0] = 0; // we are not using this coefficient but keep it to not confuse with indices
    LR24->b[1] = (4.0 * (wc4 + sq_tmp1 - k4 - sq_tmp2)) * norm;
    LR24->b[2] = (6.0 * wc4 - 8.0 * wc2 * k2 + 6.0 * k4) * norm;
    LR24->b[3] = (4.0 * (wc4 - sq_tmp1 + sq_tmp2 - k4)) * norm;
    LR24->b[4] = (k4 - 2.0 * sq_tmp1 + wc4 - 2.0 * sq_tmp2 + 4.0 * wc2 * k2) * norm;
}

void FxMath::fxCalcParameters_Reverb(float data[], float roomSizeMs, float rt60, float feedbackLowPassFreq, float dry, float wet)
{
    float samplerate = config->GetUint(MP_ID::SAMPLERATE);

    data[0] = pow(10.0f, (-60.0f / (rt60 / (roomSizeMs * 1.5f * 0.001f))) / 20.0f); // decay = 10^(dBperCycle/20)  ->  -1.5dB/cycle = x0.85
    data[1] = (2.0f * PI * feedbackLowPassFreq) / (samplerate + 2.0f * PI * feedbackLowPassFreq); // 7kHz = 43982,297150257105338477007365913 / 91982,297150257105338477007365913 <- alpha = (2 * pi * f_c) / (f_s + 2 * pi * f_c) = (2 * pi * 7000Hz) / (48000Hz + 2 * pi * 7000Hz)
    data[2] = dry;
    data[3] = wet;
    data[4] = roomSizeMs;
    data[5] = (roomSizeMs * samplerate / 1000.0f);
}

void FxMath::fxCalcParameters_Chorus(float data[], float depth[2], float delayMs[2], float phase[2], float freq[2], float mix)
{
    float samplerate = config->GetUint(MP_ID::SAMPLERATE);

    data[0] = depth[0];
    data[1] = depth[1];
    data[2] = delayMs[0] * samplerate / 1000.0f;
    data[3] = delayMs[1] * samplerate / 1000.0f;
    data[4] = phase[0];
    data[5] = phase[1];
    data[6] = (2.0f * PI * freq[0]) / samplerate;
    data[7] = (2.0f * PI * freq[1]) / samplerate;
    data[8] = mix;
}

void FxMath::fxCalcParameters_TransientShaper(float data[], float tFastMs, float tMediumMs, float tSlowMs, float attack, float sustain, float delayMs, bool stereoLink, float outputGain)
{
    float samplerate = config->GetUint(MP_ID::SAMPLERATE);

    data[0] = 1.0f - exp(-1.0f / (samplerate * (tFastMs / 1000.0f))); // attack-envelope: 0.05 = softer response, 0.2 = fast on steep edges
    data[1] = 1.0f - exp(-1.0f / (samplerate * (tMediumMs / 1000.0f)));
    data[2] = 1.0f - exp(-1.0f / (samplerate * (tSlowMs / 1000.0f))); // sustain-envelope: 0.05 = short boost, 0.001 = wide punch
    data[3] = attack; // amount of the attack: <1 = less attack, 1 = Neutral, >1 = more attack
    data[4] = sustain; // amount of the sustain: <1 = less sustain, 1 = Neutral, >1 = more sustain
    data[5] = (delayMs * samplerate / 1000.0f); // 1ms
    data[6] = stereoLink;
    data[7] = outputGain;
}

void FxMath::fxCalcParameters_Overdrive(float data[], float preGain, float Q, float bias, float hpfInputFreq, float lpfInputFreq, float lpfOutputFreq)
{
    float samplerate = config->GetUint(MP_ID::SAMPLERATE);

    data[0] = powf(10.0f, preGain / 20.0f);
    data[1] = Q;
    data[2] = bias;
    data[3] = 1.0f / (1.0f + 2.0f * PI * hpfInputFreq * (1.0f / samplerate)); // 1.0f / (1.0f + 2.0f * (float)M_PI * f_c * (1.0f/f_s))
    data[4] = (2.0f * PI * lpfInputFreq) / (samplerate + 2.0f * PI * lpfInputFreq); // (2.0f * (float)M_PI * f_c) / (f_s + 2.0f * (float)M_PI * f_c)
    data[5] = (2.0f * PI * lpfOutputFreq) / (samplerate + 2.0f * PI * lpfOutputFreq); // (2.0f * (float)M_PI * f_c) / (f_s + 2.0f * (float)M_PI * f_c)
}

void FxMath::fxCalcParameters_Delay(float data[], float delayMs[2])
{
    float samplerate = config->GetUint(MP_ID::SAMPLERATE);

    data[0] = (delayMs[0] * samplerate / 1000.0f);
    data[1] = (delayMs[1] * samplerate / 1000.0f);
}

void FxMath::fxCalcParameters_MultibandCompressor(float data[], int channel, int band, float threshold, float ratio, float attack, float hold, float release, float makeup)
{
    float samplerate = (float)config->GetUint(MP_ID::SAMPLERATE) / (float)DSP_SAMPLES_IN_BUFFER; // DSP calculates once per buffer

    data[0] = channel;
    data[1] = band;
    data[2] = threshold;
    data[3] = ratio;
    data[4] = 1.0f - exp(-2197.22457734f / (samplerate * attack)); // ln(10%) - ln(90%) = -2.197224577
    data[5] = hold * samplerate / 1000.0f;
    data[6] = 1.0f - exp(-2197.22457734f / (samplerate * release)); // ln(10%) - ln(90%) = -2.197224577
    data[7] = pow(10.0f, makeup / 20.0f);
}

void FxMath::fxCalcParameters_MultibandCompressorFreq(float data[], int channel, float freq[4])
{
    // Band 1: calculate coeffs for high-cut
    // Band 2..4: calculate coeffs for low- and high-cut
    // Band 5: calculate coeffs for low-cut
    /*
   _____  f0  _____  f1  _____  f2  _____  f3  _____
        \    /     \    /     \    /     \    /
     b0  \  /  b1   \  /   b2  \  /  b3   \  /   b4
          \/         \/         \/         \/
          /\         /\         /\         /\
         /  \       /  \       /  \       /  \
  */

    sPEQ peq;
    peq.Q = 1.0 / sqrt(2.0); // we take 0.707 as Q-factor to have zero gain at the crossover-point
    peq.gain = 1.0;
    float samplerate = config->GetUint(MP_ID::SAMPLERATE);
    data[0] = channel;

    // calculate coeffs for high-cut (low-pass)
    peq.type = 6;
    peq.fc = freq[0];
    RecalcFilterCoefficients_PEQ(&peq);
    data[1] = peq.a[0];
    data[2] = peq.a[1];
    data[3] = peq.a[2];
    data[4] = -peq.b[1];
    data[5] = -peq.b[2];

    for (int i = 1; i < 4; i++)
    {
        // inner bands: calculate low- and high-cut

        // calculate coeffs for low-cut (high-pass)
        peq.type = 7;
        peq.fc = freq[i - 1];
        RecalcFilterCoefficients_PEQ(&peq);
        data[6 + ((i - 1) * 10) + 0] = peq.a[0];
        data[6 + ((i - 1) * 10) + 1] = peq.a[1];
        data[6 + ((i - 1) * 10) + 2] = peq.a[2];
        data[6 + ((i - 1) * 10) + 3] = -peq.b[1];
        data[6 + ((i - 1) * 10) + 4] = -peq.b[2];

        // calculate coeffs for high-cut (low-pass)
        peq.type = 6;
        peq.fc = freq[i];
        RecalcFilterCoefficients_PEQ(&peq);
        data[6 + ((i - 1) * 10) + 5] = peq.a[0];
        data[6 + ((i - 1) * 10) + 6] = peq.a[1];
        data[6 + ((i - 1) * 10) + 7] = peq.a[2];
        data[6 + ((i - 1) * 10) + 8] = -peq.b[1];
        data[6 + ((i - 1) * 10) + 9] = -peq.b[2];
    }

    // Band 5: calculate coeffs for low-cut (high-pass)
    peq.type = 7;
    peq.fc = freq[3];
    RecalcFilterCoefficients_PEQ(&peq);
    data[36] = peq.a[0];
    data[37] = peq.a[1];
    data[38] = peq.a[2];
    data[39] = -peq.b[1];
    data[40] = -peq.b[2];
}

void FxMath::fxCalcParameters_DynamicEQ(float data[], int band, int type, float frequency, float staticGain, float maxDynamicGain, float Q, float threshold, float ratio, float attack, float release)
{
    data[0] = band;
    data[1] = type;

    // set control-type
    switch (type)
    {
        case 1: // Peak-Filter
            // here the control-filter has to be a band-pass
            data[2] = 4;
            break;
        case 2: // Low-Shelf
            // here the control-filter has to be a low-pass
            data[2] = 6;
            break;
        case 3: // High-Shelf
            // here the control-filter has to be a high-pass
            data[2] = 7;
            break;
        default:
            data[2] = 4; // dont send an uninitialized value for all other types
            break;
    }

    data[3] = frequency;
    data[4] = staticGain;
    data[5] = maxDynamicGain;
    data[6] = Q;
    data[7] = threshold;
    data[8] = ratio;

    float fs = (float)config->GetUint(MP_ID::SAMPLERATE) / (float)DSP_SAMPLES_IN_BUFFER; // DSP calculates once per buffer
    data[9] = 1.0f - exp(-1000.0f / (fs * attack)); // convert ms to coeff
    data[10] = 1.0f - exp(-1000.0f / (fs * release)); // convert ms to coeff
}

void FxMath::fxCalcParameters_GuitarAmp(float data[], float preAmp, float buzz, float punch, float crunch, float drive, float level, float even, float odd, bool cabinet)
{
    // for now we are sending only Gain-Parameters
    data[0] = 0; // FX_GA_MSG_GAINS = 0
    data[1] = 2; // channel: 0=left, 1=right, 2=both

    data[2] = helper->db2lin((3.6f * preAmp) - 6.0f);  // 0..10 -> -6dB .. 30dB
    data[3] = helper->db2lin((2.4f * buzz) - 12.0f);   // 0..10 -> -12 .. 12dB
    data[4] = helper->db2lin((2.4f * punch) - 12.0f);  // 0..10 -> -12 .. 12dB
    data[5] = helper->db2lin((2.4f * crunch) - 12.0f); // 0..10 -> -12 .. 12dB
    data[6] = helper->db2lin((2.4f * drive) - 6.0f);   // 0..10 -> -6 .. 18dB
    data[7] = (level <= 0.0f) ? 0.0f : helper->db2lin(4.0f * (level - 5.0f)); // off, -16 .. 20dB
    data[8] = 0.04f * even; // 0..10 -> 0 .. 0.4
    data[9] = 1.0f - (0.09f * odd); // 0..10 -> 0.1 .. 1.0
    data[10] = cabinet ? 1.0f : 0.0f; // on / off
}

void FxMath::fxCalcParameters_DeFeedback(float data[], float sensitiviy, float maxDepth, float notchBandwidth, float numberOfFilters, float fixedFilters, float holdTime, float releaseRate, bool safetyGain)
{
    data[0] = sensitiviy;
    data[1] = maxDepth;
    data[2] = notchBandwidth;
    data[3] = numberOfFilters;
    data[4] = fixedFilters;
    data[5] = holdTime;
    data[6] = releaseRate;
    data[7] = safetyGain ? 1.0f : 0.0f;
}

void FxMath::fxCalcParameters_SurroundUpmixer(float data[], float CenterAmount, float FrontWidth, float PrimaryGain, float FrontAmbience, float AntiPhasetoRear, float RearAmbience, float RearDirect, float RearDelay, float DecorrelationGain, float ReverbSend, float RT60, float ReverbRear, float ReverbFront)
{
    data[0] = CenterAmount;
    data[1] = FrontWidth;
    data[2] = PrimaryGain;
    data[3] = FrontAmbience;
    data[4] = AntiPhasetoRear;
    data[5] = RearAmbience;
    data[6] = RearDirect;
    data[7] = RearDelay;
    data[8] = DecorrelationGain;
    data[9] = ReverbSend;
    data[10] = RT60;
    data[11] = ReverbRear;
    data[12] = ReverbFront;
}

void FxMath::fxCalcParameters_RoomCal(float data[], int numberOfPEQs, bool performCalibration, bool resetParameters, int numberOfMics, float maximumFrequency)
{
    data[0] = numberOfPEQs;
    data[1] = performCalibration ? 1.0f : 0.0f;
    data[2] = resetParameters ? 1.0f : 0.0f;
    data[3] = numberOfMics;
    data[4] = maximumFrequency;
}

// packet-format: see fxRoom.h of OpenAudioDSP
void FxMath::fxCalcParameters_Room(float data[35], float size, float rt60Ms, float bass, float high, float predelayMs, float diffusion, float earlyDb, float lateDb, float width, float lowCut, float highCut, float dry)
{
    const float samplerate = config->GetUint(MP_ID::SAMPLERATE);
    const float lowPassFactor = -2.0f * PI / samplerate; // coefficient of a one-pole low-pass: 1 - e^(-2 * pi * f / fs)

    data[0] = size;
    data[1] = predelayMs * samplerate / 1000.0f;
    data[2] = 0.7f * diffusion;
    data[3] = dry;
    data[4] = earlyDb <= -60.0f ? 0.0f : powf(10.0f, earlyDb / 20.0f);
    data[5] = lateDb <= -60.0f ? 0.0f : powf(10.0f, lateDb / 20.0f);
    data[6] = width;
    data[7] = 1.0f - expf(lowPassFactor * lowCut);
    data[8] = 1.0f - expf(lowPassFactor * highCut);
    data[9] = 1.0f - expf(lowPassFactor * 200.0f); // split between lows and mids
    data[10] = 1.0f - expf(lowPassFactor * 5000.0f); // split between mids and highs

    // every delay-line of the feedback-network needs its own gain to reach -60dB after RT60
    const float lineDelays[8] = {887, 1013, 1151, 1303, 1483, 1669, 1873, 2111}; // samples at size 1.0
    for (uint line = 0; line < 8; line++)
    {
        const float exponent = -3.0f * roundf(lineDelays[line] * size) / (samplerate * rt60Ms / 1000.0f);
        data[11 + line] = powf(10.0f, exponent / bass);
        data[19 + line] = powf(10.0f, exponent);
        data[27 + line] = powf(10.0f, exponent / high);
    }
}

}
