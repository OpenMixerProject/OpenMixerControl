#pragma once

#include <functional>
#include <vector>
#include "pagebindings.h"

namespace OMC
{

// Colors of the graphics, same as in the styles of the EEZ-project
namespace UiColor
{
inline lv_color_t Grid()
{
    return lv_color_hex(0x2d343c);
}
inline lv_color_t Axis()
{
    return lv_color_hex(0x5b646e);
}
inline lv_color_t Text()
{
    return lv_color_hex(0xe9edf1);
}
inline lv_color_t Dim()
{
    return lv_color_hex(0x97a1ac);
}
inline lv_color_t Accent()
{
    return lv_color_hex(0xf0a020);
}
inline lv_color_t Shade()
{
    return lv_color_hex(0x4a3512);
}
inline lv_color_t Off()
{
    return lv_color_hex(0x20262d);
}
inline lv_color_t Green()
{
    return lv_color_hex(0x38b45a);
}
inline lv_color_t Yellow()
{
    return lv_color_hex(0xe8c832);
}
inline lv_color_t Red()
{
    return lv_color_hex(0xd8403a);
}

// same order as X32_COLOR
inline lv_color_t Channel(uint color)
{
    static const uint32_t colors[] = {0x3a424b, 0xe0403a, 0x38b45a, 0xe8c832, 0x3a78e0, 0xd050c0, 0x30b8c8, 0xe9edf1};
    return lv_color_hex(colors[color % 8]);
}
}

// Draws directly into a panel of the EEZ-project (style "ui_canvas"). Compared to many single LVGL-objects only the
// changed parts have to be redrawn, which is important for the meters on the slow CPU of the console.
// All coordinates are relative to the upper left corner of the panel.
class Canvas
{
    public:
        typedef std::function<void(Canvas&)> DrawFunction;

        void Attach(lv_obj_t* panel, DrawFunction drawFunction)
        {
            obj = panel;
            draw = std::move(drawFunction);
            lv_obj_add_event_cb(obj, OnDraw, LV_EVENT_DRAW_MAIN_END, this);
        }

        void Invalidate() { lv_obj_invalidate(obj); }

        void Invalidate(int x, int y, int w, int h)
        {
            if (w <= 0 || h <= 0)
            {
                return;
            }
            if (collecting)
            {
                sPart& part = parts[max(0, min((int)PARTS - 1, x / PART_WIDTH))];
                if (!part.used)
                {
                    part = {true, x, y, x + w, y + h};
                    return;
                }
                part.x1 = min(part.x1, x);
                part.y1 = min(part.y1, y);
                part.x2 = max(part.x2, x + w);
                part.y2 = max(part.y2, y + h);
                return;
            }
            lv_area_t area;
            lv_obj_get_coords(obj, &area);
            lv_area_t part = {area.x1 + x, area.y1 + y, area.x1 + x + w - 1, area.y1 + y + h - 1};
            lv_obj_invalidate_area(obj, &part);
        }

        // Many small changes at once: LVGL stores only 32 areas (LV_INV_BUF_SIZE) and redraws the whole screen if there
        // are more. So everything between BeginChanges() and EndChanges() is combined to a few neighbouring areas.
        void BeginChanges() { collecting = true; }
        void EndChanges()
        {
            collecting = false;
            for (sPart& part : parts)
            {
                if (part.used)
                {
                    Invalidate(part.x1, part.y1, part.x2 - part.x1, part.y2 - part.y1);
                }
                part.used = false;
            }
        }

        // is this part redrawn at the moment?
        bool IsVisible(int x, int y, int w, int h)
        {
            const lv_area_t& clip = layer->_clip_area;
            return originX + x <= clip.x2 && originX + x + w > clip.x1 && originY + y <= clip.y2 && originY + y + h > clip.y1;
        }

        void Fill(int x, int y, int w, int h, lv_color_t color, int radius = 0)
        {
            if (w <= 0 || h <= 0 || !IsVisible(x, y, w, h))
            {
                return;
            }
            lv_draw_fill_dsc_t dsc;
            lv_draw_fill_dsc_init(&dsc);
            dsc.color = color;
            dsc.radius = radius;
            lv_area_t area = {originX + x, originY + y, originX + x + w - 1, originY + y + h - 1};
            lv_draw_fill(layer, &dsc, &area);
        }

        void Text(int x, int y, int w, const String& text, lv_color_t color, lv_text_align_t align = LV_TEXT_ALIGN_LEFT, const lv_font_t* font = &lv_font_montserrat_10)
        {
            if (!IsVisible(x, y, w, font->line_height))
            {
                return;
            }
            lv_draw_label_dsc_t dsc;
            lv_draw_label_dsc_init(&dsc);
            dsc.text = text.c_str();
            dsc.text_local = 1; // LVGL makes a copy
            dsc.color = color;
            dsc.font = font;
            dsc.align = align;
            dsc.flag = LV_TEXT_FLAG_EXPAND; // no line-breaks
            lv_area_t area = {originX + x, originY + y, originX + x + w - 1, originY + y + font->line_height - 1};
            lv_draw_label(layer, &dsc, &area);
        }

        void Line(int x1, int y1, int x2, int y2, lv_color_t color, int width)
        {
            if (!IsVisible(min(x1, x2) - width, min(y1, y2) - width, abs(x2 - x1) + 2 * width + 1, abs(y2 - y1) + 2 * width + 1))
            {
                return;
            }
            lv_draw_line_dsc_t dsc;
            lv_draw_line_dsc_init(&dsc);
            dsc.color = color;
            dsc.width = width;
            dsc.round_start = 1;
            dsc.round_end = 1;
            dsc.p1.x = originX + x1;
            dsc.p1.y = originY + y1;
            dsc.p2.x = originX + x2;
            dsc.p2.y = originY + y2;
            lv_draw_line(layer, &dsc);
        }

        int Width() { return lv_obj_get_width(obj); }
        int Height() { return lv_obj_get_height(obj); }

    private:
        lv_obj_t* obj = nullptr;
        lv_layer_t* layer = nullptr;
        int originX = 0;
        int originY = 0;
        DrawFunction draw;

        struct sPart
        {
                bool used;
                int x1, y1, x2, y2;
        };
        static constexpr uint PARTS = 16;
        static constexpr int PART_WIDTH = 50;
        sPart parts[PARTS] = {};
        bool collecting = false;

        static void OnDraw(lv_event_t* e)
        {
            Canvas* canvas = (Canvas*)lv_event_get_user_data(e);
            lv_area_t area;
            lv_obj_get_coords(canvas->obj, &area);
            canvas->originX = area.x1;
            canvas->originY = area.y1;
            canvas->layer = lv_event_get_layer(e);
            canvas->draw(*canvas);
        }
};

// Audio-level from -60 dBFS to 0 dBFS as part of a canvas
class MeterBar
{
    public:
        int x = 0, y = 0, w = 0, h = 0;
        bool horizontal = false;

        MeterBar(int posX, int posY, int width, int height, bool isHorizontal = false) : x(posX), y(posY), w(width), h(height), horizontal(isHorizontal) {}

        int Length() const { return horizontal ? w : h; }
        int DbToPixel(float db) const { return (int)(max(0.0f, min(1.0f, (db + 60.0f) / 60.0f)) * Length() + 0.5f); }

        // redraws only the difference to the last level
        void Set(Canvas& canvas, float db)
        {
            const bool newClip = db >= -0.5f;
            const int newLevel = DbToPixel(db);
            if (newClip != clip)
            {
                clip = newClip;
                level = newLevel;
                canvas.Invalidate(x, y, w, h);
                return;
            }
            if (newLevel == level)
            {
                return;
            }
            const int low = min(level, newLevel), high = max(level, newLevel);
            level = newLevel;
            if (horizontal)
            {
                canvas.Invalidate(x + low, y, high - low, h);
            }
            else
            {
                canvas.Invalidate(x, y + h - high, w, high - low);
            }
        }

        void Draw(Canvas& canvas) const
        {
            if (clip)
            {
                canvas.Fill(x, y, w, h, UiColor::Red());
                return;
            }
            const int yellow = DbToPixel(-18.0f), red = DbToPixel(-6.0f), length = Length();
            Part(canvas, 0, min(level, yellow), UiColor::Green());
            Part(canvas, yellow, min(level, red), UiColor::Yellow());
            Part(canvas, red, level, UiColor::Accent());
            Part(canvas, level, length, UiColor::Off());
        }

    private:
        int level = 0;
        bool clip = false;

        void Part(Canvas& canvas, int from, int to, lv_color_t color) const
        {
            if (horizontal)
            {
                canvas.Fill(x + from, y, to - from, h, color);
            }
            else
            {
                canvas.Fill(x, y + h - to, w, to - from, color);
            }
        }
};

}
