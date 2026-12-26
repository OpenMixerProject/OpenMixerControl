#pragma once

#include "page.h"

using namespace std;

namespace OMC
{

// Common parts of the pages "Gate" and "Dynamics", both are using the same tab of the EEZ-project:
// transfer curve with the current audio-level, gain-reduction-meter, all parameters and layers of encoder-functions (Up/Down)
class PageDynamicsBase : public Page
{
        using enum MP_ID;

    public:

        PageDynamicsBase(PageBaseParameter* pagebasepar, X32_PAGE pageId, MP_ID pageEnableId, MP_ID pageGainReductionId, const vector<MP_ID>& pageParameterIds, float pageMinimum)
            : Page(pagebasepar), page(pageId), enableId(pageEnableId), gainReductionId(pageGainReductionId), parameterIds(pageParameterIds), minimum(pageMinimum)
        {
            tabLayer0 = objects.maintab;
            tabIndex0 = 2;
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

        virtual bool IsAvailable(uint chanIndex) = 0;
        virtual void BindEncoders() = 0;
        virtual sCurve GetCurve(uint chanIndex) = 0;

        void OnInit() override
        {
            lv_obj_t* widgets[] = {objects.dyn_1, objects.dyn_2, objects.dyn_3, objects.dyn_4, objects.dyn_5, objects.dyn_6, objects.dyn_7, objects.dyn_8, objects.dyn_9};
            for (lv_obj_t* widget : widgets)
            {
                parameterCells.push_back(LVGLParameterCell(widget));
            }

            // the widgets are shared by two pages, so only the visible one is allowed to draw
            graph.Attach(objects.dyn_graph, [this](Canvas& canvas)
                { if (IsActive()) { DrawGraph(canvas); } });
            reductionMeter.Attach(objects.dyn_reduction, [this](Canvas& canvas)
                { if (IsActive()) { DrawReduction(canvas); } });
        }

        void OnShow() override
        {
            UpdateBinding();
            graph.Invalidate();
            reductionMeter.Invalidate();
        }

        void OnChange(bool force_update) override
        {
            const uint chanIndex = config->GetUint(SELECTED_CHANNEL);

            if (ChangeLayer(layer, LAYERS) || config->HasParameterChanged(SELECTED_CHANNEL))
            {
                // other channels can have other functions
                UpdateBinding();
                force_update = true;
            }

            if (force_update || config->HasParametersChanged(parameterIds, chanIndex) || config->HasParameterChanged(enableId, chanIndex))
            {
                UpdateCells(chanIndex);
                CalcCurve(chanIndex);
                graph.Invalidate();
            }
        }

        void OnUpdateMeters() override
        {
            const uint chanIndex = config->GetUint(SELECTED_CHANNEL);
            if (!IsAvailable(chanIndex))
            {
                return;
            }

            // audio-level: only the area around the old and the new position is redrawn
            const float level = config->GetFloat(CHANNEL_METER_DECAYED_POST_GAIN, chanIndex);
            const float reduction = max(0.0f, config->GetFloat(gainReductionId, chanIndex));
            const int newX = level > minimum ? LevelToX(min(level, 0.0f)) : -1;
            const int newY = LevelToY(max(minimum, min(level - reduction, 0.0f)));
            if (newX != dotX || newY != dotY)
            {
                if (dotX >= 0)
                {
                    graph.Invalidate(dotX - DOT, dotY - DOT, 2 * DOT + 1, 2 * DOT + 1);
                }
                dotX = newX;
                dotY = newY;
                if (dotX >= 0)
                {
                    graph.Invalidate(dotX - DOT, dotY - DOT, 2 * DOT + 1, 2 * DOT + 1);
                }
            }

            const int newReduction = (int)(reduction * 10.0f); // 0.1 dB
            if (newReduction != lastReduction)
            {
                const int before = ReductionToPixel(lastReduction), now = ReductionToPixel(newReduction);
                lastReduction = newReduction;
                reductionMeter.Invalidate(6, 6 + min(before, now), 14, abs(now - before));
                SetLabelTextIfChanged(objects.dyn_reduction_text, String(newReduction / 10.0f, 1).c_str());
            }
        }

    private:

        static constexpr uint LAYERS = 2;
        static constexpr int GRAPH_X = 32, GRAPH_Y = 8, GRAPH_W = 350, GRAPH_H = 294;
        static constexpr int STEP = 5; // pixel per point of the curve
        static constexpr int DOT = 7;

        X32_PAGE page;
        MP_ID enableId;
        MP_ID gainReductionId;
        vector<MP_ID> parameterIds;
        float minimum; // of the graph in dB

        vector<LVGLParameterCell> parameterCells;
        Canvas graph;
        Canvas reductionMeter;
        int curveY[GRAPH_W / STEP + 1] = {};
        int thresholdX = 0;
        int dotX = -1;
        int dotY = 0;
        int lastReduction = 0;

        bool IsActive() { return config->GetUint(ACTIVE_PAGE) == (uint)page; }

        int LevelToX(float level) { return GRAPH_X + (int)(GRAPH_W * (1.0f - level / minimum)); }
        int LevelToY(float level) { return GRAPH_Y + (int)(GRAPH_H * level / minimum); }
        int ReductionToPixel(int reduction) { return min(reduction, 300) * 290 / 300; }

        void UpdateBinding()
        {
            const uint chanIndex = config->GetUint(SELECTED_CHANNEL);
            const bool available = IsAvailable(chanIndex);

            if (available)
            {
                SetHint("", layer, LAYERS);
            }
            else
            {
                SetHint("Not available for this channel");
            }

            if (AreEncodersOccupied())
            {
                return;
            }
            ResetEncoderBinding();
            if (!available)
            {
                return;
            }
            BindEncoders();

            // the button of the first encoder switches the function on, all others reset the value of their encoder
            for (uint i = 1; i < MAX_DISPLAY_ENCODER; i++)
            {
                SurfaceBindingParameter* binding = config->GetSurfaceBinding(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_1, i));
                if (binding != 0)
                {
                    config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, i), MixerparameterAction::RESET_SELECTED_CHANNEL, binding->mp_id);
                }
            }
        }

        bool IsBoundToEncoder(MP_ID id)
        {
            for (uint i = 0; i < MAX_DISPLAY_ENCODER; i++)
            {
                SurfaceBindingParameter* binding = config->GetSurfaceBinding(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_1, i));
                if (binding != 0 && binding->mp_id == id)
                {
                    return true;
                }
            }
            return false;
        }

        void UpdateCells(uint chanIndex)
        {
            const bool available = IsAvailable(chanIndex);
            const bool enabled = config->GetBool(enableId, chanIndex);
            for (uint i = 0; i < parameterCells.size(); i++)
            {
                if (!available || i >= parameterIds.size())
                {
                    parameterCells[i].Hide();
                    continue;
                }
                parameterCells[i].Set(config->GetParameter(parameterIds[i]), chanIndex);
                parameterCells[i].SetActive(IsBoundToEncoder(parameterIds[i]));
            }
            SetHidden(objects.dyn_state, !available);
            SetLabelTextIfChanged(objects.dyn_state, enabled ? "ON" : "OFF");
            SetIndicator(objects.dyn_state, enabled);
            SetLabelTextIfChanged(objects.dyn_info, available ? "Dot: current level of this channel" : "This function is not available for the selected channel.");
        }

        void CalcCurve(uint chanIndex)
        {
            if (!IsAvailable(chanIndex))
            {
                return;
            }

            const sCurve curve = GetCurve(chanIndex);
            const float kneeHalf = 0.5f * curve.knee;
            for (uint i = 0; i < std::size(curveY); i++)
            {
                const float inputLevel = minimum * (1.0f - (float)(i * STEP) / (float)GRAPH_W);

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
                const float reduction = min(over * curve.slope, curve.range);
                const float gain = curve.dry + curve.wet * powf(10.0f, reduction / -20.0f);
                const float outputLevel = inputLevel + 20.0f * log10f(max(gain, 1e-6f));
                curveY[i] = LevelToY(max(minimum, min(outputLevel, 0.0f)));
            }
            thresholdX = LevelToX(max(minimum, min(curve.threshold, 0.0f)));
        }

        void DrawGraph(Canvas& canvas)
        {
            const uint chanIndex = config->GetUint(SELECTED_CHANNEL);
            for (int db = (int)minimum; db <= 0; db += 10)
            {
                canvas.Fill(LevelToX(db), GRAPH_Y, 1, GRAPH_H, UiColor::Grid());
                canvas.Fill(GRAPH_X, LevelToY(db), GRAPH_W, 1, UiColor::Grid());
                canvas.Text(LevelToX(db) - 15, GRAPH_Y + GRAPH_H + 6, 30, String(db), UiColor::Dim(), LV_TEXT_ALIGN_CENTER);
                canvas.Text(0, LevelToY(db) - 6, GRAPH_X - 5, String(db), UiColor::Dim(), LV_TEXT_ALIGN_RIGHT);
            }
            if (!IsAvailable(chanIndex))
            {
                return;
            }

            canvas.Line(LevelToX(minimum), LevelToY(minimum), LevelToX(0), LevelToY(0), UiColor::Axis(), 1);
            canvas.Fill(thresholdX, GRAPH_Y, 1, GRAPH_H, UiColor::Text());

            const lv_color_t color = config->GetBool(enableId, chanIndex) ? UiColor::Accent() : UiColor::Axis();
            for (uint i = 1; i < std::size(curveY); i++)
            {
                canvas.Line(GRAPH_X + (i - 1) * STEP, curveY[i - 1], GRAPH_X + i * STEP, curveY[i], color, 3);
            }
            if (dotX >= 0)
            {
                canvas.Fill(dotX - DOT, dotY - DOT, 2 * DOT + 1, 2 * DOT + 1, UiColor::Green(), DOT);
            }
        }

        void DrawReduction(Canvas& canvas)
        {
            const int reduction = ReductionToPixel(lastReduction);
            canvas.Fill(6, 6, 14, reduction, UiColor::Accent());
            canvas.Fill(6, 6 + reduction, 14, 290 - reduction, UiColor::Off());
            for (int db = 10; db < 30; db += 10)
            {
                canvas.Fill(1, 6 + ReductionToPixel(db * 10), 5, 1, UiColor::Dim());
            }
        }
};

}
