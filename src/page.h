#pragma once

#include <algorithm>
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
    private:
        SurfaceElementId confirmEncoder = SurfaceElementId::NONE; // waits for the second press
        uint32_t confirmTime = 0;
 
        String GetEncoderName(Mixerparameter* parameter, uint index, MixerparameterAction action);

    protected:
        Surface* surface;

        X32_PAGE nextPage = X32_PAGE::NONE;
        X32_PAGE prevPage = X32_PAGE::NONE;

        bool noLedOnRack = false;

        lv_obj_t* tabLayer0 = nullptr;
        uint32_t tabIndex0 = 0;
        lv_obj_t* tabLayer1 = nullptr;
        uint32_t tabIndex1 = 0;

        bool hideEncoders = false;
        bool encoder_binding = false;

        // encoder binding
        map<SurfaceElementId, LVGLEncoderWidget*> lvgl_encoder_widgets;
        sDisplayEncoder custom_encoder[MAX_DISPLAY_ENCODER] = {};

        // Mute-Group-Mode uses the encoders of all pages, OnShow() is called when this mode is left
        bool AreEncodersOccupied() { return config->GetBool(MP_ID::DISPLAY_MUTE_GROUP); }

        bool initDone = false;
        bool utilityMode = false;

        void BindEncoder(uint encoder, MP_ID mp_id, uint mp_index = 0);
        void BindEncoder(SurfaceElementId encoder, MP_ID mp_id, uint mp_index = 0);
        void BindEncoder(uint encoder, MP_ID mp_id, MP_ID mp_id_button, uint mp_index = 0);
        void BindEncoder(SurfaceElementId encoder, MP_ID mp_id, MP_ID mp_id_button, uint mp_index = 0);

        void SetEncoder(uint encoder, MP_ID mp, String buttonPressLabel);
        void SetEncoder(uint encoder, String label, String buttonPressLabel);
        void SetEncoderValue(uint encoder, float enc1);
        void SetEncoderValue(uint encoder, uint enc1);
        void SetEncoderValue(uint encoder, int enc1);
        void SetEncoderValuesEmpty();
        void UnbindEncoders();
        void UnbindEncoder(uint encoder);
        void SetEncoderHighlight(uint encoder, bool highlight);

        // Functions without a Mixerparameter: OnChangeCustomEncoder() and OnChangeCustomButton() are called
        void SetCustomEncoder(uint encoder, String name, String value, int percent = -1); // percent < 0: without bar
        void SetCustomButton(uint encoder, String text, bool highlight = false);

        // Dangerous functions have to be pressed twice: returns true at the second time
        bool Confirm(SurfaceElementId encoder);
        void CancelConfirm();

        // Text beside the tabs. layerCount > 1: other functions are available with Up/Down
        void SetHint(String text, uint layer = 0, uint layerCount = 0);
        // handles the buttons Up/Down, returns true if the layer has changed
        bool ChangeLayer(uint& layer, uint layerCount);
        void UpdateTabs();

        void SyncEncoderWidgets(bool force);
        void SyncEncoderWidget(SurfaceElementId elementIdEncoder, SurfaceElementId elementIdButton, bool force);

        void ClearEncoder(LVGLEncoderWidget* binding);
        void ClearEncoderButton(LVGLEncoderWidget* binding);
        void SetEncoderButton(LVGLEncoderWidget* binding, String text, bool highlight, bool warning);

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
        virtual void OnConfirmTimeout() {}
        // titles of the tabs that are selected with Left/Right
        virtual vector<String> GetTabs(uint& activeTab);

    public:
        Page(PageBaseParameter* pagebasepar);

        void Init();
        void Show();
        void ResetEncoderBinding();
        void UpdateMeters();
        void Change(bool syncAll = false);
        void ChangeCustomButton(SurfaceElementId surface_element_id);
        void ChangeCustomEncoder(SurfaceElementId surface_element_id, int amount);

        void BindCustom(SurfaceElementId surface_element_id, String label);

        void UtilityMode(bool mode);

        X32_PAGE GetNextPage();
        X32_PAGE GetPrevPage();
};

}
