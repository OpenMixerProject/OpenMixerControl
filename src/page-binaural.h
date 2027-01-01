#pragma once

#include "page.h"
#include "routing-names.h"

using namespace std;

namespace OMC
{

// Positions of the 16 sources around the listener. Replaces the page "Effects" if the binaural mixer is running on DSP2
//   Left/Right -> source 1-16
//   Up/Down    -> next/previous group of parameters
//   Encoder 1  -> selects the source, the button turns it on or off
class PageBinaural : public Page
{
        using enum MP_ID;

    private:

        static constexpr uint LAYERS = 3;
        static constexpr uint COLUMNS = MAX_DISPLAY_ENCODER - 1; // encoder 1 selects the source
        static constexpr uint ENCODER_CIRCLE = 5;                // last encoder of the layer "Head"

        struct sFunction
        {
                MP_ID id;
                bool perSource;
        };
        const vector<sFunction> functions[LAYERS] = {
            {{BINAURAL_VOLUME, true}, {BINAURAL_AZIMUTH, true}, {BINAURAL_ELEVATION, true}, {BINAURAL_DISTANCE, true}, {BINAURAL_ROTATION, true}},
            {{BINAURAL_ROTATION_VERTICAL, true}, {BINAURAL_REVERB_LEVEL, false}, {BINAURAL_REVERB_TIME, false}, {BINAURAL_MASTER, false}},
            {{BINAURAL_HEAD_YAW, false}, {BINAURAL_HEAD_PITCH, false}, {BINAURAL_HEAD_ROLL, false}}};

        // panel (800x326): map on the left side, list of all sources on the right side
        static constexpr int PANEL_WIDTH = 800;
        static constexpr int PANEL_HEIGHT = 326;
        static constexpr int MAP_CENTER = PANEL_HEIGHT / 2;
        static constexpr int MAP_RADIUS = 142;
        static constexpr int LIST_X = 336;
        static constexpr int LIST_Y = 24;
        static constexpr int LIST_ROW = 18;

        RoutingNames names;
        lv_obj_t* panel = nullptr;
        Canvas canvas;
        uint source = 0;
        uint layer = 0;

    public:

        PageBinaural(PageBaseParameter* pagebasepar) : Page(pagebasepar), names(pagebasepar->config)
        {
            tabLayer0 = objects.maintab;
            tabIndex0 = 10; // same tab as the effects
        }

        void OnInit() override
        {
            // TODO: move this panel to the EEZ-project
            panel = lv_obj_create(lv_obj_get_parent(objects.fx_1));
            lv_obj_set_pos(panel, 0, 0);
            lv_obj_set_size(panel, PANEL_WIDTH, PANEL_HEIGHT);
            lv_obj_remove_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
            add_style_ui_canvas(panel);
            lv_obj_set_style_bg_color(panel, lv_color_hex(0x101317), 0); // covers the cells of the effects
            lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
            canvas.Attach(panel, [this](Canvas& c)
                { Draw(c); });
            SetVisible(false);
        }

        // the panel covers the parameters of the page "Effects"
        void SetVisible(bool visible) { SetHidden(panel, !visible); }

        void OnShow() override
        {
            UpdateBinding();
        }

        vector<String> GetTabs(uint& activeTab) override
        {
            activeTab = 0;
            return {"Binaural"};
        }

        void OnChange(bool force_update) override
        {
            if (config->HasParameterChanged(DISPLAY_LEFT))
            {
                SelectSource(-1);
            }
            if (config->HasParameterChanged(DISPLAY_RIGHT))
            {
                SelectSource(1);
            }
            if (ChangeLayer(layer, LAYERS))
            {
                UpdateBinding();
            }
            if (config->HasParameterChanged(BINAURAL_ENABLE, source))
            {
                UpdateSourceEncoder();
            }
            if (force_update || config->HasParametersChanged(MP_CAT::BINAURAL) || config->HasParametersChanged({ROUTING_DSP_OUTPUT, CHANNEL_NAME}))
            {
                canvas.Invalidate();
            }
        }

        void OnChangeCustomEncoder(SurfaceElementId surface_element_id, int amount) override
        {
            if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_1)
            {
                SelectSource(amount);
            }
        }

        void OnChangeCustomButton(SurfaceElementId surface_element_id) override
        {
            if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_1)
            {
                config->Toggle(BINAURAL_ENABLE, source);
                return;
            }
            if (surface_element_id == config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, ENCODER_CIRCLE) && Confirm(surface_element_id))
            {
                for (uint i = 0; i < BINAURAL_SOURCES; i++)
                {
                    const float angle = i * 360.0f / BINAURAL_SOURCES;
                    config->Set(BINAURAL_AZIMUTH, angle > 180.0f ? angle - 360.0f : angle, i);
                    config->Set(BINAURAL_ELEVATION, 0.0f, i);
                }
            }
        }

    private:

        uint GetInput(uint index) { return config->GetUint(ROUTING_DSP_OUTPUT, DSP_OUTPUT_IDX_FXSEND + index); }

        // the binaural mix returns to the main bus by default, so this would be a loop
        bool IsFeedback(uint index) { return GetInput(index) == DSP_BUF_IDX_MAINLEFT || GetInput(index) == DSP_BUF_IDX_MAINRIGHT; }

        void SelectSource(int amount)
        {
            source = (((int)source + amount) % BINAURAL_SOURCES + BINAURAL_SOURCES) % BINAURAL_SOURCES;
            UpdateBinding();
            canvas.Invalidate();
        }

        void UpdateSourceEncoder()
        {
            const bool enabled = config->GetBool(BINAURAL_ENABLE, source);
            SetCustomEncoder(0, "Source", String(source + 1) + " " + names.SourceName(ROUTING_STAGE::DSP_OUTPUT, GetInput(source)));
            SetCustomButton(0, enabled ? "On" : "Off", enabled);
        }

        void UpdateBinding()
        {
            static const char* titles[LAYERS] = {"Position", "Room", "Head"};
            SetHint(titles[layer], layer, LAYERS);
            if (AreEncodersOccupied())
            {
                return;
            }
            ResetEncoderBinding();
            UpdateSourceEncoder();
            for (uint i = 0; i < functions[layer].size(); i++)
            {
                const sFunction& function = functions[layer][i];
                const uint index = function.perSource ? source : 0;
                config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_2, i), MixerparameterAction::CHANGE, function.id, index);
                config->SurfaceBind(config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_2, i), MixerparameterAction::RESET, function.id, index);
            }
            if (layer == LAYERS - 1)
            {
                SetCustomEncoder(ENCODER_CIRCLE, "All sources", "Circle");
                SetCustomButton(ENCODER_CIRCLE, "Arrange");
            }
        }

        // logarithmic scale, so near sources do not overlap
        int GetRadius(float distance)
        {
            Mixerparameter* parameter = config->GetParameter(BINAURAL_DISTANCE);
            return (int)(MAP_RADIUS * logf(distance / parameter->GetMin()) / logf(parameter->GetMax() / parameter->GetMin()) + 0.5f);
        }

        void Draw(Canvas& c)
        {
            if (c.IsVisible(0, 0, LIST_X, PANEL_HEIGHT))
            {
                DrawMap(c);
            }
            DrawList(c);
        }

        void DrawRing(Canvas& c, int radius, lv_color_t color)
        {
            c.Fill(MAP_CENTER - radius, MAP_CENTER - radius, 2 * radius + 1, 2 * radius + 1, color, LV_RADIUS_CIRCLE);
            c.Fill(MAP_CENTER - radius + 1, MAP_CENTER - radius + 1, 2 * radius - 1, 2 * radius - 1, lv_color_hex(0x101317), LV_RADIUS_CIRCLE);
        }

        // view from above, the listener looks upwards
        void DrawMap(Canvas& c)
        {
            const float rings[] = {config->GetParameter(BINAURAL_DISTANCE)->GetMax(), 5.0f, 1.0f};
            for (float distance : rings)
            {
                DrawRing(c, GetRadius(distance), UiColor::Grid());
            }
            c.Line(MAP_CENTER, MAP_CENTER - MAP_RADIUS, MAP_CENTER, MAP_CENTER + MAP_RADIUS, UiColor::Grid(), 1);
            c.Line(MAP_CENTER - MAP_RADIUS, MAP_CENTER, MAP_CENTER + MAP_RADIUS, MAP_CENTER, UiColor::Grid(), 1);
            for (float distance : rings)
            {
                c.Text(MAP_CENTER + 3, MAP_CENTER + GetRadius(distance) - 13, 40, String(distance, 0) + " m", UiColor::Dim());
            }
            c.Text(MAP_CENTER - 40, 3, 80, "Front", UiColor::Dim(), LV_TEXT_ALIGN_CENTER);

            // head with nose, turned like the parameter
            const float yaw = config->GetFloat(BINAURAL_HEAD_YAW) * (float)M_PI / 180.0f;
            c.Line(MAP_CENTER, MAP_CENTER, MAP_CENTER + (int)lroundf(14.0f * sinf(yaw)), MAP_CENTER - (int)lroundf(14.0f * cosf(yaw)), UiColor::Text(), 5);
            c.Fill(MAP_CENTER - 9, MAP_CENTER - 9, 19, 19, UiColor::Text(), LV_RADIUS_CIRCLE);

            // the selected source is on top
            for (uint i = 0; i < BINAURAL_SOURCES; i++)
            {
                if (i != source)
                {
                    DrawSource(c, i);
                }
            }
            DrawSource(c, source);
        }

        void DrawSource(Canvas& c, uint index)
        {
            const float azimuth = config->GetFloat(BINAURAL_AZIMUTH, index) * (float)M_PI / 180.0f;
            const int radius = GetRadius(config->GetFloat(BINAURAL_DISTANCE, index));
            const int x = MAP_CENTER + (int)lroundf(radius * sinf(azimuth));
            const int y = MAP_CENTER - (int)lroundf(radius * cosf(azimuth));

            if (index == source)
            {
                c.Fill(x - 12, y - 12, 25, 25, UiColor::Accent(), LV_RADIUS_CIRCLE);
            }
            const bool enabled = config->GetBool(BINAURAL_ENABLE, index);
            c.Fill(x - 9, y - 9, 19, 19, enabled ? UiColor::Green() : UiColor::Axis(), LV_RADIUS_CIRCLE);
            c.Text(x - 10, y - 5, 21, String(index + 1), UiColor::Text(), LV_TEXT_ALIGN_CENTER);
        }

        void DrawList(Canvas& c)
        {
            struct sColumn
            {
                    const char* title;
                    int x, w;
                    MP_ID id;
            };
            static const sColumn columns[] = {{"Volume", 124, 56, BINAURAL_VOLUME}, {"Azimuth", 182, 56, BINAURAL_AZIMUTH}, {"Elevation", 240, 58, BINAURAL_ELEVATION},
                {"Distance", 300, 58, BINAURAL_DISTANCE}, {"Rotation", 360, 62, BINAURAL_ROTATION}};

            c.Text(LIST_X + 28, 6, 90, "Input", UiColor::Dim());
            for (const sColumn& column : columns)
            {
                c.Text(LIST_X + column.x, 6, column.w, column.title, UiColor::Dim(), LV_TEXT_ALIGN_RIGHT);
            }

            for (uint i = 0; i < BINAURAL_SOURCES; i++)
            {
                const int y = LIST_Y + i * LIST_ROW;
                if (!c.IsVisible(LIST_X, y, PANEL_WIDTH - LIST_X, LIST_ROW))
                {
                    continue;
                }
                const bool enabled = config->GetBool(BINAURAL_ENABLE, i);
                const lv_color_t color = enabled ? UiColor::Text() : UiColor::Dim();
                if (i == source)
                {
                    c.Fill(LIST_X, y, PANEL_WIDTH - LIST_X - 6, LIST_ROW, UiColor::Shade(), 3);
                }
                c.Text(LIST_X + 2, y + 2, 20, String(i + 1), enabled ? UiColor::Green() : UiColor::Dim(), LV_TEXT_ALIGN_RIGHT, &lv_font_montserrat_12);
                c.Text(LIST_X + 28, y + 2, 96, names.SourceName(ROUTING_STAGE::DSP_OUTPUT, GetInput(i)), IsFeedback(i) ? UiColor::Red() : color, LV_TEXT_ALIGN_LEFT, &lv_font_montserrat_12);
                for (const sColumn& column : columns)
                {
                    c.Text(LIST_X + column.x, y + 2, column.w, GetDisplayValue(config->GetParameter(column.id), i), color, LV_TEXT_ALIGN_RIGHT, &lv_font_montserrat_12);
                }
            }
        }
};

}
