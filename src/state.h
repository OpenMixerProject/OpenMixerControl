#pragma once

#include <chrono>
#include <stdint.h>
#include <time.h>
#include "defines.h"
#include "../lib/WString.h"
#include "helper.h"

namespace OMC
{

// Class for holding only "temporary" state data during runtime
class State
{

    public:

        bool bodyless = false;
        bool raspi = false;
        bool bodyless_with_surface_and_adda = true;

        bool IsRunnigOnRealMixer() {
            return !bodyless && !raspi && !bodyless_with_surface_and_adda;
        }

        // the console was started without a stored configuration: offer the one of the USB-thumbdrive
        bool offerUsbConfig = false;

        time_t autosaveTime = 0; // last successful autosave, 0 = none since the start

        // DSPs

        float dspLoad[2];
        float dspFreeHeapWords[2];
        float dspAudioGlitchCounter[2];
        float dspVersion[2];

        srDspChannel rChannel[MAX_EQ_CHANNELS];

        // peaks of the DSP-signals without a vchannel: FX-Insert 1-8, DSP2-Aux 1-8, Monitor L/R and Talkback
        uint32_t extraMeter[EXTRA_METERS] = {};
        uint32_t extraMeterDecay[EXTRA_METERS] = {};

        // spectrum of DSP2: 64 logarithmic bands, amplitude with full-scale = 2^31 (see rta.c of OpenAudioDSP)
        float rtaData[RTA_BANDS] = {};

        bool x32core_lcdmode_setup;
        uint8_t ledbrightness = LED_BRIGHTNESS_4;

        // DEBUG
        uint8_t debugvalue = 0;
        uint8_t debugvalue2 = 0;
        bool dsp_disable_activity_light = false;
        bool dsp_disable_readout = false;
        bool surface_disable_lcd_update = false;
        bool surface_disable_meter_update = false;

        uint simulator_last_key = 0;
        // \DEBUG

        uint32_t fpga_spi_speed = 0;
        uint32_t dsp_spi_config_speed = 0;
        uint32_t dsp_spi_speed = 0;
};


}
