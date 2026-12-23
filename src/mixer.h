#pragma once

#include <map>
#include <vector>

#include "external.h"
#include "defines.h"
#include "config.h"
#include "types.h"
#include "base.h"

#include "helper.h"

#include "surface.h"

#include "dsp1.h"
#include "fpga.h"
#include "adda.h"
#include "card.h"

using namespace std;
using enum MP_ID;

namespace OMC
{

class Mixer : public X32Base
{
    private:

        // solo is (somewhere) activated
        bool solo = false;

        // program that is currently running on DSP2 (0 = --D2, 1 = --D2b). The constructor of DSP1 loads program 0
        uint loadedDsp2Program = 0;

        // last common values of linked matrices
        map<pair<MP_ID, uint>, float> linkedValues;

        void halSendGain(uint8_t dspChannel);
        void SyncLinkedMatrices();

    public:
                  
        Fpga* fpga;
        Adda* adda;
        Card* card;
        DSP1* dsp;

        String debugText;

        Mixer(X32BaseParameter* basepar);
        void Init();
        void Tick100ms();

        void SetBusSend(uint8_t vChannelIndex, uint8_t index, float value);        
        String GetCardModelString();

        void ClearSolo();
        bool IsSoloActivated();

        void Sync();
        uint8_t halGetDspInputSource(uint8_t dspChannel);
};

}