#pragma once



#include <stdint.h>

#include "defines.h"
#include "base.h"

using namespace std;
using enum MP_ID;

#include "artnet/artnet.h"

namespace OMC
{
    class Artnet : public X32Base
    {
        public:
            Artnet(X32BaseParameter* basepar);
            void Init();
            void Tick(); // called every 50ms
            void Sync();
            void SetChannel(uint16_t channel, float value, float timeMs);
            //float GetValue(uint16_t channel);

        private:
            artnet_node node = nullptr;
            uint8_t dmxOutput[MAX_ARTNET_CHANNELS] = {};
            float dmx[MAX_ARTNET_CHANNELS] = {};
            float dmxDest[MAX_ARTNET_CHANNELS] = {};
            float dmxStep[MAX_ARTNET_CHANNELS] = {}; // has the sign of the fade (positive = fade in, negative = fade out)
    };
}