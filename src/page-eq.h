#pragma once

#include "page.h"

using namespace std;

namespace OMC
{

class PageEq : public Page
{

        using enum MP_ID;

    public:
        PageEq(PageBaseParameter* pagebasepar) : Page(pagebasepar)
        {
            prevPage = X32_PAGE::COMPRESSOR;
            nextPage = X32_PAGE::SENDS;
            tabLayer0 = objects.maintab;
            tabIndex0 = 0;
            tabLayer1 = objects.hometab;
            tabIndex1 = 4;
            noLedOnRack = true;

            fxmath = new FxMath(pagebasepar);
        }

        void OnInit() override
        {
            // setup EQ-graph
            lv_chart_set_type(objects.current_channel_eq, LV_CHART_TYPE_LINE);
            lv_obj_set_style_size(objects.current_channel_eq, 0, 0, LV_PART_INDICATOR);
            lv_obj_set_style_line_width(objects.current_channel_eq, 5, LV_PART_ITEMS);
            chartSeriesEQ = lv_chart_add_series(objects.current_channel_eq, lv_palette_main(LV_PALETTE_AMBER), LV_CHART_AXIS_PRIMARY_Y);
            chartSeriesEQPhase = lv_chart_add_series(objects.current_channel_eq, lv_palette_main(LV_PALETTE_GREEN), LV_CHART_AXIS_SECONDARY_Y);
            lv_chart_set_div_line_count(objects.current_channel_eq, 5, 7); // hdiv_num, vdiv_num
            lv_chart_set_range(objects.current_channel_eq, LV_CHART_AXIS_PRIMARY_Y, -15000, 15000);
            lv_chart_set_range(objects.current_channel_eq, LV_CHART_AXIS_SECONDARY_Y, -15000, 15000);
            lv_chart_set_point_count(objects.current_channel_eq, 200);
            lv_chart_set_series_color(objects.current_channel_eq, chartSeriesEQ, lv_color_hex(0xef7900));
            lv_chart_set_series_color(objects.current_channel_eq, chartSeriesEQPhase, lv_color_hex(0x008000));
            //chart-shadow: 0x7e4000
        }

        void OnShow() override
        {
            UpdateBinding();

            // don't draw EQ here as it is drawn in OnChange event afterwards
        }

        void OnChange(bool force_update) override
        {
            if (config->HasParameterChanged(DISPLAY_UP) || config->HasParameterChanged(DISPLAY_DOWN))
            {
                layer = config->HasParameterChanged(DISPLAY_UP) ? 0 : 1;
                UpdateBinding();
            }
            else if (config->HasParameterChanged(SELECTED_CHANNEL))
            {
                // other channels can have other functions
                UpdateBinding();
            }

            if (config->HasParametersChanged(MP_CAT::CHANNEL_EQ, config->GetUint(SELECTED_CHANNEL)) ||
                config->HasParametersChanged({BANKING_EQ, SELECTED_CHANNEL}) ||
                force_update)
            {
                DrawEq();
                SyncEncoderWidgets(true);
            }
        }

    private:
        lv_chart_series_t* chartSeriesEQ;
        lv_chart_series_t* chartSeriesEQPhase;
        FxMath* fxmath;
        uint layer = 0; // selected encoder-functions

        void UpdateBinding()
        {
            uint chanIndex = config->GetUint(SELECTED_CHANNEL);

            if (AreEncodersOccupied())
            {
                return;
            }

            ResetEncoderBinding();
            if (helper->HasLowcut(chanIndex))
            {
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_1, MixerparameterAction::CHANGE_SELECTED_CHANNEL, (layer == 0) ? CHANNEL_LOWCUT_FREQ : CHANNEL_LOWCUT_SLOPE);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, MixerparameterAction::TOGGLE_SELECTED_CHANNEL, CHANNEL_LOWCUT_ENABLE);
            }
            if (helper->GetEqBandCount(chanIndex) > 0)
            {
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_2, MixerparameterAction::CHANGE__MP_INDIRECT__SELECTED_CHANNEL, CHANNEL_EQ_FREQ1, (uint)BANKING_EQ);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_3, MixerparameterAction::CHANGE__MP_INDIRECT__SELECTED_CHANNEL, CHANNEL_EQ_GAIN1, (uint)BANKING_EQ);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_4, MixerparameterAction::CHANGE__MP_INDIRECT__SELECTED_CHANNEL, CHANNEL_EQ_Q1, (uint)BANKING_EQ);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_5, MixerparameterAction::CHANGE__MP_INDIRECT__SELECTED_CHANNEL, CHANNEL_EQ_TYPE1, (uint)BANKING_EQ);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_6, MixerparameterAction::CHANGE, BANKING_EQ);
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_BUTTON_6, MixerparameterAction::TOGGLE_SELECTED_CHANNEL, CHANNEL_EQ_ENABLE);
            }
        }

        // values for each pixel that depend only on the samplerate (200 points between 20 Hz and 20 kHz)
        static constexpr uint EQ_POINTS = 200;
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
            int32_t* chartSeriesEqPoints = lv_chart_get_series_y_array(objects.current_channel_eq, chartSeriesEQ);
            int32_t* chartSeriesEqPhasePoints = lv_chart_get_series_y_array(objects.current_channel_eq, chartSeriesEQPhase);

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
                chartSeriesEqPoints[pixel] = gain * 1000.0f; // convert to primary Y-axis range (+/-15 -> +/-15,000)
                chartSeriesEqPhasePoints[pixel] = phase * (-15000.0f / PI); // convert to secondary Y-axis range (+/-PI -> +/-15,000)
            }

            lv_chart_refresh(objects.current_channel_eq);
        }
};

}
