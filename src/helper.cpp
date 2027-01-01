/*
	____                  __   ______ ___
   / __ \                 \ \ / /___ \__ \
  | |  | |_ __   ___ _ __  \ V /  __) | ) |
  | |  | | '_ \ / _ \ '_ \  > <  |__ < / /
  | |__| | |_) |  __/ | | |/ . \ ___) / /_
   \____/| .__/ \___|_| |_/_/ \_\____/____|
		 | |
		 |_|

  OpenX32 - The OpenSource Operating System for the Behringer X32 Audio Mixing Console
  Copyright 2025 OpenMixerProject
  https://github.com/OpenMixerProject/OpenX32

  This program is free software; you can redistribute it and/or
  modify it under the terms of the GNU General Public License
  version 3 as published by the Free Software Foundation.

  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
  GNU General Public License for more details.
*/

#include <math.h>
#include <stdint.h>

// includes for reading IP-Address
#include <sys/stat.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "helper.h"

#include "defines.h"

namespace OMC
{

void Helper::Log(const char* format, ...)
{
    va_list args;
    va_start(args, format);

    vprintf(format, args);
    fflush(stdout); // immediately write to console!

    va_end(args);
}

void Helper::Error(const char* format, ...)
{
    va_list args;
    va_start(args, format);

    vprintf((String("ERROR: ") + String(format)).c_str(), args);
    fflush(stdout); // immediately write to console!

    va_end(args);
}

unsigned int Helper::Checksum(char* str)
{
    unsigned int sum = 0;
    while (*str)
    {
        sum += *str;
        str++;
    }
    return sum;
}

/// @brief Returns the device of the USB-thumbdrive, or 0 if there is none.
/// OpenX32 mounts it to /mnt/usb. A mounted directory is on another device than its parent.
dev_t Helper::GetUsbDevice()
{
    struct stat usb;
    struct stat parent;
    if (stat("/mnt/usb", &usb) != 0 || stat("/mnt", &parent) != 0 || usb.st_dev == parent.st_dev)
    {
        return 0;
    }
    return usb.st_dev;
}

int Helper::ReadConfig(const char* filename, const char* key, char* value_buffer, size_t buffer_size)
{
    FILE* file = NULL;
    char line[64];
    int found = -2;

    if (buffer_size == 0)
    {
        return -3;
    }
    value_buffer[0] = '\0'; // return an empty string if the key is not found

    // open file
    file = fopen(filename, "r");
    if (file == NULL)
    {
        // no configuration-file
        strncpy(value_buffer, "Mysterious", buffer_size - 1);
        value_buffer[buffer_size - 1] = '\0';
        return -1;
    }

    size_t key_len = strlen(key);
    char search_pattern[key_len + 2];
    snprintf(search_pattern, sizeof(search_pattern), "%s", key);

    // read file line by line
    while (fgets(line, sizeof(line), file) != NULL)
    {
        if (strncmp(line, search_pattern, strlen(search_pattern)) == 0)
        {
            char* value_start = line + strlen(search_pattern);

            // remove spaces (if any)
            while (*value_start == ' ' || *value_start == '\t')
            {
                value_start++;
            }

            // remove unwanted characters from the end
            char* newline_pos = strchr(value_start, '\n');
            if (newline_pos != NULL)
            {
                *newline_pos = '\0';
            }
            char* cr_pos = strchr(value_start, '\r');
            if (cr_pos != NULL)
            {
                *cr_pos = '\0';
            }

            // copy value to buffer
            size_t value_len = strlen(value_start);
            if (value_len >= buffer_size)
            {
                found = -3; // buffer to small
                break;
            }
            strncpy(value_buffer, value_start, buffer_size - 1);
            value_buffer[buffer_size - 1] = '\0';
            found = 0; // success
            break; // value found. End loop
        }
    }
    fclose(file);

    return found;
}

float Helper::Fadervalue2dBfs(uint16_t faderValue)
{
    // X32 uses three different scales on fader. This function converters
    // the linear RAW-fader-value into a dBfs value matching the silk-screen
    // of the faders
    const uint16_t FADER_MAX = 4095;
    //const uint16_t FADER_0DB = (uint16_t)(0.75 * FADER_MAX);  // unused
    const uint16_t FADER_MINUS_10DB = (uint16_t)(0.5 * FADER_MAX);
    const uint16_t FADER_MINUS_30DB = (uint16_t)(0.25 * FADER_MAX);
    const uint16_t FADER_MINUS_INFDB = 0;

    if (faderValue <= FADER_MINUS_INFDB)
    {
        return VOLUME_MIN;
    }

    // Group A: +10 dBfs to -10 dBfs (Fader from 4095 to FADER_MINUS_10DB)
    if (faderValue >= FADER_MINUS_10DB)
    {
        // linear interpolation between -10 dBfs and +10 dBfs
        // Range: 20 dBfs
        float range_fader = FADER_MAX - FADER_MINUS_10DB;
        float position_fader = faderValue - FADER_MINUS_10DB;
        float interpolated_dbfs = (position_fader / range_fader) * 20.0 - 10.0;
        return interpolated_dbfs;
    }
    // Group B: -10 dBfs to -30 dBfs (Fader from FADER_MINUS_10DB to FADER_MINUS_30DB)
    else if (faderValue > FADER_MINUS_30DB && faderValue < FADER_MINUS_10DB)
    {
        // linear interpolation between -30 dBfs and -10 dBfs
        // Range: 20 dBfs
        float range_fader = FADER_MINUS_10DB - FADER_MINUS_30DB;
        float position_fader = faderValue - FADER_MINUS_30DB;
        float interpolated_dbfs = (position_fader / range_fader) * 20.0 - 30.0;
        return interpolated_dbfs;
    }
    // Group C: -30 dBfs to -70 dBfs (-inf) (Fader from FADER_MINUS_30DB to FADER_MINUS_INFDB)
    else
    {
        // linear interpolation between -70 dBfs and -30 dBfs
        // Range: 40 dBfs
        float range_fader = FADER_MINUS_30DB - FADER_MINUS_INFDB;
        float position_fader = faderValue - FADER_MINUS_INFDB;
        float interpolated_dbfs = (position_fader / range_fader) * 40.0 - 70.0;
        return interpolated_dbfs;
    }
}

float Helper::Fadervalue2DMX(uint16_t fadervalue)
{
    return (float)fadervalue * (255.0f / 4095.0f);
}

uint16_t Helper::Oscvalue2Fadervalue(float oscValue)
{
    return (uint16_t)(oscValue * 0x0FFF);
}

float Helper::Fadervalue2Oscvalue(uint16_t faderValue)
{
    return (float)faderValue / (float)0x0FFF;
}

float Helper::Dbfs2Oscvalue(float dbfsValue)
{
    return Fadervalue2Oscvalue(Dbfs2Fader(dbfsValue));
}


/*

30.60.2026 - Generated using Google Gemini and modified by https://github.com/schulz-alexander:

Wandelt einen Spitzenwert ohne log10() mittels binärer Suche in einer Tabelle in dBFS um
(abgerundet auf ganze dB, 6 = Übersteuerung, -120 = kein Signal)

*/
int Helper::get_dbfs_from_peak_arm_opt(uint32_t raw_sample)
{
    // raw_sample ist bereits der Betrag des Spitzenwertes und kann bei Übersteuerung größer
    // als 0x7FFFFFFF werden, darf also nicht als vorzeichenbehafteter Wert behandelt werden
    const uint32_t peak = raw_sample;

    // Randbereiche direkt abfangen
    if (peak >= dbfs_lut[0])
        return 6;
    if (peak <= dbfs_lut[66])
        return -120;

    // Binäre Suche nach dem ersten Eintrag, der nicht größer als der Spitzenwert ist
    // (maximal 7 Durchläufe für 67 Einträge)
    int lo = 1;
    int hi = 66;
    while (lo < hi)
    {
        int mid = (lo + hi) >> 1;
        if (peak >= dbfs_lut[mid])
        {
            hi = mid;
        }
        else
        {
            lo = mid + 1;
        }
    }

    // Rückgabe gemappt auf dBFS (6 - Index)
    return 6 - lo;
}

int Helper::GetVuPixelsNonLinear(int dbfs)
{
    const uint8_t dbfs_to_pixel_lut[61] = {
        0,  /* -60 dBFS (0.0 px) */
        0,  /* -59 dBFS */
        1,  /* -58 dBFS */
        1,  /* -57 dBFS */
        1,  /* -56 dBFS */
        2,  /* -55 dBFS */
        2,  /* -54 dBFS */
        3,  /* -53 dBFS */
        3,  /* -52 dBFS */
        3,  /* -51 dBFS */
        4,  /* -50 dBFS */
        4,  /* -49 dBFS */
        5,  /* -48 dBFS */
        5,  /* -47 dBFS */
        5,  /* -46 dBFS */
        6,  /* -45 dBFS */
        6,  /* -44 dBFS */
        7,  /* -43 dBFS */
        7,  /* -42 dBFS */
        7,  /* -41 dBFS */
        8,  /* -40 dBFS */
        8,  /* -39 dBFS */
        9,  /* -38 dBFS */
        9,  /* -37 dBFS */
        9,  /* -36 dBFS */
        10, /* -35 dBFS */
        10, /* -34 dBFS */
        10, /* -33 dBFS */
        10, /* -32 dBFS */
        10, /* -31 dBFS */
        10, /* -30 dBFS (5.0 px) */ // Dein Stützpunkt
        11, /* -29 dBFS */
        12, /* -28 dBFS */
        13, /* -27 dBFS */
        14, /* -26 dBFS */
        15, /* -25 dBFS */
        16, /* -24 dBFS */
        17, /* -23 dBFS */
        17, /* -22 dBFS */
        18, /* -21 dBFS */
        19, /* -20 dBFS */
        20, /* -119 dBFS */
        21, /* -18 dBFS (10.5 px) */ // Dein Stützpunkt
        23, /* -17 dBFS */
        24, /* -16 dBFS */
        26, /* -15 dBFS */
        28, /* -14 dBFS */
        29, /* -13 dBFS */
        31, /* -12 dBFS (15.5 px) */ // Dein Stützpunkt
        33, /* -11 dBFS */
        35, /* -10 dBFS */
        37, /* -9 dBFS */
        38, /* -8 dBFS */
        40, /* -7 dBFS */
        42, /* -6 dBFS (21.0 px) */  // Dein Stützpunkt
        45, /* -5 dBFS */
        49, /* -4 dBFS */
        52, /* -3 dBFS (26.0 px) */  // Dein Stützpunkt
        55, /* -2 dBFS */
        57, /* -1 dBFS */
        60 /* 0 dBFS (30.0 px) */  // Dein Stützpunkt
    };

    // 2. Auf den GUI-Bereich begrenzen
    if (dbfs > 0)
        dbfs = 0;
    if (dbfs < -60)
        dbfs = -60;

    // 3. Versatz einrechnen, sodass -60 dBFS -> Index 0 wird
    int lut_index = dbfs + 60;

    // 4. Skalierten Pixelwert aus der Tabelle holen
    int scaled_pixels = dbfs_to_pixel_lut[lut_index];

    // 5. Zurückskalieren (Division durch 2) mittels schnellem Bit-Shift nach rechts.
    // Falls deine GUI-Engine Fließkommazahlen für Pixel erlaubt (z.B. Qt/QML oder Cairo),
    // könntest du hier auch: return (float)scaled_pixels / 2.0f; nutzen.
    return scaled_pixels >> 1;
}

// komplett sprungfreier (branchless) und ungerollter C-Code
uint8_t Helper::GetMeter6Info(int dbfs)
{
    uint8_t bitfield = 0;

    // Jedes 'if' wird vom ARM-Compiler in einen einzigen, bedingten Befehl (ORRGE) übersetzt.
    if (dbfs >= -60)
        bitfield |= 0b00000001; // Bit 0
    if (dbfs >= -30)
        bitfield |= 0b00000010; // Bit 1
    if (dbfs >= -18)
        bitfield |= 0b00000100; // Bit 2
    if (dbfs >= -12)
        bitfield |= 0b00001000; // Bit 3
    if (dbfs >= -6)
        bitfield |= 0b00010000; // Bit 4
    if (dbfs >= -1)
        bitfield |= 0b00100000; // Bit 5

    return bitfield;
}

// komplett sprungfreier (branchless) und ungerollter C-Code
uint8_t Helper::GetMeter8Info(int dbfs)
{
    uint8_t bitfield = 0;

    // Jedes 'if' wird vom ARM-Compiler in einen einzigen, bedingten Befehl (ORRGE) übersetzt.
    if (dbfs >= -60)
        bitfield |= 0x01; // Bit 0
    if (dbfs >= -30)
        bitfield |= 0x02; // Bit 1
    if (dbfs >= -18)
        bitfield |= 0x04; // Bit 2
    if (dbfs >= -12)
        bitfield |= 0x08; // Bit 3
    if (dbfs >= -9)
        bitfield |= 0x10; // Bit 4
    if (dbfs >= -6)
        bitfield |= 0x20; // Bit 5
    if (dbfs >= -3)
        bitfield |= 0x40; // Bit 6
    if (dbfs >= -1)
        bitfield |= 0x80; // Bit 7

    return bitfield;
}

// komplett sprungfreier (branchless) und ungerollter C-Code
uint32_t Helper::GetMeter18Info(int dbfs)
{
    uint32_t bitfield = 0;

    // Jedes 'if' wird vom ARM-Compiler in einen einzigen, bedingten Befehl (ORRGE) übersetzt.
    if (dbfs >= main_led_lut_18[0])
        bitfield |= (1UL << 0);  // -45 dBFS
    if (dbfs >= main_led_lut_18[1])
        bitfield |= (1UL << 1);  // -42 dBFS
    if (dbfs >= main_led_lut_18[2])
        bitfield |= (1UL << 2);  // -39 dBFS
    if (dbfs >= main_led_lut_18[3])
        bitfield |= (1UL << 3);  // -36 dBFS
    if (dbfs >= main_led_lut_18[4])
        bitfield |= (1UL << 4);  // -33 dBFS
    if (dbfs >= main_led_lut_18[5])
        bitfield |= (1UL << 5);  // -30 dBFS
    if (dbfs >= main_led_lut_18[6])
        bitfield |= (1UL << 6);  // -27 dBFS
    if (dbfs >= main_led_lut_18[7])
        bitfield |= (1UL << 7);  // -24 dBFS
    if (dbfs >= main_led_lut_18[8])
        bitfield |= (1UL << 8); // -21 dBFS
    if (dbfs >= main_led_lut_18[9])
        bitfield |= (1UL << 9);  // -18 dBFS
    if (dbfs >= main_led_lut_18[10])
        bitfield |= (1UL << 10); // -15 dBFS
    if (dbfs >= main_led_lut_18[11])
        bitfield |= (1UL << 11); // -12 dBFS
    if (dbfs >= main_led_lut_18[12])
        bitfield |= (1UL << 12); // -10 dBFS
    if (dbfs >= main_led_lut_18[13])
        bitfield |= (1UL << 13); // -8 dBFS
    if (dbfs >= main_led_lut_18[14])
        bitfield |= (1UL << 14); // -6 dBFS
    if (dbfs >= main_led_lut_18[15])
        bitfield |= (1UL << 15); // -4 dBFS
    if (dbfs >= main_led_lut_18[16])
        bitfield |= (1UL << 16); // -2 dBFS
    if (dbfs >= main_led_lut_18[17])
        bitfield |= (1UL << 17); //  0 dBFS

    return bitfield;
}

// komplett sprungfreier (branchless) und ungerollter C-Code
uint32_t Helper::GetMeter24Info(int dbfs)
{
    uint32_t bitfield = 0;

    // Jedes 'if' wird vom ARM-Compiler in einen einzigen, bedingten Befehl (ORRGE) übersetzt.
    if (dbfs >= main_led_lut_24[0])
        bitfield |= (1UL << 0);  // -57 dBFS
    if (dbfs >= main_led_lut_24[1])
        bitfield |= (1UL << 1);  // -54 dBFS
    if (dbfs >= main_led_lut_24[2])
        bitfield |= (1UL << 2);  // -51 dBFS
    if (dbfs >= main_led_lut_24[3])
        bitfield |= (1UL << 3);  // -48 dBFS
    if (dbfs >= main_led_lut_24[4])
        bitfield |= (1UL << 4);  // -45 dBFS
    if (dbfs >= main_led_lut_24[5])
        bitfield |= (1UL << 5);  // -42 dBFS
    if (dbfs >= main_led_lut_24[6])
        bitfield |= (1UL << 6);  // -39 dBFS
    if (dbfs >= main_led_lut_24[7])
        bitfield |= (1UL << 7);  // -36 dBFS
    if (dbfs >= main_led_lut_24[8])
        bitfield |= (1UL << 8);  // -33 dBFS
    if (dbfs >= main_led_lut_24[9])
        bitfield |= (1UL << 9);  // -30 dBFS
    if (dbfs >= main_led_lut_24[10])
        bitfield |= (1UL << 10); // -27 dBFS
    if (dbfs >= main_led_lut_24[11])
        bitfield |= (1UL << 11); // -24 dBFS
    if (dbfs >= main_led_lut_24[12])
        bitfield |= (1UL << 12); // -21 dBFS
    if (dbfs >= main_led_lut_24[13])
        bitfield |= (1UL << 13); // -18 dBFS
    if (dbfs >= main_led_lut_24[14])
        bitfield |= (1UL << 14); // -15 dBFS
    if (dbfs >= main_led_lut_24[15])
        bitfield |= (1UL << 15); // -12 dBFS
    if (dbfs >= main_led_lut_24[16])
        bitfield |= (1UL << 16); // -10 dBFS
    if (dbfs >= main_led_lut_24[17])
        bitfield |= (1UL << 17);
    if (dbfs >= main_led_lut_24[18])
        bitfield |= (1UL << 18);
    if (dbfs >= main_led_lut_24[19])
        bitfield |= (1UL << 19);
    if (dbfs >= main_led_lut_24[20])
        bitfield |= (1UL << 20);
    if (dbfs >= main_led_lut_24[21])
        bitfield |= (1UL << 21);
    if (dbfs >= main_led_lut_24[22])
        bitfield |= (1UL << 22);
    if (dbfs >= main_led_lut_24[23])
        bitfield |= (1UL << 23);

    return bitfield;
}


uint16_t Helper::Dbfs2Fader(float dbfsValue)
{
    const uint16_t FADER_MAX = 4095;
    //const uint16_t FADER_0DB = (uint16_t)(0.75 * FADER_MAX); // unused
    const uint16_t FADER_MINUS_10DB = (uint16_t)(0.5 * FADER_MAX);
    const uint16_t FADER_MINUS_30DB = (uint16_t)(0.25 * FADER_MAX);
    const uint16_t FADER_MINUS_INFDB = 0;

    // Group A: +10 dBfs to -10 dBfs
    if (dbfsValue >= -10.0f)
    {
        // Interpolate between FADER_MINUS_10DB and FADER_MAX
        // dBfs range: -10 to +10 (20 dB)
        float normalized_dbfs = (dbfsValue + 10.0f) / 20.0f;
        uint16_t fader_value = FADER_MINUS_10DB + (uint16_t)(normalized_dbfs * (FADER_MAX - FADER_MINUS_10DB));
        if (fader_value > FADER_MAX)
            return FADER_MAX;
        return fader_value;
    }
    // Group B: -10 dBfs to -30 dBfs
    else if (dbfsValue >= -30.0f)
    {
        // Interpolate between FADER_MINUS_30DB and FADER_MINUS_10DB
        // dBfs range: -30 to -10 (20 dB)
        float normalized_dbfs = (dbfsValue + 30.0f) / 20.0f;
        uint16_t fader_value = FADER_MINUS_30DB + (uint16_t)(normalized_dbfs * (FADER_MINUS_10DB - FADER_MINUS_30DB));
        if (fader_value > FADER_MINUS_10DB)
            return FADER_MINUS_10DB - 1; // -1 to avoid crossing into the next group
        return fader_value;
    }
    // Group C: -30 dBfs to -70 dBfs (-inf)
    else
    {
        // Interpolate between FADER_MINUS_INFDB and FADER_MINUS_30DB
        // dBfs range: -70 to -30 (40 dB)
        if (dbfsValue <= -70.0f)
        {
            return FADER_MINUS_INFDB;
        }
        float normalized_dbfs = (dbfsValue + 70.0f) / 40.0f;
        uint16_t fader_value = FADER_MINUS_INFDB + (uint16_t)(normalized_dbfs * (FADER_MINUS_30DB - FADER_MINUS_INFDB));
        if (fader_value > FADER_MINUS_30DB)
            return FADER_MINUS_30DB - 1;
        return fader_value;
    }
}

uint16_t Helper::DMX2Fadervalue(float DMXValue)
{
    return uint16_t((DMXValue * 4095.0f) / 255.0f);
}

long Helper::GetFileSize(const char* filename)
{
    struct stat st;
    if (stat(filename, &st) == 0)
    {
        return st.st_size;
    }
    return -1; // error
}

String Helper::FormatFileSize(uint sizeByte, uint digits)
{
    if (sizeByte < 1024)
    {
        return String(sizeByte) + " Byte";
    }
    else if (sizeByte < (1024 * 1024))
    {
        return String((float)sizeByte / 1024.0f, digits) + " kB";
    }
    else if (sizeByte < (1024 * 1024 * 1024))
    {
        return String((float)sizeByte / (1024.0f * 1024.0f), digits) + " MB";
    }
    else
    {
        return String((float)sizeByte / (1024.0f * 1024.0f * 1024.0f), digits) + " GB";
    }
}

void Helper::ReverseBitOrderArray(uint8_t* data, uint32_t len)
{
    // reverse bits in array
    uint32_t* pData = (uint32_t*)data;
    for (uint32_t i = 0; i < (len / 4); i++)
    {
        *pData = ReverseBitOrder_uint32(*pData);
        pData++;
    }
}

uint32_t Helper::ReverseBitOrder_uint32(uint32_t n)
{
    n = ((n >> 1) & 0x55555555) | ((n & 0x55555555) << 1);
    n = ((n >> 2) & 0x33333333) | ((n & 0x33333333) << 2);
    n = ((n >> 4) & 0x0F0F0F0F) | ((n & 0x0F0F0F0F) << 4);
    n = ((n >> 8) & 0x00FF00FF) | ((n & 0x00FF00FF) << 8);
    n = (n >> 16) | (n << 16);
    return n;
}

// saturates a float-value to a specific minimum and maximum value
float Helper::Saturate(float value, float min, float max)
{
    if (value > max)
    {
        return max;
    }
    else if (value < min)
    {
        return min;
    }
    else
    {
        return value;
    }
}

String Helper::MixerparameterAction2String(MixerparameterAction action)
{
    using enum MixerparameterAction;

    switch (action)
    {
        case NONE:
            return "None";
        case CUSTOM:
            return "Custom";
        case REFRESH:
            return "Refresh";
        case SET:
            return "Set";
        case SET_TO_INDEX:
            return "Set To Index";
        case SET_ON_INDEX:
            return "Set On Index";
        case SET__MP_INDIRECT__SELECTED_CHANNEL:
            return "Set SC Indirect";
        case SET_SELECTED_CHANNEL:
            return "Set SC";
        case CHANGE:
            return "Change";
        case CHANGE_SELECTED_CHANNEL:
            return "Change Selected Channel";
        case CHANGE__MP_INDIRECT__SELECTED_CHANNEL:
            return "Change SC Indirect";
        case TOGGLE:
            return "Toggle";
        case TOGGLE_SELECTED_CHANNEL:
            return "Toggle Selected Channel";
        case PUSH:
            return "Push";
        case RESET:
            return "Reset";
        case RESET_SELECTED_CHANNEL:
            return "Reset SC";
        case LCD_Channel:
            return "LCD Channel";
        case LCD_Assign:
            return "LCD Assign";
        case LCD_Artnet:
            return "LCD Artnet";
        case LCD_Utility:
            return "LCD Utility";
        case VUMETER:
            return "VUMETER";
        case DMX:
            return "DMX";
        case CLEAR_SOLO:
            return "Clear Solo";
        default:
            return String("Unknown MixerparameterAction: ") + String((uint)action);
    }
}

String Helper::MixerparameterCategoryToString(MP_CAT cat)
{
    using enum MP_CAT;

    switch (cat)
    {
        case NONE:
            return "None";
        case SETTING:
            return "Setting";
        case ROUTING:
            return "Routing";
        case STATE:
            return "State";
        case GLOBAL:
            return "Global";
        case CHANNEL:
            return "Channel";
        case CHANNEL_GATE:
            return "Ch Gate";
        case CHANNEL_EQ:
            return "Ch EQ";
        case CHANNEL_DYNAMICS:
            return "Ch Dynamics";
        case CHANNEL_SENDS:
            return "Ch Sends";
        case DISPLAY:
            return "Display";
        case DMX:
            return "DMX";
        default:
            return String("Unknown Mixerparameter Category: ") + String((uint)cat);
    }
}

String Helper::getIpAddress()
{
    struct ifaddrs* ifAddrStruct = NULL;
    struct ifaddrs* ifa = NULL;
    void* tmpAddrPtr = NULL;
    String result = "";

    getifaddrs(&ifAddrStruct);
    for (ifa = ifAddrStruct; ifa != NULL; ifa = ifa->ifa_next)
    {
        if ((!ifa->ifa_addr) || (String(ifa->ifa_name) == "lo"))
        {
            continue;
        }
        if (ifa->ifa_addr->sa_family == AF_INET)
        {
            // check if its a valid IP4 Address
            tmpAddrPtr = &((struct sockaddr_in*)ifa->ifa_addr)->sin_addr;
            char addressBuffer[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, tmpAddrPtr, addressBuffer, INET_ADDRSTRLEN);
            //printf("%s IP Address %s\n", ifa->ifa_name, addressBuffer);
            result = addressBuffer;
            break;
            /*
		} else if (ifa->ifa_addr->sa_family == AF_INET6) { // check it is IP6
			// is a valid IP6 Address
			tmpAddrPtr=&((struct sockaddr_in6 *)ifa->ifa_addr)->sin6_addr;
			char addressBuffer[INET6_ADDRSTRLEN];
			inet_ntop(AF_INET6, tmpAddrPtr, addressBuffer, INET6_ADDRSTRLEN);
			printf("%s IP Address %s\n", ifa->ifa_name, addressBuffer);
*/
        }
    }
    if (ifAddrStruct != NULL)
        freeifaddrs(ifAddrStruct);
    return result;
}

bool Helper::IsInChannelBlock(uint8_t index, X32_VCHANNEL_BLOCK block)
{
    uint8_t blocksize = 0;
    switch (block)
    {
        case X32_VCHANNEL_BLOCK::NORMAL:
            {
                blocksize = (uint)X32_VCHANNEL_BLOCK_SIZE::NORMAL;
                break;
            }
        case X32_VCHANNEL_BLOCK::AUX:
            {
                blocksize = (uint)X32_VCHANNEL_BLOCK_SIZE::AUX;
                break;
            }
        case X32_VCHANNEL_BLOCK::FXRET:
            {
                blocksize = (uint)X32_VCHANNEL_BLOCK_SIZE::FXRET;
                break;
            }
        case X32_VCHANNEL_BLOCK::BUS:
            {
                blocksize = (uint)X32_VCHANNEL_BLOCK_SIZE::BUS;
                break;
            }
        case X32_VCHANNEL_BLOCK::MATRIX:
            {
                blocksize = (uint)X32_VCHANNEL_BLOCK_SIZE::MATRIX;
                break;
            }
        case X32_VCHANNEL_BLOCK::SPECIAL:
            {
                blocksize = (uint)X32_VCHANNEL_BLOCK_SIZE::SPECIAL;
                break;
            }
        case X32_VCHANNEL_BLOCK::MAINSUB:
            {
                blocksize = (uint)X32_VCHANNEL_BLOCK_SIZE::MAINSUB;
                break;
            }
        case X32_VCHANNEL_BLOCK::DCA:
            {
                blocksize = (uint)X32_VCHANNEL_BLOCK_SIZE::DCA;
                break;
            }
        case X32_VCHANNEL_BLOCK::MAIN:
            {
                blocksize = (uint)X32_VCHANNEL_BLOCK_SIZE::MAIN;
                break;
            }
    }
    return (index >= (uint)block) && (index < ((uint)block + blocksize));
}

/// @brief Index of the EQ and compressor of a bus in DSP1.
/// @return 0..15 = Mixbus, 16..21 = Matrix, 22 = Main Left (23 = Main Right), 24 = Main Sub, -1 = this vchannel is not a bus
int Helper::GetDspBusIndex(uint chanIndex)
{
    if (IsInChannelBlock(chanIndex, X32_VCHANNEL_BLOCK::BUS))
    {
        return chanIndex - (uint)X32_VCHANNEL_BLOCK::BUS;
    }
    if (IsInChannelBlock(chanIndex, X32_VCHANNEL_BLOCK::MATRIX))
    {
        return MAX_BUSSES + (chanIndex - (uint)X32_VCHANNEL_BLOCK::MATRIX);
    }
    if (chanIndex == (uint)X32_VCHANNEL_BLOCK::MAIN)
    {
        return MAX_BUSSES + MAX_MATRIX;
    }
    if (chanIndex == (uint)X32_VCHANNEL_BLOCK::MAINSUB)
    {
        return MAX_BUSSES + MAX_MATRIX + 2;
    }
    return -1;
}

/// @brief Number of EQ-bands of a vchannel, 0 = no EQ (e.g. DCA)
uint Helper::GetEqBandCount(uint chanIndex)
{
    if (chanIndex < (uint)X32_VCHANNEL_BLOCK::BUS)
    {
        return CHANNEL_EQ_BANDS;
    }
    return (GetDspBusIndex(chanIndex) >= 0) ? BUS_EQ_BANDS : 0;
}

bool Helper::HasLowcut(uint chanIndex)
{
    return chanIndex < (uint)X32_VCHANNEL_BLOCK::FXRET;
}

bool Helper::HasGate(uint chanIndex)
{
    return chanIndex < (uint)X32_VCHANNEL_BLOCK::AUX;
}

bool Helper::HasDynamics(uint chanIndex)
{
    return (chanIndex < (uint)X32_VCHANNEL_BLOCK::AUX) || (GetDspBusIndex(chanIndex) >= 0);
}

vector<string> Helper::split(string s, string delimiter)
{
    size_t pos_start = 0, pos_end, delim_len = delimiter.length();
    string token;
    vector<string> res;

    while ((pos_end = s.find(delimiter, pos_start)) != string::npos)
    {
        token = s.substr(pos_start, pos_end - pos_start);
        pos_start = pos_end + delim_len;
        res.push_back(token);
    }

    res.push_back(s.substr(pos_start));
    return res;
}


void Helper::starttimer(uint8_t timer)
{
    // timer is already running -> restart it
    if (timers.count(timer))
    {
        delete timers[timer];
    }

    plf::nanotimer* t = new plf::nanotimer();
    timers[timer] = t;
    t->start();
}

void Helper::stoptimer(uint8_t timer, const char* description)
{

    if (!timers.count(timer))
    {
        return;
    }

    plf::nanotimer* t = timers.at(timer);
    double results = t->get_elapsed_ms();

    timers.erase(timer);
    delete (t);

    printf("Timing %s: %fms\n", description, results);
}

uint8_t Helper::value2percent(float value, float value_min, float value_max)
{
    float onehundredpercent = value_max - value_min;
    float value_normiert = value - value_min;
    float onepercent = onehundredpercent / 100.0f;
    return value_normiert / onepercent;
}

uint8_t Helper::value2percent(uint8_t value, uint8_t value_min, uint8_t value_max)
{
    uint8_t onehundredpercent = value_max - value_min;
    uint8_t value_normiert = value - value_min;
    float onepercent = onehundredpercent / 100.0f;
    return value_normiert / onepercent;
}

uint8_t Helper::value2percent(int8_t value, int8_t value_min, int8_t value_max)
{
    uint8_t onehundredpercent = value_max - value_min;
    uint8_t value_normiert = value - value_min;
    float onepercent = onehundredpercent / 100.0f;
    return value_normiert / onepercent;
}

String Helper::intToHex(uint32_t val, uint8_t outputLength)
{
    String hexString;
    for (int8_t shift = outputLength * sizeof(val) - 4; shift >= 0; shift -= 4)
    {
        uint8_t hexDigit = (val >> shift) & 0xF;
        hexString += String(hexDigit, HEX);
    }
    return hexString;
}

uint32_t Helper::hexToInt(String hexString)
{
    char c[hexString.length() + 1];
    hexString.toCharArray(c, hexString.length() + 1);
    // strtol() is limited to 0x7FFFFFFF on 32-bit systems
    return strtoul(c, NULL, 16);
}

String Helper::split(String s, char parser, int index)
{
    String rs = "";
    int parserCnt = 0;
    int rFromIndex = 0, rToIndex = -1;
    while (index >= parserCnt)
    {
        rFromIndex = rToIndex + 1;
        rToIndex = s.indexOf(parser, rFromIndex);
        if (index == parserCnt)
        {
            if (rToIndex == 0 || rToIndex == -1)
                return "";
            return s.substring(rFromIndex, rToIndex);
        }
        else
            parserCnt++;
    }
    return rs;
}

uint Helper::getNumberOfEntries(String s, char separator)
{
    uint entries = 0;
    for (uint i = 0; i < s.length(); i++)
    {
        if (s[i] == separator)
            entries++;
    }
    return entries;
}

// convert seconds to string of hour, minute and seconds
String Helper::secondsToHmsHuman(uint32_t seconds)
{
    unsigned int tme = 0;
    tme = seconds;

    int hr = tme / 3600;                        //Number of seconds in an hour
    int mins = (tme - hr * 3600) / 60;              //Remove the number of hours and calculate the minutes.
    int sec = tme - hr * 3600 - mins * 60;            //Remove the number of hours and minutes, leaving only seconds.
    sec %= 60;
    mins %= 60;
    hr %= 24;

    if (seconds < 60)
    {
        // show only seconds
        return String(sec) + "s";
    }
    else if (seconds < 3600)
    {
        return (String(mins) + "min " + String(sec) + "s");
    }
    else
    {
        return (String(hr) + "h " + String(mins) + "min " + String(sec) + "s");
    }
}

String Helper::secondsToHmsTechnical(uint32_t seconds, bool withDots)
{
    unsigned int tme = 0;
    tme = seconds;

    int hr = tme / 3600;                        //Number of seconds in an hour
    int mins = (tme - hr * 3600) / 60;              //Remove the number of hours and calculate the minutes.
    int sec = tme - hr * 3600 - mins * 60;            //Remove the number of hours and minutes, leaving only seconds.
    sec %= 60;
    mins %= 60;
    hr %= 24;

    String s_hr;
    String s_min;
    String s_sec;
    if (hr < 10)
    {
        s_hr = "0" + String(hr);
    }
    else
    {
        s_hr = String(hr);
    }
    if (mins < 10)
    {
        s_min = "0" + String(mins);
    }
    else
    {
        s_min = String(mins);
    }
    if (sec < 10)
    {
        s_sec = "0" + String(sec);
    }
    else
    {
        s_sec = String(sec);
    }

    if (withDots)
    {
        return (s_hr + ":" + s_min + ":" + s_sec);
    }
    else
    {
        return (s_hr + s_min + s_sec);
    }
}

String Helper::intToStringTwoDigits(int value)
{
    String result;

    if (value < 10)
        result = "0" + String(value);
    else
        result = String(value);

    return result;
}

String Helper::intToHexString(int value)
{
    String result;

    if (value < 0x10)
        result = '0' + String(value, HEX);
    else
        result = String(value, HEX);

    return result;
}

float Helper::rescale(float input, float inputMin, float inputMax, float outputMin, float outputMax)
{
    // Verhindert Division durch Null, falls der Eingangsbereich ungültig ist
    if (inputMax == inputMin)
    {
        return outputMin;
    }

    // Die eigentliche Skalierungsformel
    return (input - inputMin) * (outputMax - outputMin) / (inputMax - inputMin) + outputMin;
}

int32_t Helper::rescale(int32_t input, int32_t inputMin, int32_t inputMax, int32_t outputMin, int32_t outputMax)
{
    if (inputMax == inputMin)
    {
        return outputMin;
    }

    int32_t inputRange = inputMax - inputMin;
    int32_t outputRange = outputMax - outputMin;
    int32_t inputDiff = input - inputMin;

    // Direktes Abschneiden ohne Rundung für maximale CPU-Zyklen-Ersparnis
    return (inputDiff * outputRange) / inputRange + outputMin;
}

float Helper::db2lin(float dB)
{
    return powf(10.0f, dB / 20.0f);
}

int Helper::CheckBoundaries(int value, int amount, int lowerbound, int upperbound)
{
    int value_new = value + amount;

    if (value_new < lowerbound)
    {
        value_new = lowerbound;
    }

    if (value_new > upperbound)
    {
        value_new = upperbound;
    }

    return value_new;
}

uint8_t Helper::CalculateWingChecksum(const uint8_t* payload, size_t len)
{
    unsigned int sum = 0;
    for (size_t i = 0; i < len; ++i)
    {
        sum = (sum + payload[i]) & 0xffu;
    }
    return (uint8_t)(((sum & 0xffu) ^ (len & 0xffu)) | 0x80u);
}

String Helper::RoutingGetOutputNameByIndex(uint8_t index)
{
    /*
    // 64 DSP-output-channels:
    // 1-32		Main-Output to FPGA
    // 33-40	Aux-Output to FPGA
    // 41-56	FX-Sends 1-16 to DSP2
    // 57-64	FX-Aux to DSP2
*/
    if ((index >= 1) && (index <= 32))
    {
        return String("DSP Out ") + index;
    }
    else if ((index >= 33) && (index <= 40))
    {
        return String("DSP AuxOut ") + (index - 32);
    }
    else if ((index >= 41) && (index <= 56))
    {
        return String("FX SendOut ") + (index - 40);
        // the following channels are FX AUX Send 1-8 to DSP2
    }
    else if ((index == 57))
    {
        return String("Linux Audio L");
    }
    else if ((index == 58))
    {
        return String("Linux Audio R");
    }
    else if ((index == 59))
    {
        return String("AES/EBU Out L");
    }
    else if ((index == 60))
    {
        return String("AES/EBU Out R");
    }
    else if ((index == 61))
    {
        return String("Unused Ch 5");
    }
    else if ((index == 62))
    {
        return String("Unused Ch 6");
    }
    else if ((index == 63))
    {
        return String("Unused Ch 7");
    }
    else if (index == 64)
    {
        return String("RTA Source");
    }

    return "???";
}

}
