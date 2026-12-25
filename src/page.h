#pragma once

#include <map>

#include "external.h"

#include "defines.h"
#include "enum.h"
#include "base.h"
#include "page-baseparameter.h"
#include "mixer.h"
#include "pagebindings.h"
#include "canvas.h"

#include "eez/screens.h"
#include "eez/images.h"
#include "eez/styles.h"

using namespace std;
using enum MP_ID;

namespace OMC
{

class Page : public X32Base
{
    protected:
        Surface* surface;

        X32_PAGE nextPage = X32_PAGE::NONE;
        X32_PAGE prevPage = X32_PAGE::NONE;

        bool noLedOnRack = false;

        lv_obj_t* tabLayer0 = nullptr; 
        uint32_t tabIndex0 = 0;

        bool hideEncoders = false;

        // function of a display-encoder that is not directly bound to a Mixerparameter
        struct sCell {
            String name;
            String value;
            int percent = -1;       // < 0: without bar
            String button;
            bool highlight = false; // of the button
        };

        map<SurfaceElementId, LVGLEncoderWidget*> lvgl_encoder_widgets;
        sCell cells[MAX_DISPLAY_ENCODER];

        // Mute-Group-Mode uses the encoders of all pages, OnShow() is called when this mode is left
        bool AreEncodersOccupied() { return config->GetBool(MP_ID::DISPLAY_MUTE_GROUP); }

        bool initDone = false;
        bool hasUtility = false; // page has alternative functions for the button "Utility"

        // Binding of the display-encoders, encoder = 0..5
        SurfaceElementId EncoderId(uint encoder) { return config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_1, encoder); }
        SurfaceElementId ButtonId(uint encoder) { return config->CalcSurfaceElementId(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, encoder); }
        void BindEncoder(uint encoder, MP_ID id, uint index) { config->SurfaceBind(EncoderId(encoder), MixerparameterAction::CHANGE, id, index); }
        void BindEncoderSelected(uint encoder, MP_ID id) { config->SurfaceBind(EncoderId(encoder), MixerparameterAction::CHANGE_SELECTED_CHANNEL, id); }
        void BindToggle(uint encoder, MP_ID id, uint index) { config->SurfaceBind(ButtonId(encoder), MixerparameterAction::TOGGLE, id, index); }
        void BindToggleSelected(uint encoder, MP_ID id) { config->SurfaceBind(ButtonId(encoder), MixerparameterAction::TOGGLE_SELECTED_CHANNEL, id); }
        void BindReset(uint encoder, MP_ID id, uint index) { config->SurfaceBind(ButtonId(encoder), MixerparameterAction::RESET, id, index); }
        void BindResetSelected(uint encoder, MP_ID id) { config->SurfaceBind(ButtonId(encoder), MixerparameterAction::RESET_SELECTED_CHANNEL, id); }

        // Functions of the page itself: OnChangeCustomEncoder() and OnChangeCustomButton() are called
        void SetEncoder(uint encoder, const String& name, const String& value, int percent = -1);
        void SetButton(uint encoder, const String& text, bool highlight = false);

        // Dangerous functions have to be pressed twice, returns true at the second time
        bool Confirm(uint encoder);
        bool IsConfirming(uint encoder) { return confirmEncoder == (int)encoder; }
        void CancelConfirm();

        // Text on the right side of the tabs. layerCount > 1: other functions are available with Up/Down
        void SetHint(const String& text, uint layer = 0, uint layerCount = 0);
        // handles the buttons Up/Down, returns true if the layer has changed
        bool ChangeLayer(uint& layer, uint layerCount);

        void ResetEncoderBinding();
        void SyncEncoderWidgets(bool force);

        //###################################################
        //# Default implementation of virtual functions,
        //# can be overridden by pages
        //###################################################

        virtual void OnInit() {}
        virtual void OnUpdateMeters() {}
        virtual void OnShow() {}
        virtual void OnChange(bool force_update) {}
        virtual void OnChangeCustomButton(SurfaceElementId surface_element_id) {}
        virtual void OnChangeCustomEncoder(SurfaceElementId surface_element_id, int amount) {}
        virtual void OnUtility(bool active) {}
        virtual void OnConfirmTimeout() {}
        // titles of the tabs that are selected with Left/Right
        virtual vector<String> GetTabs(uint& activeTab);
        void UpdateTabs();

    public:
        Page(PageBaseParameter* pagebasepar);

        void Init();
        void Show();
        void UpdateMeters();
        void Change(bool syncAll = false);
        void ChangeCustomButton(SurfaceElementId surface_element_id);
        void ChangeCustomEncoder(SurfaceElementId surface_element_id, int amount);


        X32_PAGE GetNextPage();
        X32_PAGE GetPrevPage();

    private:
        int confirmEncoder = -1;
        uint32_t confirmTime = 0;

        void BindMuteGroups();
        String GetEncoderName(Mixerparameter* parameter, uint index, MixerparameterAction action);
        void SyncEncoderWidget(uint encoder, bool force);
};

}