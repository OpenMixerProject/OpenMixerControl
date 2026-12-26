#pragma once

#include "page-routing-base.h"

namespace OMC
{

class PageRoutingChannels : public PageRoutingBase
{
    public:

        PageRoutingChannels(PageBaseParameter* pagebasepar) : PageRoutingBase(pagebasepar, ROUTING_STAGE::DSP_INPUT)
        {
            prevPage = X32_PAGE::ROUTING_FPGA;
            nextPage = X32_PAGE::ROUTING_DSP2;
        }
};

}
