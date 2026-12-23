#pragma once

#include <cstdint>
#include <mutex>
#include <vector>

#include "../lib_ext/lvgl/lvgl.h"

namespace OMC
{

/// @brief Streams the content of the LVGL display to the web interface.
///
/// LVGL reports every redrawn area shortly before it is written to the display. The pixels are compared
/// with a copy of the display (RGB565) and only tiles with a different content are marked as changed.
/// Every client remembers which version of a tile it has already received. So a slow connection skips
/// intermediate pictures and never builds up a delay.
///
/// Without a client there is neither a copy of the display nor any additional load.
class WebScreen
{
    public:

        static constexpr int TILE_WIDTH = 32;
        static constexpr int TILE_HEIGHT = 16;

        // ---- main thread (LVGL) ----

        ~WebScreen();
        void SetActive(bool active);

        // ---- any thread ----

        /// @brief Appends changed tiles to "out" until about maxBytes are reached.
        /// @param sent versions of the tiles this client has already received (empty = send everything)
        /// @return true if there are more changed tiles left
        bool Encode(std::vector<uint32_t>& sent, std::vector<uint8_t>& out, size_t maxBytes);

        /// @brief Copies an area of pixels and marks the changed tiles (public for the tests)
        void Capture(int x, int y, int w, int h, const uint8_t* pixels, uint32_t stride, int bytesPerPixel);
        void Allocate(int w, int h);
        void Free();

        /// @brief Compresses a block of pixels, see web-screen.cpp for the format
        static void EncodeBlock(const uint16_t* pixels, int stride, int w, int h, std::vector<uint8_t>& out);

    private:

        static void OnFlush(lv_event_t* event);

        lv_display_t* display = nullptr; // not null: the event is registered

        std::mutex mutex;
        int width = 0;
        int height = 0;
        int tilesX = 0;
        int tilesY = 0;
        std::vector<uint16_t> copy;          // current content of the display
        std::vector<uint16_t> lineBuffer;    // converted line for displays with more than 16 bit
        std::vector<uint32_t> tileVersion;   // incremented with every change, 0 = never captured
};

}
