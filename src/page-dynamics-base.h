#pragma once

#include "page.h"

using namespace std;

namespace OMC
{

// Common parts of the pages "Gate" and "Dynamics":
// transfer curve, audio-level, gain-reduction-meter and two layers of encoder-functions (Up/Down)
class PageDynamicsBase : public Page
{
        using enum MP_ID;

    public:
        // Widgets of the page, designed in EEZ Studio (OpenX32Gui.eez-project)
        struct sWidgets
        {
                lv_obj_t* chart;          // transfer curve and audio-level
                lv_obj_t* barReduction;   // gain-reduction in 0.1 dB (mode RANGE): 0dB at the top
                lv_obj_t* labelReduction;
                lv_obj_t* labelInfo;
        };

        PageDynamicsBase(PageBaseParameter* pagebasepar, const sWidgets& pageWidgets, MP_ID pageThresholdId, MP_ID pageGainReductionId, const vector<MP_ID>& pageCurveIds)
            : Page(pagebasepar), chart(pageWidgets.chart), barReduction(pageWidgets.barReduction), labelReduction(pageWidgets.labelReduction), labelInfo(pageWidgets.labelInfo),
              thresholdId(pageThresholdId), gainReductionId(pageGainReductionId), curveIds(pageCurveIds)
        {
            tabLayer0 = objects.maintab;
            tabIndex0 = 0;
            tabLayer1 = objects.hometab;
            noLedOnRack = true;
        }

    protected:
        // Settings of the transfer curve, see dynamics.h of OpenAudioDSP
        struct sCurve
        {
                float threshold = 0.0f;  // dB
                float direction = 1.0f;  // +1 = reduction above threshold, -1 = reduction below threshold
                float slope = 0.0f;      // dB reduction per dB
                float knee = 0.0f;       // dB
                float range = GAINREDUCTION_MAX * 2.0f; // maximum reduction in dB
                float wet = 1.0f;        // linear
                float dry = 0.0f;        // linear
        };

        uint layer = 0; // selected encoder-functions
        lv_color_t colorActive = lv_palette_main(LV_PALETTE_ORANGE);       // audio is above the threshold
        lv_color_t colorInactive = lv_palette_main(LV_PALETTE_BLUE_GREY);

        virtual bool IsAvailable(uint chanIndex) = 0;
        virtual void BindEncoders() = 0;
        virtual sCurve GetCurve(uint chanIndex) = 0;

        void OnInit() override
        {
            lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
            lv_obj_set_style_size(chart, 0, 0, LV_PART_INDICATOR);
            lv_obj_set_style_line_width(chart, 5, LV_PART_ITEMS);
            seriesCurve = lv_chart_add_series(chart, lv_color_hex(0xef7900), LV_CHART_AXIS_PRIMARY_Y);
            seriesAudio = lv_chart_add_series(chart, colorInactive, LV_CHART_AXIS_PRIMARY_Y);
            lv_chart_set_div_line_count(chart, 5, 7);
            lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, -6000, 0);
            lv_chart_set_point_count(chart, POINTS); // with incoming audio every 10ms we see 2 seconds of audio-history

            // register draw event callback to change color of audio level depending on the threshold
            lv_obj_add_event_cb(chart, draw_event_cb, LV_EVENT_DRAW_TASK_ADDED, this);
            lv_obj_add_flag(chart, LV_OBJ_FLAG_SEND_DRAW_TASK_EVENTS);
        }

        void OnShow() override
        {
            UpdateBinding();
        }

        void OnChange(bool force_update) override
        {
            uint chanIndex = config->GetUint(SELECTED_CHANNEL);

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

            if (force_update || config->HasParameterChanged(SELECTED_CHANNEL) || config->HasParametersChanged(curveIds, chanIndex))
            {
                DrawCurve(chanIndex);
            }
        }

        void OnUpdateMeters() override
        {
            uint chanIndex = config->GetUint(SELECTED_CHANNEL);

            // add new value to chart, chart is scaled by 100
            lv_chart_set_next_value(chart, seriesAudio, config->GetInt(CHANNEL_METER_DECAYED_POST_GAIN, chanIndex) * 100);

            int reduction = (int)(config->GetFloat(gainReductionId, chanIndex) * 10.0f); // 0.1 dB
            if (reduction != lastReduction)
            {
                lastReduction = reduction;
                int barMax = lv_bar_get_max_value(barReduction);
                lv_bar_set_value(barReduction, barMax, LV_ANIM_OFF);
                lv_bar_set_start_value(barReduction, max(0, barMax - reduction), LV_ANIM_OFF);
                lv_label_set_text(labelReduction, (String("GR ") + String(reduction / 10.0f, 1) + String("dB")).c_str());
            }
        }

    private:
        static constexpr uint POINTS = 200;

        lv_obj_t* chart;
        lv_obj_t* barReduction;
        lv_obj_t* labelReduction;
        lv_obj_t* labelInfo;
        MP_ID thresholdId;
        MP_ID gainReductionId;
        vector<MP_ID> curveIds; // Mixerparameters that are changing the curve

        lv_chart_series_t* seriesCurve = nullptr;
        lv_chart_series_t* seriesAudio = nullptr;
        int lastReduction = -1;

        void UpdateBinding()
        {
            bool available = IsAvailable(config->GetUint(SELECTED_CHANNEL));

            if (!AreEncodersOccupied())
            {
                ResetEncoderBinding();
                if (available)
                {
                    BindEncoders();
                }
            }

            lv_obj_set_flag(chart, LV_OBJ_FLAG_HIDDEN, !available);
            lv_obj_set_flag(barReduction, LV_OBJ_FLAG_HIDDEN, !available);
            lv_obj_set_flag(labelReduction, LV_OBJ_FLAG_HIDDEN, !available);
            lv_label_set_text(labelInfo, available ? (String(layer == 0 ? LV_SYMBOL_DOWN : LV_SYMBOL_UP) + String(" more functions with Up/Down (") + String(layer + 1) + String("/2)")).c_str() : "Not available for this channel");
        }

        static void draw_event_cb(lv_event_t* e)
        {
            lv_draw_task_t* draw_task = lv_event_get_draw_task(e);
            lv_draw_dsc_base_t* base_dsc = (lv_draw_dsc_base_t*)lv_draw_task_get_draw_dsc(draw_task);

            // only change audio-level line (series_id 1)
            if (base_dsc->part != LV_PART_ITEMS || lv_draw_task_get_type(draw_task) != LV_DRAW_TASK_TYPE_LINE || base_dsc->id1 != 1)
            {
                return;
            }

            PageDynamicsBase* page = (PageDynamicsBase*)lv_event_get_user_data(e);
            lv_draw_line_dsc_t* line_dsc = lv_draw_task_get_line_dsc(draw_task);
            if (!line_dsc)
            {
                return;
            }

            // newest value of the moving chart
            uint32_t point_id = (lv_chart_get_x_start_point(page->chart, page->seriesAudio) + POINTS - 1) % POINTS;
            int32_t value = lv_chart_get_series_y_array(page->chart, page->seriesAudio)[point_id];
            float threshold = page->config->GetFloat(page->thresholdId, page->config->GetUint(SELECTED_CHANNEL)) * 100.0f;
            line_dsc->color = (value >= threshold) ? page->colorActive : page->colorInactive;
        }

        void DrawCurve(uint chanIndex)
        {
            if (!IsAvailable(chanIndex))
            {
                return;
            }

            sCurve curve = GetCurve(chanIndex);
            float kneeHalf = 0.5f * curve.knee;
            int32_t* points = lv_chart_get_series_y_array(chart, seriesCurve);

            for (uint pixel = 0; pixel < POINTS; pixel++)
            {
                float inputLevel = (60.0f * ((float)pixel / (float)(POINTS - 1))) - 60.0f; // from -60 dB to 0 dB

                // same calculation as in the DSP
                float over = curve.direction * (inputLevel - curve.threshold);
                if (over <= -kneeHalf)
                {
                    over = 0.0f;
                }
                else if (over < kneeHalf)
                {
                    over = (over + kneeHalf) * (over + kneeHalf) / (2.0f * curve.knee);
                }
                float reduction = min(over * curve.slope, curve.range);
                float gain = curve.dry + curve.wet * powf(10.0f, reduction / -20.0f);
                float outputLevel = inputLevel + 20.0f * log10f(max(gain, 1e-6f));

                points[pixel] = max(-12000.0f, min(outputLevel * 100.0f, 0.0f)); // chart is scaled by 100
            }
            lv_chart_refresh(chart);
        }
};

}
