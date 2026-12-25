#include "config.h"
#include "enum.h"
#include "fx-osc.h"

namespace OMC
{
    Config::Config(String model, Helper* h, bool runAsClient)
    {
        this->runAsClient = runAsClient;
        this->helper = h;
        
        surface_binding = new map<SurfaceElementId, SurfaceBindingParameter*>();
        
        if (model == "X32CORE")
        {
            _model = OMC_MODEL::X32_CORE;
        }
        else if (model == "X32RACK")
        {
            _model = OMC_MODEL::X32_RACK;
        }
        else if (model == "X32P")
        {
            _model = OMC_MODEL::X32_PRODUCER;
        }
        else if (model == "X32C")
        {
            _model = OMC_MODEL::X32_COMPACT;
        }
        else if (model == "X32")
        {
            _model = OMC_MODEL::X32_FULL;
        }
        else if (model == "M32" )
        {
            _model =  OMC_MODEL::M32_FULL;
        }
        else if (model == "M32R" )
        {
            _model =  OMC_MODEL::M32_R;
        }
        else if (model == "WINGR" )
        {
            _model =  OMC_MODEL::WING_RACK;
        }
        else if (model == "WINGC" )
        {
            _model =  OMC_MODEL::WING_COMPACT;
        }
        else if (model == "WING" )
        {
            _model =  OMC_MODEL::WING_FULL;
        }
        else
        {
            //x32log("ERROR: No model detected!\n");
            _model = OMC_MODEL::NONE;
        }

        DefineMixerparameters();
        DefineSurfaceElements();
        DefineFxParameters();
        InitAssignBanks();
    }

    bool Config::IsClientMode()
    {
        return runAsClient;
    }

    bool Config::IsModelX32Full() {
        return (_model == OMC_MODEL::X32_FULL);
    }
    bool Config::IsModelX32FullOrM32() {
        return IsModelX32Full() || IsModelM32();
    }
    bool Config::IsModelX32FullOrCompactOrProducerOrM32OrM32R() {
        return IsModelX32Full() || IsModelX32Compact() || IsModelX32Producer() || IsModelM32() || IsModelM32R();
    }
    bool Config::IsModelX32FullOrCompactOrProducerOrM32OrM32ROrRack() {
        return IsModelX32FullOrCompactOrProducerOrM32OrM32R() || IsModelX32Rack();
    }
    bool Config::IsModelX32CompactOrProducerOrM32R() {
        return IsModelX32Compact() || IsModelX32Producer() || IsModelM32R();
    }
    bool Config::IsModelX32Core() {
        return (_model == OMC_MODEL::X32_CORE);
    }
    bool Config::IsModelX32Rack() {
        return (_model == OMC_MODEL::X32_RACK);
    }
    bool Config::IsModelX32Producer() {
        return (_model == OMC_MODEL::X32_PRODUCER);
    }
    bool Config::IsModelX32Compact() {
        return (_model == OMC_MODEL::X32_COMPACT);
    }
    bool Config::IsModelX32CompactOrM32R() {
        return IsModelX32Compact() || IsModelM32R();
    }
    bool Config::IsModelX32FullOrCompactOrM32() {
        return IsModelX32Full() || IsModelX32Compact() || IsModelM32();
    }
    bool Config::IsModelX32ProducerOrRackOrM32R() {
        return IsModelX32Producer() || IsModelX32Rack() || IsModelM32R();
    }
    bool Config::IsModelM32() {
        return (_model == OMC_MODEL::M32_FULL);
    }
    bool Config::IsModelM32R() {
        return (_model == OMC_MODEL::M32_R);
    }
    bool Config::IsModelM32C() {
        return (_model == OMC_MODEL::M32_C);
    }
    bool Config::IsModelAnyXM32() {
        return IsModelX32FullOrCompactOrProducerOrM32OrM32ROrRack() || IsModelX32Core();
    }
    bool Config::IsModelWingFull() {
        return (_model == OMC_MODEL::WING_FULL);
    }
    bool Config::IsModelWingCompact() {
        return (_model == OMC_MODEL::WING_COMPACT);
    }
    bool Config::IsModelWingRack() {
        return (_model == OMC_MODEL::WING_RACK);
    }
    bool Config::IsModelAnyWing() {
        return IsModelWingFull() || IsModelWingCompact() || IsModelWingRack();
    }

    bool Config::HasDisplay()
    {
        return IsModelX32Full() || IsModelX32Compact() || IsModelX32Producer() || IsModelX32Rack() || IsModelM32() || IsModelM32R() || IsModelAnyWing();
    }

    bool Config::HasBigDisplay()
    {
        return IsModelX32Full() || IsModelX32Compact() || IsModelM32();
    }

    bool Config::HasSmallDisplay()
    {
        return IsModelX32Producer() || IsModelX32Rack() || IsModelM32R();
    }

    bool Config::HasTouchDisplay()
    {
        return IsModelAnyWing();
    }

    //#####################################################################################################################
    //
    // ##        #######     ###    ########  
    // ##       ##     ##   ## ##   ##     ## 
    // ##       ##     ##  ##   ##  ##     ## 
    // ##       ##     ## ##     ## ##     ## 
    // ##       ##     ## ######### ##     ## 
    // ##       ##     ## ##     ## ##     ## 
    // ########  #######  ##     ## ########  
    //
    //#####################################################################################################################

    bool Config::Load(uint scene)
    {
        WString::String loadFile = String("scene") + String(scene) + String(".json");

        // no file found
        if (helper->GetFileSize(loadFile.c_str()) == -1)
        {
            return false;
        }

        if (access(loadFile.c_str(), F_OK) == -1)
        {
            helper->Error("Can not load Config. File %s does not exist.", loadFile.c_str());
            return false;
        }

        // Read file
        ifstream ifs(loadFile.c_str());
        if (!ifs) { return false; }
        ostringstream oss;
        oss << ifs.rdbuf();
        if (ifs.bad()) { return false; }
        std::string entireFile = oss.str();
        ifs.close();  

        // Parse JSON
        vector<X32ConfigFileEntry> entries;
        auto error = glz::read_json(entries, entireFile);
        if (error) 
        {
            std::string error_msg = glz::format_error(error, entireFile);
            std::cout << "ERROR: " << error_msg << std::endl;
            return false;
        }

        // Reject wrong instance counts before applying any part of the scene.
        for (const auto& entry : entries)
        {
            if ((int)entry.MixerparameterId < 0) { return false; }
            if (entry.MixerparameterId >= MP_ID::__ELEMENT_COUNTER_DO_NOT_MOVE) { continue; }
            auto* parameter = GetParameter(entry.MixerparameterId);
            if (parameter->GetId() == NONE) { continue; }
            size_t size = parameter->GetType() == MP_VALUE_TYPE::STRING ? entry.string_value.size() : entry.value.size();
            if (size != parameter->GetInstances()) { return false; }
            for (float value : entry.value) { if (!std::isfinite(value)) { return false; } }
        }
        
        // Fill Mixerparameter
        helper->Log("Load %d Mixerparameters...", entries.size());
        for (uint i=0; i < entries.size(); i++)
        {
            MP_ID parameter_id = entries.at(i).MixerparameterId;   
            
            // old or malformed entry in scene file (ID is bigger then highest known ID)
            if (parameter_id >= MP_ID::__ELEMENT_COUNTER_DO_NOT_MOVE)
            {
                continue;
            }

            Mixerparameter* parameter = GetParameter(parameter_id);
            if (parameter->GetId() == NONE) { continue; }

            uint entrysize = 0;
            switch(parameter->GetType())
            {
                case MP_VALUE_TYPE::STRING:
                    parameter->Config_SetValueString(entries.at(i).string_value);
                    entrysize = entries.at(i).string_value.size();
                    break;
                    
                default:
                    parameter->Config_SetValue(entries.at(i).value);
                    entrysize = entries.at(i).value.size();
            }

            for (uint j = 0; j < entrysize; j++)
            {
                Refresh(parameter_id, j);
            }
        }

        // everything we have loaded is already stored in a file
        // But if it's not the file used by autosave (this is scene 0),
        // it has to be written on next autosave
        unsavedChanges = (scene != 0);

        helper->Log("Config loaded.\n");
        return true;
    }

    //#####################################################################################################################
    //
    //  ######     ###    ##     ## ######## 
    // ##    ##   ## ##   ##     ## ##       
    // ##        ##   ##  ##     ## ##       
    //  ######  ##     ## ##     ## ######   
    //       ## #########  ##   ##  ##       
    // ##    ## ##     ##   ## ##   ##       
    //  ######  ##     ##    ###    ######## 
    //
    //#####################################################################################################################

    bool Config::Save(uint scene)
    {
        String saveFile = String("scene") + String(scene) + String(".json");
        helper->DEBUG_INI(DEBUGLEVEL_NORMAL, "Save config to %s", saveFile.c_str());

        vector<X32ConfigFileEntry> entries;

        // go over all known Mixerparameter an store them
        for (uint i=0; i < (uint)__ELEMENT_COUNTER_DO_NOT_MOVE; i++)
        {
            Mixerparameter* parameter = GetParameter((MP_ID)i);

            if (parameter->GetId() == NONE || parameter->IsNoConfig())
            {
                // this Mixerparameter should not be written to config file
                continue;
            }

            X32ConfigFileEntry entry;
            entry.MixerparameterId = (MP_ID)i;

            switch(parameter->GetType())
            {
                case MP_VALUE_TYPE::STRING:
                    entry.string_value = parameter->Config_GetValueString();
                    break;
                default:
                    entry.value = parameter->Config_GetValue();
            }

            entries.push_back(std::move(entry));
        }

        std::string json;
        auto error = glz::write_json(entries, json);
        if (error)
        {
            std::string error_msg = glz::format_error(error, json);
            std::cout << error_msg << std::endl;
            return false;
        }

        // Replace the previous scene only after the new file has been written and closed.
        String temporary = saveFile + ".tmp";
        std::ofstream out(temporary.c_str());
        if (!out) { return false; }
        out << json;
        out.close();
        if (!out || rename(temporary.c_str(), saveFile.c_str()) != 0)
        {
            remove(temporary.c_str());
            return false;
        }

        if (scene == 0)
        {
            unsavedChanges = false;
        }
        return true;
    }

    /// @brief Checks if a Mixerparameter that is part of the scene-file was changed since the last autosave (scene 0).
    bool Config::HasUnsavedChanges()
    {
        return unsavedChanges;
    }


    //######################################################################################################################################
    //#
    //#  ##     ## #### ##      ## ######## ########  ########     ###    ########     ###    ##     ## ######## ######## ######## ########  
    //#  ###   ###  ##   ##    ##  ##       ##     ## ##     ##   ## ##   ##     ##   ## ##   ###   ### ##          ##    ##       ##     ## 
    //#  #### ####  ##    ##  ##   ##       ##     ## ##     ##  ##   ##  ##     ##  ##   ##  #### #### ##          ##    ##       ##     ## 
    //#  ## ### ##  ##     ####    ######   ########  ########  ##     ## ########  ##     ## ## ### ## ######      ##    ######   ########  
    //#  ##     ##  ##    ##  ##   ##       ##   ##   ##        ######### ##   ##   ######### ##     ## ##          ##    ##       ##   ##   
    //#  ##     ##  ##   ##    ##  ##       ##    ##  ##        ##     ## ##    ##  ##     ## ##     ## ##          ##    ##       ##    ##  
    //#  ##     ## #### ##      ## ######## ##     ## ##        ##     ## ##     ## ##     ## ##     ## ########    ##    ######## ##     ## 
    //#
    //#
    //#  ########  ######## ######## #### ##    ## #### ######## ####  #######  ##    ##  ######  
    //#  ##     ## ##       ##        ##  ###   ##  ##     ##     ##  ##     ## ###   ## ##    ## 
    //#  ##     ## ##       ##        ##  ####  ##  ##     ##     ##  ##     ## ####  ## ##       
    //#  ##     ## ######   ######    ##  ## ## ##  ##     ##     ##  ##     ## ## ## ##  ######  
    //#  ##     ## ##       ##        ##  ##  ####  ##     ##     ##  ##     ## ##  ####       ## 
    //#  ##     ## ##       ##        ##  ##   ###  ##     ##     ##  ##     ## ##   ### ##    ## 
    //#  ########  ######## ##       #### ##    ## ####    ##    ####  #######  ##    ##  ######  
    //#
    //######################################################################################################################################

    Mixerparameter* Config::DefParameter(MP_ID parameter_id, MP_CAT category, String name, uint count) {
        
        // create it
        Mixerparameter* newMpd = new Mixerparameter(parameter_id, category, name, count);

        // store in mixerparameter map (mpm)
        mpm[(uint)parameter_id] = newMpd;

        // return for further definition
        return newMpd;
    }

    void Config::DefineMixerparameters() {

        using enum MP_ID;

        // #####################
        // # Special Parameters
        // #####################

        DefParameter(NONE, MP_CAT::NONE, "None");

        // ############
        // # Settings
        // ###########

        MP_CAT cat = MP_CAT::SETTING;

        DefParameter(DEBUG_HEADER, cat, "DEBUG Header")
        ->DefStandard_Bool(true);
        
        DefParameter(DEBUG_VALUE, cat, "DEBUG")
        ->DefNoConfig()
        ->DefMinMaxStandard_Uint(0, 255, 0)
        ->DefOSC("debug");

        DefParameter(LCD_CONTRAST, cat, "LCD Contrast")
        ->DefNameShort("Contrast")
        ->DefMinMaxStandard_Uint(LCD_CONTRAST_MIN, LCD_CONTRAST_MAX, LCD_CONTRAST_DEFAULT)
        ->DefClientParameter();
        
        DefParameter(LED_BRIGHTNESS, cat, "LED Brightness")
        ->DefMinMaxStandard_Uint(LED_BRIGHTNESS_1, LED_BRIGHTNESS_4, LED_BRIGHTNESS_4)
        ->DefStepsize(64)
        ->DefClientParameter();

        DefParameter(DISPLAY_BRIGHTNESS, cat, "Display Brightness")
        ->DefMinMaxStandard_Uint(0, 255, 128) // only guessed
        ->DefClientParameter();

        DefParameter(SAMPLERATE, cat, "Samplerate")
        ->DefMinMaxStandard_Uint(44100, 48000, 48000);

        DefParameter(CHANNEL_LCD_MODE, cat, "LCD Mode")
        ->DefUOM(MP_UOM::CHANNEL_LCD_MODE)
        ->DefHideEncoderReset()
        ->DefMinMaxStandard_Uint(0, 1, 0)
        ->DefClientParameter();

        DefParameter(DSP2_PROGRAM, cat, "DSP2-Program")
        ->DefUOM(MP_UOM::DSP2_PROGRAM)
        ->DefMinMaxStandard_Uint(0, 1, 0);

        DefParameter(CARD_TYPE, cat, "Card Type")
        ->DefMinMaxStandard_Uint(0, (uint)CARD::__ELEMENT_COUNTER_DO_NOT_MOVE -1, (uint)CARD::NONE)
        ->DefCycleMode(1, 1)
        ->DefUOM(MP_UOM::CARD_TYPE)
        ->DefNoConfig(); // detected at startup

        DefParameter(CARD_SDCARD_STATE, cat, "Card SD-Card State", CARD_SDCARDS)
        ->DefMinMaxStandard_Uint(0, (uint)CARD_STATE::__ELEMENT_COUNTER_DO_NOT_MOVE, (uint)CARD_STATE::REMOVED)
        ->DefUOM(MP_UOM::CARD_SDCARD_STATE)
        ->DefNoConfig();

        DefParameter(CARD_SDCARD_TOTAL_SPACE, cat, "Card Total Space", CARD_SDCARDS)
        ->DefMinMaxStandard_Uint(0, UINT32_MAX, 0)
        ->DefUOM(MP_UOM::MEGABYTE)
        ->DefNoConfig();

        DefParameter(CARD_SDCARD_REMAINING_SPACE, cat, "Card Remaining Space", CARD_SDCARDS)
        ->DefMinMaxStandard_Uint(0, UINT32_MAX, 0)
        ->DefUOM(MP_UOM::MEGABYTE)
        ->DefNoConfig();

        DefParameter(CARD_SDCARD_USED_SPACE, cat, "Card Used Space", CARD_SDCARDS)
        ->DefMinMaxStandard_Uint(0, UINT32_MAX, 0)
        ->DefUOM(MP_UOM::MEGABYTE)
        ->DefNoConfig();
        
        DefParameter(CARD_NUMBER_OF_CHANNELS, cat, "Card Channels")
        ->DefMinMaxStandard_Uint(0, 5, 0)
        ->DefCycleMode(1, 1)
        ->DefUOM(MP_UOM::CARD_NUMBER_OF_CHANNELS);

        DefParameter(CARD_AUDIO_SOURCE, cat, "Card Source")
        ->DefMinMaxStandard_Uint(0, 1, 0)
        ->DefStepsize(1)
        ->DefUOM(MP_UOM::CARD_AUDIO_SOURCE);

        DefParameter(CARD_SDCARD, cat, "Card #")
        ->DefMinMaxStandard_Uint(0, 1, 0)
        ->DefStepsize(1)
        ->DefUOM(MP_UOM::CARD_SDCARD);

        DefParameter(CARD_POSITION, cat, "Card Position")
        ->DefMinMaxStandard_Uint(0, 24*60*60, 0) // max. 1 day in seconds
        //->DefStepsize(1)
        //->DefUOM(MP_UOM::CARD_SDCARD)
        ->DefNoConfig();

        DefParameter(CARD_TRANSPORT, cat, "Card Transport")
        ->DefMinMaxStandard_Uint(0, (uint)CARD_TRANSPORT_STATE::RECORD, 0)
        ->DefNoConfig();

        DefParameter(CARD_COMMAND, cat, "Card Command")
        ->DefMinMaxStandard_Uint(0, (uint)CARD_COMMAND_ID::__ELEMENT_COUNTER_DO_NOT_MOVE - 1, 0)
        ->DefNoConfig();

        DefParameter(CARD_SEEK, cat, "Card Seek")
        ->DefMinMaxStandard_Uint(0, 24*60*60, 0)
        ->DefNoConfig();

        DefParameter(CARD_SESSION, cat, "Card Session")
        ->DefMinMaxStandard_Uint(0, CARD_MAX_SESSIONS - 1, 0)
        ->DefNoConfig();

        DefParameter(CARD_SESSION_COUNT, cat, "Card Sessions")
        ->DefMinMaxStandard_Uint(0, CARD_MAX_SESSIONS, 0)
        ->DefNoConfig();

        DefParameter(CARD_SESSION_NAME, cat, "Card Session Name", CARD_MAX_SESSIONS)
        ->DefStandard_String("")
        ->DefNoConfig();

        DefParameter(CARD_LENGTH, cat, "Card Session Length")
        ->DefMinMaxStandard_Uint(0, 24*60*60, 0)
        ->DefNoConfig();

        DefParameter(CARD_SESSION_CHANNELS, cat, "Card Session Channels")
        ->DefMinMaxStandard_Uint(0, 32, 0)
        ->DefNoConfig();

        DefParameter(CARD_MARKER_COUNT, cat, "Card Markers")
        ->DefMinMaxStandard_Uint(0, 999, 0)
        ->DefNoConfig();

        DefParameter(CARD_MESSAGE, cat, "Card Message")
        ->DefStandard_String("")
        ->DefNoConfig();

        // ##########
        // # Routing 
        // ##########

        cat = MP_CAT::ROUTING;

        DefParameter(ROUTING_FPGA, cat, "Routing FPGA", 208)  // 208 -> size of fpga routing struct! (prepared for both AES50-ports, but only 160 are used at the moment)
        ->DefUOM(MP_UOM::FPGA_ROUTING)
        ->DefHideEncoderSlider()
        ->DefMinMaxStandard_Uint(0, NUM_INPUT_CHANNEL, 0) // 161 = OFF + 160 channels
        ->DefOSC("route_fpga");

        DefParameter(ROUTING_DSP_INPUT, cat, "Input", MAX_FPGA_TO_DSP1_CHANNELS) // 40 routable DSP-input channels from FPGA
        ->DefUOM(MP_UOM::DSP_ROUTING)
        ->DefHideEncoderSlider()
        ->DefMinMaxStandard_Uint(0, DSP_MAX_INTERNAL_CHANNELS - 1, 0) // 0=OFF, 92=Talkback
        ->DefOSC("route_dsp_in");

        DefParameter(ROUTING_DSP_INPUT_TAPPOINT, cat, "Tappoint", MAX_FPGA_TO_DSP1_CHANNELS) // 40 routable DSP-input channels from FPGA
        ->DefUOM(MP_UOM::TAPPOINT)
        ->DefMinMaxStandard_Uint(0, 4, (uint)DSP_TAP::INPUT)
        ->DefOSC("route_dsp_in_tap");

        DefParameter(ROUTING_DSP_OUTPUT, cat, "Output", (MAX_DSP1_TO_FPGA_CHANNELS + MAX_DSP1_TO_DSP2_CHANNELS)) // 40 routable DSP-output-channels to FPGA and 24 routable DSP-output-channels to DSP2
        ->DefUOM(MP_UOM::DSP_ROUTING)
        ->DefHideEncoderSlider()
        ->DefMinMaxStandard_Uint(0, DSP_MAX_INTERNAL_CHANNELS - 1, 0) // 0=OFF, 92=Talkback
        ->DefOSC("route_dsp_out");

        DefParameter(ROUTING_DSP_OUTPUT_TAPPOINT, cat, "Tappoint", (MAX_DSP1_TO_FPGA_CHANNELS + MAX_DSP1_TO_DSP2_CHANNELS)) // 40 routable DSP-output-channels to FPGA and 24 routable DSP-output-channels to DSP2
        ->DefUOM(MP_UOM::TAPPOINT)
        ->DefMinMaxStandard_Uint(0, 4, (uint)DSP_TAP::POST_FADER)
        ->DefOSC("route_dsp_out_tap");

        DefParameter(DELAY_DSP_INPUT, cat, "Delay", MAX_FPGA_TO_DSP1_CHANNELS) // 40 routable DSP-input channels from FPGA
        ->DefUOM(MP_UOM::MS)
        ->DefStepsize(0.33334f)
        ->DefMinMaxStandard_Float(0, 500, 0, 1) // 0...500ms, Default: 0ms
        ->DefOSC("ch_delay");

        DefParameter(DELAY_DSP_OUTPUT, cat, "Delay", MAX_DSP1_TO_FPGA_CHANNELS) // 40 routable DSP-output-channels with delay
        ->DefUOM(MP_UOM::MS)
        ->DefStepsize(0.33334f)
        ->DefMinMaxStandard_Float(0, 500, 0, 1) // 0...500ms, Default: 0ms
        ->DefOSC("route_dsp_out_delay");

        // ########
        // # State
        // ########

        cat = MP_CAT::STATE;

        DefParameter(SOLO_ACTIVE, cat, "Clear Solo State")
        ->DefNoConfig()
        ->DefStandard_Bool(false)
        ->DefButtonBlink();

        DefParameter(CLEAR_SOLO_COMMAND, cat, "Clear Solo Command")
        ->DefNoConfig()
        ->DefStandard_Bool(false);

        // DefParameter(ACTIVE_SCENE, cat, "Active Scene")
        // ->DefMinMaxStandard_Uint(0, 99, 0);

        DefParameter(SELECTED_CHANNEL, cat, "Selected Ch")
        ->DefUOM(MP_UOM::ZERO_BASED_INDEX__START_BY_ONE)
        ->DefHideEncoderReset()
        ->DefMinMaxStandard_Uint(0, MAX_VCHANNELS - 1, 0)
        ->DefClientParameter();

        DefParameter(ACTIVE_PAGE, cat, "Active Page")
        ->DefHideEncoderSlider()
        ->DefMinMaxStandard_Uint(0, (uint)X32_PAGE::__ELEMENT_COUNTER_DO_NOT_MOVE - 1, (uint)X32_PAGE::HOME)
        ->DefClientParameter();

        DefParameter(BANKING_EQ, cat, "EQ")
        ->DefUOM(MP_UOM::BANKING_EQ)
        ->DefHideEncoderReset()
        ->DefMinMaxStandard_Uint(0, MAX_CHAN_EQS - 1, 0)
        ->DefClientParameter();

        DefParameter(BANKING_INPUT, cat, "Banking Input")
        ->DefHideEncoderReset()
        ->DefMinMaxStandard_Uint(0, (uint)OMCBankId::__ELEMENT_COUNTER_DO_NOT_MOVE - 1, (uint)OMCBankId::None)
        ->DefClientParameter();

        DefParameter(BANKING_BUS, cat, "Banking Bus")
        ->DefHideEncoderReset()
        ->DefMinMaxStandard_Uint(0, (uint)OMCBankId::__ELEMENT_COUNTER_DO_NOT_MOVE - 1, (uint)OMCBankId::None)
        ->DefClientParameter();

        DefParameter(BANKING_BUS_SENDS, cat, "Banking Bus Sends")
        ->DefHideEncoderReset()
        ->DefMinMaxStandard_Uint(0, 3, 0)
        ->DefClientParameter();

        DefParameter(BANKING_ASSIGN, cat, "Banking Assign")
        ->DefHideEncoderReset()
        ->DefMinMaxStandard_Uint(0, 2, 0)
        ->DefClientParameter();

        // Virtual keyboard on surface, as a prototype just on the Bus Section

        DefParameter(VKEYBOARD_ACTIVE, cat, "Virtual Keyboard Active")
        ->DefNoConfig()
        ->DefStandard_Bool(false)
        ->DefClientParameter();

        DefParameter(VKEYBOARD_STRING, cat, "Virtual Keyboard", CHANNEL_NAME_MAX_LENGTH)
        ->DefNoConfig()
        ->DefStandard_String("")
        ->DefClientParameter();

        DefParameter(VKEYBOARD_VKEYS, cat, "Virtual Keyboard VKeys", CHANNEL_NAME_MAX_LENGTH * 2)
        ->DefNoConfig()
        ->DefStandard_Bool(false)
        ->DefClientParameter();

        DefParameter(IP_ADDRESS, cat, "IP-Address", 1)
        ->DefNoConfig()
        ->DefStandard_String("0.0.0.0")
        ->DefOSC("ip_address");

        DefParameter(AES50A_DEVICE_NAME, cat, "AES50A Device Name", 1)
        ->DefNoConfig()
        ->DefStandard_String("...")
        ->DefOSC("aes50a_device_name");

        DefParameter(AES50B_DEVICE_NAME, cat, "AES50B Device Name", 1)
        ->DefNoConfig()
        ->DefStandard_String("...")
        ->DefOSC("aes50b_device_name");

        // ###########
        // # Display
        // ###########

        cat = MP_CAT::DISPLAY;

        DefParameter(DISPLAY_UTILITY, cat, "Display Utility")->DefNoConfig()->DefStandard_Bool(false)->DefClientParameter();
        DefParameter(DISPLAY_MUTE_GROUP, cat, "Display Mute Group")->DefNoConfig()->DefStandard_Bool(false)->DefClientParameter();

        DefParameter(DISPLAY_LEFT, cat, "Display Left")->DefNoConfig()->DefStandard_Bool(false)->DefClientParameter();
        DefParameter(DISPLAY_RIGHT, cat, "Display Right")->DefNoConfig()->DefStandard_Bool(false)->DefClientParameter();
        DefParameter(DISPLAY_UP, cat, "Display Up")->DefNoConfig()->DefStandard_Bool(false)->DefClientParameter();
        DefParameter(DISPLAY_DOWN, cat, "Display Down")->DefNoConfig()->DefStandard_Bool(false)->DefClientParameter();

        // ###########
        // # Global
        // ###########

        cat = MP_CAT::GLOBAL;

        DefParameter(MONITOR_VOLUME, cat, "Monitor")
        ->DefNameShort("Mon")
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(CHANNEL_VOLUME_MIN, CHANNEL_VOLUME_MAX, 0.0f, 1)
        ->DefOSC("mon_lvl");

        DefParameter(MONITOR_TAPPOINT, cat, "Monitor Tappoint")
        ->DefMinMaxStandard_Uint(0, 81, 0);

        // Tappoint of soloed channels: Pre Fader = PFL, Post Fader = AFL
        DefParameter(SOLO_TAPPOINT, cat, "Solo Tap")
        ->DefUOM(MP_UOM::TAPPOINT)
        ->DefHideEncoderSlider()
        ->DefMinMaxStandard_Uint((uint)DSP_TAP::INPUT, (uint)DSP_TAP::POST_FADER, (uint)DSP_TAP::PRE_FADER)
        ->DefOSC("solo_tap");

        // Mute Group "master switches"
        for (uint i = 0; i < MUTE_GROUPS; i++)
        {
            DefParameter(MpCalcId(MUTE_GROUP_1_MUTE, i), cat, String("Mute Grp ") + String(i+1) + String(" On"))
            ->DefStandard_Bool(false)
            ->DefAssignMembersIfTo(DISPLAY_MUTE_GROUP, MpCalcId(MUTE_GROUP_1, i))
            ->DefOSC(String("mgrp") + String(i+1) + String("_mute"));
        }

        // DCA Group "master" - for DCA Spill and assigning the DCA Group via select button
        for (uint i = 0; i < DCA_GROUPS; i++)
        {
            DefParameter(MpCalcId(DCA_GROUP_1_MASTER, i), cat, String("DCA Grp ") + String(i+1) + String(" Spill"))
            ->DefStandard_Bool(false)
            ->DefAssignMembersIfTo(DISPLAY_UTILITY, MpCalcId(DCA_GROUP_1, i))
            ->DefButtonBlink();
        }


        // ###########
        // # Channels
        // ###########

        cat = MP_CAT::CHANNEL;

        DefParameter(CHANNEL_NAME_INTERN, cat, "Ch Name (intern)", MAX_VCHANNELS)
        ->DefNoConfig()
        ->DefStandard_String("CH", false, true)
        ->DefReadonly();
        
        DefParameter(CHANNEL_NAME, cat, "Ch Name", MAX_VCHANNELS)
        ->DefStandard_String("Kanal", false, true)
        ->DefOSC("ch_name");    

        DefParameter(CHANNEL_COLOR, cat, "Ch Color", MAX_VCHANNELS)
        ->DefNameShort("Color")
        ->DefMinMaxStandard_Uint((uint)X32_COLOR::BLACK, (uint)X32_COLOR::WHITE, (uint)X32_COLOR::YELLOW)
        ->DefOSC("ch_color");

        DefParameter(CHANNEL_COLOR_INVERTED, cat, "Ch Color Inverted", MAX_VCHANNELS)
        ->DefNameShort("ColInv")
        ->DefStandard_Bool(false)
        ->DefOSC("ch_color_inverted");
        
        DefParameter(CHANNEL_PHASE_INVERT, cat, "Phase Inverted", MAX_VCHANNELS)
        ->DefNameShort("Phase")
        ->DefStandard_Bool(false)
        ->DefOSC("ch_phase");
        
        DefParameter(CHANNEL_PHANTOM, cat, "Phantom", MAX_VCHANNELS)
        ->DefNameShort("48V")
        ->DefStandard_Bool(false)
        ->DefOSC("ch_phantom");
        
        DefParameter(CHANNEL_GAIN, cat, "Gain", MAX_VCHANNELS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(CHANNEL_GAIN_MIN, CHANNEL_GAIN_MAX, 0.0f, 1)
        ->DefOSC("ch_gain");
        
        DefParameter(CHANNEL_VOLUME, cat, "Volume", MAX_VCHANNELS)
        ->DefNameShort("Vol")
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(CHANNEL_VOLUME_MIN, CHANNEL_VOLUME_MAX, CHANNEL_VOLUME_MIN, 1)
        ->DefOSC("fader");

        DefParameter(CHANNEL_VOLUME_SUB, cat, "Volume Sub", MAX_VCHANNELS)
        ->DefNameShort("Sub")
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(CHANNEL_VOLUME_MIN, CHANNEL_VOLUME_MAX, CHANNEL_VOLUME_MIN, 1)
        ->DefOSC("ch_send_sub_lvl");
        
        DefParameter(CHANNEL_SOLO, cat, "Solo", MAX_VCHANNELS)
        ->DefStandard_Bool(false)
        ->DefOSC("ch_solo");
        
        DefParameter(CHANNEL_INSERT_SOURCE, cat, "Insert Source", MAX_VCHANNELS)
        ->DefNameShort("Insert")
        ->DefUOM(MP_UOM::DSP_CHANNEL)
        ->DefHideEncoderSlider()
        ->DefMinMaxStandard_Uint(DSP_BUF_IDX_OFF, DSP_BUF_IDX_TALKBACK, 0) // 0 = insert off = channel itself
        ->DefOSC("ch_insert");

        DefParameter(CHANNEL_MUTE, cat, "Mute", MAX_VCHANNELS)
        ->DefStandard_Bool(false)
        ->DefOSC("ch_mute");

        // Mute group membership: the path names the group, the OSC index selects the channel.
        for (uint i = 0; i < MUTE_GROUPS; i++)
        {
            DefParameter(MpCalcId(MUTE_GROUP_1, i), cat, String("Mute Grp ") + String(i+1) + String(" Assign"), MAX_VCHANNELS)
            ->DefStandard_Bool(false)
            ->DefOSC(String("ch_mgrp") + String(i+1));
        }
        
        // DCA Group Membership
        for (uint i = 0; i < DCA_GROUPS; i++)
        {
            DefParameter(MpCalcId(DCA_GROUP_1, i), cat, String("DCA Grp ") + String(i+1) + String(" Assign"), MAX_VCHANNELS)
            ->DefStandard_Bool(false)
            ->DefOSC(String("ch_dca") + String(i+1));
        }

        DefParameter(CHANNEL_PANORAMA, cat, "Pan/Bal", MAX_VCHANNELS)
        ->DefUOM(MP_UOM::PANORAMA)
        ->DefMinMaxStandard_Float(CHANNEL_PANORAMA_MIN, CHANNEL_PANORAMA_MAX, 0.0f)
        ->DefStepsize(2)
        ->DefOSC("ch_pan");

        DefParameter(CHANNEL_SEND_LR, cat, "Send LR", MAX_VCHANNELS)
        ->DefStandard_Bool(true)
        ->DefOSC("ch_send_lr");

        DefParameter(CHANNEL_SEND_SUB, cat, "Send Sub", MAX_VCHANNELS)
        ->DefStandard_Bool(false)
        ->DefOSC("ch_send_sub");

        // Only for matrices: the odd matrix gets the left and the even matrix the right signal
        DefParameter(CHANNEL_STEREOLINK, cat, "Stereo Link", MAX_VCHANNELS)
        ->DefNameShort("Link")
        ->DefStandard_Bool(false)
        ->DefOSC("ch_link");

        // Sends
        cat = MP_CAT::CHANNEL_SENDS;
        for (uint i = 0; i < BUS_SENDS; i++)
        {
            DefParameter(MpCalcId(CHANNEL_BUS_SEND01, i), cat, String("Bus Send ") + (i + 1), MAX_VCHANNELS)
            ->DefUOM(MP_UOM::DB)
            ->DefStepsize(0.5f)
            ->DefMinMaxStandard_Float(CHANNEL_VOLUME_MIN, CHANNEL_VOLUME_MAX, CHANNEL_VOLUME_MIN, 1)
            ->DefOSC(String("ch_send") + String(i + 1) + String("_lvl"));
        }
        
        for (uint i = 0; i < BUS_SENDS; i++)
        {
            DefParameter(MpCalcId(CHANNEL_BUS_SEND01_TAPPOINT, i), cat, String("Bus Send ")  + (i + 1) + " Tap", MAX_VCHANNELS)
            ->DefUOM(MP_UOM::TAPPOINT)
            ->DefHideEncoderSlider()
            ->DefMinMaxStandard_Uint(0, 4, (uint)DSP_TAP::POST_FADER)
            ->DefOSC(String("ch_send") + String(i + 1) + String("_tap"));
        }    

        // gate
        cat = MP_CAT::CHANNEL_GATE;

        DefParameter(CHANNEL_GATE_ENABLE, cat, "Gate Enable", MAX_VCHANNELS)
        ->DefNameShort("Gate")
        ->DefStandard_Bool(false)
        ->DefOSC("ch_gate");
    
        DefParameter(CHANNEL_GATE_TRESHOLD, cat, "Threshold", MAX_VCHANNELS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(GATE_THRESHOLD_MIN, GATE_THRESHOLD_MAX, GATE_THRESHOLD_MIN, 0)
        ->DefOSC("ch_gate_thr");
        
        DefParameter(CHANNEL_GATE_RANGE, cat, "Range", MAX_VCHANNELS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(GATE_RANGE_MIN, GATE_RANGE_MAX, GATE_RANGE_MAX, 1)
        ->DefOSC("ch_gate_range");
        
        DefParameter(CHANNEL_GATE_ATTACK, cat, "Attack", MAX_VCHANNELS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(GATE_ATTACK_MIN, GATE_ATTACK_MAX, 10.0f, 0)
        ->DefOSC("ch_gate_attack");
        
        DefParameter(CHANNEL_GATE_HOLD, cat, "Hold", MAX_VCHANNELS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(GATE_HOLD_MIN, GATE_HOLD_MAX, 50.0f, 0)
        ->DefOSC("ch_gate_hold");
        
        DefParameter(CHANNEL_GATE_RELEASE, cat, "Release", MAX_VCHANNELS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(GATE_RELEASE_MIN, GATE_RELEASE_MAX, 250.0f, 0)
        ->DefOSC("ch_gate_release");

        DefParameter(CHANNEL_GATE_MODE, cat, "Mode", MAX_VCHANNELS)
        ->DefUOM(MP_UOM::GATE_MODE)
        ->DefHideEncoderSlider()
        ->DefMinMaxStandard_Uint((uint)GATE_MODE::GATE, (uint)GATE_MODE::DUCKER, (uint)GATE_MODE::GATE)
        ->DefOSC("ch_gate_mode");

        DefParameter(CHANNEL_GATE_KEYSOURCE, cat, "Key Source", MAX_VCHANNELS)
        ->DefNameShort("Key")
        ->DefUOM(MP_UOM::KEY_SOURCE)
        ->DefHideEncoderSlider()
        ->DefMinMaxStandard_Uint(DSP_BUF_IDX_OFF, DSP_BUF_IDX_MIXBUS + MAX_BUSSES - 1, DSP_BUF_IDX_OFF)
        ->DefOSC("ch_gate_key");

        // dynamics
        cat = MP_CAT::CHANNEL_DYNAMICS;

        DefParameter(CHANNEL_COMPRESSOR_ENABLE, cat, "Dynamics Enable", MAX_VCHANNELS)
        ->DefNameShort("DyEn")
        ->DefStandard_Bool(false)
        ->DefOSC("ch_dyn");

        DefParameter(CHANNEL_DYNAMICS_TRESHOLD, cat, "Threshold", MAX_VCHANNELS)
        ->DefNameShort("DyThr")
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(DYNAMICS_THRESHOLD_MIN, DYNAMICS_THRESHOLD_MAX, DYNAMICS_THRESHOLD_MAX, 0)
        ->DefOSC("ch_dyn_thr");
        
        DefParameter(CHANNEL_DYNAMICS_RATIO, cat, "Ratio", MAX_VCHANNELS)
        ->DefNameShort("DyRat")
        ->DefUOM(MP_UOM::NONE)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(DYNAMICS_RATIO_MIN, DYNAMICS_RATIO_MAX, 3, 1)
        ->DefOSC("ch_dyn_ratio");
        
        DefParameter(CHANNEL_DYNAMICS_MAKEUP, cat, "Makeup", MAX_VCHANNELS)
        ->DefNameShort("DyMUp")
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(DYNAMICS_MAKEUP_MIN, DYNAMICS_MAKEUP_MAX, DYNAMICS_MAKEUP_MIN, 1)
        ->DefOSC("ch_dyn_gain");
        
        DefParameter(CHANNEL_DYNAMICS_ATTACK, cat, "Attack", MAX_VCHANNELS)
        ->DefNameShort("DyAtt")
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(DYNAMICS_ATTACK_MIN, DYNAMICS_ATTACK_MAX, 10.0f, 0)
        ->DefOSC("ch_dyn_attack");
        
        DefParameter(CHANNEL_DYNAMICS_HOLD, cat, "Hold", MAX_VCHANNELS)
        ->DefNameShort("DyHol")
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(DYNAMICS_HOLD_MIN, DYNAMICS_HOLD_MAX, 10.0f, 0)
        ->DefOSC("ch_dyn_hold");
        
        DefParameter(CHANNEL_DYNAMICS_RELEASE, cat, "Release", MAX_VCHANNELS)
        ->DefNameShort("DyRel")
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(DYNAMICS_RELEASE_MIN, DYNAMICS_RELEASE_MAX, 150.0f, 0)
        ->DefOSC("ch_dyn_release");

        DefParameter(CHANNEL_DYNAMICS_MODE, cat, "Mode", MAX_VCHANNELS)
        ->DefNameShort("DyMod")
        ->DefUOM(MP_UOM::DYNAMICS_MODE)
        ->DefHideEncoderSlider()
        ->DefMinMaxStandard_Uint((uint)DYNAMICS_MODE::COMPRESSOR, (uint)DYNAMICS_MODE::EXPANDER, (uint)DYNAMICS_MODE::COMPRESSOR)
        ->DefOSC("ch_dyn_mode");

        DefParameter(CHANNEL_DYNAMICS_KNEE, cat, "Knee", MAX_VCHANNELS)
        ->DefNameShort("DyKne")
        ->DefStepsize(1.0f)
        ->DefMinMaxStandard_Float(0.0f, DYNAMICS_KNEE_MAX, 0.0f, 0)
        ->DefOSC("ch_dyn_knee");

        DefParameter(CHANNEL_DYNAMICS_MIX, cat, "Mix", MAX_VCHANNELS)
        ->DefNameShort("DyMix")
        ->DefUOM(MP_UOM::PERCENT)
        ->DefStepsize(0.05f)
        ->DefMinMaxStandard_Float(0.0f, 1.0f, 1.0f, 0)
        ->DefOSC("ch_dyn_mix");

        // EQ
        cat = MP_CAT::CHANNEL_EQ;

        DefParameter(CHANNEL_LOWCUT_ENABLE, cat, "Lowcut Enable", MAX_VCHANNELS)
        ->DefNameShort("LC En")
        ->DefStandard_Bool(false)
        ->DefOSC("ch_locut");

        DefParameter(CHANNEL_LOWCUT_FREQ, cat, "Lowcut", MAX_VCHANNELS)
        ->DefNameShort("LC Fr")
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1) // frequency mode
        ->DefStepsize(1)
        ->DefMinMaxStandard_Float(20.0f, 400.0f, 100.0f)
        ->DefOSC("ch_locut_freq");

        DefParameter(CHANNEL_LOWCUT_SLOPE, cat, "Lowcut Slope", MAX_VCHANNELS)
        ->DefNameShort("LC Sl")
        ->DefUOM(MP_UOM::DB_PER_OCTAVE)
        ->DefStepsize(6)
        ->DefHideEncoderSlider()
        ->DefMinMaxStandard_Uint(6, 24, 24)
        ->DefOSC("ch_locut_slope");

        DefParameter(CHANNEL_EQ_ENABLE, cat, "EQ Enable", MAX_VCHANNELS)
        ->DefNameShort("EQ En")
        ->DefStandard_Bool(false)
        ->DefOSC("ch_eq");

        // bands 5 and 6 are only used by the busses (see Helper::GetEqBandCount())
        const float channel_eq_freq[MAX_CHAN_EQS] = {125.0f, 500.0f, 2000.0f, 10000.0f, 1000.0f, 5000.0f};
        for (uint i = 0; i < MAX_CHAN_EQS; i++)
        {
            DefParameter(MpCalcId(CHANNEL_EQ_TYPE1, i), cat, String("EQ Type ") + String(i + 1), MAX_VCHANNELS)
            ->DefNameShort(String("EQTy") + String(i + 1))
            ->DefUOM(MP_UOM::EQ_TYPE)
            ->DefHideEncoderReset()
            ->DefMinMaxStandard_Uint(0, 7, 1)
            ->DefCycleMode(1, 1)
            ->DefOSC(String("ch_eq_") + String(i + 1) + String("t"));

            DefParameter(MpCalcId(CHANNEL_EQ_FREQ1, i), cat, String("EQ Freq ") + String(i + 1), MAX_VCHANNELS)
            ->DefNameShort(String("EQFr") + String(i + 1))
            ->DefUOM(MP_UOM::HZ)
            ->DefStepmode(1) // frequency mode
            ->DefMinMaxStandard_Float(20.0f, 20000.0f, channel_eq_freq[i])
            ->DefOSC(String("ch_eq_") + String(i + 1) + String("f"));

            DefParameter(MpCalcId(CHANNEL_EQ_GAIN1, i), cat, String("EQ Gain ") + String(i + 1), MAX_VCHANNELS)
            ->DefNameShort(String("EQGa") + String(i + 1))
            ->DefUOM(MP_UOM::DB)
            ->DefStepsize(0.5f)
            ->DefMinMaxStandard_Float(-15.0f, 15.0f, 0.0f, 1)
            ->DefOSC(String("ch_eq_") + String(i + 1) + String("g"));
    
            DefParameter(MpCalcId(CHANNEL_EQ_Q1, i), cat, String("EQ Q ") + String(i + 1), MAX_VCHANNELS)
            ->DefNameShort(String("EQ Q") + String(i + 1))
            ->DefStepsize(0.1f)
            ->DefMinMaxStandard_Float(0.3f, 10.0f, 2.0f, 1)
            ->DefOSC(String("ch_eq_") + String(i + 1) + String("q"));
        }

        // ###########
        // # Meter
        // ###########
        cat = MP_CAT::CHANNEL_METER;

        DefParameter(CHANNEL_METER_DECAYED_POST_GAIN, cat, String("Meter Decayed"), MAX_VCHANNELS)
        ->DefUOM(MP_UOM::DBFS)
        ->DefMinMaxStandard_Int(-120, 0, -120)
        ->DefSilent();

        DefParameter(CHANNEL_GATE_GAINREDUCTION, cat, String("Gate Reduction"), MAX_VCHANNELS)
        ->DefUOM(MP_UOM::DB)
        ->DefNoConfig()
        ->DefMinMaxStandard_Float(0.0f, GAINREDUCTION_MAX, 0.0f, 1)
        ->DefSilent();

        DefParameter(CHANNEL_DYNAMICS_GAINREDUCTION, cat, String("Dynamics Reduction"), MAX_VCHANNELS)
        ->DefUOM(MP_UOM::DB)
        ->DefNoConfig()
        ->DefMinMaxStandard_Float(0.0f, GAINREDUCTION_MAX, 0.0f, 1)
        ->DefSilent();

        DefParameter(MAIN_L_METER_DECAYED_POST_GAIN, cat, String("Meter Main L"))
        ->DefUOM(MP_UOM::DBFS)
        ->DefMinMaxStandard_Int(-120, 0, -120)
        ->DefSilent();

        DefParameter(MAIN_R_METER_DECAYED_POST_GAIN, cat, String("Meter Main R"))
        ->DefUOM(MP_UOM::DBFS)
        ->DefMinMaxStandard_Int(-120, 0, -120)
        ->DefSilent();

        DefParameter(SUB_METER_DECAYED_POST_GAIN, cat, String("Meter Sub"))
        ->DefUOM(MP_UOM::DBFS)
        ->DefMinMaxStandard_Int(-120, 0, -120)
        ->DefSilent();

        // ###########
        // # FX
        // ###########
        cat = MP_CAT::FX;

        // global

        DefParameter(FX_TYPE, cat, "FX Type", MAX_FX_SLOTS)
        ->DefMinMaxStandard_Uint((uint)FX_TYPE::NONE, (uint)FX_TYPE::__ELEMENT_COUNTER_DO_NOT_MOVE - 1, (uint)FX_TYPE::NONE)
        ->DefUOM(MP_UOM::FX_TYPE);


        // reverb
        cat = MP_CAT::FX_PARAMETER_REVERB;

        #define FX_REVERB_ROOMSIZE_MIN         0.0f // ms
        #define FX_REVERB_ROOMSIZE_DEFAULT   150.0f // ms
        #define FX_REVERB_ROOMSIZE_MAX      1000.0f // ms
        #define FX_REVERB_RT60_MIN             0.0f // s
        #define FX_REVERB_RT60_DEFAULT         3.0f // s
        #define FX_REVERB_RT60_MAX           100.0f // s
        #define FX_REVERB_LPFREQ_MIN          20.0f // Hz
        #define FX_REVERB_LPFREQ_DEFAULT   14000.0f // Hz
        #define FX_REVERB_LPFREQ_MAX       20000.0f // Hz
        #define FX_REVERB_DRY_MIN              0.0f //
        #define FX_REVERB_DRY_DEFAULT          1.0f //
        #define FX_REVERB_DRY_MAX              1.0f //
        #define FX_REVERB_WET_MIN              0.0f //
        #define FX_REVERB_WET_DEFAULT          0.25f //
        #define FX_REVERB_WET_MAX              1.0f //

        // reverb roomsize
        DefParameter(FX_REVERB_ROOMSIZE, cat, "Rev Room", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(FX_REVERB_ROOMSIZE_MIN, FX_REVERB_ROOMSIZE_MAX, FX_REVERB_ROOMSIZE_DEFAULT, 0);
        // reverb rt60
        DefParameter(FX_REVERB_RT60, cat, "Rev RT60", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::SECONDS)
        ->DefMinMaxStandard_Float(FX_REVERB_RT60_MIN, FX_REVERB_RT60_MAX, FX_REVERB_RT60_DEFAULT, 1);
        // reverb lowpass
        DefParameter(FX_REVERB_LPFREQ, cat, "Rev LPF", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1) // frequency mode
        ->DefMinMaxStandard_Float(FX_REVERB_LPFREQ_MIN, FX_REVERB_LPFREQ_MAX, FX_REVERB_LPFREQ_DEFAULT, 0);
        // reverb dry
        DefParameter(FX_REVERB_DRY, cat, "Rev Dry", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::PERCENT)
        ->DefMinMaxStandard_Float(FX_REVERB_DRY_MIN, FX_REVERB_DRY_MAX, FX_REVERB_DRY_DEFAULT);
        // reverb wet
        DefParameter(FX_REVERB_WET, cat, "Rev Wet", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::PERCENT)
        ->DefMinMaxStandard_Float(FX_REVERB_WET_MIN, FX_REVERB_WET_MAX, FX_REVERB_WET_DEFAULT);

        // chorus
        cat = MP_CAT::FX_PARAMETER_CHORUS;

        #define FX_CHORUS_DEPTH_A_MIN          0.0f //
        #define FX_CHORUS_DEPTH_A_DEFAULT     10.0f //
        #define FX_CHORUS_DEPTH_A_MAX        100.0f //
        #define FX_CHORUS_DEPTH_B_MIN          0.0f //
        #define FX_CHORUS_DEPTH_B_DEFAULT     10.0f //
        #define FX_CHORUS_DEPTH_B_MAX        100.0f //
        #define FX_CHORUS_DELAY_A_MIN          0.0f // ms
        #define FX_CHORUS_DELAY_A_DEFAULT     15.0f // ms
        #define FX_CHORUS_DELAY_A_MAX        100.0f // ms
        #define FX_CHORUS_DELAY_B_MIN          0.0f // ms
        #define FX_CHORUS_DELAY_B_DEFAULT     20.0f // ms
        #define FX_CHORUS_DELAY_B_MAX        100.0f // ms
        #define FX_CHORUS_PHASE_A_MIN          0.0f //
        #define FX_CHORUS_PHASE_A_DEFAULT      0.0f //
        #define FX_CHORUS_PHASE_A_MAX        100.0f //
        #define FX_CHORUS_PHASE_B_MIN          0.0f //
        #define FX_CHORUS_PHASE_B_DEFAULT      0.0f //
        #define FX_CHORUS_PHASE_B_MAX        100.0f //
        #define FX_CHORUS_FREQ_A_MIN          0.05f //
        #define FX_CHORUS_FREQ_A_DEFAULT       1.5f //
        #define FX_CHORUS_FREQ_A_MAX          10.0f //
        #define FX_CHORUS_FREQ_B_MIN          0.05f //
        #define FX_CHORUS_FREQ_B_DEFAULT       1.6f //
        #define FX_CHORUS_FREQ_B_MAX          10.0f //

        // chorus depth
        DefParameter(FX_CHORUS_DEPTH_A, cat, "Depth A", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefMinMaxStandard_Float(FX_CHORUS_DEPTH_A_MIN, FX_CHORUS_DEPTH_A_MAX, FX_CHORUS_DEPTH_A_DEFAULT);

        DefParameter(FX_CHORUS_DEPTH_B, cat, "Depth B", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefMinMaxStandard_Float(FX_CHORUS_DEPTH_B_MIN, FX_CHORUS_DEPTH_B_MAX, FX_CHORUS_DEPTH_B_DEFAULT);

        // chorus delay
        DefParameter(FX_CHORUS_DELAY_A, cat, "Delay A", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(FX_CHORUS_DELAY_A_MIN, FX_CHORUS_DELAY_A_MAX, FX_CHORUS_DELAY_A_DEFAULT);

        DefParameter(FX_CHORUS_DELAY_B, cat, "Delay B", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(FX_CHORUS_DELAY_B_MIN, FX_CHORUS_DELAY_B_MAX, FX_CHORUS_DELAY_B_DEFAULT);

        // chorus phase
        DefParameter(FX_CHORUS_PHASE_A, cat, "Phase A", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefMinMaxStandard_Float(FX_CHORUS_PHASE_A_MIN, FX_CHORUS_PHASE_A_MAX, FX_CHORUS_PHASE_A_DEFAULT);

        DefParameter(FX_CHORUS_PHASE_B, cat, "Phase B", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefMinMaxStandard_Float(FX_CHORUS_PHASE_B_MIN, FX_CHORUS_PHASE_B_MAX, FX_CHORUS_PHASE_B_DEFAULT);
        
        // chorus freq
        DefParameter(FX_CHORUS_FREQ_A, cat, "Freq A", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefMinMaxStandard_Float(FX_CHORUS_FREQ_A_MIN, FX_CHORUS_FREQ_A_MAX, FX_CHORUS_FREQ_A_DEFAULT, 2)
        ->DefStepmode(1);
        
        DefParameter(FX_CHORUS_FREQ_B, cat, "Freq B", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefMinMaxStandard_Float(FX_CHORUS_FREQ_B_MIN, FX_CHORUS_FREQ_B_MAX, FX_CHORUS_FREQ_B_DEFAULT, 2)
        ->DefStepmode(1);

        // chorus mix
        DefParameter(FX_CHORUS_MIX, cat, "Mix", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::PERCENT)
        ->DefMinMaxStandard_Float(0.0f, 1.0f, 0.5f);

        // transientshaper
        cat = MP_CAT::FX_PARAMETER_TRANSIENTSHAPER;

        // fast
        DefParameter(FX_TRANSIENTSHAPER_FAST, cat, "Fast", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 1000.0f, 1.0f);

        // medium
        DefParameter(FX_TRANSIENTSHAPER_MEDIUM, cat, "Medium", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 1000.0f, 15.0f);

        // slow
        DefParameter(FX_TRANSIENTSHAPER_SLOW, cat, "Slow", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 1000.0f, 150.0f);

        // attack
        DefParameter(FX_TRANSIENTSHAPER_ATTACK, cat, "Attack", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::PERCENT)
        ->DefStepsize(0.05f)
        ->DefMinMaxStandard_Float(0.0f, 5.0f, 1.0f);

        // sustain
        DefParameter(FX_TRANSIENTSHAPER_SUSTAIN, cat, "Sustain", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::PERCENT)
        ->DefStepsize(0.05f)
        ->DefMinMaxStandard_Float(0.0f, 5.0f, 1.0f);

        // delay
        DefParameter(FX_TRANSIENTSHAPER_DELAY, cat, "Delay", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 1000.0f, 1.0f);

        // Stereolink
        DefParameter(FX_TRANSIENTSHAPER_STEREOLINK, cat, "Stereolink", MAX_FX_SLOTS)
        ->DefStandard_Bool(true);

        // OutputGain
        DefParameter(FX_TRANSIENTSHAPER_OUTPUTGAIN, cat, "Output Gain", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(-24.0f, 24.0f, 0.0f, 1);

        // FX_TYPE_OVERDRIVE
        cat = MP_CAT::FX_PARAMETER_OVERDRIVE;

        DefParameter(FX_OVERDRIVE_PREGAIN, cat, "PreGain", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(0.0f, 24.0f, 10.0f, 1);

        DefParameter(FX_OVERDRIVE_Q, cat, "Q", MAX_FX_SLOTS)
        ->DefStepsize(0.025f)
        ->DefMinMaxStandard_Float(-1.0f, 1.0f, 0.2f, 2);

        DefParameter(FX_OVERDRIVE_BIAS, cat, "Bias", MAX_FX_SLOTS)
        ->DefStepsize(0.05f)
        ->DefMinMaxStandard_Float(0.0f, 1.0f, 0.2f, 2);

        DefParameter(FX_OVERDRIVE_HPF_INPUTFREQ, cat, "LC In", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(20.0f, 24000.0f, 300.0f);

        DefParameter(FX_OVERDRIVE_LPF_INPUTFREQ, cat, "HC In", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(20.0f, 24000.0f, 10000.0f);

        DefParameter(FX_OVERDRIVE_LPF_OUTPUTFREQ, cat, "HC Out", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(20.0f, 24000.0f, 10000.0f);

        // delay A/B
        cat = MP_CAT::FX_PARAMETER_DELAY;

        DefParameter(FX_DELAY_DELAY_A, cat, "Delay A", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 1000.0f, 350.0f);

        DefParameter(FX_DELAY_DELAY_B, cat, "Delay B", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 1000.0f, 450.0f);

        // FX_TYPE_MULTIBANDCOMPRESOR   channel band threshold ratio attack  hold   release   makeup
        cat = MP_CAT::FX_PARAMETER_MULTIBANDCOMPRESOR;

        DefParameter(FX_MULTIBANDCOMPRESOR_L_FREQ1, cat, "[1L] Frequency", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(20.0f, 24000.0f, 80.0f);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_FREQ2, cat, "[2L] Frequency", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(20.0f, 24000.0f, 350.0f);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_FREQ3, cat, "[3L] Frequency", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(20.0f, 24000.0f, 1500.0f);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_FREQ4, cat, "[4L] Frequency", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(20.0f, 24000.0f, 7500.0f);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND1_THRESHOLD, cat, "[1L] Threshold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(-60.0f, 0.0f, -5.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND1_RATIO, cat, "[1L] Ratio", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(1.1f, 100.0f, 1.5f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND1_ATTACK, cat, "[1L] Attack", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 120.0f, 10.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND1_HOLD, cat, "[1L] Hold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.2f, 2000.0f, 100.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND1_RELEASE, cat, "[1L] Release", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 4000.0f, 40.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND1_MAKEUP, cat, "[1L] Makeup", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(0.0f, 24.0f, 0.0f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND2_THRESHOLD, cat, "[2L] Threshold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(-60.0f, 0.0f, -5.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND2_RATIO, cat, "[2L] Ratio", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(1.1f, 100.0f, 1.5f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND2_ATTACK, cat, "[2L] Attack", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 120.0f, 10.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND2_HOLD, cat, "[2L] Hold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.2f, 2000.0f, 100.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND2_RELEASE, cat, "[2L] Release", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 4000.0f, 40.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND2_MAKEUP, cat, "[2L] Makeup", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(0.0f, 24.0f, 0.0f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND3_THRESHOLD, cat, "[3L] Threshold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(-60.0f, 0.0f, -5.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND3_RATIO, cat, "[3L] Ratio", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(1.1f, 100.0f, 1.5f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND3_ATTACK, cat, "[3L] Attack", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 120.0f, 10.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND3_HOLD, cat, "[3L] Hold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.2f, 2000.0f, 100.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND3_RELEASE, cat, "[3L] Release", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 4000.0f, 40.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND3_MAKEUP, cat, "[3L] Makeup", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(0.0f, 24.0f, 0.0f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND4_THRESHOLD, cat, "[4L] Threshold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(-60.0f, 0.0f, -5.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND4_RATIO, cat, "[4L] Ratio", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(1.1f, 100.0f, 1.5f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND4_ATTACK, cat, "[4L] Attack", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 120.0f, 10.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND4_HOLD, cat, "[4L] Hold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.2f, 2000.0f, 100.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND4_RELEASE, cat, "[4L] Release", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 4000.0f, 40.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND4_MAKEUP, cat, "[4L] Makeup", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(0.0f, 24.0f, 0.0f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND5_THRESHOLD, cat, "[5L] Threshold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(-60.0f, 0.0f, -5.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND5_RATIO, cat, "[5L] Ratio", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(1.1f, 100.0f, 1.5f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND5_ATTACK, cat, "[5L] Attack", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 120.0f, 10.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND5_HOLD, cat, "[5L] Hold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.2f, 2000.0f, 100.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND5_RELEASE, cat, "[5L] Release", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 4000.0f, 40.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_L_BAND5_MAKEUP, cat, "[5L] Makeup", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(0.0f, 24.0f, 0.0f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_FREQ1, cat, "[1R] Frequency", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(20.0f, 24000.0f, 80.0f);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_FREQ2, cat, "[2R] Frequency", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(20.0f, 24000.0f, 350.0f);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_FREQ3, cat, "[3R] Frequency ", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(20.0f, 24000.0f, 1500.0f);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_FREQ4, cat, "[4R] Frequency", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(20.0f, 24000.0f, 7500.0f);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND1_THRESHOLD, cat, "[1R] Threshold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(-60.0f, 0.0f, -5.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND1_RATIO, cat, "[1R] Ratio", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(1.1f, 100.0f, 1.5f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND1_ATTACK, cat, "[1R] Attack", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 120.0f, 10.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND1_HOLD, cat, "[1R] Hold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.2f, 2000.0f, 100.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND1_RELEASE, cat, "[1R] Release", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 4000.0f, 40.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND1_MAKEUP, cat, "[1R] Makeup", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(0.0f, 24.0f, 0.0f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND2_THRESHOLD, cat, "[2R] Threshold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(-60.0f, 0.0f, -5.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND2_RATIO, cat, "[2R] Ratio", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(1.1f, 100.0f, 1.5f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND2_ATTACK, cat, "[2R] Attack", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 120.0f, 10.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND2_HOLD, cat, "[2R] Hold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.2f, 2000.0f, 100.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND2_RELEASE, cat, "[2R] Release", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 4000.0f, 40.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND2_MAKEUP, cat, "[2R] Makeup", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(0.0f, 24.0f, 0.0f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND3_THRESHOLD, cat, "[3R] Threshold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(-60.0f, 0.0f, -5.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND3_RATIO, cat, "[3R] Ratio", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(1.1f, 100.0f, 1.5f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND3_ATTACK, cat, "[3R] Attack", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 120.0f, 10.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND3_HOLD, cat, "[3R] Hold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.2f, 2000.0f, 100.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND3_RELEASE, cat, "[3R] Release", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 4000.0f, 40.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND3_MAKEUP, cat, "[3R] Makeup", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(0.0f, 24.0f, 0.0f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND4_THRESHOLD, cat, "[4R] Threshold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(-60.0f, 0.0f, -5.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND4_RATIO, cat, "[4R] Ratio", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(1.1f, 100.0f, 1.5f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND4_ATTACK, cat, "[4R] Attack", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 120.0f, 10.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND4_HOLD, cat, "[4R] Hold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.2f, 2000.0f, 100.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND4_RELEASE, cat, "[4R] Release", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 4000.0f, 40.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND4_MAKEUP, cat, "[4R] Makeup", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(0.0f, 24.0f, 0.0f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND5_THRESHOLD, cat, "[5R] Threshold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(-60.0f, 0.0f, -5.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND5_RATIO, cat, "[5R] Ratio", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(1.1f, 100.0f, 1.5f, 1);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND5_ATTACK, cat, "[5R] Attack", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 120.0f, 10.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND5_HOLD, cat, "[5R] Hold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.2f, 2000.0f, 100.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND5_RELEASE, cat, "[5R] Release", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 4000.0f, 40.0f, 0);

        DefParameter(FX_MULTIBANDCOMPRESOR_R_BAND5_MAKEUP, cat, "[5R] Makeup", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(0.0f, 24.0f, 0.0f, 1);

        // FX_TYPE_DYNAMICEQ            band type freq staticGain  maxDynGain  Q  thresh  ratio  attack  release
        cat = MP_CAT::FX_PARAMETER_DYNAMICEQ;

        DefParameter(FX_DYNAMICEQ_BAND1_TYPE, cat, "[1] Type", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::EQ_TYPE)
        ->DefHideEncoderReset()
        ->DefMinMaxStandard_Uint(0, 7, 1);

        DefParameter(FX_DYNAMICEQ_BAND1_FREQ, cat, "[1] Frequency", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(20.0f, 24000.0f, 300.0f);

        DefParameter(FX_DYNAMICEQ_BAND1_STATICGAIN, cat, "[1] StaticGain", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(-15.0f, 15.0f, 0.0f, 1);
        
        DefParameter(FX_DYNAMICEQ_BAND1_MAXDYNGAIN, cat, "[1] DynamicGain", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(-25.0f, 25.0f, 0.0f, 1);

        DefParameter(FX_DYNAMICEQ_BAND1_Q, cat, "[1] Q", MAX_FX_SLOTS)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.3f, 10.0f, 2.0f, 1);

        DefParameter(FX_DYNAMICEQ_BAND1_THRESHOLD, cat, "[1] Threshold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(-60.0f, 0.0f, 0.0f, 0);

        DefParameter(FX_DYNAMICEQ_BAND1_RATIO, cat, "[1] Ratio", MAX_FX_SLOTS)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(1.1f, 100.0f, 3, 1);

        DefParameter(FX_DYNAMICEQ_BAND1_ATTACK, cat, "[1] Attack", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 120.0f, 50.0f, 0);

        DefParameter(FX_DYNAMICEQ_BAND1_RELEASE, cat, "[1] Release", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(5.0f, 4000.0f, 300.0f);
        
        DefParameter(FX_DYNAMICEQ_BAND2_TYPE, cat, "[2] Type", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::EQ_TYPE)
        ->DefHideEncoderReset()
        ->DefMinMaxStandard_Uint(0, 7, 1);

        DefParameter(FX_DYNAMICEQ_BAND2_FREQ, cat, "[2] Frequency", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(20.0f, 24000.0f, 1000.0f);

        DefParameter(FX_DYNAMICEQ_BAND2_STATICGAIN, cat, "[2] StaticGain", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(-15.0f, 15.0f, 0.0f, 1);

        DefParameter(FX_DYNAMICEQ_BAND2_MAXDYNGAIN, cat, "[2] DynamicGain", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(-25.0f, 25.0f, 0.0f, 1);

        DefParameter(FX_DYNAMICEQ_BAND2_Q, cat, "[2] Q", MAX_FX_SLOTS)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.3f, 10.0f, 2.0f, 1);

        DefParameter(FX_DYNAMICEQ_BAND2_THRESHOLD, cat, "[2] Threshold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(-60.0f, 0.0f, 0.0f, 0);

        DefParameter(FX_DYNAMICEQ_BAND2_RATIO, cat, "[2] Ratio", MAX_FX_SLOTS)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(1.1f, 100.0f, 3, 1);

        DefParameter(FX_DYNAMICEQ_BAND2_ATTACK, cat, "[2] Attack", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 120.0f, 50.0f);

        DefParameter(FX_DYNAMICEQ_BAND2_RELEASE, cat, "[2] Release", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(5.0f, 4000.0f, 300.0f);

        DefParameter(FX_DYNAMICEQ_BAND3_TYPE, cat, "[3] Type", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::EQ_TYPE)
        ->DefHideEncoderReset()
        ->DefMinMaxStandard_Uint(0, 7, 1);

        DefParameter(FX_DYNAMICEQ_BAND3_FREQ, cat, "[3] Frequency", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(20.0f, 24000.0f, 5000.0f);

        DefParameter(FX_DYNAMICEQ_BAND3_STATICGAIN, cat, "[3] StaticGain", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(-15.0f, 15.0f, 0.0f, 1);

        DefParameter(FX_DYNAMICEQ_BAND3_MAXDYNGAIN, cat, "[3] DynamicGain", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(-25.0f, 25.0f, 0.0f, 1);

        DefParameter(FX_DYNAMICEQ_BAND3_Q, cat, "[3] Q", MAX_FX_SLOTS)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.3f, 10.0f, 2.0f, 1);

        DefParameter(FX_DYNAMICEQ_BAND3_THRESHOLD, cat, "[3] Threshold", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(-60.0f, 0.0f, 0.0f, 0);

        DefParameter(FX_DYNAMICEQ_BAND3_RATIO, cat, "[3] Ratio", MAX_FX_SLOTS)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(1.1f, 100.0f, 3, 1);

        DefParameter(FX_DYNAMICEQ_BAND3_ATTACK, cat, "[3] Attack", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(0.0f, 120.0f, 50.0f);

        DefParameter(FX_DYNAMICEQ_BAND3_RELEASE, cat, "[3] Release", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefMinMaxStandard_Float(5.0f, 4000.0f, 300.0f);

        // DeFeedback
        cat = MP_CAT::FX_PARAMETER_DEFEEDBACK;

        DefParameter(FX_DEFEEDBACK_SENSITIVITY, cat, "Sensitivity", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.0f, 1.0f, 0.5f, 1);

        DefParameter(FX_DEFEEDBACK_MAXDEPTH, cat, "Max. Depth", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefStepsize(1.0f)
        ->DefMinMaxStandard_Float(-30.0f, -3.0f, -18.0f);

        DefParameter(FX_DEFEEDBACK_NOTCHBANDWIDTH, cat, "Notch Bndw.", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefStepsize(0.05f)
        ->DefMinMaxStandard_Float(0.02f, 0.5f, 0.1f, 2);

        DefParameter(FX_DEFEEDBACK_NUMBEROFFILTERS, cat, "No. Filters", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefStepsize(1.0f)
        ->DefMinMaxStandard_Float(1.0f, 8.0f, 8.0f);

        DefParameter(FX_DEFEEDBACK_FIXEDFILTERS, cat, "Fixed Filters", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefStepsize(1.0f)
        ->DefMinMaxStandard_Float(0.0f, 8.0f, 0.0f);

        DefParameter(FX_DEFEEDBACK_HOLDTIME, cat, "Hold Time", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::SECONDS)
        ->DefStepsize(1.0f)
        ->DefMinMaxStandard_Float(1.0f, 600.0f, 5.0f);

        DefParameter(FX_DEFEEDBACK_RELEASERATE, cat, "Release Rate", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.1f, 20.0f, 1.0f, 1);

        DefParameter(FX_DEFEEDBACK_SAFETYGAIN, cat, "Safety Gain", MAX_FX_SLOTS)
        ->DefStandard_Bool(true);


        // surround-upmixer
        cat = MP_CAT::FX_PARAMETER_SURROUNDUPMIXER;

        DefParameter(FX_SURROUNDUPMIXER_CENTERAMOUNT, cat, "Center", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.0f, 1.0f, 0.8f, 1);

        DefParameter(FX_SURROUNDUPMIXER_FRONTWIDTH, cat, "Front Width", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.0f, 1.3f, 1.0f, 1);

        DefParameter(FX_SURROUNDUPMIXER_PRIMARYGAIN, cat, "Primary Gain", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.0f, 1.0f, 1.0f, 1);

        DefParameter(FX_SURROUNDUPMIXER_FRONTAMBIENCE, cat, "Front Amb", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.0f, 1.0f, 0.7071f, 1);

        DefParameter(FX_SURROUNDUPMIXER_ANTIPHASETOREAR, cat, "APhase2R", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.0f, 1.0f, 0.8f, 1);

        DefParameter(FX_SURROUNDUPMIXER_REARAMBIENCE, cat, "Rear Amb", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.0f, 1.0f, 0.7071f, 1);

        DefParameter(FX_SURROUNDUPMIXER_REARDIRECT, cat, "Rear Direct", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.0f, 1.0f, 0.3f, 1);

        DefParameter(FX_SURROUNDUPMIXER_REARDELAY, cat, "Rear Delay", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::MS)
        ->DefStepsize(0.5f)
        ->DefMinMaxStandard_Float(0.0f, 20.0f, 12.0f, 1);

        DefParameter(FX_SURROUNDUPMIXER_DECORRELATIONGAIN, cat, "Decor. Gain", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.0f, 1.0f, 0.5f, 1);

        DefParameter(FX_SURROUNDUPMIXER_REVERBSEND, cat, "Reverb Send", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.0f, 1.0f, 0.5f, 1);

        DefParameter(FX_SURROUNDUPMIXER_RT60, cat, "RT60", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::SECONDS)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.0f, 3.0f, 0.8f, 1);

        DefParameter(FX_SURROUNDUPMIXER_REVERBREAR, cat, "Reverb Rear", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.0f, 1.0f, 0.35f, 1);

        DefParameter(FX_SURROUNDUPMIXER_REVERBFRONT, cat, "Reverb Front", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefStepsize(0.1f)
        ->DefMinMaxStandard_Float(0.0f, 1.0f, 0.1f, 1);

        // FX_TYPE_GUITARAMP
        cat = MP_CAT::FX_PARAMETER_GUITARAMP;

        DefParameter(FX_GUITARAMP_PREAMP, cat, "PreAmp", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(0.0f, 10.0f, 5.0f);

        DefParameter(FX_GUITARAMP_BUZZ, cat, "Buzz", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(0.0f, 10.0f, 5.0f);

        DefParameter(FX_GUITARAMP_PUNCH, cat, "Punch", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(0.0f, 10.0f, 5.0f);

        DefParameter(FX_GUITARAMP_CRUNCH, cat, "Crunch", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(0.0f, 10.0f, 5.0f);

        DefParameter(FX_GUITARAMP_DRIVE, cat, "Drive", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(0.0f, 10.0f, 5.0f);

        DefParameter(FX_GUITARAMP_LEVEL, cat, "Level", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(0.0f, 10.0f, 5.0f);

        DefParameter(FX_GUITARAMP_EVEN, cat, "Even", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefMinMaxStandard_Float(0.0f, 20.0f, 10.0f);

        DefParameter(FX_GUITARAMP_ODD, cat, "Odd", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefMinMaxStandard_Float(0.0f, 20.0f, 10.0f);

        DefParameter(FX_GUITARAMP_CABINET, cat, "Cabinet", MAX_FX_SLOTS)
        ->DefStandard_Bool(true);

        // FX_TYPE_ROOMCAL
        cat = MP_CAT::FX_PARAMETER_ROOMCAL;

        DefParameter(FX_ROOMCAL_NUMBEROFPEQS, cat, "No. of PEQs", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefMinMaxStandard_Int(4, 12, 8);

        DefParameter(FX_ROOMCAL_PERFORMCALIBRATION, cat, "Calibrate", MAX_FX_SLOTS)
        ->DefStandard_Bool(false);

        DefParameter(FX_ROOMCAL_RESETPARAMETERS, cat, "Reset", MAX_FX_SLOTS)
        ->DefStandard_Bool(false);

        DefParameter(FX_ROOMCAL_NUMBEROFMICS, cat, "No. of Mics", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::NONE)
        ->DefMinMaxStandard_Int(1, 2, 1);

        DefParameter(FX_ROOMCAL_MAXFREQUENCY, cat, "Max. Frequency", MAX_FX_SLOTS)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1) // frequency mode
        ->DefStepsize(1)
        ->DefMinMaxStandard_Float(1000.0f, 20000.0f, 16000.0f);

        // ########
        // # DMX
        // ########

        cat = MP_CAT::DMX;

        DefParameter(DMX_ARTNET_ENABLE, cat, "ArtNet Enabled")
        ->DefStandard_Bool(true);

        DefParameter(DMX_ARTNET_VALUE, cat, "ArtNet Value", MAX_ARTNET_CHANNELS)
        ->DefMinMaxStandard_Float(0, 255, 0);

        DefParameter(OSC_FREQUENCY, MP_CAT::FX, "Osc Frequency", 2)
        ->DefUOM(MP_UOM::HZ)
        ->DefStepmode(1)
        ->DefMinMaxStandard_Float(20.0f, 20000.0f, 1000.0f)
        ->DefOSC("osc_frequency");

        DefParameter(OSC_LEVEL, MP_CAT::FX, "Osc Level", 2)
        ->DefUOM(MP_UOM::DB)
        ->DefMinMaxStandard_Float(-120.0f, 0.0f, -120.0f, 1)
        ->DefOSC("osc_level");

        //#####################################################
        //#  fill all empty parameter indexes with MP_ID::NONE
        //#####################################################
        for (uint i = 0; i < (uint)MP_ID::__ELEMENT_COUNTER_DO_NOT_MOVE; i++)
        {
            if (mpm[i] == 0)
            {
                mpm[i] = mpm[(uint)MP_ID::NONE];
            }
            DefineFxOsc(mpm[i]);
        }
    }


    //########################################################################################################################################
    //#
    //#    ######  ######## ########       ##  ######   ######## ########       ##  ######  ##     ##    ###    ##    ##  ######   ######## 
    //#   ##    ## ##          ##         ##  ##    ##  ##          ##         ##  ##    ## ##     ##   ## ##   ###   ## ##    ##  ##       
    //#   ##       ##          ##        ##   ##        ##          ##        ##   ##       ##     ##  ##   ##  ####  ## ##        ##       
    //#    ######  ######      ##       ##    ##   #### ######      ##       ##    ##       ######### ##     ## ## ## ## ##   #### ######   
    //#         ## ##          ##      ##     ##    ##  ##          ##      ##     ##       ##     ## ######### ##  #### ##    ##  ##       
    //#   ##    ## ##          ##     ##      ##    ##  ##          ##     ##      ##    ## ##     ## ##     ## ##   ### ##    ##  ##       
    //#    ######  ########    ##    ##        ######   ########    ##    ##        ######  ##     ## ##     ## ##    ##  ######   ######## 
    //#
    //########################################################################################################################################

    map<String, MP_ID>* Config::GetOscPaths()
    {
        map<String, MP_ID>* oscPaths = new map<String, MP_ID>();

        // Build map of osc-paths from Mixerparameters
        for (uint m = 0; m < (uint)MP_ID::__ELEMENT_COUNTER_DO_NOT_MOVE; m++)
        {
            Mixerparameter* parameter = mpm[m];

            if (parameter->IsOSC())
            {
                oscPaths->insert({parameter->GetOSC(), parameter->GetId()});
            }
        }

        return oscPaths;
    }

    void Config::SetCallbackSet(OscSendToServerCallbackSet callback, void* arg)
    {
        oscCallbackSet = callback;
        callbackArg = arg;
    }

    void Config::SetCallbackChange(OscSendToServerCallbackChange callback, void* arg)
    {
        oscCallbackChange = callback;
        callbackArg = arg;
    }

    void Config::SetCallbackToogle(OscSendToServerCallbackToogle callback, void* arg)
    {
        oscCallbackToogle = callback;
        callbackArg = arg;
    }

    void Config::SetCallbackReset(OscSendToServerCallbackReset callback, void* arg)
    {
        oscCallbackReset = callback;
        callbackArg = arg;
    }

    map<MP_ID, set<uint>>* Config::GetChangedParameterList()
    {
        return mp_changedlist;
    }

    // Calculate the Mixerparameter ID (usefull for loops or other iterative situations)
    MP_ID Config::MpCalcId(MP_ID mp_id, int amount)
    {
        // the parameters of EQ-band 5 and 6 have been added later, so their IDs do not follow band 1 to 4
        if (amount >= CHANNEL_EQ_BANDS && amount < MAX_CHAN_EQS)
        {
            switch (mp_id)
            {
                case CHANNEL_EQ_TYPE1:
                    return (MP_ID)((uint)CHANNEL_EQ_TYPE5 + (amount - CHANNEL_EQ_BANDS));
                case CHANNEL_EQ_FREQ1:
                    return (MP_ID)((uint)CHANNEL_EQ_FREQ5 + (amount - CHANNEL_EQ_BANDS));
                case CHANNEL_EQ_GAIN1:
                    return (MP_ID)((uint)CHANNEL_EQ_GAIN5 + (amount - CHANNEL_EQ_BANDS));
                case CHANNEL_EQ_Q1:
                    return (MP_ID)((uint)CHANNEL_EQ_Q5 + (amount - CHANNEL_EQ_BANDS));
                default:
                    break;
            }
        }

        return (MP_ID)(((uint)mp_id) + amount);
    }

    vector<uint> Config::GetChangedParameterIndexes(const vector<MP_CAT>& parameter_cats)
    {
        vector<uint> changedIndexes;

        for (MP_CAT const& cat : parameter_cats)
        {
            for (uint index : GetChangedParameterIndexes(cat))
            {
                // each index only once, even if it has changes in multiple categories
                if (std::find(changedIndexes.begin(), changedIndexes.end(), index) == changedIndexes.end())
                {
                    changedIndexes.push_back(index);
                }
            }
        }

        return changedIndexes;
    }

    /// @brief Checks if the Mixerparameter can be changed at this index. For example not all Mixerparameters
    /// with an index for the channel are available for all channels: ROUTING_DSP_INPUT has only 40 instances,
    /// but a bus or the main channel can be selected while the encoder is turned.
    bool Config::IsChangeable(MP_ID mp, uint index)
    {
        if (GetParameter(mp)->IsChangeable(index))
        {
            return true;
        }

        if (helper->DEBUG_MIXER(DEBUGLEVEL_NORMAL))
        {
            helper->DEBUG_MIXER(DEBUGLEVEL_NORMAL, "Mixerparameter \"%s\" can not be changed on index %d", GetParameter(mp)->GetName().c_str(), index);
        }
        return false;
    }

    vector<uint> Config::GetChangedParameterIndexes(MP_CAT parameter_cat)
    {
        vector<uint> changedIndexes;

        for (auto const& [parameter_id, indexSet] : *mp_changedlist)
        {
            if (mpm[(uint)parameter_id]->GetCategory() == parameter_cat)
            {
                for (auto const& index : indexSet)
                {
                    if (std::find(changedIndexes.begin(), changedIndexes.end(), index) == changedIndexes.end())
                    {
                        changedIndexes.push_back(index);
                    } 
                }
            }
        }

        return changedIndexes;
    }

    vector<uint> Config::GetChangedParameterIndexes(const vector<MP_ID>& filter_ids)
    {
        vector<uint> changedIndexes;
        
        // go over the list of changed Mixerparameter
        for (auto const& [parameter_id, indexSet] : *mp_changedlist)
        {
            // changed Mixerparameter matches to filter
            if (find(filter_ids.begin(), filter_ids.end(), parameter_id) != filter_ids.end())
            {
                for (auto const& index : indexSet)
                {
                    if (find(changedIndexes.begin(), changedIndexes.end(), index) == changedIndexes.end())
                    {
                        changedIndexes.push_back(index);
                    } 
                }
            }
        }

        return changedIndexes;
    }

    /// @brief Checks if the data of any of the Mixerparameters has changed.
    /// @param parameter_id The ids of the Mixerparameters to check.
    /// @param index The index of the Mixerparameters (usual the vchannel index or FX slot index).
    /// @return True if any data has changed.
    bool Config::HasParametersChanged(const vector<MP_ID>& parameter_id)
    {
        for (MP_ID id : parameter_id)
        {
            if (HasParameterChanged(id))
            {
                return true;
            }
        }

        return false;
    }

    bool Config::HasParametersChanged(std::initializer_list<MP_ID> parameter_id)
    {
        for (MP_ID id : parameter_id)
        {
            if (HasParameterChanged(id))
            {
                return true;
            }
        }

        return false;
    }

    /// @brief Checks if the data of any of the Mixerparameters has changed.
    /// @param parameter_id The ids of the Mixerparameters to check.
    /// @param index The index of the Mixerparameters (usual the vchannel index or FX slot index).
    /// @return True if any data has changed.
    bool Config::HasParametersChanged(const vector<MP_ID>& parameter_id, uint index)
    {
        for (MP_ID id : parameter_id)
        {
            if (HasParameterChanged(id, index))
            {
                return true;
            }
        }

        return false;
    }

    bool Config::HasParametersChanged(std::initializer_list<MP_ID> parameter_id, uint index)
    {
        for (MP_ID id : parameter_id)
        {
            if (HasParameterChanged(id, index))
            {
                return true;
            }
        }

        return false;
    }

    /// @brief Checks if the data of any of the Mixerparameters has changed.
    /// @param parameter_cat The category of the Mixerparameters to check.
    /// @param index The index of the Mixerparameters (usual the vchannel index or FX slot index).
    /// @return True if any data has changed.
    bool Config::HasParametersChanged(MP_CAT parameter_cat)
    {
        for (auto const& [parameter_id, indexSet] : *mp_changedlist)
        {
            if (mpm[(uint)parameter_id]->GetCategory() == parameter_cat)
            {
                return true;
            }
        }

        return false;
    }

    /// @brief Checks if the data of any of the Mixerparameters has changed.
    /// @param parameter_cat The category of the Mixerparameters to check.
    /// @param index The index of the Mixerparameters (usual the vchannel index or FX slot index).
    /// @return True if any data has changed.
    bool Config::HasParametersChanged(MP_CAT parameter_cat, uint index)
    {
        for (auto const& [parameter_id, indexSet] : *mp_changedlist)
        {
            if (mpm[(uint)parameter_id]->GetCategory() == parameter_cat && indexSet.contains(index))
            {
                return true;
            }
        }

        return false;
    }

    /// @brief Checks if the data of the Mixerparameter has changed.
    /// @param parameter_id The id of the Mixerparameter to check.
    /// @param index The index of the Mixerparameter (usual the vchannel index or FX slot index).
    /// @return True if the data has changed.
    bool Config::HasParameterChanged(MP_ID parameter_id)
    {
        return mp_changedlist->contains(parameter_id);
    }

    /// @brief Checks if the data of the Mixerparameter has changed.
    /// @param parameter_id The id of the Mixerparameter to check.
    /// @param index The index of the Mixerparameter (usual the vchannel index or FX slot index).
    /// @return True if the data has changed.
    bool Config::HasParameterChanged(MP_ID parameter_id, uint index)
    {
        auto changed = mp_changedlist->find(parameter_id);
        return changed != mp_changedlist->end() && changed->second.contains(index);
    }


    /// @brief Checks, if the value of the bound Mixerparameter has changed
    /// @param id The surface element which bound Mixerparameter should be checked
    /// @return 
    bool Config::HasBoundParameterChanged(SurfaceElementId id)
    {
        SurfaceBindingParameter* binding = GetSurfaceBinding(id);    
        if (binding == 0)
        {
            return false;
        }

        MP_ID parameter_id = ParameterCalcId(binding);
        uint parameter_index = ParameterCalcIndex(binding);

        bool hasChanged = mp_changedlist->contains(parameter_id) && mp_changedlist->at(parameter_id).contains(parameter_index);

        if (ParameterDependsOn(binding) != NONE)
        {
            hasChanged |= HasParameterChanged(ParameterDependsOn(binding));
        }

        return hasChanged;
    }

    /// @brief Checks if any data in the Mixerparameters has changed.
    /// @return True if the data in any Mixerparameter has changed.
    bool Config::HasAnyParameterChanged()
    {
        return mp_changedlist->size() > 0;
    }

    void Config::SaveResetAndUnfreezeChangedParameterList()
    {
        // Reset
        if (mp_changedlist->size() != 0)
        {
            helper->DEBUG_X32CTRL(DEBUGLEVEL_VERBOSE, "-------------------- Reset list of changed Mixerparameters ---------------------------");
            mp_changedlist->clear();
        }

        // Copy changes since freeze
        if (mp_changedlist_temp->size() != 0)
        {
            mp_changedlist->swap(*mp_changedlist_temp); // mp_changedlist is empty at this point
        }

        // Unfreeze
        MixerParameterChangelistFreeze = false;
    }

    Mixerparameter* Config::GetParameter(MP_ID mp)
    {
        return mpm[(uint)mp];
    }

    float Config::GetFloat(MP_ID mp, uint index)
    {
        return mpm[(uint)mp]->GetFloat(index);
    }

    int Config::GetInt(MP_ID mp, uint index)
    {
        return mpm[(uint)mp]->GetInt(index);
    }

    uint Config::GetUint(MP_ID mp, uint index)
    {
        return mpm[(uint)mp]->GetUint(index);
    }

    bool Config::GetBool(MP_ID mp, uint index)
    {
        return mpm[(uint)mp]->GetBool(index);
    }

    String Config::GetString(MP_ID mp, uint index)
    {
        return mpm[(uint)mp]->GetString(index);
    }

    uint Config::GetPercent(MP_ID mp, uint index)
    {
        return mpm[(uint)mp]->GetPercent(index);
    }

    bool Config::GetBlink(MP_ID mp)
    {
        return mpm[(uint)mp]->GetBlink();
    }

    void Config::Set(MP_ID mp, float value, uint index)
    {
        if (IsClientMode() && GetParameter(mp)->IsOSC() && !(GetParameter(mp)->IsClientParameter()))
        {
            // Send Parameter to Server via Callback
            if (oscCallbackSet)
            {
                oscCallbackSet(callbackArg, mp, "", value, index);
            }
        }
        else
        {
            // Process Parameter localy
            if (!IsChangeable(mp, index)) { return; }
            mpm[(uint)mp]->Set(value, index);
            SetParameterChanged(mp, index);
        }
    }

    void Config::Set(MP_ID mp, String value_string, uint index)
    {
        if (IsClientMode() && GetParameter(mp)->IsOSC() && !(GetParameter(mp)->IsClientParameter()))
        {
            // Send Parameter to Server via Callback
            if (oscCallbackSet)
            {
                oscCallbackSet(callbackArg, mp, value_string, 0.0f, index);
            }
        }
        else
        {
            // Process Parameter localy
            if (!IsChangeable(mp, index)) { return; }
            mpm[(uint)mp]->Set(value_string, index);
            SetParameterChanged(mp, index);
        }
    }

    void Config::SetParameterUnchanged(MP_ID mp)
    {
        if (mp_changedlist->contains(mp))
        {
            mp_changedlist->erase(mp);
        }
    }

    // Freeze the mp_changedlist, so it stays consistent
    void Config::FreezeParameterList()
    {
        MixerParameterChangelistFreeze = true;
    }

    void Config::SetParameterChanged(MP_ID mp, uint index)
    {
        // Mixerparameter is silent, so no change notification
        if (GetParameter(mp)->IsSilent())
        {
            return;
        }

        // remember that the scene-file has to be written on next autosave
        if (!GetParameter(mp)->IsNoConfig())
        {
            unsavedChanges = true;
        }

        // Mixerparameter changelist is frozen, write changes to temporary list
        if (MixerParameterChangelistFreeze)
        {
            (*mp_changedlist_temp)[mp].insert(index);
        }
        else // normal operation
        {
            (*mp_changedlist)[mp].insert(index);
        }

        if (helper->DEBUG_MIXER(DEBUGLEVEL_VERBOSE))
        {
            Mixerparameter* parameter = GetParameter(mp);

            String message = "DEBUG_MIXER: Mixerparameter \"" + parameter->GetName() + "\"";
            
            if (parameter->GetInstances() > 1)
            {
                message += " (at Index " + String(index) + ")";
            }
            
            message += " has changed to " + parameter->GetFormatedValue(index);

            if (parameter->GetType() != MP_VALUE_TYPE::STRING )
            {
                message += " (raw: " + String(parameter->GetFloat(index)) + ")";
            }

            message += "\n";

            helper->Log(message.c_str());
        }
    }

    void Config::Change(MP_ID mp, int amount, uint index)
    {
        if (IsClientMode() && GetParameter(mp)->IsOSC() && !(GetParameter(mp)->IsClientParameter()))
        {
            // Send Parameter to Server via Callback
            if (oscCallbackChange)
            {
                oscCallbackChange(callbackArg, mp, amount, index);
            }
        }
        else
        {
            // Process Parameter localy
            if (!IsChangeable(mp, index)) { return; }
            mpm[(uint)mp]->Change(amount, index);
            SetParameterChanged(mp, index);
        }
    }

    void Config::Toggle(MP_ID mp, uint index)
    {
        if (IsClientMode() && GetParameter(mp)->IsOSC() && !(GetParameter(mp)->IsClientParameter()))
        {
            // Send Parameter to Server via Callback
            if (oscCallbackToogle)
            {
                oscCallbackToogle(callbackArg, mp, index);
            }
        }
        else
        {
            // Process Parameter localy
            if (!IsChangeable(mp, index)) { return; }
            mpm[(uint)mp]->Toggle(index);
            SetParameterChanged(mp, index);
        }
    }

    // sets the Mixerparameter to changed, so that it is reloaded
    void Config::Refresh(MP_ID mp, uint index)
    {
        SetParameterChanged(mp, index);
    }

    // sets all Mixerparameters that are stored in a scene to changed, like Load() does
    void Config::RefreshAll()
    {
        for (uint i = 0; i < (uint)MP_ID::__ELEMENT_COUNTER_DO_NOT_MOVE; i++)
        {
            Mixerparameter* parameter = GetParameter((MP_ID)i);
            if (parameter->GetId() == NONE || parameter->IsNoConfig()) { continue; }

            for (uint index = 0; index < parameter->GetInstances(); index++)
            {
                Refresh((MP_ID)i, index);
            }
        }
    }

    void Config::Reset(MP_ID mp, uint index)
    {
        if (IsClientMode() && GetParameter(mp)->IsOSC() && !(GetParameter(mp)->IsClientParameter()))
        {
            // Send Parameter to Server via Callback
            if (oscCallbackReset)
            {
                oscCallbackReset(callbackArg, mp, index);
            }
        }
        else
        {
            // Process Parameter localy
            if (!IsChangeable(mp, index)) { return; }
            mpm[(uint)mp]->Reset(index);
            SetParameterChanged(mp, index);
        }
    }

    MP_ID Config::ParameterCalcId(SurfaceBindingParameter* binding_parameter)
    {
        switch(binding_parameter->mp_action)
        {
            case MixerparameterAction::SET__MP_INDIRECT__SELECTED_CHANNEL:
            case MixerparameterAction::CHANGE__MP_INDIRECT__SELECTED_CHANNEL:
                {
                    uint stepsize = binding_parameter->extra_value;
                    if (stepsize == 0)
                    {
                        stepsize = 1;
                    }
                    return MpCalcId(binding_parameter->mp_id, (GetUint((MP_ID)binding_parameter->mp_index)) * stepsize);
                }
            default:
                return binding_parameter->mp_id;
        }
    }

    uint Config::ParameterCalcIndex(SurfaceBindingParameter* binding_parameter)
    {
        switch(binding_parameter->mp_action)
        {
            case MixerparameterAction::SET_TO_INDEX:
                return 0;
                break;
            case MixerparameterAction::TOGGLE_SELECTED_CHANNEL:
            case MixerparameterAction::SET_SELECTED_CHANNEL:
            case MixerparameterAction::SET__MP_INDIRECT__SELECTED_CHANNEL:
            case MixerparameterAction::CHANGE_SELECTED_CHANNEL:
            case MixerparameterAction::CHANGE__MP_INDIRECT__SELECTED_CHANNEL:
            case MixerparameterAction::RESET_SELECTED_CHANNEL:
                return GetUint(SELECTED_CHANNEL);
                break;
            default:
                return binding_parameter->mp_index;
        }
    }

    MP_ID Config::ParameterDependsOn(SurfaceBindingParameter* binding_parameter)
    {
        return ParameterDependsOn(binding_parameter->mp_action);
    }

    MP_ID Config::ParameterDependsOn(MixerparameterAction mp_action)
    {
        switch(mp_action)
        {
            case MixerparameterAction::TOGGLE_SELECTED_CHANNEL:
            case MixerparameterAction::SET_SELECTED_CHANNEL:
            case MixerparameterAction::SET__MP_INDIRECT__SELECTED_CHANNEL:
            case MixerparameterAction::CHANGE_SELECTED_CHANNEL:
            case MixerparameterAction::CHANGE__MP_INDIRECT__SELECTED_CHANNEL:
            case MixerparameterAction::RESET_SELECTED_CHANNEL:
                return SELECTED_CHANNEL;
                break;
            default:
                return NONE;
        }
    }

// #######################
// #
// # ######## ##      ## 
// # ##        ##    ##  
// # ##         ##  ##   
// # ######      ####    
// # ##         ##  ##   
// # ##        ##    ##  
// # ##       ##      ## 
// #
// #######################

    void Config::DefineFxParameters()
    {
        fx_parameters[FX_TYPE::REVERB].push_back(MP_ID::FX_REVERB_ROOMSIZE);
        fx_parameters[FX_TYPE::REVERB].push_back(MP_ID::FX_REVERB_RT60);
        fx_parameters[FX_TYPE::REVERB].push_back(MP_ID::FX_REVERB_LPFREQ);
        fx_parameters[FX_TYPE::REVERB].push_back(MP_ID::FX_REVERB_DRY);
        fx_parameters[FX_TYPE::REVERB].push_back(MP_ID::FX_REVERB_WET);


        fx_parameters[FX_TYPE::CHORUS].push_back(FX_CHORUS_DEPTH_A);
        fx_parameters[FX_TYPE::CHORUS].push_back(FX_CHORUS_DELAY_A);
        fx_parameters[FX_TYPE::CHORUS].push_back(FX_CHORUS_PHASE_A);
        fx_parameters[FX_TYPE::CHORUS].push_back(FX_CHORUS_FREQ_A);
        fx_parameters[FX_TYPE::CHORUS].push_back(FX_CHORUS_DEPTH_B);
        fx_parameters[FX_TYPE::CHORUS].push_back(FX_CHORUS_DELAY_B);
        fx_parameters[FX_TYPE::CHORUS].push_back(FX_CHORUS_PHASE_B);
        fx_parameters[FX_TYPE::CHORUS].push_back(FX_CHORUS_FREQ_B);
        fx_parameters[FX_TYPE::CHORUS].push_back(FX_CHORUS_MIX);


        fx_parameters[FX_TYPE::DELAY].push_back(FX_DELAY_DELAY_A);
        fx_parameters[FX_TYPE::DELAY].push_back(FX_DELAY_DELAY_B);


        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND1_TYPE);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND1_FREQ);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND1_STATICGAIN);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND1_MAXDYNGAIN);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND1_Q);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND1_THRESHOLD);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND1_RATIO);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND1_ATTACK);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND1_RELEASE);
    
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND2_TYPE);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND2_FREQ);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND2_STATICGAIN);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND2_MAXDYNGAIN);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND2_Q);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND2_THRESHOLD);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND2_RATIO);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND2_ATTACK);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND2_RELEASE);

        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND3_TYPE);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND3_FREQ);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND3_STATICGAIN);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND3_MAXDYNGAIN);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND3_Q);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND3_THRESHOLD);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND3_RATIO);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND3_ATTACK);
        fx_parameters[FX_TYPE::DYNAMICEQ].push_back(MP_ID::FX_DYNAMICEQ_BAND3_RELEASE);


        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_FREQ1);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_FREQ2);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_FREQ3);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_FREQ4);

        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND1_THRESHOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND1_RATIO);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND1_ATTACK);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND1_HOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND1_RELEASE);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND1_MAKEUP);

        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND2_THRESHOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND2_RATIO);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND2_ATTACK);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND2_HOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND2_RELEASE);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND2_MAKEUP);

        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND3_THRESHOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND3_RATIO);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND3_ATTACK);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND3_HOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND3_RELEASE);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND3_MAKEUP);

        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND4_THRESHOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND4_RATIO);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND4_ATTACK);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND4_HOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND4_RELEASE);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND4_MAKEUP);

        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND5_THRESHOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND5_RATIO);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND5_ATTACK);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND5_HOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND5_RELEASE);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_L_BAND5_MAKEUP);
        
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_FREQ1);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_FREQ2);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_FREQ3);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_FREQ4);

        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND1_THRESHOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND1_RATIO);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND1_ATTACK);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND1_HOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND1_RELEASE);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND1_MAKEUP);

        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND2_THRESHOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND2_RATIO);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND2_ATTACK);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND2_HOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND2_RELEASE);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND2_MAKEUP);

        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND3_THRESHOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND3_RATIO);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND3_ATTACK);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND3_HOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND3_RELEASE);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND3_MAKEUP);

        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND4_THRESHOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND4_RATIO);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND4_ATTACK);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND4_HOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND4_RELEASE);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND4_MAKEUP);

        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND5_THRESHOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND5_RATIO);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND5_ATTACK);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND5_HOLD);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND5_RELEASE);
        fx_parameters[FX_TYPE::MULTIBANDCOMPRESOR].push_back(MP_ID::FX_MULTIBANDCOMPRESOR_R_BAND5_MAKEUP);


        fx_parameters[FX_TYPE::OVERDRIVE].push_back(MP_ID::FX_OVERDRIVE_PREGAIN);
        fx_parameters[FX_TYPE::OVERDRIVE].push_back(MP_ID::FX_OVERDRIVE_Q);
        fx_parameters[FX_TYPE::OVERDRIVE].push_back(MP_ID::FX_OVERDRIVE_BIAS);
        fx_parameters[FX_TYPE::OVERDRIVE].push_back(MP_ID::FX_OVERDRIVE_HPF_INPUTFREQ);
        fx_parameters[FX_TYPE::OVERDRIVE].push_back(MP_ID::FX_OVERDRIVE_LPF_INPUTFREQ);
        fx_parameters[FX_TYPE::OVERDRIVE].push_back(MP_ID::FX_OVERDRIVE_LPF_OUTPUTFREQ);

        fx_parameters[FX_TYPE::GUITARAMP].push_back(MP_ID::FX_GUITARAMP_PREAMP);
        fx_parameters[FX_TYPE::GUITARAMP].push_back(MP_ID::FX_GUITARAMP_BUZZ);
        fx_parameters[FX_TYPE::GUITARAMP].push_back(MP_ID::FX_GUITARAMP_PUNCH);
        fx_parameters[FX_TYPE::GUITARAMP].push_back(MP_ID::FX_GUITARAMP_CRUNCH);
        fx_parameters[FX_TYPE::GUITARAMP].push_back(MP_ID::FX_GUITARAMP_DRIVE);
        fx_parameters[FX_TYPE::GUITARAMP].push_back(MP_ID::FX_GUITARAMP_LEVEL);
        fx_parameters[FX_TYPE::GUITARAMP].push_back(MP_ID::FX_GUITARAMP_EVEN);
        fx_parameters[FX_TYPE::GUITARAMP].push_back(MP_ID::FX_GUITARAMP_ODD);
        fx_parameters[FX_TYPE::GUITARAMP].push_back(MP_ID::FX_GUITARAMP_CABINET);

        fx_parameters[FX_TYPE::TRANSIENTSHAPER].push_back(MP_ID::FX_TRANSIENTSHAPER_FAST);
        fx_parameters[FX_TYPE::TRANSIENTSHAPER].push_back(MP_ID::FX_TRANSIENTSHAPER_MEDIUM);
        fx_parameters[FX_TYPE::TRANSIENTSHAPER].push_back(MP_ID::FX_TRANSIENTSHAPER_SLOW);
        fx_parameters[FX_TYPE::TRANSIENTSHAPER].push_back(MP_ID::FX_TRANSIENTSHAPER_ATTACK);
        fx_parameters[FX_TYPE::TRANSIENTSHAPER].push_back(MP_ID::FX_TRANSIENTSHAPER_SUSTAIN);
        fx_parameters[FX_TYPE::TRANSIENTSHAPER].push_back(MP_ID::FX_TRANSIENTSHAPER_DELAY);
        fx_parameters[FX_TYPE::TRANSIENTSHAPER].push_back(MP_ID::FX_TRANSIENTSHAPER_STEREOLINK);
        fx_parameters[FX_TYPE::TRANSIENTSHAPER].push_back(MP_ID::FX_TRANSIENTSHAPER_OUTPUTGAIN);

        fx_parameters[FX_TYPE::DEFEEDBACK].push_back(MP_ID::FX_DEFEEDBACK_SENSITIVITY);
        fx_parameters[FX_TYPE::DEFEEDBACK].push_back(MP_ID::FX_DEFEEDBACK_MAXDEPTH);
        fx_parameters[FX_TYPE::DEFEEDBACK].push_back(MP_ID::FX_DEFEEDBACK_NOTCHBANDWIDTH);
        fx_parameters[FX_TYPE::DEFEEDBACK].push_back(MP_ID::FX_DEFEEDBACK_NUMBEROFFILTERS);
        fx_parameters[FX_TYPE::DEFEEDBACK].push_back(MP_ID::FX_DEFEEDBACK_FIXEDFILTERS);
        fx_parameters[FX_TYPE::DEFEEDBACK].push_back(MP_ID::FX_DEFEEDBACK_HOLDTIME);
        fx_parameters[FX_TYPE::DEFEEDBACK].push_back(MP_ID::FX_DEFEEDBACK_RELEASERATE);
        fx_parameters[FX_TYPE::DEFEEDBACK].push_back(MP_ID::FX_DEFEEDBACK_SAFETYGAIN);

        fx_parameters[FX_TYPE::SURROUNDUPMIXER].push_back(MP_ID::FX_SURROUNDUPMIXER_CENTERAMOUNT);
        fx_parameters[FX_TYPE::SURROUNDUPMIXER].push_back(MP_ID::FX_SURROUNDUPMIXER_FRONTWIDTH);
        fx_parameters[FX_TYPE::SURROUNDUPMIXER].push_back(MP_ID::FX_SURROUNDUPMIXER_PRIMARYGAIN);
        fx_parameters[FX_TYPE::SURROUNDUPMIXER].push_back(MP_ID::FX_SURROUNDUPMIXER_FRONTAMBIENCE);
        fx_parameters[FX_TYPE::SURROUNDUPMIXER].push_back(MP_ID::FX_SURROUNDUPMIXER_ANTIPHASETOREAR);
        fx_parameters[FX_TYPE::SURROUNDUPMIXER].push_back(MP_ID::FX_SURROUNDUPMIXER_REARAMBIENCE);
        fx_parameters[FX_TYPE::SURROUNDUPMIXER].push_back(MP_ID::FX_SURROUNDUPMIXER_REARDIRECT);
        fx_parameters[FX_TYPE::SURROUNDUPMIXER].push_back(MP_ID::FX_SURROUNDUPMIXER_REARDELAY);
        fx_parameters[FX_TYPE::SURROUNDUPMIXER].push_back(MP_ID::FX_SURROUNDUPMIXER_DECORRELATIONGAIN);
        fx_parameters[FX_TYPE::SURROUNDUPMIXER].push_back(MP_ID::FX_SURROUNDUPMIXER_REVERBSEND);
        fx_parameters[FX_TYPE::SURROUNDUPMIXER].push_back(MP_ID::FX_SURROUNDUPMIXER_RT60);
        fx_parameters[FX_TYPE::SURROUNDUPMIXER].push_back(MP_ID::FX_SURROUNDUPMIXER_REVERBREAR);
        fx_parameters[FX_TYPE::SURROUNDUPMIXER].push_back(MP_ID::FX_SURROUNDUPMIXER_REVERBFRONT);

        fx_parameters[FX_TYPE::ROOMCAL].push_back(MP_ID::FX_ROOMCAL_NUMBEROFPEQS);
        fx_parameters[FX_TYPE::ROOMCAL].push_back(MP_ID::FX_ROOMCAL_PERFORMCALIBRATION);
        fx_parameters[FX_TYPE::ROOMCAL].push_back(MP_ID::FX_ROOMCAL_RESETPARAMETERS);
        fx_parameters[FX_TYPE::ROOMCAL].push_back(MP_ID::FX_ROOMCAL_NUMBEROFMICS);
        fx_parameters[FX_TYPE::ROOMCAL].push_back(MP_ID::FX_ROOMCAL_MAXFREQUENCY);
    }

    int Config::GetFxParameterCountFromType(enum FX_TYPE fxType)
    {
        return fx_parameters[fxType].size();
    }

    MP_ID Config::GetFxParameterFromType(enum FX_TYPE fxType, uint parameterIndex)
    {
        if (parameterIndex >= GetFxParameterCountFromType(fxType))
        {
            return MP_ID::NONE;
        }

        return fx_parameters[fxType][parameterIndex];
    }

    //#############################################################################################################################################
    //#
    //#  ######  ##     ## ########  ########    ###     ######  ######## ######## ##       ######## ##     ## ######## ##    ## ########  ######  
    //# ##    ## ##     ## ##     ## ##         ## ##   ##    ## ##       ##       ##       ##       ###   ### ##       ###   ##    ##    ##    ## 
    //# ##       ##     ## ##     ## ##        ##   ##  ##       ##       ##       ##       ##       #### #### ##       ####  ##    ##    ##       
    //#  ######  ##     ## ########  ######   ##     ## ##       ######   ######   ##       ######   ## ### ## ######   ## ## ##    ##     ######  
    //#       ## ##     ## ##   ##   ##       ######### ##       ##       ##       ##       ##       ##     ## ##       ##  ####    ##          ## 
    //# ##    ## ##     ## ##    ##  ##       ##     ## ##    ## ##       ##       ##       ##       ##     ## ##       ##   ###    ##    ##    ## 
    //#  ######   #######  ##     ## ##       ##     ##  ######  ######## ######## ######## ######## ##     ## ######## ##    ##    ##     ######  
    //#
    //#############################################################################################################################################


    SurfaceElement* Config::DefSurfaceElements(SurfaceElementId element_id, String name) {
        
        // create it
        SurfaceElement* newSE = new SurfaceElement(element_id, name);

        sem[(uint)element_id] = newSE;

        // return for further definition
        return newSE;
    }

    void Config::DefineSurfaceElements()
    {
        using enum SurfaceElementId;

        /*
        
        Create all(!) possible Surfaceelements, really ALL of all posible models!
        
        */

        //#############################################
        //
        //  ##      ## ##     ## ########    #####   
        //   ##    ##  ###   ###        ## ##     ## 
        //    ##  ##   #### ####        ##        ## 
        //     ####    ## ### ##  #######       ##   
        //    ##  ##   ##     ##        ##   ##      
        //   ##    ##  ##     ##        ## ##        
        //  ##      ## ##     ## ########  ######### 
        //
        //#############################################

        // Board Main

        // Only X32 Core
        DefSurfaceElements(SCENE_SETUP, "SCENE/SETUP");
        DefSurfaceElements(SCENE_SETUP_RED, "SCENE_SETUP_RED");
        DefSurfaceElements(CORE_LCD, "CORE_LCD");
        DefSurfaceElements(LED_AES_A_GREEN, "LED AES A GREEN");
        DefSurfaceElements(LED_AES_A_RED, "LED AES A RED");
        DefSurfaceElements(LED_AES_B_GREEN, "LED AES B GREEN");
        DefSurfaceElements(LED_AES_B_RED, "LED AES B RED");


        // Only X32 Rack
        DefSurfaceElements(CHANNEL_SOLO, "SOLO");
        DefSurfaceElements(CHANNEL_MUTE, "MUTE");
        DefSurfaceElements(CHANNEL_LEVEL, "Channel Level");
        DefSurfaceElements(CHANNEL_ENCODER, "Channel Encoder");
        DefSurfaceElements(CHANNEL_ENCODER_BUTTON, "Channel Encoder Button");
        DefSurfaceElements(MAIN_LEVEL, "Main Level");

        DefSurfaceElements(VIEW_USB_RED, "VIEW USB Red");

        DefSurfaceElements(TALK_A, "TALK A");
        DefSurfaceElements(TALK_B, "TALK B");
        DefSurfaceElements(VIEW_TALK, "VIEW TALK");

        DefSurfaceElements(LED_IN, "LED Inputs");
        DefSurfaceElements(LED_AUX_FX, "LED Aux/Fx");
        DefSurfaceElements(LED_BUS, "LED Bus");
        DefSurfaceElements(LED_DCA, "LED DCA");
        DefSurfaceElements(LED_MAIN, "LED Main");
        DefSurfaceElements(LED_MATRIX, "LED Matrix");

        DefSurfaceElements(MONITOR_MONO, "MONITOR MONO");
        DefSurfaceElements(MONITOR_DIM, "MONITOR DIM");
        DefSurfaceElements(VIEW_MONITOR, "VIEW MONITOR");

        DefSurfaceElements(USB_ACCESS, "USB ACCESS");
        DefSurfaceElements(VIEW_USB, "VIEW USB");

        DefSurfaceElements(GAIN_ENCODER, "GAIN");
        DefSurfaceElements(PHANTOM_48V, "48V");
        DefSurfaceElements(PHASE_INVERT, "PHASE INVERT");
        DefSurfaceElements(PREAMP_VUMETER, "PREAMP VUMETER");
        DefSurfaceElements(LOW_CUT_FREQ_ENCODER, "LOW CUT FREQ");
        DefSurfaceElements(LOW_CUT, "LOW CUT");
        DefSurfaceElements(VIEW_CONFIG, "VIEW CONFIG");

        DefSurfaceElements(GATE_THRESHOLD_ENCODER, "GATE THRESHOLD");
        DefSurfaceElements(GATE, "GATE / DUCKER");
        DefSurfaceElements(VIEW_GATE, "VIEW GATE");
        DefSurfaceElements(GATE_DYNAMICS_VUMETER, "GATE DYNAMICS VUMETER");
        DefSurfaceElements(DYNAMICS_THRESHOLD_ENCODER, "DYNAMICS THRESHOLD");
        DefSurfaceElements(COMP_EXP, "COMP / EXP");
        DefSurfaceElements(VIEW_DYNAMICS, "VIEW DYNAMICS");

        DefSurfaceElements(EQ_HCUT_LED, "EQ HCUT LED");
        DefSurfaceElements(EQ_HSHV_LED, "EQ HSHV LED");
        DefSurfaceElements(EQ_VEQ_LED, "EQ VEQ LED");
        DefSurfaceElements(EQ_PEQ_LED, "EQ PEQ LED");
        DefSurfaceElements(EQ_LSHV_LED, "EQ LSHV LED");
        DefSurfaceElements(EQ_LCUT_LED, "EQ LCUT LED");
        DefSurfaceElements(EQ_MODE, "EQ MODE");
        DefSurfaceElements(EQ, "EQUALIZER");
        DefSurfaceElements(EQ_Q_ENCODER, "EQ Q");
        DefSurfaceElements(EQ_FREQ_ENCODER, "EQ FREQ");
        DefSurfaceElements(EQ_GAIN_ENCODER, "EQ GAIN");
        DefSurfaceElements(EQ_HIGH, "EQ HIGH");
        DefSurfaceElements(EQ_HIGH_MID, "EQ HIGH MID");
        DefSurfaceElements(EQ_LOW_MID, "EQ LOW MID");
        DefSurfaceElements(EQ_LOW, "EQ LOW");
        DefSurfaceElements(VIEW_EQ, "VIEW EQ");

        DefSurfaceElements(BUS_SEND_ENCODER_1, "BUS SEND ENCODER 1");
        DefSurfaceElements(BUS_SEND_ENCODER_2, "BUS SEND ENCODER 2");
        DefSurfaceElements(BUS_SEND_ENCODER_3, "BUS SEND ENCODER 3");
        DefSurfaceElements(BUS_SEND_ENCODER_4, "BUS SEND ENCODER 4");
        DefSurfaceElements(BUS_SEND_1_4, "1-4");
        DefSurfaceElements(BUS_SEND_5_8, "5-8");
        DefSurfaceElements(BUS_SEND_9_12, "9-12");
        DefSurfaceElements(BUS_SEND_13_16, "13-16");
        DefSurfaceElements(VIEW_MIX_BUS_SENDS, "VIEW BUS SENDS");
        
        DefSurfaceElements(MAIN_BUS_LEVEL_ENCODER, "MAIN BUS LEVEL");
        DefSurfaceElements(MONO_BUS, "MONO BUS");
        DefSurfaceElements(PAN_BAL_ENCODER, "PAN / BAL");
        DefSurfaceElements(MAIN_LR_BUS, "STEREO BUS");
        DefSurfaceElements(VIEW_MAIN, "VIEW MAIN BUS");

        DefSurfaceElements(DISPLAY_ENCODER_1, "Display Encoder 1");
        DefSurfaceElements(DISPLAY_ENCODER_2, "Display Encoder 2");
        DefSurfaceElements(DISPLAY_ENCODER_3, "Display Encoder 3");
        DefSurfaceElements(DISPLAY_ENCODER_4, "Display Encoder 4");
        DefSurfaceElements(DISPLAY_ENCODER_5, "Display Encoder 5");
        DefSurfaceElements(DISPLAY_ENCODER_6, "Display Encoder 6");

        DefSurfaceElements(DISPLAY_ENCODER_BUTTON_1, "Display Encoder Button 1");
        DefSurfaceElements(DISPLAY_ENCODER_BUTTON_2, "Display Encoder Button 2");
        DefSurfaceElements(DISPLAY_ENCODER_BUTTON_3, "Display Encoder Button 3");
        DefSurfaceElements(DISPLAY_ENCODER_BUTTON_4, "Display Encoder Button 4");
        DefSurfaceElements(DISPLAY_ENCODER_BUTTON_5, "Display Encoder Button 5");
        DefSurfaceElements(DISPLAY_ENCODER_BUTTON_6, "Display Encoder Button 6");

        DefSurfaceElements(HOME, "HOME");
        DefSurfaceElements(METERS, "METERS");
        DefSurfaceElements(ROUTING, "ROUTING");
        DefSurfaceElements(SETUP, "SETUP");
        DefSurfaceElements(LIBRARY, "LIBRARY");
        DefSurfaceElements(EFFECTS, "EFFECTS");
        DefSurfaceElements(MUTE_GRP, "MUTE_GRP");
        DefSurfaceElements(UTILITY, "UTILITY");

        DefSurfaceElements(UP, "Up");
        DefSurfaceElements(DOWN, "Down");
        DefSurfaceElements(LEFT, "Left");
        DefSurfaceElements(RIGHT, "Right");

        // Board L or R

        DefSurfaceElements(DAW_REMOTE, "DAW Remote");

        // Board L 

        DefSurfaceElements(CH1_16, "CH 1-16");
        DefSurfaceElements(CH17_32, "CH 17-32");
        DefSurfaceElements(AUX_USB_RX_RET, "AUX IN / USB, FX RETURNS");
        DefSurfaceElements(BUS_MASTER, "BUS MASTER");
        
        DefSurfaceElements(CH1_8, "CH 1-8");
        DefSurfaceElements(CH9_16, "CH 9-16");
        DefSurfaceElements(CH17_24, "CH 17-24");
        DefSurfaceElements(CH25_32, "CH 25-32");
        DefSurfaceElements(AUX_USB, "AUX IN 1-6 / USB REC");
        DefSurfaceElements(FX_RET, "EFFECTS RETURNS");
        DefSurfaceElements(BUS1_8_MASTER, "BUS 1-8 MASTER");
        DefSurfaceElements(BUS9_16_MASTER, "BUS 9-16 MASTER");

        // Board R

        DefSurfaceElements(SEND_ON_FADER, "SENDS ON FADER");
        DefSurfaceElements(DCA, "GROUP DCA 1-8");
        DefSurfaceElements(BUS1_8, "BUS 1-8");
        DefSurfaceElements(BUS9_16, "BUS 9-16");
        DefSurfaceElements(MATRIX_MAIN, "MATRIX 1-6, MAIN C");
        DefSurfaceElements(COMP_MAIN, "COMP MAIN");
        DefSurfaceElements(CLEAR_SOLO, "CLEAR SOLO");

        DefSurfaceElements(BOARD_R_SELECT_MAIN, "MAIN SELECT");
        DefSurfaceElements(BOARD_R_SOLO_MAIN, "MAIN SOLO");
        DefSurfaceElements(BOARD_R_LCD_MAIN, "MAIN LCD");
        DefSurfaceElements(BOARD_R_MUTE_MAIN, "MAIN MUTE");
        DefSurfaceElements(BOARD_R_FADER_MAIN, "MAIN FADER");

        // Board Extra

        DefSurfaceElements(VIEW_SCENES, "VIEW SCENES");
        DefSurfaceElements(SCENES_PREV, "PREV");
        DefSurfaceElements(SCENES_NEXT, "NEXT");
        DefSurfaceElements(SCENES_UNDO, "UNDO");
        DefSurfaceElements(SCENES_GO, "GO");

        DefSurfaceElements(VIEW_ASSIGN, "VIEW ASSIGN");
        DefSurfaceElements(ASSIGN_ENCODER_1, "Encoder 1");
        DefSurfaceElements(ASSIGN_ENCODER_2, "Encoder 2");
        DefSurfaceElements(ASSIGN_ENCODER_3, "Encoder 3");
        DefSurfaceElements(ASSIGN_ENCODER_4, "Encoder 4");
        DefSurfaceElements(ASSIGN_LCD_1, "LCD 1");
        DefSurfaceElements(ASSIGN_LCD_2, "LCD 2");
        DefSurfaceElements(ASSIGN_LCD_3, "LCD 3");
        DefSurfaceElements(ASSIGN_LCD_4, "LCD 4");
        DefSurfaceElements(ASSIGN_1, "Button 1");
        DefSurfaceElements(ASSIGN_2, "Button 2");
        DefSurfaceElements(ASSIGN_3, "Button 3");
        DefSurfaceElements(ASSIGN_4, "Button 4");
        DefSurfaceElements(ASSIGN_5, "Button 5");
        DefSurfaceElements(ASSIGN_6, "Button 6");
        DefSurfaceElements(ASSIGN_7, "Button 7");
        DefSurfaceElements(ASSIGN_8, "Button 8");
        DefSurfaceElements(ASSIGN_9, "Button 9");
        DefSurfaceElements(ASSIGN_10, "Button 10");
        DefSurfaceElements(ASSIGN_11, "Button 11");
        DefSurfaceElements(ASSIGN_12, "Button 12");
        DefSurfaceElements(ASSIGN_A, "ASSIGN A");
        DefSurfaceElements(ASSIGN_B, "ASSIGN B");
        DefSurfaceElements(ASSIGN_C, "ASSIGN C");

        DefSurfaceElements(MUTE_GROUP_1, "MUTE GROUP 1");
        DefSurfaceElements(MUTE_GROUP_2, "MUTE GROUP 2");
        DefSurfaceElements(MUTE_GROUP_3, "MUTE GROUP 3");
        DefSurfaceElements(MUTE_GROUP_4, "MUTE GROUP 4");
        DefSurfaceElements(MUTE_GROUP_5, "MUTE GROUP 5");
        DefSurfaceElements(MUTE_GROUP_6, "MUTE GROUP 6");

        // Channelstrips Board L, M, R

        for (uint i = 0; i < 8; i++)
        {
            String indexString = String(i+1);
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_L_SELECT_1)+i), String("BOARD L SELECT ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_L_VUMETER_1)+i), String("BOARD L VUMETER ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_L_SOLO_1)+i), String("BOARD L SOLO ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_L_LCD_1)+i), String("BOARD L LCD ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_L_MUTE_1)+i), String("BOARD L MUTE ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_L_FADER_1)+i), String("BOARD L FADER ") + indexString);
        
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_M_SELECT_1)+i), String("BOARD M SELECT ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_M_VUMETER_1)+i), String("BOARD M VUMETER ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_M_SOLO_1)+i), String("BOARD M SOLO ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_M_LCD_1)+i), String("BOARD M LCD ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_M_MUTE_1)+i), String("BOARD M MUTE ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_M_FADER_1)+i), String("BOARD M FADER ") + indexString);

            DefSurfaceElements((SurfaceElementId)(((int)BOARD_R_SELECT_1)+i), String("BOARD R SELECT ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_R_VUMETER_1)+i), String("BOARD R VUMETER ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_R_SOLO_1)+i), String("BOARD R SOLO ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_R_LCD_1)+i), String("BOARD R LCD ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_R_MUTE_1)+i), String("BOARD R MUTE ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)BOARD_R_FADER_1)+i), String("BOARD R FADER ") + indexString);
        }


        //########################################
        //
        //  ##      ## #### ##    ##  ######   
        //  ##  ##  ##  ##  ###   ## ##    ##  
        //  ##  ##  ##  ##  ####  ## ##        
        //  ##  ##  ##  ##  ## ## ## ##   #### 
        //  ##  ##  ##  ##  ##  #### ##    ##  
        //  ##  ##  ##  ##  ##   ### ##    ##  
        //  ###  ###  #### ##    ##  ######   
        //
        //########################################

        DefSurfaceElements(SurfaceElementId::WING_DISPLAY_ENCODER, "SELECT Encoder");
        DefSurfaceElements(SurfaceElementId::WING_DISPLAY_SELECT, "SELECT Button");

        DefSurfaceElements(SurfaceElementId::WING_CH1_12, "CH 1-12");
        DefSurfaceElements(SurfaceElementId::WING_CH13_24, "CH 13-24");
        DefSurfaceElements(SurfaceElementId::WING_CH25_36, "CH 25-36");
        DefSurfaceElements(SurfaceElementId::WING_CH37_40_AUX, "CH 37-40 AUX");
        DefSurfaceElements(SurfaceElementId::WING_BUS_MASTER, "BUS MASTER");
        DefSurfaceElements(SurfaceElementId::WING_MAIN_MATRIX, "MAIN MATRIX");
        DefSurfaceElements(SurfaceElementId::WING_DCA, "DCA");
        DefSurfaceElements(SurfaceElementId::WING_USER_1, "USER_1");
        DefSurfaceElements(SurfaceElementId::WING_USER_2, "USER_2");
        DefSurfaceElements(SurfaceElementId::WING_FOUR_PREV, "< 4");
        DefSurfaceElements(SurfaceElementId::WING_FOUR_FWD, "4 >");

        for (uint i = 0; i < WING_MAX_FADERS; i++)
        {
            String indexString = String(i+1);
            DefSurfaceElements((SurfaceElementId)(((int)WING_LCD_1)+i), String("LCD ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)WING_SELECT_1)+i), String("SELECT ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)WING_SOLO_1)+i), String("SOLO ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)WING_VUMETER_1)+i), String("VUMETER ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)WING_MUTE_1)+i), String("MUTE ") + indexString);
            DefSurfaceElements((SurfaceElementId)(((int)WING_FADER_1)+i), String("FADER ") + indexString);
        }



    //##############################################################################################################################
    //
    //  ##     ##  #######  ########  ######## ##       ##        ######  ########  ########  ######  #### ######## ####  ######  
    //  ###   ### ##     ## ##     ## ##       ##       ##       ##    ## ##     ## ##       ##    ##  ##  ##        ##  ##    ## 
    //  #### #### ##     ## ##     ## ##       ##       ##       ##       ##     ## ##       ##        ##  ##        ##  ##       
    //  ## ### ## ##     ## ##     ## ######   ##       ##        ######  ########  ######   ##        ##  ######    ##  ##       
    //  ##     ## ##     ## ##     ## ##       ##       ##             ## ##        ##       ##        ##  ##        ##  ##       
    //  ##     ## ##     ## ##     ## ##       ##       ##       ##    ## ##        ##       ##    ##  ##  ##        ##  ##    ## 
    //  ##     ##  #######  ########  ######## ######## ########  ######  ##        ########  ######  #### ##       ####  ######  
    //
    //##############################################################################################################################


        /*
        
        Define modelspecific details

        */

        if (IsModelX32Full())
        {
            // ######## ##     ## ##       ##       
            // ##       ##     ## ##       ##       
            // ##       ##     ## ##       ##       
            // ######   ##     ## ##       ##       
            // ##       ##     ## ##       ##       
            // ##       ##     ## ##       ##       
            // ##        #######  ######## ######## 


            // Board Main

            GetSurfaceElement(VIEW_CONFIG)                  ->DefButton(X32_BOARD_MAIN, 0x00);
            GetSurfaceElement(PHANTOM_48V)                  ->DefButton(X32_BOARD_MAIN, 0x01);
            GetSurfaceElement(PHASE_INVERT)                 ->DefButton(X32_BOARD_MAIN, 0x02);
            GetSurfaceElement(LOW_CUT)                      ->DefButton(X32_BOARD_MAIN, 0x03);
            
            GetSurfaceElement(VIEW_GATE)                    ->DefButton(X32_BOARD_MAIN, 0x04);
            GetSurfaceElement(VIEW_DYNAMICS)                ->DefButton(X32_BOARD_MAIN, 0x05);
            GetSurfaceElement(GATE)                         ->DefButton(X32_BOARD_MAIN, 0x06);
            GetSurfaceElement(COMP_EXP)                     ->DefButton(X32_BOARD_MAIN, 0x07);
            
            GetSurfaceElement(EQ_MODE)                     ->DefButton(X32_BOARD_MAIN, 0x08);
            GetSurfaceElement(EQ)                           ->DefButton(X32_BOARD_MAIN, 0x09);
            GetSurfaceElement(VIEW_EQ)                      ->DefButton(X32_BOARD_MAIN, 0x0A);
            GetSurfaceElement(EQ_HIGH)                      ->DefButton(X32_BOARD_MAIN, 0x0B);
            GetSurfaceElement(EQ_HIGH_MID)                  ->DefButton(X32_BOARD_MAIN, 0x0C);
            GetSurfaceElement(EQ_LOW_MID)                   ->DefButton(X32_BOARD_MAIN, 0x0D);
            GetSurfaceElement(EQ_LOW)                       ->DefButton(X32_BOARD_MAIN, 0x0E);
            
            GetSurfaceElement(VIEW_MIX_BUS_SENDS)           ->DefButton(X32_BOARD_MAIN, 0x0F);
            GetSurfaceElement(VIEW_MAIN)                    ->DefButton(X32_BOARD_MAIN, 0x14);
            GetSurfaceElement(MONO_BUS)                     ->DefButton(X32_BOARD_MAIN, 0x15);
            GetSurfaceElement(MAIN_LR_BUS)                  ->DefButton(X32_BOARD_MAIN, 0x16);

            GetSurfaceElement(EQ_HCUT_LED)                  ->DefLed(X32_BOARD_MAIN, 0x17);
            GetSurfaceElement(EQ_HSHV_LED)                  ->DefLed(X32_BOARD_MAIN, 0x18);
            GetSurfaceElement(EQ_VEQ_LED)                   ->DefLed(X32_BOARD_MAIN, 0x19);
            GetSurfaceElement(EQ_PEQ_LED)                   ->DefLed(X32_BOARD_MAIN, 0x1A);
            GetSurfaceElement(EQ_LSHV_LED)                  ->DefLed(X32_BOARD_MAIN, 0x1B);
            GetSurfaceElement(EQ_LCUT_LED)                  ->DefLed(X32_BOARD_MAIN, 0x1C);

            GetSurfaceElement(UP)                           ->DefButton(X32_BOARD_MAIN, 0x1D)->DefNoLed();
            GetSurfaceElement(LEFT)                         ->DefButton(X32_BOARD_MAIN, 0x1E)->DefNoLed();
            GetSurfaceElement(RIGHT)                        ->DefButton(X32_BOARD_MAIN, 0x1F)->DefNoLed();
            GetSurfaceElement(DOWN)                         ->DefButton(X32_BOARD_MAIN, 0x20)->DefNoLed();

            GetSurfaceElement(USB_ACCESS)                   ->DefLed(X32_BOARD_MAIN, 0x21);

            GetSurfaceElement(HOME)                         ->DefButton(X32_BOARD_MAIN, 0x22);
            GetSurfaceElement(METERS)                       ->DefButton(X32_BOARD_MAIN, 0x23);
            GetSurfaceElement(ROUTING)                      ->DefButton(X32_BOARD_MAIN, 0x24);
            GetSurfaceElement(SETUP)                        ->DefButton(X32_BOARD_MAIN, 0x25);
            GetSurfaceElement(LIBRARY)                      ->DefButton(X32_BOARD_MAIN, 0x26);
            GetSurfaceElement(EFFECTS)                      ->DefButton(X32_BOARD_MAIN, 0x27);
            GetSurfaceElement(MUTE_GRP)                     ->DefButton(X32_BOARD_MAIN, 0x28);
            GetSurfaceElement(UTILITY)                      ->DefButton(X32_BOARD_MAIN, 0x29);

            GetSurfaceElement(MONITOR_MONO)                 ->DefButton(X32_BOARD_MAIN, 0x2B);
            GetSurfaceElement(MONITOR_DIM)                  ->DefButton(X32_BOARD_MAIN, 0x2C);
            GetSurfaceElement(VIEW_MONITOR)                 ->DefButton(X32_BOARD_MAIN, 0x2D);
            GetSurfaceElement(TALK_A)                       ->DefButton(X32_BOARD_MAIN, 0x2E);
            GetSurfaceElement(TALK_B)                       ->DefButton(X32_BOARD_MAIN, 0x2F);
            GetSurfaceElement(VIEW_TALK)                    ->DefButton(X32_BOARD_MAIN, 0x30);

            GetSurfaceElement(VIEW_USB)                     ->DefButton(X32_BOARD_MAIN, 0x31);

            GetSurfaceElement(GAIN_ENCODER)                 ->DefEncoder(X32_BOARD_MAIN, 0x00, 0x2A);
            GetSurfaceElement(LOW_CUT_FREQ_ENCODER)         ->DefEncoder(X32_BOARD_MAIN, 0x01, 0x2B);
            GetSurfaceElement(GATE_THRESHOLD_ENCODER)       ->DefEncoder(X32_BOARD_MAIN, 0x02, 0x2C);
            GetSurfaceElement(DYNAMICS_THRESHOLD_ENCODER)   ->DefEncoder(X32_BOARD_MAIN, 0x03, 0x2D);
            GetSurfaceElement(EQ_Q_ENCODER)                 ->DefEncoder(X32_BOARD_MAIN, 0x04, 0x2E);
            GetSurfaceElement(EQ_FREQ_ENCODER)              ->DefEncoder(X32_BOARD_MAIN, 0x05, 0x2F);
            GetSurfaceElement(EQ_GAIN_ENCODER)              ->DefEncoder(X32_BOARD_MAIN, 0x06, 0x30);

            GetSurfaceElement(BUS_SEND_ENCODER_1)           ->DefEncoder(X32_BOARD_MAIN, 0x07, 0x3A);
            GetSurfaceElement(BUS_SEND_ENCODER_2)           ->DefEncoder(X32_BOARD_MAIN, 0x08, 0x3A);
            GetSurfaceElement(BUS_SEND_ENCODER_3)           ->DefEncoder(X32_BOARD_MAIN, 0x09, 0x3C);
            GetSurfaceElement(BUS_SEND_ENCODER_4)           ->DefEncoder(X32_BOARD_MAIN, 0x0A, 0x3C);
            GetSurfaceElement(BUS_SEND_1_4)                 ->DefButton(X32_BOARD_MAIN, 0x10);
            GetSurfaceElement(BUS_SEND_5_8)                 ->DefButton(X32_BOARD_MAIN, 0x11);
            GetSurfaceElement(BUS_SEND_9_12)                ->DefButton(X32_BOARD_MAIN, 0x12);
            GetSurfaceElement(BUS_SEND_13_16)               ->DefButton(X32_BOARD_MAIN, 0x13);

            GetSurfaceElement(MAIN_BUS_LEVEL_ENCODER)       ->DefEncoder(X32_BOARD_MAIN, 0x0B, 0x31); // BG-LED?
            GetSurfaceElement(PAN_BAL_ENCODER)              ->DefEncoder(X32_BOARD_MAIN, 0x0C, 0x32); // BG-LED?

            GetSurfaceElement(DISPLAY_ENCODER_1)            ->DefEncoder(X32_BOARD_MAIN, 0x0D);
            GetSurfaceElement(DISPLAY_ENCODER_2)            ->DefEncoder(X32_BOARD_MAIN, 0x0E);
            GetSurfaceElement(DISPLAY_ENCODER_3)            ->DefEncoder(X32_BOARD_MAIN, 0x0F);
            GetSurfaceElement(DISPLAY_ENCODER_4)            ->DefEncoder(X32_BOARD_MAIN, 0x10);
            GetSurfaceElement(DISPLAY_ENCODER_5)            ->DefEncoder(X32_BOARD_MAIN, 0x11);
            GetSurfaceElement(DISPLAY_ENCODER_6)            ->DefEncoder(X32_BOARD_MAIN, 0x12);

            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_1)     ->DefButton(X32_BOARD_MAIN, 0x17);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_2)     ->DefButton(X32_BOARD_MAIN, 0x18);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_3)     ->DefButton(X32_BOARD_MAIN, 0x19);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_4)     ->DefButton(X32_BOARD_MAIN, 0x1A);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_5)     ->DefButton(X32_BOARD_MAIN, 0x1B);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_6)     ->DefButton(X32_BOARD_MAIN, 0x1C);

            // Board L

            GetSurfaceElement(DAW_REMOTE)                   ->DefButton(X32_BOARD_L, 0x00);

            GetSurfaceElement(CH1_16)                       ->DefButton(X32_BOARD_L, 0x01);
            GetSurfaceElement(CH17_32)                      ->DefButton(X32_BOARD_L, 0x02);
            GetSurfaceElement(AUX_USB_RX_RET)               ->DefButton(X32_BOARD_L, 0x03);
            GetSurfaceElement(BUS_MASTER)                   ->DefButton(X32_BOARD_L, 0x04);

            // Board R

            GetSurfaceElement(SEND_ON_FADER)                ->DefButton(X32_BOARD_R, 0x00);

            GetSurfaceElement(DCA)                          ->DefButton(X32_BOARD_R, 0x01);
            GetSurfaceElement(BUS1_8)                       ->DefButton(X32_BOARD_R, 0x02);
            GetSurfaceElement(BUS9_16)                      ->DefButton(X32_BOARD_R, 0x03);
            GetSurfaceElement(MATRIX_MAIN)                  ->DefButton(X32_BOARD_R, 0x04);
            GetSurfaceElement(CLEAR_SOLO)                   ->DefButton(X32_BOARD_R, 0x05);

            GetSurfaceElement(BOARD_R_SELECT_MAIN)          ->DefButton(X32_BOARD_R, 0x28);
            GetSurfaceElement(BOARD_R_SOLO_MAIN)            ->DefButton(X32_BOARD_R, 0x38);
            GetSurfaceElement(BOARD_R_LCD_MAIN)             ->DefLcd(X32_BOARD_R, 0x08);
            GetSurfaceElement(BOARD_R_MUTE_MAIN)            ->DefButton(X32_BOARD_R, 0x48);
            GetSurfaceElement(BOARD_R_FADER_MAIN)           ->DefFader(X32_BOARD_R, 0x08);

            // Board Extra

            GetSurfaceElement(VIEW_SCENES)                  ->DefButton(X32_BOARD_EXTRA, 0x00);
            GetSurfaceElement(SCENES_PREV)                  ->DefButton(X32_BOARD_EXTRA, 0x01);
            GetSurfaceElement(SCENES_NEXT)                  ->DefButton(X32_BOARD_EXTRA, 0x02);
            GetSurfaceElement(SCENES_UNDO)                  ->DefButton(X32_BOARD_EXTRA, 0x03);
            GetSurfaceElement(SCENES_GO)                    ->DefButton(X32_BOARD_EXTRA, 0x04);
            
            GetSurfaceElement(VIEW_ASSIGN)                  ->DefButton(X32_BOARD_EXTRA, 0x05);
            GetSurfaceElement(ASSIGN_ENCODER_1)             ->DefEncoder(X32_BOARD_EXTRA, 0x00);
            GetSurfaceElement(ASSIGN_ENCODER_2)             ->DefEncoder(X32_BOARD_EXTRA, 0x01);
            GetSurfaceElement(ASSIGN_ENCODER_3)             ->DefEncoder(X32_BOARD_EXTRA, 0x02);
            GetSurfaceElement(ASSIGN_ENCODER_4)             ->DefEncoder(X32_BOARD_EXTRA, 0x03);
            GetSurfaceElement(ASSIGN_LCD_1)                 ->DefLcd(X32_BOARD_EXTRA, 0);
            GetSurfaceElement(ASSIGN_LCD_2)                 ->DefLcd(X32_BOARD_EXTRA, 1);
            GetSurfaceElement(ASSIGN_LCD_3)                 ->DefLcd(X32_BOARD_EXTRA, 2);
            GetSurfaceElement(ASSIGN_LCD_4)                 ->DefLcd(X32_BOARD_EXTRA, 3);
            GetSurfaceElement(ASSIGN_5)                     ->DefButton(X32_BOARD_EXTRA, 0x06);
            GetSurfaceElement(ASSIGN_6)                     ->DefButton(X32_BOARD_EXTRA, 0x07);
            GetSurfaceElement(ASSIGN_7)                     ->DefButton(X32_BOARD_EXTRA, 0x08);
            GetSurfaceElement(ASSIGN_8)                     ->DefButton(X32_BOARD_EXTRA, 0x09);
            GetSurfaceElement(ASSIGN_9)                     ->DefButton(X32_BOARD_EXTRA, 0x0A);
            GetSurfaceElement(ASSIGN_10)                    ->DefButton(X32_BOARD_EXTRA, 0x0B);
            GetSurfaceElement(ASSIGN_11)                    ->DefButton(X32_BOARD_EXTRA, 0x0C);
            GetSurfaceElement(ASSIGN_12)                    ->DefButton(X32_BOARD_EXTRA, 0x0D);

            GetSurfaceElement(ASSIGN_A)                     ->DefButton(X32_BOARD_EXTRA, 0x0E);
            GetSurfaceElement(ASSIGN_B)                     ->DefButton(X32_BOARD_EXTRA, 0x0F);
            GetSurfaceElement(ASSIGN_C)                     ->DefButton(X32_BOARD_EXTRA, 0x10);
            
            GetSurfaceElement(MUTE_GROUP_1)                 ->DefButton(X32_BOARD_EXTRA, 0x11);
            GetSurfaceElement(MUTE_GROUP_2)                 ->DefButton(X32_BOARD_EXTRA, 0x12);
            GetSurfaceElement(MUTE_GROUP_3)                 ->DefButton(X32_BOARD_EXTRA, 0x13);
            GetSurfaceElement(MUTE_GROUP_4)                 ->DefButton(X32_BOARD_EXTRA, 0x14);
            GetSurfaceElement(MUTE_GROUP_5)                 ->DefButton(X32_BOARD_EXTRA, 0x15);
            GetSurfaceElement(MUTE_GROUP_6)                 ->DefButton(X32_BOARD_EXTRA, 0x16);
        }
        else if (IsModelX32Compact())
        {
            //  ######   #######  ##     ## ########     ###     ######  ######## 
            // ##    ## ##     ## ###   ### ##     ##   ## ##   ##    ##    ##    
            // ##       ##     ## #### #### ##     ##  ##   ##  ##          ##    
            // ##       ##     ## ## ### ## ########  ##     ## ##          ##    
            // ##       ##     ## ##     ## ##        ######### ##          ##    
            // ##    ## ##     ## ##     ## ##        ##     ## ##    ##    ##    
            //  ######   #######  ##     ## ##        ##     ##  ######     ##    


            // Board Main

            GetSurfaceElement(TALK_A)                       ->DefButton(X32_BOARD_MAIN, 0x00);
            GetSurfaceElement(TALK_B)                       ->DefButton(X32_BOARD_MAIN, 0x01);
            GetSurfaceElement(MONITOR_DIM)                  ->DefButton(X32_BOARD_MAIN, 0x02);
            GetSurfaceElement(VIEW_MONITOR)                 ->DefButton(X32_BOARD_MAIN, 0x03);

            GetSurfaceElement(VIEW_USB)                     ->DefButton(X32_BOARD_MAIN, 0x04);

            
            GetSurfaceElement(PHANTOM_48V)                  ->DefButton(X32_BOARD_MAIN, 0x05);
            GetSurfaceElement(PHASE_INVERT)                 ->DefButton(X32_BOARD_MAIN, 0x06);
            GetSurfaceElement(LOW_CUT)                      ->DefButton(X32_BOARD_MAIN, 0x07);
            GetSurfaceElement(VIEW_CONFIG)                  ->DefButton(X32_BOARD_MAIN, 0x08);

            GetSurfaceElement(GATE)                         ->DefButton(X32_BOARD_MAIN, 0x09);
            GetSurfaceElement(VIEW_GATE)                    ->DefButton(X32_BOARD_MAIN, 0x0A);

            GetSurfaceElement(COMP_EXP)                     ->DefButton(X32_BOARD_MAIN, 0x0B);
            GetSurfaceElement(VIEW_DYNAMICS)                ->DefButton(X32_BOARD_MAIN, 0x0C);

            GetSurfaceElement(EQ)                           ->DefButton(X32_BOARD_MAIN, 0x0D);
            GetSurfaceElement(EQ_MODE)                     ->DefButton(X32_BOARD_MAIN, 0x0E);
            GetSurfaceElement(EQ_HIGH)                      ->DefButton(X32_BOARD_MAIN, 0x0F);
            GetSurfaceElement(EQ_HIGH_MID)                  ->DefButton(X32_BOARD_MAIN, 0x10);
            GetSurfaceElement(EQ_LOW_MID)                   ->DefButton(X32_BOARD_MAIN, 0x11);
            GetSurfaceElement(EQ_LOW)                       ->DefButton(X32_BOARD_MAIN, 0x12);
            GetSurfaceElement(VIEW_EQ)                      ->DefButton(X32_BOARD_MAIN, 0x13);

            GetSurfaceElement(VIEW_MIX_BUS_SENDS)           ->DefButton(X32_BOARD_MAIN, 0x14);
            GetSurfaceElement(MONO_BUS)                     ->DefButton(X32_BOARD_MAIN, 0x15);
            GetSurfaceElement(MAIN_LR_BUS)                  ->DefButton(X32_BOARD_MAIN, 0x16);
            GetSurfaceElement(VIEW_MAIN)                    ->DefButton(X32_BOARD_MAIN, 0x17);

            GetSurfaceElement(HOME)                         ->DefButton(X32_BOARD_MAIN, 0x1E);
            GetSurfaceElement(METERS)                       ->DefButton(X32_BOARD_MAIN, 0x1F);
            GetSurfaceElement(ROUTING)                      ->DefButton(X32_BOARD_MAIN, 0x20);
            GetSurfaceElement(SETUP)                        ->DefButton(X32_BOARD_MAIN, 0x21);
            GetSurfaceElement(LIBRARY)                      ->DefButton(X32_BOARD_MAIN, 0x22);
            GetSurfaceElement(EFFECTS)                      ->DefButton(X32_BOARD_MAIN, 0x23);
            GetSurfaceElement(MUTE_GRP)                     ->DefButton(X32_BOARD_MAIN, 0x24);
            GetSurfaceElement(UTILITY)                      ->DefButton(X32_BOARD_MAIN, 0x25);

            GetSurfaceElement(UP)                           ->DefButton(X32_BOARD_MAIN, 0x26)->DefNoLed();
            GetSurfaceElement(DOWN)                         ->DefButton(X32_BOARD_MAIN, 0x27)->DefNoLed();
            GetSurfaceElement(LEFT)                         ->DefButton(X32_BOARD_MAIN, 0x28)->DefNoLed();
            GetSurfaceElement(RIGHT)                        ->DefButton(X32_BOARD_MAIN, 0x29)->DefNoLed();

            GetSurfaceElement(EQ_HCUT_LED)                  ->DefLed(X32_BOARD_MAIN, 0x18);
            GetSurfaceElement(EQ_HSHV_LED)                  ->DefLed(X32_BOARD_MAIN, 0x19);
            GetSurfaceElement(EQ_VEQ_LED)                   ->DefLed(X32_BOARD_MAIN, 0x1A);
            GetSurfaceElement(EQ_PEQ_LED)                   ->DefLed(X32_BOARD_MAIN, 0x1B);
            GetSurfaceElement(EQ_LSHV_LED)                  ->DefLed(X32_BOARD_MAIN, 0x1C);
            GetSurfaceElement(EQ_LCUT_LED)                  ->DefLed(X32_BOARD_MAIN, 0x1D);

            GetSurfaceElement(USB_ACCESS)                   ->DefLed(X32_BOARD_MAIN, 0x26);

            GetSurfaceElement(GAIN_ENCODER)                 ->DefEncoder(X32_BOARD_MAIN, 0x00, 0x2A);
            GetSurfaceElement(LOW_CUT_FREQ_ENCODER)         ->DefEncoder(X32_BOARD_MAIN, 0x01, 0x2B);
            GetSurfaceElement(GATE_THRESHOLD_ENCODER)       ->DefEncoder(X32_BOARD_MAIN, 0x02, 0x2C);
            GetSurfaceElement(DYNAMICS_THRESHOLD_ENCODER)   ->DefEncoder(X32_BOARD_MAIN, 0x03, 0x2D);
            GetSurfaceElement(EQ_Q_ENCODER)                 ->DefEncoder(X32_BOARD_MAIN, 0x04, 0x2E);
            GetSurfaceElement(EQ_FREQ_ENCODER)              ->DefEncoder(X32_BOARD_MAIN, 0x05, 0x2F);
            GetSurfaceElement(EQ_GAIN_ENCODER)              ->DefEncoder(X32_BOARD_MAIN, 0x06, 0x30);
            GetSurfaceElement(MAIN_BUS_LEVEL_ENCODER)       ->DefEncoder(X32_BOARD_MAIN, 0x07, 0x31);
            GetSurfaceElement(PAN_BAL_ENCODER)              ->DefEncoder(X32_BOARD_MAIN, 0x08, 0x32);

            GetSurfaceElement(DISPLAY_ENCODER_1)            ->DefEncoder(X32_BOARD_MAIN, 0x09);
            GetSurfaceElement(DISPLAY_ENCODER_2)            ->DefEncoder(X32_BOARD_MAIN, 0x0A);
            GetSurfaceElement(DISPLAY_ENCODER_3)            ->DefEncoder(X32_BOARD_MAIN, 0x0B);
            GetSurfaceElement(DISPLAY_ENCODER_4)            ->DefEncoder(X32_BOARD_MAIN, 0x0C);
            GetSurfaceElement(DISPLAY_ENCODER_5)            ->DefEncoder(X32_BOARD_MAIN, 0x0D);
            GetSurfaceElement(DISPLAY_ENCODER_6)            ->DefEncoder(X32_BOARD_MAIN, 0x0E);

            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_1)     ->DefButton(X32_BOARD_MAIN, 0x18);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_2)     ->DefButton(X32_BOARD_MAIN, 0x19);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_3)     ->DefButton(X32_BOARD_MAIN, 0x1A);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_4)     ->DefButton(X32_BOARD_MAIN, 0x1B);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_5)     ->DefButton(X32_BOARD_MAIN, 0x1C);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_6)     ->DefButton(X32_BOARD_MAIN, 0x1D);


            // Board L

            GetSurfaceElement(CH1_8)                        ->DefButton(X32_BOARD_L, 0x00);
            GetSurfaceElement(CH9_16)                       ->DefButton(X32_BOARD_L, 0x01);
            GetSurfaceElement(CH17_24)                      ->DefButton(X32_BOARD_L, 0x02);
            GetSurfaceElement(CH25_32)                      ->DefButton(X32_BOARD_L, 0x03);
            GetSurfaceElement(AUX_USB)                      ->DefButton(X32_BOARD_L, 0x04);
            GetSurfaceElement(FX_RET)                       ->DefButton(X32_BOARD_L, 0x05);
            GetSurfaceElement(BUS1_8_MASTER)                ->DefButton(X32_BOARD_L, 0x06);
            GetSurfaceElement(BUS9_16_MASTER)               ->DefButton(X32_BOARD_L, 0x07);

            // Board R

            GetSurfaceElement(DAW_REMOTE)                   ->DefButton(X32_BOARD_R, 0x00);
            GetSurfaceElement(SEND_ON_FADER)                ->DefButton(X32_BOARD_R, 0x01);

            GetSurfaceElement(DCA)                          ->DefButton(X32_BOARD_R, 0x02);
            GetSurfaceElement(BUS1_8)                       ->DefButton(X32_BOARD_R, 0x03);
            GetSurfaceElement(BUS9_16)                      ->DefButton(X32_BOARD_R, 0x04);
            GetSurfaceElement(MATRIX_MAIN)                  ->DefButton(X32_BOARD_R, 0x05);
            GetSurfaceElement(CLEAR_SOLO)                   ->DefButton(X32_BOARD_R, 0x06);

            GetSurfaceElement(SCENES_UNDO)                  ->DefButton(X32_BOARD_R, 0x07);
            GetSurfaceElement(SCENES_GO)                    ->DefButton(X32_BOARD_R, 0x08);
            GetSurfaceElement(SCENES_PREV)                  ->DefButton(X32_BOARD_R, 0x09);
            GetSurfaceElement(SCENES_NEXT)                  ->DefButton(X32_BOARD_R, 0x0A);
            GetSurfaceElement(VIEW_SCENES)                  ->DefButton(X32_BOARD_R, 0x0B);

            GetSurfaceElement(ASSIGN_1)                     ->DefButton(X32_BOARD_R, 0x0C);
            GetSurfaceElement(ASSIGN_2)                     ->DefButton(X32_BOARD_R, 0x0D);
            GetSurfaceElement(ASSIGN_3)                     ->DefButton(X32_BOARD_R, 0x0E);
            GetSurfaceElement(ASSIGN_4)                     ->DefButton(X32_BOARD_R, 0x0F);
            GetSurfaceElement(ASSIGN_5)                     ->DefButton(X32_BOARD_R, 0x10);
            GetSurfaceElement(ASSIGN_6)                     ->DefButton(X32_BOARD_R, 0x11);
            GetSurfaceElement(ASSIGN_7)                     ->DefButton(X32_BOARD_R, 0x12);
            GetSurfaceElement(ASSIGN_8)                     ->DefButton(X32_BOARD_R, 0x13);
            GetSurfaceElement(VIEW_ASSIGN)                  ->DefButton(X32_BOARD_R, 0x14);

            GetSurfaceElement(MUTE_GROUP_1)                 ->DefButton(X32_BOARD_R, 0x15);
            GetSurfaceElement(MUTE_GROUP_2)                 ->DefButton(X32_BOARD_R, 0x16);
            GetSurfaceElement(MUTE_GROUP_3)                 ->DefButton(X32_BOARD_R, 0x17);
            GetSurfaceElement(MUTE_GROUP_4)                 ->DefButton(X32_BOARD_R, 0x18);
            GetSurfaceElement(MUTE_GROUP_5)                 ->DefButton(X32_BOARD_R, 0x19);
            GetSurfaceElement(MUTE_GROUP_6)                 ->DefButton(X32_BOARD_R, 0x1A);

            GetSurfaceElement(BOARD_R_SELECT_MAIN)          ->DefButton(X32_BOARD_R, 0x28);
            GetSurfaceElement(BOARD_R_SOLO_MAIN)            ->DefButton(X32_BOARD_R, 0x38);
            GetSurfaceElement(BOARD_R_LCD_MAIN)             ->DefLcd(X32_BOARD_R, 0x08);
            GetSurfaceElement(BOARD_R_MUTE_MAIN)            ->DefButton(X32_BOARD_R, 0x48);
            GetSurfaceElement(BOARD_R_FADER_MAIN)           ->DefFader(X32_BOARD_R, 0x08);

        }
        else if (IsModelX32Producer())
        {
            // ########  ########   #######  ########  ##     ##  ######  ######## ########  
            // ##     ## ##     ## ##     ## ##     ## ##     ## ##    ## ##       ##     ## 
            // ##     ## ##     ## ##     ## ##     ## ##     ## ##       ##       ##     ## 
            // ########  ########  ##     ## ##     ## ##     ## ##       ######   ########  
            // ##        ##   ##   ##     ## ##     ## ##     ## ##       ##       ##   ##   
            // ##        ##    ##  ##     ## ##     ## ##     ## ##    ## ##       ##    ##  
            // ##        ##     ##  #######  ########   #######   ######  ######## ##     ## 


            // Board Main - upper LCD-area buttons
            // Producer has dedicated 48V / polarity / low-cut keys where
            // Compact places VIEW_USB, so the preamp/gate/comp/EQ block is
            // shifted -1 vs Compact; VIEW_USB relocates to 0x13.
            GetSurfaceElement(TALK_A)                       ->DefButton(X32_BOARD_MAIN, 0x00);
            GetSurfaceElement(TALK_B)                       ->DefButton(X32_BOARD_MAIN, 0x01);
            GetSurfaceElement(MONITOR_DIM)                  ->DefButton(X32_BOARD_MAIN, 0x02);
            GetSurfaceElement(VIEW_MONITOR)                 ->DefButton(X32_BOARD_MAIN, 0x03);

            GetSurfaceElement(PHANTOM_48V)                  ->DefButton(X32_BOARD_MAIN, 0x04);
            GetSurfaceElement(PHASE_INVERT)                 ->DefButton(X32_BOARD_MAIN, 0x05);
            GetSurfaceElement(LOW_CUT)                      ->DefButton(X32_BOARD_MAIN, 0x06);
            GetSurfaceElement(VIEW_CONFIG)                  ->DefButton(X32_BOARD_MAIN, 0x07);

            GetSurfaceElement(GATE)                         ->DefButton(X32_BOARD_MAIN, 0x08);
            GetSurfaceElement(VIEW_GATE)                    ->DefButton(X32_BOARD_MAIN, 0x09);

            GetSurfaceElement(COMP_EXP)                     ->DefButton(X32_BOARD_MAIN, 0x0A);
            GetSurfaceElement(VIEW_DYNAMICS)                ->DefButton(X32_BOARD_MAIN, 0x0B);

            GetSurfaceElement(EQ)                           ->DefButton(X32_BOARD_MAIN, 0x0C);
            GetSurfaceElement(EQ_MODE)                      ->DefButton(X32_BOARD_MAIN, 0x0D);
            GetSurfaceElement(EQ_HIGH)                      ->DefButton(X32_BOARD_MAIN, 0x0E);
            GetSurfaceElement(EQ_HIGH_MID)                  ->DefButton(X32_BOARD_MAIN, 0x0F);
            GetSurfaceElement(EQ_LOW_MID)                   ->DefButton(X32_BOARD_MAIN, 0x10);
            GetSurfaceElement(EQ_LOW)                       ->DefButton(X32_BOARD_MAIN, 0x11);
            GetSurfaceElement(VIEW_EQ)                      ->DefButton(X32_BOARD_MAIN, 0x12);

            GetSurfaceElement(VIEW_USB)                     ->DefButton(X32_BOARD_MAIN, 0x13);

            GetSurfaceElement(VIEW_MIX_BUS_SENDS)           ->DefButton(X32_BOARD_MAIN, 0x14);
            GetSurfaceElement(MONO_BUS)                     ->DefButton(X32_BOARD_MAIN, 0x15);
            GetSurfaceElement(MAIN_LR_BUS)                  ->DefButton(X32_BOARD_MAIN, 0x16);
            GetSurfaceElement(VIEW_MAIN)                    ->DefButton(X32_BOARD_MAIN, 0x17);

            // Producer has a dedicated ASSIGN_1..8 bank where Compact has
            // the display-encoder pushes; ASSIGN view sits just after it.
            GetSurfaceElement(ASSIGN_1)                     ->DefButton(X32_BOARD_MAIN, 0x18);
            GetSurfaceElement(ASSIGN_2)                     ->DefButton(X32_BOARD_MAIN, 0x19);
            GetSurfaceElement(ASSIGN_3)                     ->DefButton(X32_BOARD_MAIN, 0x1A);
            GetSurfaceElement(ASSIGN_4)                     ->DefButton(X32_BOARD_MAIN, 0x1B);
            GetSurfaceElement(ASSIGN_5)                     ->DefButton(X32_BOARD_MAIN, 0x1C);
            GetSurfaceElement(ASSIGN_6)                     ->DefButton(X32_BOARD_MAIN, 0x1D);
            GetSurfaceElement(ASSIGN_7)                     ->DefButton(X32_BOARD_MAIN, 0x1E);
            GetSurfaceElement(ASSIGN_8)                     ->DefButton(X32_BOARD_MAIN, 0x1F);
            GetSurfaceElement(VIEW_ASSIGN)                  ->DefButton(X32_BOARD_MAIN, 0x20);

            // Screen-surround buttons. Producer also adds a MONITOR and a
            // SCENES button here that Compact doesn't have.
            GetSurfaceElement(HOME)                         ->DefButton(X32_BOARD_MAIN, 0x21);
            GetSurfaceElement(METERS)                       ->DefButton(X32_BOARD_MAIN, 0x22);
            GetSurfaceElement(ROUTING)                      ->DefButton(X32_BOARD_MAIN, 0x23);
            GetSurfaceElement(LIBRARY)                      ->DefButton(X32_BOARD_MAIN, 0x24);
            GetSurfaceElement(EFFECTS)                      ->DefButton(X32_BOARD_MAIN, 0x25);
            GetSurfaceElement(SETUP)                        ->DefButton(X32_BOARD_MAIN, 0x26);
            // 0x27 MONITOR screen-area button: no dedicated enum yet; skipped
            GetSurfaceElement(VIEW_SCENES)                  ->DefButton(X32_BOARD_MAIN, 0x28);
            GetSurfaceElement(MUTE_GRP)                     ->DefButton(X32_BOARD_MAIN, 0x29);
            GetSurfaceElement(UTILITY)                      ->DefButton(X32_BOARD_MAIN, 0x2A);

            // Arrow order on Producer is UP / LEFT / RIGHT / DOWN
            GetSurfaceElement(UP)                           ->DefButton(X32_BOARD_MAIN, 0x31)->DefNoLed();
            GetSurfaceElement(LEFT)                         ->DefButton(X32_BOARD_MAIN, 0x32)->DefNoLed();
            GetSurfaceElement(RIGHT)                        ->DefButton(X32_BOARD_MAIN, 0x33)->DefNoLed();
            GetSurfaceElement(DOWN)                         ->DefButton(X32_BOARD_MAIN, 0x34)->DefNoLed();

            // EQ shape LEDs share the Compact layout
            GetSurfaceElement(EQ_HCUT_LED)                  ->DefLed(X32_BOARD_MAIN, 0x18);
            GetSurfaceElement(EQ_HSHV_LED)                  ->DefLed(X32_BOARD_MAIN, 0x19);
            GetSurfaceElement(EQ_VEQ_LED)                   ->DefLed(X32_BOARD_MAIN, 0x1A);
            GetSurfaceElement(EQ_PEQ_LED)                   ->DefLed(X32_BOARD_MAIN, 0x1B);
            GetSurfaceElement(EQ_LSHV_LED)                  ->DefLed(X32_BOARD_MAIN, 0x1C);
            GetSurfaceElement(EQ_LCUT_LED)                  ->DefLed(X32_BOARD_MAIN, 0x1D);

            GetSurfaceElement(USB_ACCESS)                   ->DefLed(X32_BOARD_MAIN, 0x26);

            // Upper-strip encoders match Compact 1:1
            GetSurfaceElement(GAIN_ENCODER)                 ->DefEncoder(X32_BOARD_MAIN, 0x00, 0x2A);
            GetSurfaceElement(LOW_CUT_FREQ_ENCODER)         ->DefEncoder(X32_BOARD_MAIN, 0x01, 0x2B);
            GetSurfaceElement(GATE_THRESHOLD_ENCODER)       ->DefEncoder(X32_BOARD_MAIN, 0x02, 0x2C);
            GetSurfaceElement(DYNAMICS_THRESHOLD_ENCODER)   ->DefEncoder(X32_BOARD_MAIN, 0x03, 0x2D);
            GetSurfaceElement(EQ_Q_ENCODER)                 ->DefEncoder(X32_BOARD_MAIN, 0x04, 0x2E);
            GetSurfaceElement(EQ_FREQ_ENCODER)              ->DefEncoder(X32_BOARD_MAIN, 0x05, 0x2F);
            GetSurfaceElement(EQ_GAIN_ENCODER)              ->DefEncoder(X32_BOARD_MAIN, 0x06, 0x30);
            GetSurfaceElement(MAIN_BUS_LEVEL_ENCODER)       ->DefEncoder(X32_BOARD_MAIN, 0x07, 0x31);
            GetSurfaceElement(PAN_BAL_ENCODER)              ->DefEncoder(X32_BOARD_MAIN, 0x08, 0x32);

            // Display push-encoders sit right of the screen
            GetSurfaceElement(DISPLAY_ENCODER_1)            ->DefEncoder(X32_BOARD_MAIN, 0x09);
            GetSurfaceElement(DISPLAY_ENCODER_2)            ->DefEncoder(X32_BOARD_MAIN, 0x0A);
            GetSurfaceElement(DISPLAY_ENCODER_3)            ->DefEncoder(X32_BOARD_MAIN, 0x0B);
            GetSurfaceElement(DISPLAY_ENCODER_4)            ->DefEncoder(X32_BOARD_MAIN, 0x0C);
            GetSurfaceElement(DISPLAY_ENCODER_5)            ->DefEncoder(X32_BOARD_MAIN, 0x0D);
            GetSurfaceElement(DISPLAY_ENCODER_6)            ->DefEncoder(X32_BOARD_MAIN, 0x0E);

            // The push codes are 0x2B..0x30 on Producer
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_1)     ->DefButton(X32_BOARD_MAIN, 0x2B);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_2)     ->DefButton(X32_BOARD_MAIN, 0x2C);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_3)     ->DefButton(X32_BOARD_MAIN, 0x2D);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_4)     ->DefButton(X32_BOARD_MAIN, 0x2E);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_5)     ->DefButton(X32_BOARD_MAIN, 0x2F);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_6)     ->DefButton(X32_BOARD_MAIN, 0x30);


            // Board L - bank-select row matches Compact byte-for-byte
            GetSurfaceElement(CH1_8)                        ->DefButton(X32_BOARD_L, 0x00);
            GetSurfaceElement(CH9_16)                       ->DefButton(X32_BOARD_L, 0x01);
            GetSurfaceElement(CH17_24)                      ->DefButton(X32_BOARD_L, 0x02);
            GetSurfaceElement(CH25_32)                      ->DefButton(X32_BOARD_L, 0x03);
            GetSurfaceElement(AUX_USB)                      ->DefButton(X32_BOARD_L, 0x04);
            GetSurfaceElement(FX_RET)                       ->DefButton(X32_BOARD_L, 0x05);
            GetSurfaceElement(BUS1_8_MASTER)                ->DefButton(X32_BOARD_L, 0x06);
            GetSurfaceElement(BUS9_16_MASTER)               ->DefButton(X32_BOARD_L, 0x07);


            // Board R - middle bank-select row matches Compact. Producer
            // has no dedicated SCENES_PREV/NEXT/UNDO/GO buttons, no ASSIGN
            // bank on this board (assigns live on the main board), and no
            // mute-group buttons - so those entries are omitted vs Compact.
            GetSurfaceElement(DAW_REMOTE)                   ->DefButton(X32_BOARD_R, 0x00);
            GetSurfaceElement(SEND_ON_FADER)                ->DefButton(X32_BOARD_R, 0x01);

            GetSurfaceElement(DCA)                          ->DefButton(X32_BOARD_R, 0x02);
            GetSurfaceElement(BUS1_8)                       ->DefButton(X32_BOARD_R, 0x03);
            GetSurfaceElement(BUS9_16)                      ->DefButton(X32_BOARD_R, 0x04);
            GetSurfaceElement(MATRIX_MAIN)                  ->DefButton(X32_BOARD_R, 0x05);
            GetSurfaceElement(CLEAR_SOLO)                   ->DefButton(X32_BOARD_R, 0x06);

            GetSurfaceElement(BOARD_R_SELECT_MAIN)          ->DefButton(X32_BOARD_R, 0x28);
            GetSurfaceElement(BOARD_R_SOLO_MAIN)            ->DefButton(X32_BOARD_R, 0x38);
            GetSurfaceElement(BOARD_R_LCD_MAIN)             ->DefLcd(X32_BOARD_R, 0x08);
            GetSurfaceElement(BOARD_R_MUTE_MAIN)            ->DefButton(X32_BOARD_R, 0x48);
            GetSurfaceElement(BOARD_R_FADER_MAIN)           ->DefFader(X32_BOARD_R, 0x08);

        }
        else if (IsModelX32Rack())
        {
            // ########     ###     ######  ##     ## 
            // ##     ##   ## ##   ##    ## ##    ##  
            // ##     ##  ##   ##  ##       ##   ##   
            // ########  ##     ## ##       #####     
            // ##   ##   ######### ##       ##   ##   
            // ##    ##  ##     ## ##    ## ##    ##  
            // ##     ## ##     ##  ######  ##     ## 

            GetSurfaceElement(VIEW_USB)                     ->DefButton(X32_BOARD_EXTRA, 0x00);
            GetSurfaceElement(CHANNEL_SOLO)                 ->DefButton(X32_BOARD_EXTRA, 0x01);
            GetSurfaceElement(CHANNEL_MUTE)                 ->DefButton(X32_BOARD_EXTRA, 0x02);
            GetSurfaceElement(TALK_A)                       ->DefButton(X32_BOARD_EXTRA, 0x03);
            GetSurfaceElement(CLEAR_SOLO)                   ->DefButton(X32_BOARD_EXTRA, 0x04);
            GetSurfaceElement(CHANNEL_ENCODER_BUTTON)       ->DefButton(X32_BOARD_EXTRA, 0x05)->DefNoLed();

            GetSurfaceElement(VIEW_USB_RED)                 ->DefLed(X32_BOARD_EXTRA, 0x0005);

            GetSurfaceElement(HOME)                         ->DefButton(X32_BOARD_EXTRA, 0x06);
            GetSurfaceElement(METERS)                       ->DefButton(X32_BOARD_EXTRA, 0x07);
            GetSurfaceElement(ROUTING)                      ->DefButton(X32_BOARD_EXTRA, 0x08);
            GetSurfaceElement(LIBRARY)                      ->DefButton(X32_BOARD_EXTRA, 0x09);
            GetSurfaceElement(EFFECTS)                      ->DefButton(X32_BOARD_EXTRA, 0x0A);
            GetSurfaceElement(SETUP)                        ->DefButton(X32_BOARD_EXTRA, 0x0B);
            GetSurfaceElement(VIEW_MONITOR)                 ->DefButton(X32_BOARD_EXTRA, 0x0C);
            GetSurfaceElement(VIEW_SCENES)                  ->DefButton(X32_BOARD_EXTRA, 0x0D);
            GetSurfaceElement(MUTE_GRP)                     ->DefButton(X32_BOARD_EXTRA, 0x0E);
            GetSurfaceElement(UTILITY)                      ->DefButton(X32_BOARD_EXTRA, 0x0F);

            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_1)     ->DefButton(X32_BOARD_EXTRA, 0x10);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_2)     ->DefButton(X32_BOARD_EXTRA, 0x11);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_3)     ->DefButton(X32_BOARD_EXTRA, 0x12);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_4)     ->DefButton(X32_BOARD_EXTRA, 0x13);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_5)     ->DefButton(X32_BOARD_EXTRA, 0x14);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_6)     ->DefButton(X32_BOARD_EXTRA, 0x15);

            GetSurfaceElement(LED_IN)                       ->DefLed(X32_BOARD_EXTRA, 0x0010);
            GetSurfaceElement(LED_AUX_FX)                   ->DefLed(X32_BOARD_EXTRA, 0x0011);
            GetSurfaceElement(LED_BUS)                      ->DefLed(X32_BOARD_EXTRA, 0x0012);
            GetSurfaceElement(LED_DCA)                      ->DefLed(X32_BOARD_EXTRA, 0x0013);
            GetSurfaceElement(LED_MAIN)                     ->DefLed(X32_BOARD_EXTRA, 0x0014);
            GetSurfaceElement(LED_MATRIX)                   ->DefLed(X32_BOARD_EXTRA, 0x0015);

            GetSurfaceElement(CHANNEL_LEVEL)                ->DefEncoder(X32_BOARD_EXTRA, 0x00, 0x16);
            GetSurfaceElement(MAIN_LEVEL)                   ->DefEncoder(X32_BOARD_EXTRA, 0x01, 0x17);
            GetSurfaceElement(CHANNEL_ENCODER)              ->DefEncoder(X32_BOARD_EXTRA, 0x02)->DefNoLed();

            GetSurfaceElement(DISPLAY_ENCODER_1)            ->DefEncoder(X32_BOARD_EXTRA, 0x03, 0x10);
            GetSurfaceElement(DISPLAY_ENCODER_2)            ->DefEncoder(X32_BOARD_EXTRA, 0x04, 0x11);
            GetSurfaceElement(DISPLAY_ENCODER_3)            ->DefEncoder(X32_BOARD_EXTRA, 0x05, 0x12);
            GetSurfaceElement(DISPLAY_ENCODER_4)            ->DefEncoder(X32_BOARD_EXTRA, 0x06, 0x13);
            GetSurfaceElement(DISPLAY_ENCODER_5)            ->DefEncoder(X32_BOARD_EXTRA, 0x07, 0x14);
            GetSurfaceElement(DISPLAY_ENCODER_6)            ->DefEncoder(X32_BOARD_EXTRA, 0x08, 0x15);

            GetSurfaceElement(UP)                           ->DefButton(X32_BOARD_EXTRA, 0x16)->DefNoLed();
            GetSurfaceElement(LEFT)                         ->DefButton(X32_BOARD_EXTRA, 0x17)->DefNoLed();
            GetSurfaceElement(RIGHT)                        ->DefButton(X32_BOARD_EXTRA, 0x18)->DefNoLed();
            GetSurfaceElement(DOWN)                         ->DefButton(X32_BOARD_EXTRA, 0x19)->DefNoLed();
        }
        else if (IsModelX32Core())
        {
            //  ######   #######  ########  ######## 
            // ##    ## ##     ## ##     ## ##       
            // ##       ##     ## ##     ## ##       
            // ##       ##     ## ########  ######   
            // ##       ##     ## ##   ##   ##       
            // ##    ## ##     ## ##    ##  ##       
            //  ######   #######  ##     ## ######## 

            GetSurfaceElement(CORE_LCD)                     ->DefLcd(X32_BOARD_EXTRA, 0x00);

            GetSurfaceElement(SCENE_SETUP)                  ->DefButton(X32_BOARD_EXTRA, 0x00);
            GetSurfaceElement(TALK_A)                       ->DefButton(X32_BOARD_EXTRA, 0x01);
            GetSurfaceElement(ASSIGN_3)                     ->DefButton(X32_BOARD_EXTRA, 0x02);
            GetSurfaceElement(ASSIGN_4)                     ->DefButton(X32_BOARD_EXTRA, 0x03);
            GetSurfaceElement(ASSIGN_5)                     ->DefButton(X32_BOARD_EXTRA, 0x04);
            GetSurfaceElement(ASSIGN_6)                     ->DefButton(X32_BOARD_EXTRA, 0x05);
            GetSurfaceElement(CHANNEL_ENCODER_BUTTON)       ->DefButton(X32_BOARD_EXTRA, 0x06);

            GetSurfaceElement(ASSIGN_ENCODER_1)             ->DefEncoder(X32_BOARD_EXTRA, 0x00);
            GetSurfaceElement(ASSIGN_ENCODER_2)             ->DefEncoder(X32_BOARD_EXTRA, 0x01);
            GetSurfaceElement(CHANNEL_ENCODER)              ->DefEncoder(X32_BOARD_EXTRA, 0x02);

            GetSurfaceElement(SCENE_SETUP_RED)              ->DefLed(X32_BOARD_EXTRA, 0x06);
            GetSurfaceElement(LED_IN)                       ->DefLed(X32_BOARD_EXTRA, 0x07);
            GetSurfaceElement(LED_AUX_FX)                   ->DefLed(X32_BOARD_EXTRA, 0x08);
            GetSurfaceElement(LED_BUS)                      ->DefLed(X32_BOARD_EXTRA, 0x09);
            GetSurfaceElement(LED_MATRIX)                   ->DefLed(X32_BOARD_EXTRA, 0x0A);
            GetSurfaceElement(LED_DCA)                      ->DefLed(X32_BOARD_EXTRA, 0x0B);

            GetSurfaceElement(LED_AES_A_GREEN)              ->DefLed(X32_BOARD_EXTRA, 0x0C);
            GetSurfaceElement(LED_AES_A_RED)                ->DefLed(X32_BOARD_EXTRA, 0x0D);
            GetSurfaceElement(LED_AES_B_GREEN)              ->DefLed(X32_BOARD_EXTRA, 0x0E);
            GetSurfaceElement(LED_AES_B_RED)                ->DefLed(X32_BOARD_EXTRA, 0x0F);
        }
        else if (IsModelM32())
        {
            // ##     ## ########    #####   
            // ###   ###        ## ##     ## 
            // #### ####        ##        ## 
            // ## ### ##  #######       ##   
            // ##     ##        ##   ##      
            // ##     ##        ## ##        
            // ##     ## ########  ######### 


            // Config / Preamp
            GetSurfaceElement(GAIN_ENCODER)                 ->DefEncoder(X32_BOARD_MAIN, 0x00, 0x2A);
            GetSurfaceElement(PHANTOM_48V)                  ->DefButton(X32_BOARD_MAIN, 0x01);
            GetSurfaceElement(PHASE_INVERT)                 ->DefButton(X32_BOARD_MAIN, 0x02);
            GetSurfaceElement(LOW_CUT_FREQ_ENCODER)         ->DefEncoder(X32_BOARD_MAIN, 0x01, 0x2B);
            GetSurfaceElement(LOW_CUT)                      ->DefButton(X32_BOARD_MAIN, 0x03);
            GetSurfaceElement(VIEW_CONFIG)                  ->DefButton(X32_BOARD_MAIN, 0x00);
            
            // Gate
            GetSurfaceElement(GATE_THRESHOLD_ENCODER)       ->DefEncoder(X32_BOARD_MAIN, 0x02, 0x2C);
            GetSurfaceElement(GATE)                         ->DefButton(X32_BOARD_MAIN, 0x06);
            GetSurfaceElement(VIEW_GATE)                    ->DefButton(X32_BOARD_MAIN, 0x04);

            // Dynamics
            GetSurfaceElement(DYNAMICS_THRESHOLD_ENCODER)   ->DefEncoder(X32_BOARD_MAIN, 0x03, 0x2D);
            GetSurfaceElement(COMP_EXP)                     ->DefButton(X32_BOARD_MAIN, 0x07);
            GetSurfaceElement(VIEW_DYNAMICS)                ->DefButton(X32_BOARD_MAIN, 0x05);

            // EQ
            GetSurfaceElement(EQ_HCUT_LED)                  ->DefLed(X32_BOARD_MAIN, 0x18);
            GetSurfaceElement(EQ_HSHV_LED)                  ->DefLed(X32_BOARD_MAIN, 0x19);
            GetSurfaceElement(EQ_VEQ_LED)                   ->DefLed(X32_BOARD_MAIN, 0x1A);
            GetSurfaceElement(EQ_PEQ_LED)                   ->DefLed(X32_BOARD_MAIN, 0x1B);
            GetSurfaceElement(EQ_LSHV_LED)                  ->DefLed(X32_BOARD_MAIN, 0x1C);
            GetSurfaceElement(EQ_LCUT_LED)                  ->DefLed(X32_BOARD_MAIN, 0x1D);
            GetSurfaceElement(EQ_MODE)                      ->DefButton(X32_BOARD_MAIN, 0x0E);
            GetSurfaceElement(EQ_Q_ENCODER)                 ->DefEncoder(X32_BOARD_MAIN, 0x04, 0x2E);
            GetSurfaceElement(EQ_FREQ_ENCODER)              ->DefEncoder(X32_BOARD_MAIN, 0x05, 0x2F);
            GetSurfaceElement(EQ_GAIN_ENCODER)              ->DefEncoder(X32_BOARD_MAIN, 0x06, 0x30);
            GetSurfaceElement(EQ_HIGH)                      ->DefButton(X32_BOARD_MAIN, 0x0F);
            GetSurfaceElement(EQ_HIGH_MID)                  ->DefButton(X32_BOARD_MAIN, 0x10);
            GetSurfaceElement(EQ_LOW_MID)                   ->DefButton(X32_BOARD_MAIN, 0x11);
            GetSurfaceElement(EQ_LOW)                       ->DefButton(X32_BOARD_MAIN, 0x12);
            GetSurfaceElement(EQ)                           ->DefButton(X32_BOARD_MAIN, 0x0D);
            GetSurfaceElement(VIEW_EQ)                      ->DefButton(X32_BOARD_MAIN, 0x13);

            // Bus Sends        
            GetSurfaceElement(BUS_SEND_ENCODER_1)           ->DefEncoder(X32_BOARD_MAIN, 0x07, 0x3A);
            GetSurfaceElement(BUS_SEND_ENCODER_2)           ->DefEncoder(X32_BOARD_MAIN, 0x08, 0x3A);
            GetSurfaceElement(BUS_SEND_ENCODER_3)           ->DefEncoder(X32_BOARD_MAIN, 0x09, 0x3C);
            GetSurfaceElement(BUS_SEND_ENCODER_4)           ->DefEncoder(X32_BOARD_MAIN, 0x0A, 0x3C);
            GetSurfaceElement(BUS_SEND_1_4)                 ->DefButton(X32_BOARD_MAIN, 0x10);
            GetSurfaceElement(BUS_SEND_5_8)                 ->DefButton(X32_BOARD_MAIN, 0x11);
            GetSurfaceElement(BUS_SEND_9_12)                ->DefButton(X32_BOARD_MAIN, 0x12);
            GetSurfaceElement(BUS_SEND_13_16)               ->DefButton(X32_BOARD_MAIN, 0x13);
            GetSurfaceElement(VIEW_MIX_BUS_SENDS)           ->DefButton(X32_BOARD_MAIN, 0x0F);

            // Recorder
            GetSurfaceElement(VIEW_USB)                     ->DefButton(X32_BOARD_MAIN, 0x31);
            GetSurfaceElement(USB_ACCESS)                   ->DefLed(X32_BOARD_MAIN, 0x21);

            // Main Bus
            GetSurfaceElement(MAIN_BUS_LEVEL_ENCODER)       ->DefEncoder(X32_BOARD_MAIN, 0x0B, 0x31); // BG-LED?
            GetSurfaceElement(MONO_BUS)                     ->DefButton(X32_BOARD_MAIN, 0x15);
            GetSurfaceElement(PAN_BAL_ENCODER)              ->DefEncoder(X32_BOARD_MAIN, 0x0C, 0x32); // BG-LED?
            GetSurfaceElement(MAIN_LR_BUS)                  ->DefButton(X32_BOARD_MAIN, 0x16);
            GetSurfaceElement(VIEW_MAIN)                    ->DefButton(X32_BOARD_MAIN, 0x14);

            // Display
            GetSurfaceElement(HOME)                         ->DefButton(X32_BOARD_MAIN, 0x22);
            GetSurfaceElement(METERS)                       ->DefButton(X32_BOARD_MAIN, 0x23);
            GetSurfaceElement(ROUTING)                      ->DefButton(X32_BOARD_MAIN, 0x24);
            GetSurfaceElement(SETUP)                        ->DefButton(X32_BOARD_MAIN, 0x25);
            GetSurfaceElement(LIBRARY)                      ->DefButton(X32_BOARD_MAIN, 0x26);
            GetSurfaceElement(EFFECTS)                      ->DefButton(X32_BOARD_MAIN, 0x27);
            GetSurfaceElement(MUTE_GRP)                     ->DefButton(X32_BOARD_MAIN, 0x28);
            GetSurfaceElement(UTILITY)                      ->DefButton(X32_BOARD_MAIN, 0x29);

            GetSurfaceElement(DISPLAY_ENCODER_1)            ->DefEncoder(X32_BOARD_MAIN, 0x0D);
            GetSurfaceElement(DISPLAY_ENCODER_2)            ->DefEncoder(X32_BOARD_MAIN, 0x0E);
            GetSurfaceElement(DISPLAY_ENCODER_3)            ->DefEncoder(X32_BOARD_MAIN, 0x0F);
            GetSurfaceElement(DISPLAY_ENCODER_4)            ->DefEncoder(X32_BOARD_MAIN, 0x10);
            GetSurfaceElement(DISPLAY_ENCODER_5)            ->DefEncoder(X32_BOARD_MAIN, 0x11);
            GetSurfaceElement(DISPLAY_ENCODER_6)            ->DefEncoder(X32_BOARD_MAIN, 0x12);

            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_1)     ->DefButton(X32_BOARD_MAIN, 0x17);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_2)     ->DefButton(X32_BOARD_MAIN, 0x18);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_3)     ->DefButton(X32_BOARD_MAIN, 0x19);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_4)     ->DefButton(X32_BOARD_MAIN, 0x1A);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_5)     ->DefButton(X32_BOARD_MAIN, 0x1B);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_6)     ->DefButton(X32_BOARD_MAIN, 0x1C);

            GetSurfaceElement(UP)                           ->DefButton(X32_BOARD_MAIN, 0x1D)->DefNoLed();
            GetSurfaceElement(LEFT)                         ->DefButton(X32_BOARD_MAIN, 0x1E)->DefNoLed();
            GetSurfaceElement(RIGHT)                        ->DefButton(X32_BOARD_MAIN, 0x1F)->DefNoLed();
            GetSurfaceElement(DOWN)                         ->DefButton(X32_BOARD_MAIN, 0x20)->DefNoLed();
        
            // Monitor
            GetSurfaceElement(MONITOR_MONO)                 ->DefButton(X32_BOARD_MAIN, 0x2B);
            GetSurfaceElement(MONITOR_DIM)                  ->DefButton(X32_BOARD_MAIN, 0x2C);
            GetSurfaceElement(VIEW_MONITOR)                 ->DefButton(X32_BOARD_MAIN, 0x2D);

            // Talkback
            GetSurfaceElement(TALK_A)                       ->DefButton(X32_BOARD_MAIN, 0x2E);
            GetSurfaceElement(TALK_B)                       ->DefButton(X32_BOARD_MAIN, 0x2F);
            GetSurfaceElement(VIEW_TALK)                    ->DefButton(X32_BOARD_MAIN, 0x30);

            // Board L
            GetSurfaceElement(DAW_REMOTE)                   ->DefButton(X32_BOARD_L, 0x00);

            GetSurfaceElement(CH1_16)                       ->DefButton(X32_BOARD_L, 0x01);
            GetSurfaceElement(CH17_32)                      ->DefButton(X32_BOARD_L, 0x02);
            GetSurfaceElement(AUX_USB_RX_RET)               ->DefButton(X32_BOARD_L, 0x03);
            GetSurfaceElement(BUS_MASTER)                   ->DefButton(X32_BOARD_L, 0x04);

            // Board R
            GetSurfaceElement(SEND_ON_FADER)                ->DefButton(X32_BOARD_R, 0x00);

            GetSurfaceElement(DCA)                          ->DefButton(X32_BOARD_R, 0x01);
            GetSurfaceElement(BUS1_8)                       ->DefButton(X32_BOARD_R, 0x02);
            GetSurfaceElement(BUS9_16)                      ->DefButton(X32_BOARD_R, 0x03);
            GetSurfaceElement(MATRIX_MAIN)                  ->DefButton(X32_BOARD_R, 0x04);

            GetSurfaceElement(BOARD_R_SELECT_MAIN)          ->DefButton(X32_BOARD_R, 0x28);
            GetSurfaceElement(CLEAR_SOLO)                   ->DefButton(X32_BOARD_R, 0x05);
            GetSurfaceElement(BOARD_R_SOLO_MAIN)            ->DefButton(X32_BOARD_R, 0x38);
            GetSurfaceElement(BOARD_R_LCD_MAIN)             ->DefLcd(X32_BOARD_R, 0x08);
            GetSurfaceElement(BOARD_R_MUTE_MAIN)            ->DefButton(X32_BOARD_R, 0x48);
            GetSurfaceElement(BOARD_R_FADER_MAIN)           ->DefFader(X32_BOARD_R, 0x08);

            // Board Extra
            GetSurfaceElement(SCENES_PREV)                  ->DefButton(X32_BOARD_EXTRA, 0x01);
            GetSurfaceElement(SCENES_NEXT)                  ->DefButton(X32_BOARD_EXTRA, 0x02);
            GetSurfaceElement(SCENES_UNDO)                  ->DefButton(X32_BOARD_EXTRA, 0x03);
            GetSurfaceElement(SCENES_GO)                    ->DefButton(X32_BOARD_EXTRA, 0x04);
            GetSurfaceElement(VIEW_SCENES)                  ->DefButton(X32_BOARD_EXTRA, 0x00);
            
            GetSurfaceElement(ASSIGN_ENCODER_1)             ->DefEncoder(X32_BOARD_EXTRA, 0x00);
            GetSurfaceElement(ASSIGN_ENCODER_2)             ->DefEncoder(X32_BOARD_EXTRA, 0x01);
            GetSurfaceElement(ASSIGN_ENCODER_3)             ->DefEncoder(X32_BOARD_EXTRA, 0x02);
            GetSurfaceElement(ASSIGN_ENCODER_4)             ->DefEncoder(X32_BOARD_EXTRA, 0x03);
            GetSurfaceElement(ASSIGN_LCD_1)                 ->DefLcd(X32_BOARD_EXTRA, 0);
            GetSurfaceElement(ASSIGN_LCD_2)                 ->DefLcd(X32_BOARD_EXTRA, 1);
            GetSurfaceElement(ASSIGN_LCD_3)                 ->DefLcd(X32_BOARD_EXTRA, 2);
            GetSurfaceElement(ASSIGN_LCD_4)                 ->DefLcd(X32_BOARD_EXTRA, 3);
            GetSurfaceElement(ASSIGN_5)                     ->DefButton(X32_BOARD_EXTRA, 0x06);
            GetSurfaceElement(ASSIGN_6)                     ->DefButton(X32_BOARD_EXTRA, 0x07);
            GetSurfaceElement(ASSIGN_7)                     ->DefButton(X32_BOARD_EXTRA, 0x08);
            GetSurfaceElement(ASSIGN_8)                     ->DefButton(X32_BOARD_EXTRA, 0x09);
            GetSurfaceElement(ASSIGN_9)                     ->DefButton(X32_BOARD_EXTRA, 0x0A);
            GetSurfaceElement(ASSIGN_10)                    ->DefButton(X32_BOARD_EXTRA, 0x0B);
            GetSurfaceElement(ASSIGN_11)                    ->DefButton(X32_BOARD_EXTRA, 0x0C);
            GetSurfaceElement(ASSIGN_12)                    ->DefButton(X32_BOARD_EXTRA, 0x0D);
            GetSurfaceElement(ASSIGN_A)                     ->DefButton(X32_BOARD_EXTRA, 0x0E);
            GetSurfaceElement(ASSIGN_B)                     ->DefButton(X32_BOARD_EXTRA, 0x0F);
            GetSurfaceElement(ASSIGN_C)                     ->DefButton(X32_BOARD_EXTRA, 0x10);
            GetSurfaceElement(VIEW_ASSIGN)                  ->DefButton(X32_BOARD_EXTRA, 0x05);

            // Mute Groups
            GetSurfaceElement(MUTE_GROUP_1)                 ->DefButton(X32_BOARD_EXTRA, 0x11);
            GetSurfaceElement(MUTE_GROUP_2)                 ->DefButton(X32_BOARD_EXTRA, 0x12);
            GetSurfaceElement(MUTE_GROUP_3)                 ->DefButton(X32_BOARD_EXTRA, 0x13);
            GetSurfaceElement(MUTE_GROUP_4)                 ->DefButton(X32_BOARD_EXTRA, 0x14);
            GetSurfaceElement(MUTE_GROUP_5)                 ->DefButton(X32_BOARD_EXTRA, 0x15);
            GetSurfaceElement(MUTE_GROUP_6)                 ->DefButton(X32_BOARD_EXTRA, 0x16);
        }
        else if (IsModelM32R())
        {
            // ##     ## ########    #####   ########  
            // ###   ###        ## ##     ## ##     ## 
            // #### ####        ##        ## ##     ## 
            // ## ### ##  #######       ##   ########  
            // ##     ##        ##   ##      ##   ##   
            // ##     ##        ## ##        ##    ##  
            // ##     ## ########  ######### ##     ## 

            // Talkback
            GetSurfaceElement(TALK_A)                       ->DefButton(X32_BOARD_MAIN, 0x00);
            GetSurfaceElement(TALK_B)                       ->DefButton(X32_BOARD_MAIN, 0x01);
            GetSurfaceElement(MONITOR_DIM)                  ->DefButton(X32_BOARD_MAIN, 0x02);
            GetSurfaceElement(VIEW_MONITOR)                 ->DefButton(X32_BOARD_MAIN, 0x03);

            // Rec
            GetSurfaceElement(VIEW_USB)                     ->DefButton(X32_BOARD_MAIN, 0x04);
            GetSurfaceElement(USB_ACCESS)                   ->DefLed(X32_BOARD_MAIN, 0x26); // ?

            // Config/Preamp
            GetSurfaceElement(PHANTOM_48V)                  ->DefButton(X32_BOARD_MAIN, 0x05);
            GetSurfaceElement(PHASE_INVERT)                 ->DefButton(X32_BOARD_MAIN, 0x06);
            GetSurfaceElement(LOW_CUT)                      ->DefButton(X32_BOARD_MAIN, 0x07);
            GetSurfaceElement(VIEW_CONFIG)                  ->DefButton(X32_BOARD_MAIN, 0x08);
            GetSurfaceElement(GAIN_ENCODER)                 ->DefEncoder(X32_BOARD_MAIN, 0x00, 0x2A);
            GetSurfaceElement(LOW_CUT_FREQ_ENCODER)         ->DefEncoder(X32_BOARD_MAIN, 0x01, 0x2B);

            // Gate
            GetSurfaceElement(GATE_THRESHOLD_ENCODER)       ->DefEncoder(X32_BOARD_MAIN, 0x02, 0x2C);
            GetSurfaceElement(GATE)                         ->DefButton(X32_BOARD_MAIN, 0x09);
            GetSurfaceElement(VIEW_GATE)                    ->DefButton(X32_BOARD_MAIN, 0x0A);

            // Dynamics
            GetSurfaceElement(DYNAMICS_THRESHOLD_ENCODER)   ->DefEncoder(X32_BOARD_MAIN, 0x03, 0x2D);
            GetSurfaceElement(COMP_EXP)                     ->DefButton(X32_BOARD_MAIN, 0x0B);
            GetSurfaceElement(VIEW_DYNAMICS)                ->DefButton(X32_BOARD_MAIN, 0x0C);

            // EQ
            GetSurfaceElement(EQ_HCUT_LED)                  ->DefLed(X32_BOARD_MAIN, 0x18); // ?
            GetSurfaceElement(EQ_HSHV_LED)                  ->DefLed(X32_BOARD_MAIN, 0x19); // ?
            GetSurfaceElement(EQ_VEQ_LED)                   ->DefLed(X32_BOARD_MAIN, 0x1A); // ?
            GetSurfaceElement(EQ_PEQ_LED)                   ->DefLed(X32_BOARD_MAIN, 0x1B); // ?
            GetSurfaceElement(EQ_LSHV_LED)                  ->DefLed(X32_BOARD_MAIN, 0x1C); // ?
            GetSurfaceElement(EQ_LCUT_LED)                  ->DefLed(X32_BOARD_MAIN, 0x1D); // ?
            GetSurfaceElement(EQ_MODE)                      ->DefButton(X32_BOARD_MAIN, 0x0D);
            GetSurfaceElement(EQ_Q_ENCODER)                 ->DefEncoder(X32_BOARD_MAIN, 0x04, 0x2E);
            GetSurfaceElement(EQ_FREQ_ENCODER)              ->DefEncoder(X32_BOARD_MAIN, 0x05, 0x2F);
            GetSurfaceElement(EQ_GAIN_ENCODER)              ->DefEncoder(X32_BOARD_MAIN, 0x06, 0x30);
            GetSurfaceElement(EQ_HIGH)                      ->DefButton(X32_BOARD_MAIN, 0x0F);
            GetSurfaceElement(EQ_HIGH_MID)                  ->DefButton(X32_BOARD_MAIN, 0x10);
            GetSurfaceElement(EQ_LOW_MID)                   ->DefButton(X32_BOARD_MAIN, 0x11);
            GetSurfaceElement(EQ_LOW)                       ->DefButton(X32_BOARD_MAIN, 0x12);
            GetSurfaceElement(EQ)                           ->DefButton(X32_BOARD_MAIN, 0x0E);
            GetSurfaceElement(VIEW_EQ)                      ->DefButton(X32_BOARD_MAIN, 0x13);

            // Bus send
            GetSurfaceElement(VIEW_MIX_BUS_SENDS)           ->DefButton(X32_BOARD_MAIN, 0x42);

            // Assign
            GetSurfaceElement(ASSIGN_1)                     ->DefButton(X32_BOARD_MAIN, 0x14);
            GetSurfaceElement(ASSIGN_2)                     ->DefButton(X32_BOARD_MAIN, 0x15);
            GetSurfaceElement(ASSIGN_3)                     ->DefButton(X32_BOARD_MAIN, 0x16);
            GetSurfaceElement(ASSIGN_4)                     ->DefButton(X32_BOARD_MAIN, 0x17);
            GetSurfaceElement(ASSIGN_5)                     ->DefButton(X32_BOARD_MAIN, 0x18);
            GetSurfaceElement(ASSIGN_6)                     ->DefButton(X32_BOARD_MAIN, 0x19);
            GetSurfaceElement(ASSIGN_7)                     ->DefButton(X32_BOARD_MAIN, 0x1A);
            GetSurfaceElement(ASSIGN_8)                     ->DefButton(X32_BOARD_MAIN, 0x1B);
            GetSurfaceElement(VIEW_ASSIGN)                  ->DefButton(X32_BOARD_MAIN, 0x1C);

            // Main Bus
            GetSurfaceElement(MAIN_BUS_LEVEL_ENCODER)       ->DefEncoder(X32_BOARD_MAIN, 0x07, 0x31); // M/C Level
            GetSurfaceElement(PAN_BAL_ENCODER)              ->DefEncoder(X32_BOARD_MAIN, 0x08, 0x32);
            GetSurfaceElement(MONO_BUS)                     ->DefButton(X32_BOARD_MAIN, 0x1D);
            GetSurfaceElement(MAIN_LR_BUS)                  ->DefButton(X32_BOARD_MAIN, 0x1E);
            GetSurfaceElement(VIEW_MAIN)                    ->DefButton(X32_BOARD_MAIN, 0x1F);

            // Fader Layer
            GetSurfaceElement(CH1_8)                        ->DefButton(X32_BOARD_MAIN, 0x20);
            GetSurfaceElement(CH9_16)                       ->DefButton(X32_BOARD_MAIN, 0x21);
            GetSurfaceElement(CH17_24)                      ->DefButton(X32_BOARD_MAIN, 0x22);
            GetSurfaceElement(CH25_32)                      ->DefButton(X32_BOARD_MAIN, 0x23);
            GetSurfaceElement(AUX_USB)                      ->DefButton(X32_BOARD_MAIN, 0x24);
            GetSurfaceElement(FX_RET)                       ->DefButton(X32_BOARD_MAIN, 0x25);
            GetSurfaceElement(BUS1_8_MASTER)                ->DefButton(X32_BOARD_MAIN, 0x26);
            GetSurfaceElement(BUS9_16_MASTER)               ->DefButton(X32_BOARD_MAIN, 0x27);
            
            GetSurfaceElement(DAW_REMOTE)                   ->DefButton(X32_BOARD_MAIN, 0x28);
            GetSurfaceElement(SEND_ON_FADER)                ->DefButton(X32_BOARD_MAIN, 0x29);

            GetSurfaceElement(DCA)                          ->DefButton(X32_BOARD_MAIN, 0x2A);
            GetSurfaceElement(BUS1_8)                       ->DefButton(X32_BOARD_MAIN, 0x2B);
            GetSurfaceElement(BUS9_16)                      ->DefButton(X32_BOARD_MAIN, 0x2C);
            GetSurfaceElement(MATRIX_MAIN)                  ->DefButton(X32_BOARD_MAIN, 0x2D);

            // Display
            GetSurfaceElement(HOME)                         ->DefButton(X32_BOARD_MAIN, 0x2E);
            GetSurfaceElement(METERS)                       ->DefButton(X32_BOARD_MAIN, 0x2F);
            GetSurfaceElement(ROUTING)                      ->DefButton(X32_BOARD_MAIN, 0x30);
            GetSurfaceElement(LIBRARY)                      ->DefButton(X32_BOARD_MAIN, 0x31);
            GetSurfaceElement(EFFECTS)                      ->DefButton(X32_BOARD_MAIN, 0x32);
            GetSurfaceElement(SETUP)                        ->DefButton(X32_BOARD_MAIN, 0x33);
            // 0x34 MONITOR screen-area button: no dedicated enum yet; skipped
            GetSurfaceElement(VIEW_SCENES)                  ->DefButton(X32_BOARD_MAIN, 0x35);
            GetSurfaceElement(MUTE_GRP)                     ->DefButton(X32_BOARD_MAIN, 0x36);
            GetSurfaceElement(UTILITY)                      ->DefButton(X32_BOARD_MAIN, 0x37);

            GetSurfaceElement(DISPLAY_ENCODER_1)            ->DefEncoder(X32_BOARD_MAIN, 0x09);
            GetSurfaceElement(DISPLAY_ENCODER_2)            ->DefEncoder(X32_BOARD_MAIN, 0x0A);
            GetSurfaceElement(DISPLAY_ENCODER_3)            ->DefEncoder(X32_BOARD_MAIN, 0x0B);
            GetSurfaceElement(DISPLAY_ENCODER_4)            ->DefEncoder(X32_BOARD_MAIN, 0x0C);
            GetSurfaceElement(DISPLAY_ENCODER_5)            ->DefEncoder(X32_BOARD_MAIN, 0x0D);
            GetSurfaceElement(DISPLAY_ENCODER_6)            ->DefEncoder(X32_BOARD_MAIN, 0x0E);

            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_1)     ->DefButton(X32_BOARD_MAIN, 0x38);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_2)     ->DefButton(X32_BOARD_MAIN, 0x39);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_3)     ->DefButton(X32_BOARD_MAIN, 0x3A);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_4)     ->DefButton(X32_BOARD_MAIN, 0x3B);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_5)     ->DefButton(X32_BOARD_MAIN, 0x3C);
            GetSurfaceElement(DISPLAY_ENCODER_BUTTON_6)     ->DefButton(X32_BOARD_MAIN, 0x3D);

            GetSurfaceElement(UP)                           ->DefButton(X32_BOARD_MAIN, 0x3E)->DefNoLed();
            GetSurfaceElement(DOWN)                         ->DefButton(X32_BOARD_MAIN, 0x41)->DefNoLed();
            GetSurfaceElement(LEFT)                         ->DefButton(X32_BOARD_MAIN, 0x3F)->DefNoLed();
            GetSurfaceElement(RIGHT)                        ->DefButton(X32_BOARD_MAIN, 0x40)->DefNoLed();

            // Main Fader
            GetSurfaceElement(BOARD_R_SELECT_MAIN)          ->DefButton(X32_BOARD_R, 0x28);
            GetSurfaceElement(CLEAR_SOLO)                   ->DefButton(X32_BOARD_R, 0x00);
            GetSurfaceElement(BOARD_R_SOLO_MAIN)            ->DefButton(X32_BOARD_R, 0x38);
            GetSurfaceElement(BOARD_R_LCD_MAIN)             ->DefLcd(X32_BOARD_R, 0x08);
            GetSurfaceElement(BOARD_R_MUTE_MAIN)            ->DefButton(X32_BOARD_R, 0x48);
            GetSurfaceElement(BOARD_R_FADER_MAIN)           ->DefFader(X32_BOARD_R, 0x08);
        }

        /*

        Define channelstrips as blocks, because they are similiar

        */

        if (IsModelX32FullOrCompactOrProducerOrM32OrM32R())
        {
            for (uint i = 0; i < 8; i++)
            {
                GetSurfaceElement((SurfaceElementId)(((int)BOARD_L_SELECT_1)+i))    ->DefButton(X32_BOARD_L, 0x20 + i);
                GetSurfaceElement((SurfaceElementId)(((int)BOARD_L_SOLO_1)+i))      ->DefButton(X32_BOARD_L, 0x30 + i);
                GetSurfaceElement((SurfaceElementId)(((int)BOARD_L_LCD_1)+i))       ->DefLcd(X32_BOARD_L, i);
                GetSurfaceElement((SurfaceElementId)(((int)BOARD_L_MUTE_1)+i))      ->DefButton(X32_BOARD_L, 0x40 + i);
                GetSurfaceElement((SurfaceElementId)(((int)BOARD_L_FADER_1)+i))     ->DefFader(X32_BOARD_L, i);
            
                if (IsModelX32FullOrM32())
                {
                    GetSurfaceElement((SurfaceElementId)(((int)BOARD_M_SELECT_1)+i))    ->DefButton(X32_BOARD_M, 0x20 + i);
                    GetSurfaceElement((SurfaceElementId)(((int)BOARD_M_SOLO_1)+i))      ->DefButton(X32_BOARD_M, 0x30 + i);
                    GetSurfaceElement((SurfaceElementId)(((int)BOARD_M_LCD_1)+i))       ->DefLcd(X32_BOARD_M, i);
                    GetSurfaceElement((SurfaceElementId)(((int)BOARD_M_MUTE_1)+i))      ->DefButton(X32_BOARD_M, 0x40 + i);
                    GetSurfaceElement((SurfaceElementId)(((int)BOARD_M_FADER_1)+i))     ->DefFader(X32_BOARD_M, i);
                }

                GetSurfaceElement((SurfaceElementId)(((int)BOARD_R_SELECT_1)+i))    ->DefButton(X32_BOARD_R, 0x20 + i);
                GetSurfaceElement((SurfaceElementId)(((int)BOARD_R_SOLO_1)+i))      ->DefButton(X32_BOARD_R, 0x30 + i);
                GetSurfaceElement((SurfaceElementId)(((int)BOARD_R_LCD_1)+i))       ->DefLcd(X32_BOARD_R, i);
                GetSurfaceElement((SurfaceElementId)(((int)BOARD_R_MUTE_1)+i))      ->DefButton(X32_BOARD_R, 0x40 + i);
                GetSurfaceElement((SurfaceElementId)(((int)BOARD_R_FADER_1)+i))     ->DefFader(X32_BOARD_R, i);
            }
        }

        //########################################
        //
        //  ##      ## #### ##    ##  ######   
        //  ##  ##  ##  ##  ###   ## ##    ##  
        //  ##  ##  ##  ##  ####  ## ##        
        //  ##  ##  ##  ##  ## ## ## ##   #### 
        //  ##  ##  ##  ##  ##  #### ##    ##  
        //  ##  ##  ##  ##  ##   ### ##    ##  
        //  ###  ###  #### ##    ##  ######   
        //
        //########################################

        if (IsModelAnyWing())
        {
            // PNLC
            GetSurfaceElement(SurfaceElementId::WING_CH1_12)             ->DefButton(OMC_BOARD_WING, 0x28);
            GetSurfaceElement(SurfaceElementId::HOME)                    ->DefButton(OMC_BOARD_WING_PNLC, 0x00);
            GetSurfaceElement(SurfaceElementId::EFFECTS)                 ->DefButton(OMC_BOARD_WING_PNLC, 0x01);
            GetSurfaceElement(SurfaceElementId::METERS)                  ->DefButton(OMC_BOARD_WING_PNLC, 0x02);
            GetSurfaceElement(SurfaceElementId::ROUTING)                 ->DefButton(OMC_BOARD_WING_PNLC, 0x03);
            GetSurfaceElement(SurfaceElementId::SETUP)                   ->DefButton(OMC_BOARD_WING_PNLC, 0x04);
            GetSurfaceElement(SurfaceElementId::LIBRARY)                 ->DefButton(OMC_BOARD_WING_PNLC, 0x05);
            GetSurfaceElement(SurfaceElementId::UTILITY)                 ->DefButton(OMC_BOARD_WING_PNLC, 0x06);

            GetSurfaceElement(SurfaceElementId::WING_DISPLAY_SELECT)     ->DefButton(OMC_BOARD_WING_PNLC, 0x07);
            GetSurfaceElement(SurfaceElementId::WING_DISPLAY_ENCODER)    ->DefEncoder(OMC_BOARD_WING_PNLC, 0x00);

            GetSurfaceElement(SurfaceElementId::CLEAR_SOLO)              ->DefButton(OMC_BOARD_WING_PNLC, 0x08);

            GetSurfaceElement(SurfaceElementId::DISPLAY_ENCODER_1)       ->DefEncoder(OMC_BOARD_WING_PNLC, 0x01);
            GetSurfaceElement(SurfaceElementId::DISPLAY_ENCODER_2)       ->DefEncoder(OMC_BOARD_WING_PNLC, 0x02);
            GetSurfaceElement(SurfaceElementId::DISPLAY_ENCODER_3)       ->DefEncoder(OMC_BOARD_WING_PNLC, 0x03);
            GetSurfaceElement(SurfaceElementId::DISPLAY_ENCODER_4)       ->DefEncoder(OMC_BOARD_WING_PNLC, 0x04);
            GetSurfaceElement(SurfaceElementId::DISPLAY_ENCODER_5)       ->DefEncoder(OMC_BOARD_WING_PNLC, 0x05);
            GetSurfaceElement(SurfaceElementId::DISPLAY_ENCODER_6)       ->DefEncoder(OMC_BOARD_WING_PNLC, 0x06);
        }

        if (IsModelWingCompact())
        {
            /* Define just the elements the detected hardware has! */

            

            // CSC
            GetSurfaceElement(SurfaceElementId::WING_CH1_12)                                      ->DefButton(OMC_BOARD_WING, 0x28);
            GetSurfaceElement(SurfaceElementId::WING_CH13_24)                                     ->DefButton(OMC_BOARD_WING, 0x29);
            GetSurfaceElement(SurfaceElementId::WING_CH25_36)                                     ->DefButton(OMC_BOARD_WING, 0x2A);
            GetSurfaceElement(SurfaceElementId::WING_CH37_40_AUX)                                 ->DefButton(OMC_BOARD_WING, 0x2B);
            GetSurfaceElement(SurfaceElementId::WING_BUS_MASTER)                                  ->DefButton(OMC_BOARD_WING, 0x2C);
            GetSurfaceElement(SurfaceElementId::WING_MAIN_MATRIX)                                 ->DefButton(OMC_BOARD_WING, 0x2D);
            GetSurfaceElement(SurfaceElementId::WING_DCA)                                         ->DefButton(OMC_BOARD_WING, 0x2E);
            GetSurfaceElement(SurfaceElementId::WING_USER_1)                                      ->DefButton(OMC_BOARD_WING, 0x2F);
            GetSurfaceElement(SurfaceElementId::WING_USER_2)                                      ->DefButton(OMC_BOARD_WING, 0x30);
            GetSurfaceElement(SurfaceElementId::WING_FOUR_PREV)                                   ->DefButton(OMC_BOARD_WING, 0x31);
            GetSurfaceElement(SurfaceElementId::WING_FOUR_FWD)                                    ->DefButton(OMC_BOARD_WING, 0x32);

            GetSurfaceElement(SurfaceElementId::ASSIGN_1)                       ->DefButton(OMC_BOARD_WING, 0x38);
            GetSurfaceElement(SurfaceElementId::ASSIGN_2)                       ->DefButton(OMC_BOARD_WING, 0x39);
            GetSurfaceElement(SurfaceElementId::ASSIGN_3)                       ->DefButton(OMC_BOARD_WING, 0x3A);
            GetSurfaceElement(SurfaceElementId::ASSIGN_4)                       ->DefButton(OMC_BOARD_WING, 0x3B);
            GetSurfaceElement(SurfaceElementId::ASSIGN_5)                       ->DefButton(OMC_BOARD_WING, 0x3C);
            GetSurfaceElement(SurfaceElementId::ASSIGN_6)                       ->DefButton(OMC_BOARD_WING, 0x3D);
            GetSurfaceElement(SurfaceElementId::ASSIGN_7)                       ->DefButton(OMC_BOARD_WING, 0x3E);
            GetSurfaceElement(SurfaceElementId::ASSIGN_8)                       ->DefButton(OMC_BOARD_WING, 0x3F);
            GetSurfaceElement(SurfaceElementId::ASSIGN_9)                       ->DefButton(OMC_BOARD_WING, 0x40);

            for (uint i = 0; i < 13; i++)
            {
                GetSurfaceElement((SurfaceElementId)(((int)WING_SELECT_1)+i))    ->DefButton(OMC_BOARD_WING, 0x00 + (0x03 * i));
                GetSurfaceElement((SurfaceElementId)(((int)WING_SOLO_1)+i))      ->DefButton(OMC_BOARD_WING, 0x01 + (0x03 * i));
                GetSurfaceElement((SurfaceElementId)(((int)WING_LCD_1)+i))       ->DefLcd(OMC_BOARD_WING, i);
                GetSurfaceElement((SurfaceElementId)(((int)WING_MUTE_1)+i))      ->DefButton(OMC_BOARD_WING, 0x02 + (0x03 * i));
                GetSurfaceElement((SurfaceElementId)(((int)WING_FADER_1)+i))     ->DefFader(OMC_BOARD_WING, i);
            }
        }
    }

    SurfaceElementId Config::CalcSurfaceElementId(SurfaceElementId id, int amount)
    {
        return (SurfaceElementId)(((uint)id) + amount);
    }

    bool Config::HasSurfaceElement(SurfaceElementId id)
    {
        return sem[(uint)id] != 0;
    }

    SurfaceElement* Config::GetSurfaceElement(SurfaceElementId id)
    {
        if (sem[(uint)id] == 0)
        {
            helper->Error("SurfaceElement %d is not defined!\n", (uint)id);
        }
        return sem[(uint)id];
    }

    SurfaceElement* Config::GetSurfaceElementButton_XM32(OMC_BOARD board, uint16_t value)
    {
        for (SurfaceElement* element : sem)
        {
            if (
                element != 0 &&
                element->element_type == SurfaceElementType::Button &&
                element->GetBoard() == board &&
                element->GetIndex() == (value & 0x7F)
            )
            {
                return element;
            }
        }

        return 0;
    }

    SurfaceElement* Config::GetSurfaceElementButton_Wing(OMC_BOARD board, uint index)
    {
        for (SurfaceElement* element : sem)
        {
            if (
                element != 0 &&
                element->element_type == SurfaceElementType::Button &&
                element->GetBoard() == board &&
                element->GetIndex() == index
            )
            {
                return element;
            }
        }

        return 0;
    }

    SurfaceElement* Config::GetSurfaceElementEncoder(OMC_BOARD board, uint8_t index)
    {
        for (SurfaceElement* element : sem)
        {
            if (
                element != 0 &&
                element->element_type == SurfaceElementType::Encoder &&
                element->GetBoard() == board &&
                element->GetIndex() == index
            )
            {
                return element;
            }
        }

        return 0;
    }

    SurfaceElement* Config::GetSurfaceElementFader(OMC_BOARD board, uint8_t index)
    {
        for (SurfaceElement* element : sem)
        {
            if (
                element != 0 &&
                element->element_type == SurfaceElementType::Fader &&
                element->GetBoard() == board &&
                element->GetIndex() == index
            )
            {
                return element;
            }
        }

        return 0;
    }

    void Config::SurfaceBindParameter(SurfaceElementId surfaceelement_id, SurfaceBindingParameter* binding_parameter)
    {
        if (binding_parameter == 0)
        {
            // unbind if there is no binding at all
            SurfaceUnbind(surfaceelement_id);

            return;
        }

        if (helper->DEBUG_SURFACE(DEBUGLEVEL_NORMAL))
        {	
            String surfaceElementName = GetSurfaceElement(surfaceelement_id)->GetName();
            
            String MixerparameterName = "None";
            if (binding_parameter->mp_id != MP_ID::NONE)
            {        
                MixerparameterName = GetParameter(binding_parameter->mp_id)->GetName();
            }

            String MixerparemeterAction = "None";
            if (binding_parameter->mp_action != MixerparameterAction::NONE)
            {        
                MixerparemeterAction = helper->MixerparameterAction2String(binding_parameter->mp_action);
            }

            helper->Log("DEBUG_SURFACE: Binding: \"%s\" ---(%s)---> \"%s\" on Index \"%d\"\n",
                surfaceElementName.c_str(),
                MixerparemeterAction.c_str(),
                MixerparameterName.c_str(),
                binding_parameter->mp_index
            );
        }

        auto owned = owned_surface_bindings.find(surfaceelement_id);
        if (owned != owned_surface_bindings.end() && &owned->second != binding_parameter)
        {
            owned_surface_bindings.erase(owned);
        }

        if (surface_binding->contains(surfaceelement_id))
        {
            // Binding already exists -> overwrite it
            surface_binding->at(surfaceelement_id) = binding_parameter;
        }
        else
        {
            // Create new binding
            surface_binding->insert({surfaceelement_id, binding_parameter});
        }

        surface_binding_changed.insert(surfaceelement_id);	
    }

    void Config::SurfaceBind(SurfaceElementId surfaceelement_id, MixerparameterAction action, MP_ID mixerparaemter_id, uint mixerparameter_index, uint extra_value)
    {
        auto& binding_parameter = owned_surface_bindings[surfaceelement_id];
        binding_parameter.FillBindingParameter(action, mixerparaemter_id, mixerparameter_index, extra_value);
        binding_parameter.custom_label = "";
        SurfaceBindParameter(surfaceelement_id, &binding_parameter);
    }

    void Config::SurfaceUnbind(SurfaceElementId surfaceelement_id)
    {
        if (surface_binding->contains(surfaceelement_id))
        {
            surface_binding->erase(surfaceelement_id);
        }
        owned_surface_bindings.erase(surfaceelement_id);

        // syncSurface() processes only existing bindings. Without removing the element here it
        // stays in the list forever and triggers a full surface-sync every 10ms
        surface_binding_changed.erase(surfaceelement_id);
    }

    void Config::SurfaceBindCustom(SurfaceElementId surfaceelement_id, String labeltext)
    {
        auto& binding_parameter = owned_surface_bindings[surfaceelement_id];
        binding_parameter.FillBindingParameter(MixerparameterAction::CUSTOM, NONE, 0);
        binding_parameter.custom_label = labeltext;
        SurfaceBindParameter(surfaceelement_id, &binding_parameter);
    }

    bool Config::HasAnySurfaceBindingChanged()
    {
        return surface_binding_changed.size() > 0;
    }

    bool Config::HasSurfaceBindingChanged(SurfaceElementId elementId)
    {
        return surface_binding_changed.contains(elementId);
    }

    void Config::RemoveSurfaceBindingChanged(SurfaceElementId elementId)
    {
        surface_binding_changed.erase(elementId);
    }

    map<SurfaceElementId, SurfaceBindingParameter*>* Config::GetSurfaceBinding()
    {
        return surface_binding;
    }

    SurfaceBindingParameter* Config::GetSurfaceBinding(SurfaceElementId elementId)
    {
        if(surface_binding->contains(elementId))
        {
            return surface_binding->at(elementId);
        }

        return 0;
    }

    void Config::InitAssignBanks()
    {
        assingBanks[(uint)X32AssignBankId::Bank_A] = new OMCAssignBank(X32AssignBankId::Bank_A, String("Assign A"));
        assingBanks[(uint)X32AssignBankId::Bank_B] = new OMCAssignBank(X32AssignBankId::Bank_B, String("Assign B"));
        assingBanks[(uint)X32AssignBankId::Bank_C] = new OMCAssignBank(X32AssignBankId::Bank_C, String("Assign C"));

        if(IsModelX32Full())
        {
            OMCAssignBank* bank = assingBanks[(uint)X32AssignBankId::Bank_A];

            bank->bindingMap->at(SurfaceElementId::ASSIGN_ENCODER_1)->FillBindingParameter(MixerparameterAction::CHANGE, CHANNEL_VOLUME, 0);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_ENCODER_2)->FillBindingParameter(MixerparameterAction::CHANGE, CHANNEL_VOLUME, 1);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_ENCODER_3)->FillBindingParameter(MixerparameterAction::CHANGE, CHANNEL_VOLUME, 2);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_ENCODER_4)->FillBindingParameter(MixerparameterAction::CHANGE, CHANNEL_VOLUME, 3);

            bank->bindingMap->at(SurfaceElementId::ASSIGN_LCD_1)->FillBindingParameter(MixerparameterAction::LCD_Channel, NONE, 0);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_LCD_2)->FillBindingParameter(MixerparameterAction::LCD_Channel, NONE, 1);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_LCD_3)->FillBindingParameter(MixerparameterAction::LCD_Channel, NONE, 2);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_LCD_4)->FillBindingParameter(MixerparameterAction::LCD_Channel, NONE, 3);

            bank->bindingMap->at(SurfaceElementId::ASSIGN_5)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_SOLO, 0);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_6)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_SOLO, 1);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_7)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_SOLO, 2);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_8)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_SOLO, 3);

            bank->bindingMap->at(SurfaceElementId::ASSIGN_9)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_MUTE, 0);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_10)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_MUTE, 1);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_11)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_MUTE, 2);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_12)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_MUTE, 3);

            bank = assingBanks[(uint)X32AssignBankId::Bank_B];

            bank->bindingMap->at(SurfaceElementId::ASSIGN_ENCODER_1)->FillBindingParameter(MixerparameterAction::CHANGE, CHANNEL_VOLUME, 0);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_ENCODER_2)->FillBindingParameter(MixerparameterAction::CHANGE, CHANNEL_VOLUME, 1);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_ENCODER_3)->FillBindingParameter(MixerparameterAction::CHANGE, CHANNEL_VOLUME, 2);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_ENCODER_4)->FillBindingParameter(MixerparameterAction::CHANGE, CHANNEL_VOLUME, 3);

            bank->bindingMap->at(SurfaceElementId::ASSIGN_LCD_1)->FillBindingParameter(MixerparameterAction::LCD_Assign, NONE, 0);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_LCD_2)->FillBindingParameter(MixerparameterAction::LCD_Assign, NONE, 1);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_LCD_3)->FillBindingParameter(MixerparameterAction::LCD_Assign, NONE, 2);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_LCD_4)->FillBindingParameter(MixerparameterAction::LCD_Assign, NONE, 3);

            bank->bindingMap->at(SurfaceElementId::ASSIGN_5)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_SOLO, 0);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_6)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_SOLO, 1);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_7)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_SOLO, 2);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_8)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_SOLO, 3);

            bank->bindingMap->at(SurfaceElementId::ASSIGN_9)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_MUTE, 0);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_10)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_MUTE, 1);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_11)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_MUTE, 2);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_12)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_MUTE, 3);

            bank = assingBanks[(uint)X32AssignBankId::Bank_C];

            bank->bindingMap->at(SurfaceElementId::ASSIGN_ENCODER_1)->FillBindingParameter(MixerparameterAction::CHANGE_SELECTED_CHANNEL, CHANNEL_GAIN, 0);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_ENCODER_2)->FillBindingParameter(MixerparameterAction::CHANGE, CHANNEL_GAIN, 1);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_ENCODER_3)->FillBindingParameter(MixerparameterAction::CHANGE, CHANNEL_GAIN, 2);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_ENCODER_4)->FillBindingParameter(MixerparameterAction::CHANGE, CHANNEL_EQ_FREQ1, 0);

            bank->bindingMap->at(SurfaceElementId::ASSIGN_LCD_1)->FillBindingParameter(MixerparameterAction::LCD_Assign, NONE, 0);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_LCD_2)->FillBindingParameter(MixerparameterAction::LCD_Assign, NONE, 1);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_LCD_3)->FillBindingParameter(MixerparameterAction::LCD_Assign, NONE, 2);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_LCD_4)->FillBindingParameter(MixerparameterAction::LCD_Assign, NONE, 3);

            bank->bindingMap->at(SurfaceElementId::ASSIGN_5)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_PHANTOM, 0);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_6)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_PHANTOM, 1);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_7)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_PHANTOM, 2);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_8)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_PHANTOM, 3);

            bank->bindingMap->at(SurfaceElementId::ASSIGN_9)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_LOWCUT_ENABLE, 0);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_10)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_LOWCUT_FREQ, 0);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_11)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_EQ_ENABLE, 0);
            bank->bindingMap->at(SurfaceElementId::ASSIGN_12)->FillBindingParameter(MixerparameterAction::TOGGLE, CHANNEL_EQ_FREQ1, 0);
        }
    }

    OMCAssignBank* Config::GetAssignBank(X32AssignBankId id)
    {
        return assingBanks[(uint)id];
    }

    void Config::PrintOscDoc()
    {
        printf("\n");
        printf("OpenMixerControl OSC-Documentation (work in progress - do not trust)\n");
        printf("\n");
        printf("\n");
        printf("General format of OSC-Message\n");
        printf("------------------------------\n");
        printf("\n");
        printf("/<action>/<parameter>/<index> ,<format> <values>\n");
        printf("\n");
        printf("<action> = set, change, toggle, reset\n");
        printf("<parameter> = See table at the end.\n");
        printf("<index> = index of the channel or item, starts with 1\n");
        printf("<format> = Depends on the action:\n");
        printf("    set -> \"f\" <value as float> \n");
        printf("    set -> \"s\" <value as string>\n");
        printf("    change -> \"f\" <amount as float>\n");
        printf("    toggle -> format and values are ignored\n");
        printf("    reset -> format and values are ignored\n");
        printf("\n");
        printf("Examples\n");
        printf("--------\n");
        printf("\n");
        printf("Toggle mute of channel 3: /toggle/ch_mute/3\n");
        printf("\n");
        printf("Set mute of channel 3 On: /set/ch_mute/3 ,f 1.0\n");
        printf("Set mute of channel 3 Off: /set/ch_mute/3 ,f 0.0\n");
        printf("\n");
        printf("Set volume of channel 10 to 30dB: /set/ch_volume/20 ,f 30.0\n");
        printf("\n");
        printf("\n");
        printf("Table of parameters\n");
        printf("-------------------\n");
        printf("\n");
        printf("--------------------------------------------------------\n");
        printf("| Mixerparameter              | parameter              |\n");
        printf("--------------------------------------------------------\n");
        
        // go over all known Mixerparameter
        for (uint i=0; i < (uint)__ELEMENT_COUNTER_DO_NOT_MOVE; i++)
        {
            Mixerparameter* parameter = GetParameter((MP_ID)i);

            if (parameter->GetId() == NONE || !parameter->IsOSC())
            {
                continue;
            }

            printf("| %-27s | %-22s |\n", parameter->GetName().c_str(), parameter->GetOSC().c_str());
        }
        printf("--------------------------------------------------------\n");
        printf("\n");
        printf("\n");
    }
}
