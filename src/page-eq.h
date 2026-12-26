#pragma once

#include "page.h"

using namespace std;

namespace OMC
{

// Lowcut and EQ of the selected channel: frequency-response with one handle per band and the settings of all bands
class PageEq : public Page
{
        using enum MP_ID;

    public:

        PageEq(PageBaseParameter* pagebasepar) : Page(pagebasepar)
        {
            prevPage = X32_PAGE::COMPRESSOR;
            nextPage = X32_PAGE::SENDS;
            tabLayer0 = objects.maintab;
            tabIndex0 = 3;
            noLedOnRack = true;
            fxmath = new FxMath(pagebasepar);
        }

        void OnInit() override
        {
            lv_obj_t* widgets[] = {objects.eq_1, objects.eq_2, objects.eq_3, objects.eq_4, objects.eq_5, objects.eq_6, objects.eq_7};
            for (lv_obj_t* widget : widgets)
            {
                bandCells.push_back(LVGLParameterCell(widget));
            }
            graph.Attach(objects.eq_graph, [this](Canvas& canvas)
                { DrawGraph(canvas); });
        }

        void OnShow() override
        {
            UpdateBinding();
        }

        void OnChange(bool force_update) override
        {
            const uint chanIndex = config->GetUint(SELECTED_CHANNEL);
            if (ChangeLayer(layer, 2) || config->HasParameterChanged(SELECTED_CHANNEL))
            {
                // other channels can have other functions
                UpdateBinding();
                force_update = true;
            }

            if (config->HasParametersChanged(MP_CAT::CHANNEL_EQ, chanIndex) || config->HasParameterChanged(BANKING_EQ) || config->HasParameterChanged(SAMPLERATE) || force_update)
            {
                DrawEq();
                UpdateCells(chanIndex);
                SyncEncoderWidgets(true);
            }
        }

        void OnChangeCustomButton(SurfaceElementId surface_element_id) override
        {
            const uint chanIndex = config->GetUint(SELECTED_CHANNEL);
            const MP_ID ids[] = {CHANNEL_EQ_FREQ1, CHANNEL_EQ_GAIN1, CHANNEL_EQ_Q1, CHANNEL_EQ_TYPE1};
            for (uint i = 0; i < std::size(ids); i++)
            {
                if (surface_element_id == config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_2, i))
                {
                    config->Reset(config->MpCalcId(ids[i], config->GetUint(BANKING_EQ)), chanIndex);
                }
            }
        }

    private:

        static constexpr int GRAPH_X = 34, GRAPH_Y = 8, GRAPH_W = 756, GRAPH_H = 224;
        static constexpr int STEP = 4;       // pixel per point of the curve
        static constexpr uint EQ_POINTS = GRAPH_W / STEP + 1; // between 20 Hz and 20 kHz
        static constexpr float RANGE = 18.0f; // +/- dB

        FxMath* fxmath;
        Canvas graph;
        vector<LVGLParameterCell> bandCells; // lowcut and six bands
        uint layer = 0; // selected encoder-functions
        int curveY[EQ_POINTS] = {};
        int phaseY[EQ_POINTS] = {};

        static int GainToY(float gain) { return GRAPH_Y + (int)(GRAPH_H * (0.5f - max(-RANGE, min(gain, RANGE)) / (2.0f * RANGE))); }
        static int FreqToX(float freq) { return GRAPH_X + (int)(GRAPH_W * log10f(max(freq, 20.0f) / 20.0f) / 3.0f); }

        void UpdateBinding()
        {
            const uint chanIndex = config->GetUint(SELECTED_CHANNEL);
            const bool lowcut = helper->HasLowcut(chanIndex);
            const bool eq = helper->GetEqBandCount(chanIndex) > 0;

            if (lowcut)
            {
                SetHint(layer == 0 ? "Lowcut frequency" : "Lowcut slope", layer, 2);
            }
            else
            {
                SetHint(eq ? "" : "Not available for this channel");
            }

            if (AreEncodersOccupied())
            {
                return;
            }
            ResetEncoderBinding();
            if (lowcut)
            {
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_1, MixerparameterAction::CHANGE_SELECTED_CHANNEL, (layer == 0) ? CHANNEL_LOWCUT_FREQ : CHANNEL_LOWCUT_SLOPE);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, MixerparameterAction::TOGGLE_SELECTED_CHANNEL, CHANNEL_LOWCUT_ENABLE);
            }
            if (eq)
            {
                const MP_ID ids[] = {CHANNEL_EQ_FREQ1, CHANNEL_EQ_GAIN1, CHANNEL_EQ_Q1, CHANNEL_EQ_TYPE1};
                for (uint i = 0; i < std::size(ids); i++)
                {
                    config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_2, i), MixerparameterAction::CHANGE__MP_INDIRECT__SELECTED_CHANNEL, ids[i], (uint)BANKING_EQ);
                    SetCustomButton(i + 1, "Reset");
                }
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_6, MixerparameterAction::CHANGE, BANKING_EQ);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_6, MixerparameterAction::TOGGLE_SELECTED_CHANNEL, CHANNEL_EQ_ENABLE);
            }
        }

        void UpdateCells(uint chanIndex)
        {
            const uint bandCount = helper->GetEqBandCount(chanIndex);

            if (helper->HasLowcut(chanIndex))
            {
                bandCells[0].Set(String("LC ") + config->GetParameter(CHANNEL_LOWCUT_SLOPE)->GetFormatedValue(chanIndex),
                    config->GetBool(CHANNEL_LOWCUT_ENABLE, chanIndex) ? config->GetParameter(CHANNEL_LOWCUT_FREQ)->GetFormatedValue(chanIndex) : String("Off"));
            }
            else
            {
                bandCells[0].Hide();
            }

            for (uint band = 0; band < MAX_CHAN_EQS; band++)
            {
                LVGLParameterCell& cell = bandCells[band + 1];
                if (band >= bandCount)
                {
                    cell.Hide();
                    continue;
                }
                const EQ_TYPE type = (EQ_TYPE)config->GetUint(config->MpCalcId(CHANNEL_EQ_TYPE1, band), chanIndex);
                String name = String(band + 1) + " " + config->GetParameter(config->MpCalcId(CHANNEL_EQ_TYPE1, band))->GetFormatedValue(chanIndex);
                if (HasGain(type))
                {
                    name += "  " + config->GetParameter(config->MpCalcId(CHANNEL_EQ_GAIN1, band))->GetFormatedValue(chanIndex);
                }
                cell.Set(name, config->GetParameter(config->MpCalcId(CHANNEL_EQ_FREQ1, band))->GetFormatedValue(chanIndex));
                cell.SetActive(band == config->GetUint(BANKING_EQ));
            }
        }

        static bool HasGain(EQ_TYPE type) { return type == EQ_TYPE::PEQ || type == EQ_TYPE::LOWSHELV || type == EQ_TYPE::HIGHSHELV; }

        // values for each pixel that depend only on the samplerate
        uint tableSamplerate = 0;
        float tableFreq[EQ_POINTS];
        float tablePhi[EQ_POINTS]; // sin^2(omega / 2)
        float tableCos[EQ_POINTS];
        float tableSin[EQ_POINTS];

        void CalcTables(uint samplerate)
        {
            if (samplerate == tableSamplerate)
            {
                return;
            }

            for (uint pixel = 0; pixel < EQ_POINTS; pixel++)
            {
                tableFreq[pixel] = 20.0f * powf(1000.0f, ((float)pixel / (float)(EQ_POINTS - 1)));
                float omega = (2.0f * PI * tableFreq[pixel]) / (float)samplerate;
                float sinHalf = sinf(omega * 0.5f);
                tablePhi[pixel] = sinHalf * sinHalf;
                tableCos[pixel] = cosf(omega);
                tableSin[pixel] = sinf(omega);
            }
            tableSamplerate = samplerate;
        }

        void DrawEq()
        {
            uint selectedChannelIndex = config->GetUint(SELECTED_CHANNEL);

            bool lowCutEnabled = helper->HasLowcut(selectedChannelIndex) && config->GetBool(CHANNEL_LOWCUT_ENABLE, selectedChannelIndex);
            bool eqEnabled = config->GetBool(CHANNEL_EQ_ENABLE, selectedChannelIndex);

            CalcTables(config->GetUint(SAMPLERATE));

            // the filter-coefficients are the same for all pixels, so calculate them only once
            sPEQ filters[MAX_LOWCUT_SECTIONS + MAX_CHAN_EQS] = {};
            uint filterCount = 0;
            if (lowCutEnabled)
            {
                filterCount += fxmath->CalcChannelLowcut(selectedChannelIndex, &filters[0]);
            }
            if (eqEnabled)
            {
                filterCount += fxmath->CalcChannelEq(selectedChannelIndex, &filters[filterCount]);
            }

            // calculate the filter-response between 20 Hz and 20 kHz for LowCut and all PEQs
            for (uint pixel = 0; pixel < EQ_POINTS; pixel++)
            {
                float gain = 0.0f; // dB
                float phase = 0.0f; // rad

                if (filterCount > 0)
                {
                    float magnitudeSquared = 1.0f;
                    float real = 1.0f;
                    float imag = 0.0f;
                    for (uint i = 0; i < filterCount; i++)
                    {
                        fxmath->CalcResponse_PEQ(&filters[i], tablePhi[pixel], tableCos[pixel], tableSin[pixel], &magnitudeSquared, &real, &imag);
                    }

                    // limit to -100dB, as log10(0) is not defined (e.g. center of a notch)
                    gain = 10.0f * log10f(max(magnitudeSquared, 1e-10f));
                    phase = atan2f(imag, real);
                }

                // limit phase to +/- PI
                while (phase > PI)
                    phase -= 2.0f * PI;
                while (phase < -PI)
                    phase += 2.0f * PI;

                // draw points
                curveY[pixel] = GainToY(gain);
                phaseY[pixel] = GainToY(phase * (-RANGE / PI)); // +/-PI uses the complete height
            }

            graph.Invalidate();
        }

        void DrawGraph(Canvas& canvas)
        {
            const uint chanIndex = config->GetUint(SELECTED_CHANNEL);
            const bool lowcut = helper->HasLowcut(chanIndex) && config->GetBool(CHANNEL_LOWCUT_ENABLE, chanIndex);
            const bool eq = config->GetBool(CHANNEL_EQ_ENABLE, chanIndex);
            const uint bandCount = helper->GetEqBandCount(chanIndex);
            const lv_color_t color = (lowcut || eq) ? UiColor::Accent() : UiColor::Axis();
            const int zero = GainToY(0.0f);

            // area between the curve and 0dB
            for (int x = 0; x < GRAPH_W; x += 2)
            {
                const int point = x / STEP;
                const int y = curveY[point] + (curveY[point + 1] - curveY[point]) * (x % STEP) / STEP;
                canvas.Fill(GRAPH_X + x, min(y, zero), 2, abs(zero - y), UiColor::Shade());
            }

            static const int freqs[] = {20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000};
            for (int freq : freqs)
            {
                const int x = FreqToX(freq);
                canvas.Fill(x, GRAPH_Y, 1, GRAPH_H, UiColor::Grid());
                canvas.Text(min(x - 20, GRAPH_X + GRAPH_W - 36), GRAPH_Y + GRAPH_H + 4, 40, freq >= 1000 ? String(freq / 1000) + "k" : String(freq), UiColor::Dim(), LV_TEXT_ALIGN_CENTER);
            }
            for (int db = -15; db <= 15; db += 5)
            {
                canvas.Fill(GRAPH_X, GainToY(db), GRAPH_W, 1, db == 0 ? UiColor::Axis() : UiColor::Grid());
                canvas.Text(0, GainToY(db) - 6, GRAPH_X - 5, db > 0 ? String("+") + String(db) : String(db), UiColor::Dim(), LV_TEXT_ALIGN_RIGHT);
            }

            for (uint i = 1; (lowcut || eq) && i < EQ_POINTS; i++)
            {
                // the phase jumps between +PI and -PI
                if (abs(phaseY[i] - phaseY[i - 1]) < GRAPH_H / 2)
                {
                    canvas.Line(GRAPH_X + (i - 1) * STEP, phaseY[i - 1], GRAPH_X + i * STEP, phaseY[i], lv_color_hex(0x2a7a40), 1);
                }
            }
            for (uint i = 1; i < EQ_POINTS; i++)
            {
                canvas.Line(GRAPH_X + (i - 1) * STEP, curveY[i - 1], GRAPH_X + i * STEP, curveY[i], color, 3);
            }

            // handles
            const uint selected = config->GetUint(BANKING_EQ);
            if (helper->HasLowcut(chanIndex))
            {
                DrawHandle(canvas, FreqToX(config->GetFloat(CHANNEL_LOWCUT_FREQ, chanIndex)), GainToY(-12.0f), "LC", lowcut, false);
            }
            for (uint pass = 0; pass < 2; pass++) // the selected band has to be visible
            {
                for (uint band = 0; band < bandCount; band++)
                {
                    if ((band == selected) != (pass == 1))
                    {
                        continue;
                    }
                    const bool hasGain = HasGain((EQ_TYPE)config->GetUint(config->MpCalcId(CHANNEL_EQ_TYPE1, band), chanIndex));
                    const float gain = hasGain ? config->GetFloat(config->MpCalcId(CHANNEL_EQ_GAIN1, band), chanIndex) : 0.0f;
                    DrawHandle(canvas, FreqToX(config->GetFloat(config->MpCalcId(CHANNEL_EQ_FREQ1, band), chanIndex)), GainToY(gain), String(band + 1), eq, band == selected);
                }
            }
        }

        void DrawHandle(Canvas& canvas, int x, int y, const String& text, bool enabled, bool selected)
        {
            const int radius = selected ? 13 : 10;
            if (selected)
            {
                canvas.Fill(x - radius - 2, y - radius - 2, 2 * radius + 5, 2 * radius + 5, UiColor::Text(), radius + 2);
            }
            lv_color_t color;
            if (enabled)
            {
                color = selected ? UiColor::Accent() : lv_color_hex(0x9a6a1c);
            }
            else
            {
                color = selected ? UiColor::Dim() : UiColor::Axis();
            }
            canvas.Fill(x - radius, y - radius, 2 * radius + 1, 2 * radius + 1, color, radius);
            canvas.Text(x - 15, y - 7, 31, text, lv_color_hex(0x101010), LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_12);
        }
};

}
