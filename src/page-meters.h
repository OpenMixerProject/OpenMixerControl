#pragma once

#include "enum.h"
#include "page.h"

using namespace std;
using enum MP_ID;

namespace OMC
{

// Levels, faders, mute and solo of all channels. Up/Down selects inputs, outputs or the signals of the DSPs without a channel
class PageMeters : public Page
{
    private:

        static constexpr uint VIEWS = 3;
        static constexpr int METER_Y = 24, METER_H = 246;

        struct sStrip
        {
                int vchannel;    // -1: extraMeter
                uint extraMeter; // index of state->extraMeterDecay
                String name;
                MeterBar meter;
        };

        Canvas canvas;
        vector<sStrip> strips;
        uint view = 0;
        int stripWidth = 1;
        vector<pair<int, String>> headers; // position and text

    public:

        PageMeters(PageBaseParameter* pagebasepar) : Page(pagebasepar)
        {
            nextPage = X32_PAGE::RTA;
            tabLayer0 = objects.maintab;
            tabIndex0 = 6;
        }

        void OnInit() override
        {
            canvas.Attach(objects.meters_canvas, [this](Canvas& c)
                { Draw(c); });
            LoadView();
        }

        void OnShow() override
        {
            LoadView();
            if (AreEncodersOccupied())
            {
                return;
            }
            ResetEncoderBinding();
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_1, MixerparameterAction::CHANGE, MONITOR_VOLUME);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, MixerparameterAction::RESET, MONITOR_VOLUME);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_2, MixerparameterAction::CHANGE, SOLO_TAPPOINT);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_2, MixerparameterAction::CLEAR_SOLO, SOLO_ACTIVE);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_4, MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_VOLUME);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_4, MixerparameterAction::TOGGLE_SELECTED_CHANNEL, CHANNEL_MUTE);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_3, MixerparameterAction::TOGGLE_SELECTED_CHANNEL, CHANNEL_SOLO);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_5, MixerparameterAction::CHANGE, CHANNEL_VOLUME, (uint)X32_VCHANNEL_BLOCK::MAINSUB);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_5, MixerparameterAction::TOGGLE, CHANNEL_MUTE, (uint)X32_VCHANNEL_BLOCK::MAINSUB);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_6, MixerparameterAction::CHANGE, CHANNEL_VOLUME, (uint)X32_VCHANNEL_BLOCK::MAIN);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_6, MixerparameterAction::TOGGLE, CHANNEL_MUTE, (uint)X32_VCHANNEL_BLOCK::MAIN);
        }

        void OnChange(bool force_update) override
        {
            if (ChangeLayer(view, VIEWS))
            {
                LoadView();
                return;
            }
            if (force_update)
            {
                canvas.Invalidate();
                return;
            }
            canvas.BeginChanges();
            for (const sStrip& strip : strips)
            {
                if (strip.vchannel >= 0 && config->HasParametersChanged({CHANNEL_SOLO, CHANNEL_MUTE, CHANNEL_VOLUME, CHANNEL_COLOR}, strip.vchannel))
                {
                    canvas.Invalidate(strip.meter.x - 2, 0, stripWidth, canvas.Height());
                }
            }
            canvas.EndChanges();
        }

        void OnUpdateMeters() override
        {
            canvas.BeginChanges();
            for (sStrip& strip : strips)
            {
                float level = -120.0f;
                if (strip.vchannel >= 0)
                {
                    level = config->GetFloat(CHANNEL_METER_DECAYED_POST_GAIN, strip.vchannel);
                }
                else if (state->extraMeterDecay[strip.extraMeter] > 0)
                {
                    level = 20.0f * log10f(state->extraMeterDecay[strip.extraMeter] / 2147483648.0f);
                }
                strip.meter.Set(canvas, level);
            }
            canvas.EndChanges();
        }

    private:

        void LoadView()
        {
            static const char* titles[VIEWS] = {"Inputs", "Outputs", "DSP signals"};
            SetHint(titles[view], view, VIEWS);
            strips.clear();
            headers.clear();

            struct sBlock
            {
                    const char* title;
                    int first;
                    uint count;
                    const char* prefix;
            };
            vector<sBlock> blocks;
            switch (view)
            {
                case 0:
                    blocks = {{"Channel 1-32", 0, 32, ""}, {"AUX", 32, 8, ""}, {"FX Return", 40, 8, ""}};
                    break;
                case 1:
                    blocks = {{"Mixbus", 48, 16, ""}, {"Matrix", 64, 6, ""}, {"DCA", 72, 8, ""}, {"Sub", 71, 1, "Sub"}, {"Main", 80, 1, "Main"}};
                    break;
                default:
                    blocks = {{"FX Insert Return", -1, 8, "FX"}, {"DSP2 AUX", -9, 8, ""}, {"Monitor / Talkback", -17, 3, ""}};
                    break;
            }

            uint total = 0;
            for (const sBlock& block : blocks)
            {
                total += block.count;
            }
            const int gap = 6;
            stripWidth = (canvas.Width() - 34 - gap * (int)blocks.size()) / (int)total;
            const int meterWidth = min(26, stripWidth - 4);

            int x = 30;
            for (const sBlock& block : blocks)
            {
                headers.push_back({x, block.title});
                for (uint i = 0; i < block.count; i++)
                {
                    static const char* aux[] = {"Lnx L", "Lnx R", "Surr. C", "Surr. L", "Surr. R", "Subw.", "Osc 1", "Osc 2", "Mon L", "Mon R", "Talkb."};
                    sStrip strip = {-1, 0, String(block.prefix), MeterBar(x + 2, METER_Y, meterWidth, METER_H)};
                    if (block.first >= 0)
                    {
                        strip.vchannel = block.first + i;
                        if (block.count > 1)
                        {
                            strip.name = String(i + 1);
                        }
                    }
                    else
                    {
                        // first = -1 - index of the extraMeter
                        strip.extraMeter = -1 - block.first + i;
                        if (strip.extraMeter < 8)
                        {
                            strip.name = String(i / 2 + 5) + (i % 2 ? "R" : "L");
                        }
                        else
                        {
                            strip.name = aux[strip.extraMeter - 8];
                        }
                    }
                    strips.push_back(strip);
                    x += stripWidth;
                }
                x += gap;
            }
            canvas.Invalidate();
        }

        void Draw(Canvas& c)
        {
            for (const auto& [x, title] : headers)
            {
                c.Text(x + 2, 6, 160, title, UiColor::Text(), LV_TEXT_ALIGN_LEFT, &lv_font_montserrat_12);
            }
            for (int db = -60; db <= 0; db += 10)
            {
                c.Text(0, METER_Y + METER_H - 6 + (db + 60) * -METER_H / 60, 26, String(db), UiColor::Dim(), LV_TEXT_ALIGN_RIGHT);
            }

            const uint selected = config->GetUint(SELECTED_CHANNEL);
            for (const sStrip& strip : strips)
            {
                const MeterBar& m = strip.meter;
                if (!c.IsVisible(m.x - 2, 0, stripWidth, c.Height()))
                {
                    continue;
                }
                m.Draw(c);
                const bool isSelected = strip.vchannel == (int)selected;
                c.Text(m.x - 6, METER_Y + METER_H + 6, m.w + 12, strip.name, isSelected ? UiColor::Accent() : UiColor::Text(), LV_TEXT_ALIGN_CENTER);
                if (strip.vchannel < 0)
                {
                    continue;
                }

                // fader
                const float volume = max(CHANNEL_VOLUME_MIN, config->GetFloat(CHANNEL_VOLUME, strip.vchannel));
                c.Fill(m.x - 1, METER_Y + METER_H - 3 - (int)((volume - CHANNEL_VOLUME_MIN) / (10.0f - CHANNEL_VOLUME_MIN) * (METER_H - 6)), m.w + 2, 4, UiColor::Text());

                const bool mute = config->GetBool(CHANNEL_MUTE, strip.vchannel), solo = config->GetBool(CHANNEL_SOLO, strip.vchannel);
                c.Fill(m.x, METER_Y + METER_H + 22, m.w, 11, mute ? UiColor::Red() : UiColor::Off());
                c.Text(m.x - 4, METER_Y + METER_H + 22, m.w + 8, "M", mute ? UiColor::Text() : UiColor::Axis(), LV_TEXT_ALIGN_CENTER);
                c.Fill(m.x, METER_Y + METER_H + 36, m.w, 11, solo ? UiColor::Accent() : UiColor::Off());
                c.Text(m.x - 4, METER_Y + METER_H + 36, m.w + 8, "S", solo ? lv_color_hex(0x101010) : UiColor::Axis(), LV_TEXT_ALIGN_CENTER);
            }
        }
};

}
