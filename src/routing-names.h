#pragma once

#include "defines.h"
#include "config.h"

using namespace std;

namespace OMC
{

// The three stages one after the other: FPGA -> DSP input -> channels -> DSP output -> FPGA. Every destination has exactly
// one source. Destinations are indexes, sources are values (0 = off) of the Mixerparameters, see FPGA_xxx and DSP_BUF_IDX_xxx
enum class ROUTING_STAGE
{
    FPGA,
    DSP_INPUT,
    DSP_OUTPUT
};

// Part of the sources or destinations, e.g. all XLR-inputs
struct sRoutingGroup
{
        const char* name;
        uint first;
        uint count;
};

// Names and connections of the signals, same behaviour as in the web interface
class RoutingNames
{
    public:

        explicit RoutingNames(Config* c) : config(c) {}

        static MP_ID Parameter(ROUTING_STAGE stage)
        {
            switch (stage)
            {
                case ROUTING_STAGE::FPGA: return MP_ID::ROUTING_FPGA;
                case ROUTING_STAGE::DSP_INPUT: return MP_ID::ROUTING_DSP_INPUT;
                default: return MP_ID::ROUTING_DSP_OUTPUT;
            }
        }

        static const vector<sRoutingGroup>& Targets(ROUTING_STAGE stage)
        {
            // constants of the FPGA-outputs are 1-based
            static const vector<sRoutingGroup> fpga = {
                {"DSP In", FPGA_OUTPUT_IDX_DSP - 1, 40}, {"XLR", FPGA_OUTPUT_IDX_XLR - 1, 16}, {"AUX", FPGA_OUTPUT_IDX_AUX - 1, 8}, {"Ultranet", FPGA_OUTPUT_IDX_ULTRANET - 1, 16},
                {"Card", FPGA_OUTPUT_IDX_CARD - 1, 32}, {"AES50 A", FPGA_OUTPUT_IDX_AES50A - 1, 48}, {"AES50 B", FPGA_OUTPUT_IDX_AES50B - 1, 48}};
            static const vector<sRoutingGroup> input = {{"Channels", DSP_INPUT_IDX_CHANNEL, 32}, {"AUX", DSP_INPUT_IDX_AUX, 8}};
            static const vector<sRoutingGroup> output = {{"DSP Out", DSP_OUTPUT_IDX_CHANNEL, 40}, {"FX Send", DSP_OUTPUT_IDX_FXSEND, 16}, {"DSP2", DSP_OUTPUT_IDX_LINUX_L, 8}};
            switch (stage)
            {
                case ROUTING_STAGE::FPGA: return fpga;
                case ROUTING_STAGE::DSP_INPUT: return input;
                default: return output;
            }
        }

        static const vector<sRoutingGroup>& Sources(ROUTING_STAGE stage)
        {
            static const vector<sRoutingGroup> fpga = {
                {"XLR", FPGA_INPUT_IDX_XLR, 32}, {"Card", FPGA_INPUT_IDX_CARD, 32}, {"AUX / Talkb.", FPGA_INPUT_IDX_AUX, 8}, {"DSP Out", FPGA_INPUT_IDX_DSP_RETURN, 40},
                {"AES50 A", FPGA_INPUT_IDX_AES50A, 48}, {"AES50 B", FPGA_INPUT_IDX_AES50B, 48}};
            static const vector<sRoutingGroup> dsp = {
                {"DSP In", DSP_BUF_IDX_DSPCHANNEL, 40}, {"FX 1-4", DSP_BUF_IDX_DSP2_FXRET, 8}, {"Mixbus", DSP_BUF_IDX_MIXBUS, 16}, {"FX 5-8", DSP_BUF_IDX_DSP2_FXINS, 8},
                {"Main / Matrix", DSP_BUF_IDX_MAINLEFT, 9}, {"DSP2 / Mon.", DSP_BUF_IDX_DSP2_AUX, 11}};
            return stage == ROUTING_STAGE::FPGA ? fpga : dsp;
        }

        String SourceName(ROUTING_STAGE stage, uint value)
        {
            if (value == 0)
            {
                return "Off";
            }
            if (stage != ROUTING_STAGE::FPGA)
            {
                if (value >= DSP_BUF_IDX_DSP2_FXRET && value < DSP_BUF_IDX_MIXBUS)
                {
                    return FxName(1, value - DSP_BUF_IDX_DSP2_FXRET);
                }
                if (value >= DSP_BUF_IDX_DSP2_FXINS && value < DSP_BUF_IDX_MAINLEFT)
                {
                    return FxName(5, value - DSP_BUF_IDX_DSP2_FXINS);
                }
            }
            String name = config->GetParameter(Parameter(stage))->GetOptionName(value);
            name.replace("FPGA -> ", "");
            name.replace("DSP2 -> ", "");
            return name;
        }

        String TargetName(ROUTING_STAGE stage, uint index)
        {
            if (stage == ROUTING_STAGE::DSP_INPUT)
            {
                return index < DSP_INPUT_IDX_AUX ? String("CH ") + String(index + 1) : String("AUX ") + String(index - DSP_INPUT_IDX_AUX + 1);
            }
            if (stage == ROUTING_STAGE::DSP_OUTPUT)
            {
                static const char* dsp2[] = {"Linux L", "Linux R", "AES/EBU L", "AES/EBU R", "Unused 5", "Unused 6", "Unused 7", "Analyzer"};
                if (index < DSP_OUTPUT_IDX_AUX)
                {
                    return String("DSP Out ") + String(index + 1);
                }
                if (index < DSP_OUTPUT_IDX_FXSEND)
                {
                    return String("DSP Aux ") + String(index - DSP_OUTPUT_IDX_AUX + 1);
                }
                if (index < DSP_OUTPUT_IDX_LINUX_L)
                {
                    return FxName(1, index - DSP_OUTPUT_IDX_FXSEND);
                }
                return dsp2[index - DSP_OUTPUT_IDX_LINUX_L];
            }
            if (index < FPGA_OUTPUT_IDX_ULTRANET - 1)
            {
                return String("XLR Out ") + String(index + 1);
            }
            if (index < FPGA_OUTPUT_IDX_CARD - 1)
            {
                return String("Ultranet ") + String(index - FPGA_OUTPUT_IDX_ULTRANET + 2);
            }
            if (index < FPGA_OUTPUT_IDX_AUX - 1)
            {
                return String("Card Out ") + String(index - FPGA_OUTPUT_IDX_CARD + 2);
            }
            if (index < FPGA_OUTPUT_IDX_AUX + 5)
            {
                return String("AUX Out ") + String(index - FPGA_OUTPUT_IDX_AUX + 2);
            }
            if (index < FPGA_OUTPUT_IDX_DSP - 1)
            {
                return index == FPGA_OUTPUT_IDX_AUX + 5 ? "C-Room L" : "C-Room R";
            }
            if (index < FPGA_OUTPUT_IDX_AES50A - 1)
            {
                return String("DSP In ") + String(index - FPGA_OUTPUT_IDX_DSP + 2);
            }
            if (index < FPGA_OUTPUT_IDX_AES50B - 1)
            {
                return String("A Out ") + String(index - FPGA_OUTPUT_IDX_AES50A + 2);
            }
            return String("B Out ") + String(index - FPGA_OUTPUT_IDX_AES50B + 2);
        }

        // where does the signal come from? Limited, as the user is able to connect a loop
        String PathTo(ROUTING_STAGE stage, uint value, uint depth = 0)
        {
            static const String arrow = String("  ") + LV_SYMBOL_RIGHT + "  ";
            const String name = SourceName(stage, value);
            if (depth < 4 && stage == ROUTING_STAGE::FPGA && value >= FPGA_INPUT_IDX_DSP_RETURN && value < FPGA_INPUT_IDX_AES50A)
            {
                return PathTo(ROUTING_STAGE::DSP_OUTPUT, config->GetUint(MP_ID::ROUTING_DSP_OUTPUT, value - FPGA_INPUT_IDX_DSP_RETURN), depth + 1) + arrow + name;
            }
            if (depth < 4 && stage != ROUTING_STAGE::FPGA && value >= DSP_BUF_IDX_DSPCHANNEL && value < DSP_BUF_IDX_DSP2_FXRET)
            {
                return PathTo(ROUTING_STAGE::FPGA, config->GetUint(MP_ID::ROUTING_FPGA, value - 1 + FPGA_OUTPUT_IDX_DSP - 1), depth + 1) + arrow + name;
            }
            return name;
        }

        // destinations of the group, connections in ascending order are combined: "1-8: XLR 1 - XLR 8"
        String Summary(ROUTING_STAGE stage, const sRoutingGroup& group, uint maxParts)
        {
            String text;
            uint parts = 0;
            for (uint i = 0; i < group.count;)
            {
                const uint source = config->GetUint(Parameter(stage), group.first + i);
                uint last = i;
                while (last + 1 < group.count && config->GetUint(Parameter(stage), group.first + last + 1) == (source == 0 ? 0 : source + (last + 1 - i)))
                {
                    // e.g. talkback follows after the AUX-inputs
                    if (source != 0 && WithoutLastWord(SourceName(stage, source)) != WithoutLastWord(SourceName(stage, source + (last + 1 - i))))
                    {
                        break;
                    }
                    last++;
                }
                if (source != 0)
                {
                    if (parts == maxParts)
                    {
                        return text + ", ...";
                    }
                    if (parts > 0)
                    {
                        text += ", ";
                    }
                    text += String(i + 1);
                    if (last > i)
                    {
                        text += String("-") + String(last + 1);
                    }
                    text += String(": ") + SourceName(stage, source);
                    if (last > i)
                    {
                        text += String("-") + LastWord(SourceName(stage, source + last - i));
                    }
                    parts++;
                }
                i = last + 1;
            }
            return parts > 0 ? text : String("Off");
        }

    private:

        Config* config;

        static String FxName(uint firstSlot, uint channel) { return String("FX ") + String(firstSlot + channel / 2) + (channel % 2 ? " R" : " L"); }
        static String WithoutLastWord(const String& text) { return text.substring(0, text.lastIndexOf(' ')); }
        static String LastWord(const String& text) { return text.substring(text.lastIndexOf(' ') + 1); }
};

}
