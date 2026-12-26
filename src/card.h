#pragma once

#include <chrono>
#include <deque>
#include <functional>
#include <vector>

#include "base.h"
#include "defines.h"

#include "adda.h"

using namespace WString;

namespace OMC
{

/// @brief Controls the expansion-card: audio-source and number of channels of X-USB and X-LIVE, recorder of the X-LIVE.
///
/// The card is connected to the same serial port as the preamps. Its answers can take a while (e.g. for reading the SD-card),
/// so the commands are put into a queue and the answers are processed in ProcessCommand(). Nothing here waits for the card.
///
/// The pages are using these Mixerparameters:
///   CARD_COMMAND, CARD_SEEK, CARD_SESSION, CARD_SDCARD, CARD_AUDIO_SOURCE, CARD_NUMBER_OF_CHANNELS   to control the card
///   CARD_TRANSPORT, CARD_POSITION, CARD_LENGTH, CARD_SESSION_xxx, CARD_SDCARD_xxx, CARD_MESSAGE, ... to show its state
///
/// Protocol: https://github.com/xn--nding-jua/XFBAPE/blob/main/Documentation/X-Card-Protocol.pdf
class Card : X32Base
{
        using enum MP_ID;
        using Clock = std::chrono::steady_clock;

    public:
        Card(X32BaseParameter* basepar, Adda* _adda);

        void Init();
        void Sync();
        void Tick10ms();
        void ProcessCommand(String command);

        // functions of the X-LIVE. False: not possible at the moment, the reason is written to CARD_MESSAGE.
        // True means only that the command is on its way, CARD_TRANSPORT changes with the answer of the card
        bool XLIVE_Stop();
        bool XLIVE_PlayPause();
        bool XLIVE_Seek(uint sampleIndex);
        bool XLIVE_RecordNewSession();
        bool XLIVE_AddMarker();
        bool XLIVE_JumpToMarker(int direction);
        bool XLIVE_DeleteSession();
        bool XLIVE_FormatCard();

        static uint32_t DateTimeToSession(uint day, uint month, uint year, uint hour, uint minute, uint second);
        static String SessionToString(uint32_t session);

    private:
        // answer is empty if the card did not answer in time
        typedef std::function<void(const String& answer)> AnswerFunction;

        struct sCommand
        {
                String command;
                String answer;      // begin of the expected answer
                uint timeout;       // ms
                AnswerFunction onAnswer;
        };

        Adda* adda;

        std::deque<sCommand> queue;
        bool waiting = false;   // for the answer of the first command in the queue
        Clock::time_point deadline;

        CARD type = CARD::NONE;
        uint identifyTries = 0;

        // settings that are active on the card
        String activeConfig;
        uint activeSource = 0;
        uint activeChannels = 0;
        uint activeCard = 0;

        std::vector<uint32_t> sessions;     // of the active SD-card, newest one first
        std::vector<uint32_t> newSessions;  // while reading the list
        uint32_t loadedSession = 0;         // 0 = none
        uint32_t wantedSession = 0;         // will be selected after reading the list
        bool sessionChanged = false;
        Clock::time_point sessionChangeTime;
        bool playAfterLoad = false;
        std::vector<uint32_t> markers;      // sample-index

        uint32_t positionSamples = 0;
        Clock::time_point positionTime;     // last time a position was received
        Clock::time_point recordStart;
        uint32_t recordingSession = 0;
        bool busy = false;                  // starting or stopping a recording, deleting, formatting

        void Send(const String& command, const String& answer, uint timeout, AnswerFunction onAnswer = nullptr, bool urgent = false);
        void Identify(const String& name);
        void SyncSettings();
        void Execute(CARD_COMMAND_ID command);

        CARD_TRANSPORT_STATE Transport() { return (CARD_TRANSPORT_STATE)config->GetUint(CARD_TRANSPORT); }
        CARD_STATE State(uint card) { return (CARD_STATE)config->GetUint(CARD_SDCARD_STATE, card); }
        bool IsReady();                     // X-LIVE with a readable SD-card, writes a message if not
        bool IsWritable();
        void SetTransport(CARD_TRANSPORT_STATE transport);
        void SetPosition(uint32_t samples);
        void SetIfChanged(MP_ID id, uint value, uint index = 0);
        bool Message(const String& text);   // always returns false

        void OnCardState(uint card, char state, const String& remaining);
        void ReadCard(uint card);
        void ReadSessions();
        void OnSessionEntry(const String& answer);
        void ShowSessions();
        void ClearSessions();
        void LoadSession();
        void ReadMarker(uint number, uint count);
        void Play();
        uint Samplerate() { return config->GetUint(SAMPLERATE); }
};

}
