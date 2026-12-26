#pragma once

#include "page-routing-base.h"

namespace OMC
{

class PageRoutingDsp : public PageRoutingBase
{
    public:

        PageRoutingDsp(PageBaseParameter* pagebasepar) : PageRoutingBase(pagebasepar, ROUTING_STAGE::DSP_OUTPUT)
        {
            prevPage = X32_PAGE::ROUTING_DSP1;
            nextPage = X32_PAGE::NONE;
        }
};

}
