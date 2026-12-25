#pragma once
#include "page.h"
using namespace std;

namespace OMC
{

class PageAbout: public Page {
    public:
        PageAbout(PageBaseParameter* pagebasepar) : Page(pagebasepar) {
            prevPage = X32_PAGE::SETUP_SURFACE;
            nextPage = X32_PAGE::DEBUG;
            tabIndex0 = 15;
            hideEncoders = true;
        }
};

}