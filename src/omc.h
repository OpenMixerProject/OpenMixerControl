#pragma once

#include "ctrl-server.h"
#include "ctrl-client.h"
#include "web-server.h"
#include "helper.h"

namespace OMC
{
    class OpenMixerControl
    {
        private:

            CtrlServer* server = 0;
            CtrlClient* client = 0;
            WebServer* web = 0;
            Config* config = 0;
            Helper* helper = 0;

        public:

            OpenMixerControl(X32BaseParameter* basepar, const WebOptions& webOptions);
            
            void Init();
            
            void Tick10ms();
            void Tick50ms();
            void Tick100ms();
            void Tick1000ms();

            void SimulatorButton();
    };
}