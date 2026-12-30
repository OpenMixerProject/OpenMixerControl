#pragma once

#include <stdint.h>
#include <vector>
#include "../lib/WString.h"
#include "../lib_ext/glaze/include/glaze/glaze.hpp"
#include "math.h"

#include "defines.h"
#include "enum.h"

using namespace std;
using namespace WString;

namespace OMC
{

/// @brief Mixerparameter contains data and many metadata about a mixer parameter. Def*-functions define, Get*-functions retrieve data, Set*/Change*/Toggle*-functions manipulate data.
class Mixerparameter
{
        friend struct glz::meta<Mixerparameter>;

    private:

        MP_ID parameter_id;
        MP_CAT category;        // category of parameter, e.g. setting, channel, fx
        MP_VALUE_TYPE value_type = MP_VALUE_TYPE::FLOAT;

        // Mixerparameter is only used for the Client (don't need to be transmitted via OSC)
        bool clientParameter = false;

        String _name;           // complete long name
        String _name_short;     // short name for thight spaces

        bool _no_config = false;  // include Mixerparameter NOT in saved config

        MP_UOM unitOfMeasurement = MP_UOM::NONE;

        float value_min = 0.0f;
        float value_max = 0.0f;
        float value_standard = 0.0f;

        String value_string_standard;

        /// @brief How many instances this Mixerparameter has.
        uint instances = 0;

        vector<float> value;
        vector<String> value_string;

        uint decimal_places = 0;
        uint stepmode = 0; // 0: linear, 1: frequency, 2: boolean toggle between 0 and 1

        // When the resulting value is too high:
        // 0: limit to max value
        // 1: set to min value
        uint cyclemode_high = 0;

        // When the resulting value is too low:
        // 0: limit to min value
        // 1: set to max value
        uint cyclemode_low = 0;

        float stepsize = 1;

        bool value_string_autoincrement_zerobased = false;

        bool button_blink = false;

        bool readonly = false;

        MixerparameterAction defaultAction = MixerparameterAction::NONE;

        /// @brief assign members via select if this Mixerparameter is true
        MP_ID assign_members_if = MP_ID::NONE;
        /// @brief assign members via select to this Mixerparameter
        MP_ID assign_members_to = MP_ID::NONE;

        /// @brief Hide slider on display encoder.
        bool hide_encoder_slider = false;

        /// @brief Hide reset label and function on display encoder.
        bool hide_encoder_reset = false;

        String osc_path = "";

        bool silent = false;


        /// @brief Checks if the index is within the specified size of the Mixerparameter.
        /// @param index The index to check.
        /// @throws std::out_of_range
        void CheckIndex(uint index)
        {
            if (index >= instances)
            {
                __throw_out_of_range((String("The index ") + String(index) + String(" is bigger than the specified instances of ") + String(instances) + String(" (zero based!) of the Mixerparameter ") + GetName() + String(".")).c_str());
            }
        }

        /// @brief Checks if a numeric value is available for this index. MP_ID::NONE and
        /// strings have no numeric values, even if the index is within the number of instances.
        bool HasValue(uint index)
        {
            return index < instances && index < value.size();
        }

        /// @brief Checks that the Mixerparameter holds numeric values.
        /// @throws std::logic_error
        void CheckHasValue(uint index)
        {
            if (!HasValue(index))
            {
                __throw_logic_error((String("The Mixerparameter ") + GetName() + String(" has no numeric value.")).c_str());
            }
        }

        /// @brief Checks if the datatype is the datatype of the Mixerparameter.
        /// @param mp_value_type The datatype to check.
        /// @throws std::bad_typeid
        void CheckDatatype(MP_VALUE_TYPE mp_value_type)
        {
            if (mp_value_type != value_type)
            {
                __throw_bad_typeid();
            }
        }

        /// @brief Checks if the Mixerparameter is not readonly and his data can be changed.
        /// @throws std::logic_error
        void CheckNotReadonly()
        {
            if (readonly)
            {
                __throw_logic_error((String("The Mixerparameter ") + GetName() + String(" can not be changed, it is readonly.")).c_str());
            }
        }

        String GetUnitOfMeasurement(bool spaceInFront, uint index, bool isResetLabel);
        String FormatValue_Intern(float value_float, uint index, bool isResetLabel);

    public:

        Mixerparameter(MP_ID mp, MP_CAT cat, String name, uint count)
        {
            parameter_id = mp;
            category = cat;

            _name = name;

            DefNameShort(name);

            instances = count;
        }

        // Short name of Mixerparameter, max. 5 Characters!
        Mixerparameter* DefNameShort(String name_short)
        {
            _name_short = name_short;
            if (_name_short.length() > 5)
            {
                _name_short = _name_short.substring(0, 5);
            }

            return this;
        }

        Mixerparameter* DefUOM(MP_UOM uom)
        {
            unitOfMeasurement = uom;

            switch (uom)
            {
                using enum MP_UOM;

                case PERCENT:
                    stepsize = 0.01f;  // percent in 1% steps
                    decimal_places = 1;
                    break;
                case SECONDS:
                    stepsize = 0.2f;  // seconds in 200ms steps
                    break;
                default:
                    stepsize = 1.0f;
                    break;
            }

            return this;
        }

        Mixerparameter* DefMinMaxStandard_Float(float min, float max, float standard, uint decimals = 0)
        {
            value_type = MP_VALUE_TYPE::FLOAT;
            value_min = min;
            value_max = max;
            value_standard = standard;
            decimal_places = decimals;

            // fill with default values
            for (uint i = 0; i < instances; i++)
            {
                value.push_back(value_standard);
            }

            return this;
        }

        Mixerparameter* DefMinMaxStandard_Uint(uint min, uint max, uint standard)
        {
            value_type = MP_VALUE_TYPE::UINT;
            value_min = min;
            value_max = max;
            value_standard = standard;
            decimal_places = 0;

            // fill with default values
            for (uint i = 0; i < instances; i++)
            {
                value.push_back(value_standard);
            }

            return this;
        }

        Mixerparameter* DefMinMaxStandard_Int(int min, int max, int standard)
        {
            value_type = MP_VALUE_TYPE::INT;
            value_min = min;
            value_max = max;
            value_standard = standard;
            decimal_places = 0;

            // fill with default values
            for (uint i = 0; i < instances; i++)
            {
                value.push_back(value_standard);
            }

            return this;
        }

        Mixerparameter* DefStandard_Bool(bool standard)
        {
            value_type = MP_VALUE_TYPE::BOOL;
            value_min = 0;
            value_max = 1;
            value_standard = standard;
            decimal_places = 0;
            hide_encoder_slider = true;

            // fill with default values
            for (uint i = 0; i < instances; i++)
            {
                value.push_back(value_standard);
            }

            return this;
        }

        Mixerparameter* DefStandard_String(String standard, bool autoincrement_zerobased = false, bool autofill_instancenumber = false)
        {
            value_type = MP_VALUE_TYPE::STRING;

            value_string_standard = standard;
            value_string_autoincrement_zerobased = autoincrement_zerobased;
            hide_encoder_slider = true;
            hide_encoder_reset = true;

            // fill with default values
            for (uint i = 0; i < instances; i++)
            {
                String s = value_string_standard;

                if (autofill_instancenumber)
                {
                    s += String(autoincrement_zerobased ? i : i + 1);
                }

                value_string.push_back(s);
            }

            return this;
        }

        Mixerparameter* DefStepsize(float steps)
        {
            stepsize = steps;

            return this;
        }

        Mixerparameter* DefStepmode(uint mode)
        {
            stepmode = mode;

            return this;
        }

        // When the resulting value is too low:
        // 0: set to min value (limit)
        // 1: set to max value (cycle around)
        // When the resulting value is too high:
        // 0: set to max value (limit)
        // 1: set to min value (cycle around)
        Mixerparameter* DefCycleMode(uint mode_low, uint mode_high)
        {
            cyclemode_low = mode_low;
            cyclemode_high = mode_high;

            return this;
        }

        // If the Mixerparameter is bound to a button and its value is true, the button blinks.
        Mixerparameter* DefButtonBlink()
        {
            button_blink = true;

            return this;
        }

        /// @brief The data of this Mixerparameter can not be changed, it is readonly.
        Mixerparameter* DefReadonly()
        {
            readonly = true;

            return this;
        }

        /// @brief assign members via select if this Mixerparameter is true
        Mixerparameter* DefAssignMembersIfTo(MP_ID MixerparameterToCheck, MP_ID MixerparameterDestination)
        {
            assign_members_if = MixerparameterToCheck;
            assign_members_to = MixerparameterDestination;

            return this;
        }

        /// @brief Hide the slider on display encoders if this Mixerparameter is bound.
        Mixerparameter* DefHideEncoderSlider()
        {
            hide_encoder_slider = true;

            return this;
        }

        /// @brief Hide the reset on display encoders if this Mixerparameter is bound.
        Mixerparameter* DefHideEncoderReset()
        {
            hide_encoder_reset = true;

            return this;
        }

        /// @brief This Mixerparameter in NOT included in the configfile.
        Mixerparameter* DefNoConfig()
        {
            _no_config = true;

            return this;
        }

        Mixerparameter* DefOSC(String path)
        {
            osc_path = path;

            return this;
        }

        // Mixerparameter is only used for the Client (don't need to be transmitted via OSC)
        Mixerparameter* DefClientParameter()
        {
            clientParameter = true;

            return this;
        }

        // No change triggering on Set, Change, Toggle or Reset
        Mixerparameter* DefSilent()
        {
            silent = true;

            return this;
        }

        //############################################################################################

        /// @brief Get the ID of the Mixerparameter.
        /// @return Mixerparameter ID.
        MP_ID GetId()
        {
            return parameter_id;
        }

        /// @brief Get the data type of the stored value.
        /// @return The data type.
        MP_VALUE_TYPE GetType()
        {
            return value_type;
        }

        bool GetHideEncoderSlider()
        {
            return hide_encoder_slider;
        }


        bool GetHideEncoderReset()
        {
            return hide_encoder_reset;
        }


        /// @brief Get the category of the Mixerparameter.
        /// @return The category.
        MP_CAT GetCategory()
        {
            return category;
        }

        MP_ID GetAssignMembersIf()
        {
            return assign_members_if;
        }

        MP_ID GetAssignMembersTo()
        {
            return assign_members_to;
        }

        uint GetDecimaPlaces()
        {
            CheckDatatype(MP_VALUE_TYPE::FLOAT);

            return decimal_places;
        }

        MP_UOM GetUOM()
        {
            return unitOfMeasurement;
        }

        /// @brief Resets the stored data.
        /// @param index The index of the parameter (usual the vchannel index or FX slot index).
        void Reset(uint index = 0)
        {
            CheckIndex(index);
            CheckNotReadonly();

            if (value_type == MP_VALUE_TYPE::STRING)
            {
                // same numbering as in DefStandard_String()
                value_string[index] = value_string_standard + String(value_string_autoincrement_zerobased ? index : index + 1);
            }
            else
            {
                CheckHasValue(index);
                value[index] = value_standard;
            }
        }

        /// @brief Sets a new value to the Mixerparameter.
        /// @param newValue The new value.
        /// @param index The index of the parameter (usual the vchannel index or FX slot index).
        void Set(float newValue, uint index = 0)
        {
            CheckIndex(index);
            CheckNotReadonly();
            CheckHasValue(index);

            if (newValue > value_max)
            {
                newValue = value_max;
            }
            else if (newValue < value_min)
            {
                newValue = value_min;
            }
            value[index] = newValue;
        }

        /// @brief Sets a new value to the Mixerparameter.
        /// @param newValue The new value.
        /// @param index The index of the parameter (usual the vchannel index or FX slot index).
        void Set(uint newValue, uint index = 0)
        {
            CheckIndex(index);
            CheckNotReadonly();
            CheckHasValue(index);

            if (newValue > value_max)
            {
                newValue = value_max;
            }
            else if (newValue < value_min)
            {
                newValue = value_min;
            }
            value[index] = newValue;
        }

        /// @brief Sets a new value to the Mixerparameter.
        /// @param newValue The new value.
        /// @param index The index of the parameter (usual the vchannel index or FX slot index).
        void Set(int newValue, uint index = 0)
        {
            CheckIndex(index);
            CheckNotReadonly();
            CheckHasValue(index);

            if (newValue > value_max)
            {
                newValue = value_max;
            }
            else if (newValue < value_min)
            {
                newValue = value_min;
            }
            value[index] = newValue;
        }

        /// @brief Sets a new value to the Mixerparameter.
        /// @param newValue The new value.
        /// @param index The index of the parameter (usual the vchannel index or FX slot index).
        void Set(bool newValue, uint index = 0)
        {
            CheckIndex(index);
            CheckNotReadonly();
            CheckHasValue(index);

            if (newValue > value_max)
            {
                newValue = value_max;
            }
            else if (newValue < value_min)
            {
                newValue = value_min;
            }
            value[index] = newValue;
        }

        /// @brief Sets a new value to the Mixerparameter.
        /// @param newValue The new value.
        /// @param index The index of the parameter (usual the vchannel index or FX slot index).
        void Set(String newValue, uint index = 0)
        {
            CheckIndex(index);
            CheckNotReadonly();

            if (index >= value_string.size())
            {
                __throw_logic_error((String("The Mixerparameter ") + GetName() + String(" is not a string.")).c_str());
            }

            value_string[index] = newValue;
        }

        // Without this overload the compiler converts a "const char*" to bool (!) and not to String
        void Set(const char* newValue, uint index = 0)
        {
            Set(String(newValue), index);
        }

        float Get(uint index = 0)
        {
            return GetFloat(index);
        }

        float GetFloat(uint index = 0)
        {
            if (HasValue(index))
            {
                return value[index];
            }

            return 0.0f;
        }

        int GetInt(uint index = 0)
        {
            if (HasValue(index))
            {
                return (int)value[index];
            }

            return 0;
        }

        uint GetUint(uint index = 0)
        {
            if (HasValue(index))
            {
                return (uint)value[index];
            }

            return 0;
        }

        String GetString(uint index = 0)
        {
            if (index < value_string.size() && value_type == MP_VALUE_TYPE::STRING)
            {
                return value_string[index];
            }

            return "";
        }

        uint GetPercent(uint index = 0)
        {
            if (HasValue(index) && value_max > value_min)
            {
                float onehunderedpercent = value_max - value_min;
                float value_normiert = value[index] - value_min;
                float onepercent = onehunderedpercent / 100.0f;
                return (uint)(value_normiert / onepercent);
            }

            return 0;
        }

        bool GetBool(uint index = 0)
        {
            if (HasValue(index) && value_type == MP_VALUE_TYPE::BOOL)
            {
                return (bool)value[index];
            }

            return false;
        }

        float GetStandard()
        {
            return value_standard;
        }

        bool IsLogarithmic()
        {
            return stepmode == 1;
        }

        float GetMin()
        {
            return value_min;
        }

        float GetMax()
        {
            return value_max;
        }

        bool GetBlink()
        {
            return button_blink;
        }

        void Change(int amount, uint index = 0)
        {
            CheckIndex(index);
            CheckNotReadonly();

            // Strings can not be 'changed'
            if (value_type == MP_VALUE_TYPE::STRING)
            {
                return;
            }

            CheckHasValue(index);

            if (stepsize == 0)
            {
                __throw_logic_error((String("Stepsize of Mixerparameter ") + GetName() + String(" is 0, so no change can happen!")).c_str());
            }

            float newValue;
            switch (stepmode)
            {
                case 0: // linear
                    newValue = value[index] + (amount * stepsize);
                    break;
                case 1: // frequency
                    newValue = value[index] * powf(2.0f, (amount * stepsize) / 12.0f); // semitone steps
                    break;
                case 2: // boolean toggle
                    newValue = (amount > 0) ? 1.0f : 0.0f;
                    break;
                default:
                    newValue = value[index] + (amount * stepsize);
                    break;
            }

            // resulting value is too low
            if (newValue < value_min)
            {
                switch (cyclemode_low)
                {
                    case 0: // limit to min value
                        newValue = value_min;
                        break;
                    case 1:
                        newValue = value_max;
                        break;
                }
            }

            // resulting value is too high
            if (newValue > value_max)
            {
                switch (cyclemode_high)
                {
                    case 0:
                        newValue = value_max;
                        break;
                    case 1:
                        newValue = value_min;
                        break;
                }
            }

            Set(newValue, index);
        }

        bool Toggle(uint index = 0)
        {
            CheckIndex(index);
            CheckNotReadonly();

            if (value_type != MP_VALUE_TYPE::STRING)
            {
                CheckHasValue(index);
            }

            if (value_type == MP_VALUE_TYPE::BOOL)
            {
                // toggle between true and false
                bool bool_value = value[index] != 0.0f;
                value[index] = !bool_value;
            }
            else if (value_type == MP_VALUE_TYPE::FLOAT || value_type == MP_VALUE_TYPE::UINT || value_type == MP_VALUE_TYPE::INT)
            {
                // increase value until max is reached, then set to min
                if (value[index] < value_max)
                {
                    if (stepsize > 0)
                    {
                        // increase by set stepsize
                        Set(value[index] + stepsize, index);
                    }
                    else
                    {
                        // increase by 5%
                        Set(value[index] + ((value_max - value_min) * 0.05f), index);
                    }
                }
                else
                {
                    // wrap around to min
                    Set(value_min, index);
                }
            }
            else
            {
                // Strings or other types are not supported here
            }
            return false;
        }

        /// @brief How many instances (Channels or FX-Slots) this parameter has.
        /// @return The number of instances.
        uint GetInstances()
        {
            return instances;
        }


        void SetName(String name)
        {
            _name = name;
        }

        String GetName()
        {
            return _name;
        }

        String GetNameShort()
        {
            return _name_short;
        }

        String GetLabel(uint index = 0)
        {
            String label = GetName();
            if (index >= (uint)X32_VCHANNEL_BLOCK::BUS && category == MP_CAT::CHANNEL_SENDS)
            {
                // Mixbusses, Main and Sub are sent to the matrices
                label.replace("Bus", "Mtx");
            }
            return label;
        }

        String GetLabelAndValue(uint index = 0)
        {
            if (index < instances)
            {
                return GetLabel(index) + String(": ") + GetFormatedValue(index);
            }

            return "";
        }

        String GetShortLabelAndValue(uint index = 0)
        {
            if (index < instances)
            {
                return GetNameShort() + String(": ") + GetFormatedValue(index);
            }

            return "";
        }

        String GetResetLabel(uint index = 0)
        {
            if (index < instances)
            {
                return String("Reset: ") + FormatValue_Intern(value_standard, index, true);
            }

            return "";
        }

        String GetFormatedValue(uint index = 0)
        {
            if (index < instances)
            {
                if (value_type == MP_VALUE_TYPE::STRING)
                {
                    return GetString(index);
                }
                else if (HasValue(index))
                {
                    return FormatValue_Intern(value[index], index, false);
                }
            }

            return "";
        }

        /// @brief Name of an option (e.g. a filter type) without changing the Mixerparameter.
        String GetOptionName(uint option)
        {
            if (!HasValue(0))
            {
                return "";
            }

            // the names are only available for stored values
            const float backup = value[0];
            value[0] = option;
            String name = FormatValue_Intern(value[0], 0, false);
            value[0] = backup;
            return name;
        }

        bool BelongsToChannel()
        {
            return category == MP_CAT::CHANNEL ||
                category == MP_CAT::CHANNEL_DYNAMICS ||
                category == MP_CAT::CHANNEL_EQ ||
                category == MP_CAT::CHANNEL_GATE ||
                category == MP_CAT::CHANNEL_SENDS;
        }

        bool BelongsToFX()
        {
            return category == MP_CAT::FX_PARAMETER_CHORUS ||
                category == MP_CAT::FX_PARAMETER_DELAY ||
                category == MP_CAT::FX_PARAMETER_DYNAMICEQ ||
                category == MP_CAT::FX_PARAMETER_MULTIBANDCOMPRESOR ||
                category == MP_CAT::FX_PARAMETER_OVERDRIVE ||
                category == MP_CAT::FX_PARAMETER_REVERB ||
                category == MP_CAT::FX_PARAMETER_TRANSIENTSHAPER ||
                category == MP_CAT::FX_PARAMETER_DEFEEDBACK ||
                category == MP_CAT::FX_PARAMETER_SURROUNDUPMIXER ||
                category == MP_CAT::FX_PARAMETER_GUITARAMP ||
                category == MP_CAT::FX_PARAMETER_ROOMCAL ||
                category == MP_CAT::FX_PARAMETER_TRUEEQ ||
                category == MP_CAT::FX_PARAMETER_ROOM;
        }

        MixerparameterAction GetPreferredAction()
        {
            MixerparameterAction action = MixerparameterAction::NONE;

            switch (value_type)
            {
                case MP_VALUE_TYPE::BOOL:
                    action = MixerparameterAction::TOGGLE;
                    break;
                case MP_VALUE_TYPE::FLOAT:
                case MP_VALUE_TYPE::UINT:
                case MP_VALUE_TYPE::INT:
                    action = MixerparameterAction::CHANGE;
                    break;
                case MP_VALUE_TYPE::STRING:
                    action = MixerparameterAction::NONE;
                    break;
            }

            return action;
        }

        /// @brief Get wether this Mixerparameter must not be in configfile.
        /// @return True if this Mixerparameter must not be in configfile.
        bool IsNoConfig()
        {
            return _no_config;
        }

        /// @brief Check if Set(), Change(), Toggle() and Reset() are allowed for this index. These
        /// functions are throwing exceptions otherwise, which terminates the whole program.
        bool IsChangeable(uint index)
        {
            return !readonly &&
                index < instances &&
                (value_type == MP_VALUE_TYPE::STRING ? index < value_string.size() : HasValue(index));
        }

        bool IsReadonly()
        {
            return readonly;
        }

        vector<float> Config_GetValue()
        {
            return value;
        }

        vector<String> Config_GetValueString()
        {
            return value_string;
        }

        void Config_SetValue(vector<float> newvalues)
        {
            value.clear();
            copy(newvalues.begin(), newvalues.end(), back_inserter(value));
        }

        void Config_SetValueString(vector<String> newvalues_string)
        {
            value_string.clear();
            copy(newvalues_string.begin(), newvalues_string.end(), back_inserter(value_string));
        }

        bool IsOSC()
        {
            return osc_path.length() > 0;
        }

        String GetOSC()
        {
            return osc_path;
        }

        bool IsClientParameter()
        {
            return clientParameter;
        }

        bool IsSilent()
        {
            return silent;
        }
};

}

template <>
struct glz::meta<OMC::Mixerparameter>
{
        using T = OMC::Mixerparameter;
        static constexpr auto value = glz::object(
            &T::parameter_id,
            &T::value //,            &T::value_string
        );
};


namespace glz
{
template <>
struct from<JSON, String>
{
        template <auto Opts>
        static void op(String& value, is_context auto&& ctx, auto&& it, auto&& end)
        {
            std::string str;
            parse<JSON>::op<Opts>(str, ctx, it, end);

            value = str.c_str();
        }
};

template <>
struct to<JSON, String>
{
        template <auto Opts>
        static void op(String& value, is_context auto&& ctx, auto&& b, auto&& ix) noexcept
        {
            serialize<JSON>::op<Opts>(value.c_str(), ctx, b, ix);
        }
};
}
