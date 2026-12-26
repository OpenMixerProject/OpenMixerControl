#pragma once

#include "page.h"

using namespace std;
using enum MP_ID;

namespace OMC
{

// Spectrum of DSP2 and the two oscillators
class PageRta : public Page
{
    private:

        static constexpr int GRAPH_X = 34, GRAPH_Y = 10, GRAPH_H = 288, BAR = 10, GAP = 1;
        static constexpr float MINIMUM = -90.0f; // dBFS
        static constexpr uint PEAK_TIME = 30;    // x 50ms

        Canvas canvas;
        int level[RTA_BANDS] = {};
        int peak[RTA_BANDS] = {};
        uint peakAge[RTA_BANDS] = {};
        bool hold = false;
        bool freeze = false;

    public:

        PageRta(PageBaseParameter* pagebasepar) : Page(pagebasepar)
        {
            prevPage = X32_PAGE::METERS;
            tabLayer0 = objects.maintab;
            tabIndex0 = 7;
        }

        void OnInit() override
        {
            canvas.Attach(objects.rta_canvas, [this](Canvas& c)
                { Draw(c); });
        }

        void OnShow() override
        {
            SetHint("top = 0 dBFS");
            if (AreEncodersOccupied())
            {
                return;
            }
            ResetEncoderBinding();
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_1, MixerparameterAction::CHANGE, ROUTING_DSP_OUTPUT, DSP_OUTPUT_IDX_RTA);
            config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_2, MixerparameterAction::CHANGE, ROUTING_DSP_OUTPUT_TAPPOINT, DSP_OUTPUT_IDX_RTA);
            SetCustomButton(0, "Peak hold", hold);
            SetCustomButton(1, "Freeze", freeze);
            for (uint i = 0; i < 2; i++)
            {
                config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_1, 2 + i * 2), MixerparameterAction::CHANGE, OSC_FREQUENCY, i);
                config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, 2 + i * 2), MixerparameterAction::RESET, OSC_FREQUENCY, i);
                config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_1, 3 + i * 2), MixerparameterAction::CHANGE, OSC_LEVEL, i);
                config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, 3 + i * 2), MixerparameterAction::RESET, OSC_LEVEL, i);
            }
        }

        void OnChange(bool force_update) override
        {
            if (config->HasParameterChanged(SAMPLERATE))
            {
                canvas.Invalidate();
            }
        }

        void OnChangeCustomButton(SurfaceElementId surface_element_id) override
        {
            if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_1)
            {
                hold = !hold;
                SetCustomButton(0, "Peak hold", hold);
            }
            if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_2)
            {
                freeze = !freeze;
                SetCustomButton(1, "Freeze", freeze);
            }
        }

        void OnUpdateMeters() override
        {
            if (freeze)
            {
                return;
            }

            canvas.BeginChanges();
            for (uint i = 0; i < RTA_BANDS; i++)
            {
                // DSP2 uses a Hann-window without compensation, so a full-scale sine has only half of its amplitude
                const float amplitude = state->rtaData[i];
                const float db = amplitude > 1.0f ? 20.0f * log10f(amplitude / 1073741824.0f) : -120.0f;
                const int newLevel = (int)(max(0.0f, min(1.0f, 1.0f - db / MINIMUM)) * GRAPH_H);

                int newPeak = peak[i];
                peakAge[i]++;
                if (newLevel >= peak[i])
                {
                    newPeak = newLevel;
                    peakAge[i] = 0;
                }
                else if (!hold && peakAge[i] > PEAK_TIME)
                {
                    newPeak = max(newLevel, peak[i] - 4);
                }

                if (newLevel == level[i] && newPeak == peak[i])
                {
                    continue;
                }
                const int high = max(max(level[i], newLevel), max(peak[i], newPeak)) + 2;
                const int low = min(min(level[i], newLevel), min(peak[i], newPeak)) - 1; // the line of the peak has two pixels
                level[i] = newLevel;
                peak[i] = newPeak;
                canvas.Invalidate(BandX(i), GRAPH_Y + GRAPH_H - high, BAR, high - low);
            }
            canvas.EndChanges();
        }

    private:

        static int BandX(uint band) { return GRAPH_X + 2 + (int)band * (BAR + GAP); }

        // center of a band, see rtaProcess() of DSP2: FFT with 512 points
        float BandFrequency(float band) { return config->GetUint(SAMPLERATE) / 512.0f * 255.0f * (expf(0.07f * band) - 1.0f) / 81.2694638f; }

        void Draw(Canvas& c)
        {
            for (int db = (int)MINIMUM; db <= 0; db += 10)
            {
                const int y = GRAPH_Y + (int)(GRAPH_H * db / MINIMUM);
                c.Fill(GRAPH_X, y, RTA_BANDS * (BAR + GAP) - GAP, 1, UiColor::Grid());
                c.Text(0, y - 6, GRAPH_X - 5, String(db), UiColor::Dim(), LV_TEXT_ALIGN_RIGHT);
            }

            static const int freqs[] = {100, 200, 500, 1000, 2000, 5000, 10000, 20000};
            for (int freq : freqs)
            {
                const float position = logf(freq / BandFrequency(1.0f) * (expf(0.07f) - 1.0f) + 1.0f) / 0.07f;
                if (position > RTA_BANDS)
                {
                    continue;
                }
                const int x = GRAPH_X + 2 + BAR / 2 + (int)(position * (BAR + GAP));
                c.Fill(x, GRAPH_Y + GRAPH_H, 1, 4, UiColor::Axis());
                c.Text(x - 25, GRAPH_Y + GRAPH_H + 7, 50, freq >= 1000 ? String(freq / 1000) + " kHz" : String(freq) + " Hz", UiColor::Dim(), LV_TEXT_ALIGN_CENTER);
            }

            const int yellow = (int)(GRAPH_H * (1.0f - 18.0f / -MINIMUM)), red = (int)(GRAPH_H * (1.0f - 6.0f / -MINIMUM)), bottom = GRAPH_Y + GRAPH_H;
            for (uint i = 0; i < RTA_BANDS; i++)
            {
                const int x = BandX(i);
                c.Fill(x, bottom - min(level[i], yellow), BAR, min(level[i], yellow), UiColor::Green());
                if (level[i] > yellow)
                {
                    c.Fill(x, bottom - min(level[i], red), BAR, min(level[i], red) - yellow, UiColor::Yellow());
                }
                if (level[i] > red)
                {
                    c.Fill(x, bottom - level[i], BAR, level[i] - red, UiColor::Red());
                }
                if (peak[i] > 0)
                {
                    c.Fill(x, bottom - peak[i] - 1, BAR, 2, UiColor::Text());
                }
            }
        }
};

}
