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

#include "card.h"

#include <algorithm>
#include <ctime>

#include "../lib_ext/doctest/doctest/doctest.h"

namespace OMC
{

using namespace std::chrono_literals;

static constexpr uint TIMEOUT = 1000;           // ms
static constexpr uint TIMEOUT_SDCARD = 6000;    // the card has to access the filesystem
static constexpr uint TIMEOUT_FORMAT = 120000;
static constexpr uint IDENTIFY_TRIES = 10;
static constexpr uint MAX_MARKERS = 99;         // number of the marker has two digits
static constexpr uint MAX_READ_SESSIONS = 1000;
static constexpr uint MIN_RECORD_SPACE = 50;    // MB

Card::Card(X32BaseParameter* basepar, Adda* _adda) : X32Base(basepar)
{
    this->adda = _adda;
}

void Card::Init()
{
    Identify(adda->GetExpansion());
}

void Card::Identify(const String& name)
{
    // all known cards (X32 Firmware 4.13)
    /*
        1 = x-ufw, x-uf      <--- implemented
        2 = x-usb            <--- implemented
        3 = x-dante
        4 = x-adat           <--- detected
        5 = x-madi           <--- detected
        6 = dn32-usb         <--- implemented
        7 = dn32-dante
        8 = dn32-adat
        9 = dn32-madi
        10 = x-urec, x-live  <--- implemented
        11 = x-wsg
        12 = dn32-urec, dn32-live <--- implemented
        13 = dn32-wsg
    */

    if (name.length() == 0 || name.startsWith("*8BE"))
    {
        // no answer or only the sign of life of the X-LIVE (once per 5 seconds) -> Tick10ms() will ask again
        type = CARD::NONE;
    }
    else if (name.indexOf("UREC") > 0 || name.indexOf("LIVE") > 0)
    {
        type = CARD::XLIVE;
    }
    else if (name.indexOf("X-UF") > 0 || name.indexOf("USB") > 0)
    {
        type = CARD::XUSB;
    }
    else if (name.indexOf("X-ADAT") > 0)
    {
        type = CARD::XADAT;
    }
    else if (name.indexOf("X-MADI") > 0)
    {
        type = CARD::XMADI;
    }
    else
    {
        type = CARD::UNKNOWN;
    }

    config->Set(CARD_TYPE, (uint)type);
    helper->DEBUG_CARD(DEBUGLEVEL_NORMAL, "CARD: detected \"%s\"", name.c_str());

    if (type == CARD::XLIVE)
    {
        // The answers are processed in OnCardState(), which reads the content if there is a SD-card
        for (uint i = 0; i < CARD_SDCARDS; i++)
        {
            Send(String("*9N") + String(i) + "#", String("*9N") + String(i), TIMEOUT_SDCARD);
        }
    }
}

// ###########################################################################
// # Queue
// ###########################################################################

void Card::Send(const String& command, const String& answer, uint timeout, AnswerFunction onAnswer, bool urgent)
{
    sCommand entry = {command, answer, timeout, std::move(onAnswer)};
    if (urgent)
    {
        queue.insert(queue.begin() + (waiting ? 1 : 0), std::move(entry));
    }
    else
    {
        queue.push_back(std::move(entry));
    }
}

void Card::Tick10ms()
{
    const auto now = Clock::now();

    if (waiting && now > deadline)
    {
        helper->DEBUG_CARD(DEBUGLEVEL_NORMAL, "CARD: no answer to %s", queue.front().command.c_str());
        waiting = false;
        AnswerFunction onAnswer = std::move(queue.front().onAnswer);
        queue.pop_front();
        if (onAnswer)
        {
            onAnswer("");
        }
    }

    if (type == CARD::NONE && queue.empty() && identifyTries < IDENTIFY_TRIES)
    {
        // the card needs some time after power-on
        identifyTries++;
        Send("*8I#", "*8", TIMEOUT, [this](const String& answer)
            { if (answer.length() > 0) { Identify(answer); } });
    }

    SyncSettings();

    if (type == CARD::XLIVE)
    {
        const CARD_TRANSPORT_STATE transport = Transport();

        // load the session when the encoder stands still
        if (sessionChanged && now - sessionChangeTime > 400ms && transport == CARD_TRANSPORT_STATE::STOP && !busy)
        {
            LoadSession();
        }

        if (transport == CARD_TRANSPORT_STATE::RECORD)
        {
            SetIfChanged(CARD_POSITION, std::chrono::duration_cast<std::chrono::seconds>(now - recordStart).count());
        }
        else if (transport == CARD_TRANSPORT_STATE::PLAY && now - positionTime > 2s &&
            config->GetUint(CARD_LENGTH) > 0 && config->GetUint(CARD_POSITION) + 1 >= config->GetUint(CARD_LENGTH))
        {
            // the card sends no position anymore: end of the session
            SetTransport(CARD_TRANSPORT_STATE::STOP);
            XLIVE_Seek(0);
        }
    }

    if (!waiting && !queue.empty())
    {
        waiting = true;
        deadline = now + std::chrono::milliseconds(queue.front().timeout);
        helper->DEBUG_CARD(DEBUGLEVEL_VERBOSE, "CARD: send %s", queue.front().command.c_str());
        adda->Send(queue.front().command);
    }
}

void Card::ProcessCommand(String command)
{
    helper->DEBUG_CARD(DEBUGLEVEL_VERBOSE, "CARD: Received Command: %s", command.c_str());

    if (command.startsWith("*8BE"))
    {
        // sign of life, every 5 seconds
        return;
    }

    if (command.startsWith("*9N22") && command.length() >= 14)
    {
        // current position: *9N22xxxxxxxx#
        if (Transport() == CARD_TRANSPORT_STATE::PLAY)
        {
            SetPosition(helper->hexToInt(command.substring(5, 13)));
        }
        return;
    }

    if (command.startsWith("*9N0") || command.startsWith("*9N1"))
    {
        /*
            Answer to *9N0# and *9N1#, but also sent by the card itself: SD-card is inserted or removed, remaining space has changed

            Format: *9N<CARD#[1]{0, 1}><STATE[1]><Remaining Space[8]><Used Space(?)[8]>#
            The space is given in sectors with 512 bytes. The last value is missing in some messages and not reliable.

            States: 0 - Ok
                    1 - Removed
                    3 - Write Protect
                    4 - Wrong Format
                    7 - Card has been formatted
                    8 - Error

            Examples
            --------

            *9N030A335F8000000000# <- 128GB Write Protected Card Slot 1
            *9N100A335F8000000000# <- 128GB Card Slot 2
            *9N0003B2348000002459# <- 32GB card with four files
            *9N0003A6D300#         <- during and after recording
        */
        OnCardState(command[3] - '0', command[4], command.length() >= 14 ? command.substring(5, 13) : String(""));
    }

    if (waiting && command.startsWith(queue.front().answer))
    {
        waiting = false;
        AnswerFunction onAnswer = std::move(queue.front().onAnswer);
        queue.pop_front();
        if (onAnswer)
        {
            onAnswer(command);
        }
    }

    // not used: *9N24xxxxxxxx# is sent several times after stopping a recording
}

// ###########################################################################
// # Mixerparameters
// ###########################################################################

// is called if any Mixerparameter has changed
void Card::Sync()
{
    if (config->HasParameterChanged(CARD_COMMAND) && config->GetUint(CARD_COMMAND) != (uint)CARD_COMMAND_ID::NONE)
    {
        const CARD_COMMAND_ID command = (CARD_COMMAND_ID)config->GetUint(CARD_COMMAND);
        config->Set(CARD_COMMAND, (uint)CARD_COMMAND_ID::NONE);
        Execute(command);
    }

    if (config->HasParameterChanged(CARD_SEEK))
    {
        XLIVE_Seek((uint32_t)std::min((uint64_t)config->GetUint(CARD_SEEK) * Samplerate(), (uint64_t)UINT32_MAX));
    }

    if (config->HasParameterChanged(CARD_SESSION) && !sessions.empty())
    {
        const uint session = std::min(config->GetUint(CARD_SESSION), (uint)sessions.size() - 1);
        const CARD_TRANSPORT_STATE transport = Transport();
        if (transport == CARD_TRANSPORT_STATE::PLAY || transport == CARD_TRANSPORT_STATE::RECORD)
        {
            // do not interrupt the show by touching the encoder
            auto active = std::find(sessions.begin(), sessions.end(), loadedSession);
            if (active != sessions.end())
            {
                SetIfChanged(CARD_SESSION, active - sessions.begin());
            }
        }
        else
        {
            SetIfChanged(CARD_SESSION, session);
            if (sessions[session] != loadedSession)
            {
                if (transport == CARD_TRANSPORT_STATE::PAUSE)
                {
                    SetTransport(CARD_TRANSPORT_STATE::STOP);
                }
                sessionChanged = true;
                sessionChangeTime = Clock::now();
            }
            else
            {
                sessionChanged = false;
            }
        }
    }
}

// Source, number of channels and SD-card. Loading a scene can change them as well
void Card::SyncSettings()
{
    SetIfChanged(CARD_TYPE, (uint)type); // was part of older scenes

    if (type != CARD::XUSB && type != CARD::XLIVE)
    {
        return;
    }

    const CARD_TRANSPORT_STATE transport = Transport();
    if (transport == CARD_TRANSPORT_STATE::RECORD || busy)
    {
        // never touch a running recording
        const bool changed = config->GetUint(CARD_AUDIO_SOURCE) != activeSource || config->GetUint(CARD_NUMBER_OF_CHANNELS) != activeChannels || config->GetUint(CARD_SDCARD) != activeCard;
        SetIfChanged(CARD_AUDIO_SOURCE, activeSource);
        SetIfChanged(CARD_NUMBER_OF_CHANNELS, activeChannels);
        SetIfChanged(CARD_SDCARD, activeCard);
        if (changed)
        {
            Message(transport == CARD_TRANSPORT_STATE::RECORD ? "Not possible while recording" : "Card is busy");
        }
        return;
    }

    // channelparameter - in / out
    // 0 - 32 / 32
    // 1 - 16 / 16
    // 2 - 32 / 8
    // 3 - 8 / 32
    // 4 - 8 / 8
    // 5 - 2 / 2
    //
    // The number in front of it depends on the samplerate, see Adda::SetSamplerate()
    activeSource = config->GetUint(CARD_AUDIO_SOURCE);
    activeChannels = config->GetUint(CARD_NUMBER_OF_CHANNELS);
    String command = String("*8C") + (Samplerate() == 44100 ? "4" : "8") + String(activeChannels);
    if (type == CARD::XLIVE)
    {
        command += activeSource == 0 ? "U" : "C";
    } // USB-interface or SD-Card
    command += "#";

    if (command != activeConfig)
    {
        activeConfig = command;
        Message("");
        Send(command, "*8Y", TIMEOUT, [this, command](const String& answer)
            {
            if (answer.length() > 0 || type != CARD::XLIVE) { return; }
            // try it a second time
            Send(command, "*8Y", TIMEOUT, [this](const String& answer) { if (answer.length() == 0) { Message("Card does not accept the source"); } }); });
    }

    if (type == CARD::XLIVE && config->GetUint(CARD_SDCARD) != activeCard)
    {
        if (transport == CARD_TRANSPORT_STATE::PLAY)
        {
            SetIfChanged(CARD_SDCARD, activeCard);
            Message("Stop the playback first");
            return;
        }
        activeCard = std::min(config->GetUint(CARD_SDCARD), (uint)CARD_SDCARDS - 1);
        SetTransport(CARD_TRANSPORT_STATE::STOP);
        ClearSessions();
        Send(String("*9R") + String(activeCard) + "#", "*9R", TIMEOUT_SDCARD);
        if (State(activeCard) == CARD_STATE::OK || State(activeCard) == CARD_STATE::WRITE_PROTECTED)
        {
            ReadSessions();
        }
    }
}

void Card::Execute(CARD_COMMAND_ID command)
{
    Message("");
    switch (command)
    {
        case CARD_COMMAND_ID::PLAY_PAUSE: XLIVE_PlayPause(); break;
        case CARD_COMMAND_ID::STOP: XLIVE_Stop(); break;
        case CARD_COMMAND_ID::RECORD: XLIVE_RecordNewSession(); break;
        case CARD_COMMAND_ID::MARKER_ADD: XLIVE_AddMarker(); break;
        case CARD_COMMAND_ID::MARKER_PREVIOUS: XLIVE_JumpToMarker(-1); break;
        case CARD_COMMAND_ID::MARKER_NEXT: XLIVE_JumpToMarker(1); break;
        case CARD_COMMAND_ID::DELETE_SESSION: XLIVE_DeleteSession(); break;
        case CARD_COMMAND_ID::FORMAT: XLIVE_FormatCard(); break;
        case CARD_COMMAND_ID::RELOAD:
            if (type == CARD::XLIVE && Transport() == CARD_TRANSPORT_STATE::STOP && !busy)
            {
                ClearSessions();
                for (uint i = 0; i < CARD_SDCARDS; i++)
                {
                    SetIfChanged(CARD_SDCARD_STATE, (uint)CARD_STATE::REMOVED, i);
                }
                Identify("*8X-LIVE#");
            }
            break;
        default: break;
    }
}

// a changed Mixerparameter triggers a sync of the whole system, so only set it if there is something new
void Card::SetIfChanged(MP_ID id, uint value, uint index)
{
    if (config->GetUint(id, index) != value)
    {
        config->Set(id, value, index);
    }
}

bool Card::Message(const String& text)
{
    if (config->GetString(CARD_MESSAGE) != text)
    {
        config->Set(CARD_MESSAGE, text);
    }
    return false;
}

void Card::SetTransport(CARD_TRANSPORT_STATE transport)
{
    if (transport == Transport())
    {
        return;
    }
    config->Set(CARD_TRANSPORT, (uint)transport);
    Message("");
}

void Card::SetPosition(uint32_t samples)
{
    positionSamples = samples;
    positionTime = Clock::now();
    SetIfChanged(CARD_POSITION, samples / Samplerate());
}

// ###########################################################################
// # SD-Cards
// ###########################################################################

void Card::OnCardState(uint card, char stateChar, const String& remaining)
{
    if (type != CARD::XLIVE || card >= CARD_SDCARDS || stateChar == '7')
    {
        return;
    }

    CARD_STATE state;
    switch (stateChar)
    {
        case '0': state = CARD_STATE::OK; break;
        case '1': state = CARD_STATE::REMOVED; break;
        case '3': state = CARD_STATE::WRITE_PROTECTED; break;
        case '4': state = CARD_STATE::WRONG_FORMAT; break;
        default: state = CARD_STATE::ERROR; break;
    }
    const bool readable = state == CARD_STATE::OK || state == CARD_STATE::WRITE_PROTECTED;
    const uint space = readable ? (uint)((uint64_t)helper->hexToInt(remaining) * 512 / 1000000) : 0;
    const uint total = readable ? config->GetUint(CARD_SDCARD_TOTAL_SPACE, card) : 0;
    SetIfChanged(CARD_SDCARD_REMAINING_SPACE, space, card);
    SetIfChanged(CARD_SDCARD_TOTAL_SPACE, total, card);
    SetIfChanged(CARD_SDCARD_USED_SPACE, total > space ? total - space : 0, card);

    if (state == State(card))
    {
        return;
    }
    SetIfChanged(CARD_SDCARD_STATE, (uint)state, card);

    if (card == activeCard)
    {
        if (Transport() != CARD_TRANSPORT_STATE::STOP)
        {
            SetTransport(CARD_TRANSPORT_STATE::STOP);
            Message("Stopped, SD card has been changed");
        }
        ClearSessions();
    }
    if (readable)
    {
        ReadCard(card);
    }
}

// size and content of a SD-card
void Card::ReadCard(uint card)
{
    const String number = String(card) + "#";
    const auto readSize = [this, card](const String& answer)
    {
        // *9G0003B70600# for a 32GB card
        if (answer.length() < 14 || (uint)(answer[3] - '0') != card)
        {
            return;
        }
        const uint total = (uint64_t)helper->hexToInt(answer.substring(5, 13)) * 512 / 1000000;
        const uint remaining = config->GetUint(CARD_SDCARD_REMAINING_SPACE, card);
        if (total < 10)
        {
            return;
        } // no card will report as 4 MB
        SetIfChanged(CARD_SDCARD_TOTAL_SPACE, total, card);
        SetIfChanged(CARD_SDCARD_USED_SPACE, total > remaining ? total - remaining : 0, card);
    };

    if (Transport() == CARD_TRANSPORT_STATE::STOP) // selecting another SD-card would interrupt playback and recording
    {
        Send(String("*9R") + number, "*9R", TIMEOUT_SDCARD);
        Send(String("*9G") + number, "*9G", TIMEOUT_SDCARD, readSize);
        if (card != activeCard)
        {
            Send(String("*9R") + String(activeCard) + "#", "*9R", TIMEOUT_SDCARD);
        }
    }
    Send(String("*9N") + number, String("*9N") + String(card), TIMEOUT_SDCARD);
    if (card == activeCard)
    {
        ReadSessions();
    }
}

void Card::ClearSessions()
{
    sessions.clear();
    loadedSession = 0;
    sessionChanged = false;
    playAfterLoad = false;
    ShowSessions();
}

void Card::ReadSessions()
{
    Send("*9AF#", "*9A", TIMEOUT_SDCARD, [this](const String& answer) // first entry
        {
        newSessions.clear();
        OnSessionEntry(answer); });
}

void Card::OnSessionEntry(const String& answer)
{
    // *9ASF582100A0# for the first entry, *9ASN582100A0# for the other ones, *9AEN00# at the end
    if (answer.startsWith("*9AS") && answer.length() >= 14 && newSessions.size() < MAX_READ_SESSIONS)
    {
        const uint32_t session = helper->hexToInt(answer.substring(5, 13));
        if (std::find(newSessions.begin(), newSessions.end(), session) == newSessions.end())
        {
            newSessions.push_back(session);
            Send("*9AN#", "*9A", TIMEOUT_SDCARD, [this](const String& answer)
                { OnSessionEntry(answer); }, true);
            return;
        }
    }

    if (answer.length() == 0)
    {
        Message("Card does not send the list of sessions");
    }

    sessions = newSessions;
    std::sort(sessions.begin(), sessions.end(), std::greater<uint32_t>());
    if (sessions.size() > CARD_MAX_SESSIONS)
    {
        sessions.resize(CARD_MAX_SESSIONS);
    } // the newest ones
    ShowSessions();

    // keep the selection
    if (wantedSession == 0)
    {
        wantedSession = loadedSession;
    }
    auto selected = std::find(sessions.begin(), sessions.end(), wantedSession);
    SetIfChanged(CARD_SESSION, selected != sessions.end() ? selected - sessions.begin() : 0);
    wantedSession = 0;
    if (!sessions.empty())
    {
        LoadSession();
    }
}

void Card::ShowSessions()
{
    for (uint i = 0; i < CARD_MAX_SESSIONS; i++)
    {
        const String name = i < sessions.size() ? SessionToString(sessions[i]) : String("");
        if (config->GetString(CARD_SESSION_NAME, i) != name)
        {
            config->Set(CARD_SESSION_NAME, name, i);
        }
    }
    SetIfChanged(CARD_SESSION_COUNT, sessions.size());
    if (sessions.empty())
    {
        markers.clear();
        positionSamples = 0;
        for (MP_ID id : {CARD_SESSION, CARD_LENGTH, CARD_SESSION_CHANNELS, CARD_MARKER_COUNT, CARD_POSITION})
        {
            SetIfChanged(id, 0);
        }
    }
}

// opens the selected session and reads its length and markers
void Card::LoadSession()
{
    sessionChanged = false;
    if (sessions.empty())
    {
        return;
    }

    const uint32_t session = sessions[std::min(config->GetUint(CARD_SESSION), (uint)sessions.size() - 1)];
    Send(String("*9B") + helper->intToHex(session, 8) + "#", "*9B", TIMEOUT_SDCARD, [this, session](const String& answer)
        {
        // *9B000 MARKERCOUNT[2] CHANNELCOUNT[2] 0 NUMBEROFTOTALSAMPLES[8] ...
        // *9B0000232000F4E900000000000#
        const bool play = playAfterLoad;
        playAfterLoad = false;
        if (std::find(sessions.begin(), sessions.end(), session) == sessions.end()) { return; } // SD-card has been changed or formatted meanwhile
        if (answer.length() < 20)
        {
            loadedSession = 0;
            Message("Session can not be opened");
            return;
        }
        loadedSession = session;
        markers.clear();
        const uint count = std::min((uint)std::max(0L, answer.substring(6, 8).toInt()), MAX_MARKERS);
        SetIfChanged(CARD_MARKER_COUNT, count);
        SetIfChanged(CARD_SESSION_CHANNELS, answer.substring(8, 10).toInt());
        SetIfChanged(CARD_LENGTH, helper->hexToInt(answer.substring(11, 19)) / Samplerate());
        SetPosition(0);
        if (count > 0) { ReadMarker(1, count); }
        if (play) { Play(); } });
}

void Card::ReadMarker(uint number, uint count)
{
    const uint32_t session = loadedSession;
    const String text = helper->intToStringTwoDigits(number);
    Send(String("*9C") + text + "#", "*9C", TIMEOUT, [this, session, text, number, count](const String& answer)
        {
        // *9C00 MARKERINDEX[2] SAMPLEINDEX[8]#
        if (session != loadedSession || answer.length() < 16 || answer.substring(5, 7) != text) { return; }
        markers.push_back(helper->hexToInt(answer.substring(7, 15)));
        std::sort(markers.begin(), markers.end());
        if (number < count) { ReadMarker(number + 1, count); } });
}

// ###########################################################################
// # Recorder
// ###########################################################################

bool Card::IsReady()
{
    if (type != CARD::XLIVE)
    {
        return Message("No X-LIVE installed");
    }
    if (busy)
    {
        return Message("Card is busy");
    }
    switch (State(activeCard))
    {
        case CARD_STATE::OK:
        case CARD_STATE::WRITE_PROTECTED: return true;
        case CARD_STATE::REMOVED: return Message(String("No SD card in slot ") + String(activeCard + 1));
        case CARD_STATE::WRONG_FORMAT: return Message("SD card has to be formatted");
        default: return Message("SD card has an error");
    }
}

bool Card::IsWritable()
{
    if (!IsReady())
    {
        return false;
    }
    if (State(activeCard) == CARD_STATE::WRITE_PROTECTED)
    {
        return Message("SD card is write protected");
    }
    return true;
}

bool Card::XLIVE_PlayPause()
{
    if (!IsReady())
    {
        return false;
    }

    switch (Transport())
    {
        case CARD_TRANSPORT_STATE::RECORD:
            return Message("Not possible while recording");

        case CARD_TRANSPORT_STATE::PLAY:
            Send("*9E#", "*9E", TIMEOUT, [this](const String& answer)
                {
                if (answer.startsWith("*9E00")) { if (Transport() == CARD_TRANSPORT_STATE::PLAY) { SetTransport(CARD_TRANSPORT_STATE::PAUSE); } }
                else { Message("Pause failed"); } }, true);
            return true;

        default:
            if (sessions.empty())
            {
                return Message("No session on this SD card");
            }
            if (sessionChanged || loadedSession == 0)
            {
                // the selected session is not opened yet
                playAfterLoad = true;
                LoadSession();
            }
            else
            {
                Play();
            }
            return true;
    }
}

void Card::Play()
{
    Send("*9D#", "*9D", TIMEOUT_SDCARD, [this](const String& answer)
        {
        if (!answer.startsWith("*9D00")) { Message("Playback failed"); return; }
        positionTime = Clock::now();
        SetTransport(CARD_TRANSPORT_STATE::PLAY);
        Message(config->GetUint(CARD_AUDIO_SOURCE) == 0 ? "Not audible, source is USB" : ""); });
}

bool Card::XLIVE_Stop()
{
    if (type != CARD::XLIVE)
    {
        return Message("No X-LIVE installed");
    }
    playAfterLoad = false;

    switch (Transport())
    {
        case CARD_TRANSPORT_STATE::RECORD:
            if (busy)
            {
                return true;
            }
            busy = true;
            Send("*9F#", "*9F", TIMEOUT_SDCARD, [this](const String& answer)
                {
                busy = false;
                if (!answer.startsWith("*9F00"))
                {
                    // it is still recording as far as we know, so Stop can be pressed again
                    Message("Card did not confirm the stop");
                    return;
                }
                SetTransport(CARD_TRANSPORT_STATE::STOP);
                Message("Recording saved");
                wantedSession = recordingSession;
                ReadCard(activeCard); }, true);
            return true;

        case CARD_TRANSPORT_STATE::PLAY:
            Send("*9E#", "*9E", TIMEOUT, [this](const String& answer)
                {
                if (!answer.startsWith("*9E00")) { Message("Stop failed"); return; }
                SetTransport(CARD_TRANSPORT_STATE::STOP);
                XLIVE_Seek(0); }, true);
            return true;

        default:
            SetTransport(CARD_TRANSPORT_STATE::STOP);
            if (loadedSession != 0)
            {
                XLIVE_Seek(0);
            }
            return true;
    }
}

bool Card::XLIVE_Seek(uint sampleIndex)
{
    if (type != CARD::XLIVE || loadedSession == 0 || Transport() == CARD_TRANSPORT_STATE::RECORD)
    {
        return false;
    }

    // turning the encoder is faster than the card, only the last position is important
    for (size_t i = waiting ? 1 : 0; i < queue.size();)
    {
        if (queue[i].answer == "*9M")
        {
            queue.erase(queue.begin() + i);
        }
        else
        {
            i++;
        }
    }
    SetPosition(sampleIndex);
    Send(String("*9M") + helper->intToHex(sampleIndex, 8) + "#", "*9M", TIMEOUT, [this](const String& answer)
        {
        if (!answer.startsWith("*9M00")) { Message("Position can not be set"); } }, true);
    return true;
}

bool Card::XLIVE_RecordNewSession()
{
    if (Transport() == CARD_TRANSPORT_STATE::RECORD)
    {
        return true;
    }
    if (Transport() == CARD_TRANSPORT_STATE::PLAY)
    {
        return Message("Stop the playback first");
    }
    if (!IsWritable())
    {
        return false;
    }
    if (config->GetUint(CARD_SDCARD_REMAINING_SPACE, activeCard) < MIN_RECORD_SPACE)
    {
        return Message("SD card is full");
    }

    // the name is the current date and time in steps of 2 seconds and has to be unique
    const std::time_t now = std::time(nullptr);
    const std::tm* tm = std::localtime(&now);
    uint32_t session = DateTimeToSession(tm->tm_mday, tm->tm_mon + 1, tm->tm_year + 1900, tm->tm_hour, tm->tm_min, tm->tm_sec);
    while (std::find(sessions.begin(), sessions.end(), session) != sessions.end())
    {
        session++;
    }

    static const char* channels[] = {"32", "16", "08", "32", "08", "02"}; // see SyncSettings()

    busy = true;
    // TODO: the zero behind the number of channels is not part of the documentation
    Send(String("*9H") + helper->intToHex(session, 8) + channels[std::min(activeChannels, 5u)] + "0#", "*9Y", TIMEOUT_SDCARD, [this, session](const String& answer)
        {
        busy = false;
        if (!answer.startsWith("*9Y00")) { Message("Recording failed"); return; }
        recordingSession = session;
        recordStart = Clock::now();
        loadedSession = 0;
        sessionChanged = false;
        markers.clear();
        SetIfChanged(CARD_MARKER_COUNT, 0);
        SetIfChanged(CARD_POSITION, 0);
        SetIfChanged(CARD_LENGTH, 0);
        SetTransport(CARD_TRANSPORT_STATE::RECORD);
        Message(""); });
    return true;
}

bool Card::XLIVE_AddMarker()
{
    if (!IsWritable())
    {
        return false;
    }

    const bool recording = Transport() == CARD_TRANSPORT_STATE::RECORD;
    if (!recording && loadedSession == 0)
    {
        return Message("No session selected");
    }
    if (markers.size() >= MAX_MARKERS)
    {
        return Message("Too many markers");
    }

    const uint32_t samples = recording ? (uint32_t)(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - recordStart).count() * Samplerate() / 1000) : positionSamples;
    Send(String("*9I") + helper->intToHex(samples, 8) + "#", "*9Y", TIMEOUT_SDCARD, [this, samples](const String& answer)
        {
        if (!answer.startsWith("*9Y00")) { Message("Marker can not be set"); return; }
        markers.push_back(samples);
        std::sort(markers.begin(), markers.end());
        SetIfChanged(CARD_MARKER_COUNT, markers.size());
        Message("Marker added"); });
    return true;
}

bool Card::XLIVE_JumpToMarker(int direction)
{
    if (!IsReady())
    {
        return false;
    }
    if (Transport() == CARD_TRANSPORT_STATE::RECORD)
    {
        return Message("Not possible while recording");
    }

    // the beginning is always a target. During playback there must be some time to jump to the marker before the last one
    const uint32_t tolerance = Transport() == CARD_TRANSPORT_STATE::PLAY ? Samplerate() * 2 : 0;
    if (direction > 0)
    {
        for (uint32_t marker : markers)
        {
            if (marker > positionSamples)
            {
                return XLIVE_Seek(marker);
            }
        }
        return Message("No further marker");
    }
    for (auto marker = markers.rbegin(); marker != markers.rend(); ++marker)
    {
        if ((uint64_t)*marker + tolerance < positionSamples)
        {
            return XLIVE_Seek(*marker);
        }
    }
    return XLIVE_Seek(0);
}

bool Card::XLIVE_DeleteSession()
{
    if (Transport() != CARD_TRANSPORT_STATE::STOP)
    {
        return Message("Stop the recorder first");
    }
    if (!IsWritable())
    {
        return false;
    }
    if (sessions.empty())
    {
        return Message("No session on this SD card");
    }

    const uint index = std::min(config->GetUint(CARD_SESSION), (uint)sessions.size() - 1);
    const uint32_t session = sessions[index];
    wantedSession = index + 1 < sessions.size() ? sessions[index + 1] : index > 0 ? sessions[index - 1]
                                                                                  : 0;
    busy = true;
    sessionChanged = false;
    Send(String("*9X") + helper->intToHex(session, 8) + "#", "*9Y", TIMEOUT_SDCARD, [this](const String& answer)
        {
        busy = false;
        Message(answer.startsWith("*9Y00") ? "Session deleted" : "Deleting failed");
        loadedSession = 0;
        ReadCard(activeCard); });
    return true;
}

bool Card::XLIVE_FormatCard()
{
    if (type != CARD::XLIVE)
    {
        return Message("No X-LIVE installed");
    }
    if (Transport() != CARD_TRANSPORT_STATE::STOP)
    {
        return Message("Stop the recorder first");
    }
    if (State(activeCard) != CARD_STATE::WRONG_FORMAT && !IsWritable())
    {
        return false;
    }
    if (busy)
    {
        return Message("Card is busy");
    }

    busy = true;
    ClearSessions();
    Message("Formatting ...");

    // be sure that the right card is formatted
    Send(String("*9R") + String(activeCard) + "#", "*9R", TIMEOUT_SDCARD, [this](const String& answer)
        {
        if (!answer.startsWith("*9R0"))
        {
            busy = false;
            Message("SD card can not be selected");
            return;
        }
        Send("*9Q~#", "*9Y", TIMEOUT_FORMAT, [this](const String& answer)
        {
            busy = false;
            Message(answer.startsWith("*9Y00") ? "SD card formatted" : "Formatting failed");
            ReadCard(activeCard);
        }, true); });
    return true;
}

// ###########################################################################
// # Names of the sessions
// ###########################################################################

// date and time in the format of a FAT-filesystem: years since 1980, steps of 2 seconds
uint32_t Card::DateTimeToSession(uint day, uint month, uint year, uint hour, uint minute, uint second)
{
    return (uint32_t)(std::max(year, 1980u) - 1980) << 25 | month << 21 | day << 16 | hour << 11 | minute << 5 | std::min(second, 59u) >> 1;
}

String Card::SessionToString(uint32_t session)
{
    char text[32];
    snprintf(text, sizeof(text), "%02u.%02u.%04u  %02u:%02u:%02u", (uint)(session >> 16) & 0x1F, (uint)(session >> 21) & 0xF, (uint)(session >> 25) + 1980,
        (uint)(session >> 11) & 0x1F, (uint)(session >> 5) & 0x3F, (uint)(session & 0x1F) << 1);
    return text;
}

TEST_CASE("CARD session names")
{
    CHECK(Card::SessionToString(0x582100A0) == "01.01.2024  00:05:00");
    CHECK(Card::SessionToString(Card::DateTimeToSession(31, 12, 2026, 23, 59, 58)) == "31.12.2026  23:59:58");
    CHECK(Card::DateTimeToSession(1, 1, 1970, 0, 0, 0) == 0x00210000);
}

}
