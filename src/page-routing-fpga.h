#pragma once

#include "page-routing-base.h"

namespace OMC
{

class PageRoutingFpga : public PageRoutingBase
{
    public:

        PageRoutingFpga(PageBaseParameter* pagebasepar) : PageRoutingBase(pagebasepar, ROUTING_STAGE::FPGA)
        {
            prevPage = X32_PAGE::ROUTING;
            nextPage = X32_PAGE::ROUTING_DSP1;
        }
};

}
