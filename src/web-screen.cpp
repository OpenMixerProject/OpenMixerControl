#include "web-screen.h"

#include <algorithm>
#include <cstring>

#include "../lib_ext/doctest/doctest/doctest.h"

namespace OMC
{

WebScreen::~WebScreen()
{
    SetActive(false);
}

void WebScreen::SetActive(bool active)
{
    if (active == (display != nullptr))
    {
        return;
    }

    if (active)
    {
        lv_display_t* defaultDisplay = lv_display_get_default();
        if (!defaultDisplay)
        {
            return;
        }

        display = defaultDisplay;
        Allocate(lv_display_get_horizontal_resolution(display), lv_display_get_vertical_resolution(display));
        lv_display_add_event_cb(display, OnFlush, LV_EVENT_FLUSH_START, this);

        // draw everything once to get a complete picture
        lv_obj_invalidate(lv_display_get_screen_active(display));
    }
    else
    {
        lv_display_remove_event_cb_with_user_data(display, OnFlush, this);
        display = nullptr;
        Free();
    }
}

void WebScreen::Allocate(int w, int h)
{
    std::lock_guard<std::mutex> lock(mutex);
    width = w;
    height = h;
    tilesX = (w + TILE_WIDTH - 1) / TILE_WIDTH;
    tilesY = (h + TILE_HEIGHT - 1) / TILE_HEIGHT;
    copy.assign((size_t)w * h, 0);
    lineBuffer.resize(w);
    tileVersion.assign((size_t)tilesX * tilesY, 0);
}

void WebScreen::Free()
{
    std::lock_guard<std::mutex> lock(mutex);
    width = height = tilesX = tilesY = 0;
    std::vector<uint16_t>().swap(copy);
    std::vector<uint16_t>().swap(lineBuffer);
    tileVersion.clear();
}

// LVGL is about to write an area to the display
void WebScreen::OnFlush(lv_event_t* event)
{
    WebScreen* screen = static_cast<WebScreen*>(lv_event_get_user_data(event));
    const lv_area_t* area = static_cast<const lv_area_t*>(lv_event_get_param(event));
    lv_draw_buf_t* buffer = lv_display_get_buf_active(screen->display);
    if (!area || !buffer || !buffer->data)
    {
        return;
    }

    const int w = lv_area_get_width(area);
    const int h = lv_area_get_height(area);
    const int bytesPerPixel = lv_color_format_get_size(lv_display_get_color_format(screen->display));
    const uint8_t* pixels = buffer->data;

    // partial rendering: the buffer contains only this area. Direct rendering: it contains the whole display
    if ((int)buffer->header.w != w || (int)buffer->header.h != h)
    {
        pixels += area->y1 * buffer->header.stride + area->x1 * bytesPerPixel;
    }

    screen->Capture(area->x1, area->y1, w, h, pixels, buffer->header.stride, bytesPerPixel);
}

void WebScreen::Capture(int x, int y, int w, int h, const uint8_t* pixels, uint32_t stride, int bytesPerPixel)
{
    std::lock_guard<std::mutex> lock(mutex);

    if (copy.empty() || x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > width || y + h > height || bytesPerPixel < 2)
    {
        return;
    }

    const int firstTile = x / TILE_WIDTH;
    const int lastTile = (x + w - 1) / TILE_WIDTH;

    for (int row = 0; row < h; row++, pixels += stride)
    {
        const uint16_t* source = reinterpret_cast<const uint16_t*>(pixels);
        if (bytesPerPixel > 2) // BGR888 or XRGB8888 (PC simulator)
        {
            for (int i = 0; i < w; i++)
            {
                const uint8_t* p = pixels + i * bytesPerPixel;
                lineBuffer[i] = ((p[2] & 0xF8) << 8) | ((p[1] & 0xFC) << 3) | (p[0] >> 3);
            }
            source = lineBuffer.data();
        }

        uint16_t* target = &copy[(size_t)(y + row) * width];
        uint32_t* version = &tileVersion[(size_t)((y + row) / TILE_HEIGHT) * tilesX];

        for (int tile = firstTile; tile <= lastTile; tile++)
        {
            const int from = std::max(x, tile * TILE_WIDTH);
            const int to = std::min(x + w, (tile + 1) * TILE_WIDTH);
            const size_t bytes = (to - from) * sizeof(uint16_t);

            // version 0: first picture, has to be sent even if it is black like the empty copy
            if (version[tile] == 0 || memcmp(target + from, source + (from - x), bytes) != 0)
            {
                memcpy(target + from, source + (from - x), bytes);
                version[tile]++;
            }
        }
    }
}

// Every block starts with three bytes: column, row and number of tiles (side by side), followed by the pixels
bool WebScreen::Encode(std::vector<uint32_t>& sent, std::vector<uint8_t>& out, size_t maxBytes)
{
    for (int row = 0;; row++)
    {
        // the lock is released after every row of tiles, so the main thread never has to wait for long
        std::lock_guard<std::mutex> lock(mutex);

        if (row >= tilesY)
        {
            return false;
        }
        if (sent.size() != tileVersion.size())
        {
            sent.assign(tileVersion.size(), 0);
        }

        for (int column = 0; column < tilesX; column++)
        {
            const size_t first = (size_t)row * tilesX;
            if (tileVersion[first + column] == sent[first + column])
            {
                continue;
            }
            if (out.size() >= maxBytes)
            {
                return true;
            }

            int count = 0;
            while (column + count < tilesX && tileVersion[first + column + count] != sent[first + column + count])
            {
                sent[first + column + count] = tileVersion[first + column + count];
                count++;
            }

            const int x = column * TILE_WIDTH;
            const int y = row * TILE_HEIGHT;
            out.push_back(column);
            out.push_back(row);
            out.push_back(count);
            EncodeBlock(&copy[(size_t)y * width + x], width,
                std::min(count * TILE_WIDTH, width - x), std::min(TILE_HEIGHT, height - y), out);

            column += count;
        }
    }
}

// Lossless compression, made for user interfaces (large areas, vertical structures, few colors). Bytes:
//   0x00..0x3F  n + 1 new pixels follow (RGB565, low byte first)
//   0x40..0x7F  repeat the previous pixel n + 1 times       (n = 63: add the next byte)
//   0x80..0xBF  copy n + 1 pixels from the line above       (n = 63: add the next byte)
//   0xC0..0xFF  one pixel with a recently used color, n = index in the color table
void WebScreen::EncodeBlock(const uint16_t* pixels, int stride, int w, int h, std::vector<uint8_t>& out)
{
    uint16_t colors[64] = {};
    uint16_t previous = 0;
    size_t newPixels = 0; // position of the last "new pixels" byte, 0 = none

    auto length = [&out](uint8_t command, int count)
    {
        if (count < 64)
        {
            out.push_back(command | (count - 1));
        }
        else
        {
            out.push_back(command | 63);
            out.push_back(count - 64);
        }
    };

    for (int y = 0; y < h; y++, pixels += stride)
    {
        const uint16_t* above = y > 0 ? pixels - stride : nullptr;

        for (int x = 0; x < w;)
        {
            const int limit = std::min(w - x, 64 + 255);
            int repeat = 0;
            while (repeat < limit && pixels[x + repeat] == previous)
            {
                repeat++;
            }

            int same = 0;
            if (above && repeat < limit)
            {
                while (same < limit && pixels[x + same] == above[x + same])
                {
                    same++;
                }
            }

            if (repeat > 0 || same > 0)
            {
                if (repeat >= same)
                {
                    length(0x40, repeat);
                    x += repeat;
                }
                else
                {
                    length(0x80, same);
                    x += same;
                    previous = pixels[x - 1];
                }
                newPixels = 0;
                continue;
            }

            const uint16_t color = pixels[x++];
            const uint8_t hash = (color ^ (color >> 5) ^ (color >> 11)) & 63;
            previous = color;

            if (colors[hash] == color)
            {
                out.push_back(0xC0 | hash);
                newPixels = 0;
                continue;
            }

            colors[hash] = color;
            if (newPixels && out[newPixels] < 63)
            {
                out[newPixels]++;
            }
            else
            {
                newPixels = out.size();
                out.push_back(0);
            }
            out.push_back(color & 0xFF);
            out.push_back(color >> 8);
        }
    }
}

// counterpart of the decoder in web/app.js
static size_t DecodeBlock(const std::vector<uint8_t>& in, size_t pos, uint16_t* pixels, int stride, int w, int h)
{
    uint16_t colors[64] = {};
    uint16_t previous = 0;
    for (int i = 0; i < w * h;)
    {
        uint8_t code = in.at(pos++);
        int n = code & 63;
        auto put = [&](uint16_t c)
        { REQUIRE(i < w * h); pixels[(i / w) * stride + i % w] = previous = c; i++; };
        auto color = [&](uint16_t c)
        { return (c ^ (c >> 5) ^ (c >> 11)) & 63; };
        switch (code >> 6)
        {
            case 0:
                for (n++; n > 0; n--, pos += 2)
                {
                    put(in.at(pos) | (in.at(pos + 1) << 8));
                    colors[color(previous)] = previous;
                }
                break;
            case 1:
                if (n == 63)
                {
                    n += in.at(pos++);
                }
                for (n++; n > 0; n--)
                {
                    put(previous);
                }
                break;
            case 2:
                if (n == 63)
                {
                    n += in.at(pos++);
                }
                for (n++; n > 0; n--)
                {
                    put(pixels[(i / w - 1) * stride + i % w]);
                }
                break;
            case 3: put(colors[n]); break;
        }
    }
    return pos;
}

TEST_CASE("WebScreen: changed tiles are transmitted without loss")
{
    const int w = 100, h = 40; // not a multiple of the tile size
    std::vector<uint16_t> picture(w * h), received(w * h, 0x1234);
    std::vector<uint32_t> sent;
    WebScreen screen;
    screen.Allocate(w, h);

    auto transmit = [&](size_t maxBytes)
    {
        size_t tiles = 0;
        for (bool more = true; more;)
        {
            std::vector<uint8_t> data;
            more = screen.Encode(sent, data, maxBytes);
            for (size_t pos = 0; pos < data.size();)
            {
                int x = data[pos] * WebScreen::TILE_WIDTH, y = data[pos + 1] * WebScreen::TILE_HEIGHT;
                int count = data[pos + 2];
                tiles += count;
                pos = DecodeBlock(data, pos + 3, &received[y * w + x], w,
                    std::min(count * WebScreen::TILE_WIDTH, w - x), std::min(WebScreen::TILE_HEIGHT, h - y));
            }
        }
        return tiles;
    };
    auto capture = [&](int x, int y, int cw, int ch)
    {
        screen.Capture(x, y, cw, ch, (const uint8_t*)&picture[y * w + x], w * 2, 2);
    };

    // a black display is transmitted as well
    capture(0, 0, w, h);
    CHECK(transmit(100000) == 4 * 3);
    CHECK(received == picture);

    // noise, areas and vertical lines
    uint32_t random = 1;
    for (int i = 0; i < w * h; i++)
    {
        random = random * 1103515245 + 12345;
        picture[i] = (i < 1200) ? random >> 16 : (i < 2400) ? 0xF800
                                                            : (i % w % 7 ? 0 : 0xFFFF);
    }
    capture(0, 0, w, h);
    transmit(50); // many small messages
    CHECK(received == picture);

    // the same content again does not cause any traffic
    capture(0, 0, w, h);
    CHECK(transmit(100000) == 0);

    // only the tile with the change is sent
    picture[20 * w + 40] ^= 0x0841;
    capture(33, 18, 20, 5);
    CHECK(transmit(100000) == 1);
    CHECK(received == picture);
}

}
