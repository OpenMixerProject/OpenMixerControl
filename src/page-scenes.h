#pragma once

#include <sys/stat.h>
#include <time.h>
#include "page.h"

using namespace std;
using enum MP_ID;

namespace OMC
{

// List of the scene-files. Loading and overwriting has to be confirmed. Also used for the button "Library"
class PageScenes : public Page
{
    private:

        static constexpr int SCENES = 100;
        static constexpr int ROWS = 8;

        lv_obj_t* rows[ROWS] = {};
        int configindex = 0;
        String message;
        bool failed = false;
        uint32_t messageTime = 0;

    public:

        PageScenes(PageBaseParameter* pagebasepar) : Page(pagebasepar)
        {
            tabLayer0 = objects.maintab;
            tabIndex0 = 11;
        }

        void OnInit() override
        {
            lv_obj_t* widgets[ROWS] = {objects.scene_1, objects.scene_2, objects.scene_3, objects.scene_4, objects.scene_5, objects.scene_6, objects.scene_7, objects.scene_8};
            std::copy(begin(widgets), end(widgets), rows);
        }

        vector<String> GetTabs(uint& activeTab) override
        {
            activeTab = 0;
            return {"Scenes"};
        }

        void OnShow() override
        {
            // a loaded scene selects its page again, the result has to stay visible
            if (lv_tick_elaps(messageTime) > 2000)
            {
                message = "";
            }
            const bool usbConfig = helper->GetFileSize(USB_CONFIG_FILE) > 0;
            if (usbConfig && state->offerUsbConfig)
            {
                state->offerUsbConfig = false; // ask only once
                message = "Settings found on the USB drive. Press \"Load USB\" to use them or leave this page to ignore them.";
                failed = false;
            }
            SetHint(String(LV_SYMBOL_UP) + LV_SYMBOL_DOWN + " Scene");
            if (!AreEncodersOccupied())
            {
                ResetEncoderBinding();

                BindCustom(SurfaceElementId::DISPLAY_ENCODER_BUTTON_1, "Load");
                BindCustom(SurfaceElementId::DISPLAY_ENCODER_BUTTON_2, "Save");
                
                if (helper->GetUsbDevice() != 0)
                {
                    if (usbConfig)
                    {
                        BindCustom(SurfaceElementId::DISPLAY_ENCODER_BUTTON_5, "Load USB");
                    }
                    BindCustom(SurfaceElementId::DISPLAY_ENCODER_BUTTON_6, "Save USB");
                }
                config->SurfaceBind(SurfaceElementId::DISPLAY_ENCODER_6, MixerparameterAction::CHANGE, USB_AUTOSAVE);
            }
            UpdateView();
        }

        void OnChange(bool force_update) override
        {
            if (config->HasParameterChanged(DISPLAY_UP))
            {
                Select(-1);
            }
            if (config->HasParameterChanged(DISPLAY_DOWN))
            {
                Select(1);
            }
        }

        void OnChangeCustomEncoder(SurfaceElementId surface_element_id, int amount) override
        {
            if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_1)
            {
                Select(amount);
            }
        }

        void OnChangeCustomButton(SurfaceElementId surface_element_id) override
        {
            struct stat info;
            const bool exists = GetInfo(configindex, info);

            // Load
            if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_1)
            {
                if (!exists)
                {
                    SetMessage("This scene is empty", true);
                }
                else if (Confirm(surface_element_id))
                {
                    const bool ok = config->Load(configindex);
                    SetMessage(ok ? "Scene loaded" : "Loading failed", !ok);
                }
                else
                {
                    SetMessage("Press \"Load\" again to replace all current settings", false);
                }
            }
            // Save
            else if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_2)
            {
                if (!exists || Confirm(surface_element_id))
                {
                    const bool ok = config->Save(configindex);
                    SetMessage(ok ? "Scene saved" : "Saving failed", !ok);
                }
                else
                {
                    SetMessage("Press \"Save\" again to overwrite this scene", false);
                }
            }
            // Load from USB
            else if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_5)
            {
                if (Confirm(surface_element_id))
                {
                    const bool ok = config->LoadFile(USB_CONFIG_FILE);
                    SetMessage(ok ? "Settings loaded from USB" : "Loading failed", !ok);
                }
                else
                {
                    SetMessage("Press \"Load USB\" again to replace all current settings", false);
                }
            }
            // Save to USB
            else if (surface_element_id == SurfaceElementId::DISPLAY_ENCODER_BUTTON_6)
            {
                // without a mounted USB drive the file would end up in the RAM
                if (helper->GetUsbDevice() == 0)
                {
                    SetMessage("No USB drive found", true);
                }
                else if (helper->GetFileSize(USB_CONFIG_FILE) <= 0 || Confirm(surface_element_id))
                {
                    const bool ok = config->SaveFile(USB_CONFIG_FILE);
                    SetMessage(ok ? "Settings saved to USB" : "Saving failed", !ok);
                    if (ok)
                    {
                        BindCustom(SurfaceElementId::DISPLAY_ENCODER_BUTTON_5, "Load USB");
                    }
                }
                else
                {
                    SetMessage("Press \"Save USB\" again to overwrite the settings on the USB drive", false);
                }
            }
            
        }

        void OnConfirmTimeout() override
        {
            SetMessage("", false);
        }

    private:

        void Select(int amount)
        {
            CancelConfirm();
            configindex = helper->CheckBoundaries(configindex, amount, 0, SCENES - 1);
            SetMessage("", false);
        }

        void SetMessage(const String& text, bool isError)
        {
            message = text;
            failed = isError;
            messageTime = lv_tick_get();
            UpdateView();
        }

        // same filename as in Config::Save()
        static bool GetInfo(int scene, struct stat& info)
        {
            return stat((String("scene") + String(scene) + ".json").c_str(), &info) == 0;
        }

        static String GetDate(const struct stat& info)
        {
            char text[32];
            const time_t changed = info.st_mtime;
            strftime(text, sizeof(text), "%d.%m.%Y  %H:%M", localtime(&changed));
            return text;
        }

        void UpdateView()
        {
            const int first = max(0, min(configindex - ROWS / 2, SCENES - ROWS));
            for (int i = 0; i < ROWS; i++)
            {
                // Widgets of the EEZ-Userwidget "ui_row"
                const int scene = first + i;
                struct stat info;
                const bool exists = GetInfo(scene, info);
                SetLabelTextIfChanged(lv_obj_get_child(rows[i], 0), String(scene).c_str());
                String name = "-";
                if (scene == 0)
                {
                    name = "Autosave";
                }
                else if (exists)
                {
                    name = String("Scene ") + String(scene);
                }
                SetLabelTextIfChanged(lv_obj_get_child(rows[i], 1), name.c_str());
                SetLabelTextIfChanged(lv_obj_get_child(rows[i], 2), exists ? GetDate(info).c_str() : "empty");
                lv_obj_set_state(rows[i], LV_STATE_CHECKED, scene == configindex);
            }

            struct stat info;
            const bool exists = GetInfo(configindex, info);
            SetLabelTextIfChanged(objects.scene_number, String(configindex).c_str());
            String sceneInfo = exists ? GetDate(info) : String("empty");
            if (configindex == 0)
            {
                sceneInfo += "\nis overwritten automatically";
            }
            SetLabelTextIfChanged(objects.scene_info, sceneInfo.c_str());
            SetHidden(objects.scene_message, message.length() == 0);
            SetLabelTextIfChanged(objects.scene_message, message.c_str());
            SetIndicator(objects.scene_message, true, failed);
            SetCustomEncoder(0, "Select scene", String(configindex), configindex * 100 / (SCENES - 1));
        }
};

}
