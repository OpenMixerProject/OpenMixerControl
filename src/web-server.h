#pragma once

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "base.h"
#include "web-screen.h"

struct mg_context;
struct mg_connection;

namespace OMC
{

struct WebOptions
{
        uint port = WEB_PORT;   // 0 = off
        std::string pin;        // empty = no login necessary
        std::string viewPin;    // only for watching, empty = not available
};

/// @brief Web interface: serves the website (src/web) and exchanges the values with the browsers via WebSocket.
///
/// The threads of the webserver never access Config, State or LVGL. Received commands are put into a queue and
/// processed in Tick10ms(). Every client has its own thread for sending, so a slow tablet neither blocks the
/// mixer nor the other clients.
///
/// Browser -> OMC, one command per line:
///   p <pin>                  login, all other commands are ignored without it (if a PIN is configured)
///   s <id> <index> <value>   set a parameter (id = MP_ID)
///   t <id> <index>           toggle a parameter
///   r <id> <index>           reset a parameter
///   n <index> <text>         name of a channel
///   c <index>                receive all parameters of this channel, -1 = none
///   b <0..15>                receive this send of all channels, -1 = none
///   g <groups>               receive parameters of these groups, sum of 1 = routing, 2 = effects, 4 = analyzer (RTA) with its spectrum,
///                            8 = recorder and expansion-card
///   k <key> <1|0>            button beside the display is pressed / released, see GetKey()
///   e <1..6> <amount>        display encoder is turned
///   m <1|0>                  transmission of the meters on / off
///   v <1|0>                  transmission of the display on / off
///   a                        a part of the display has been received and drawn
///
/// OMC -> Browser, first byte = type:
///   P  parameters (text), lines with "<id> <index> <value>"
///   A  login with a PIN is necessary
///   W  wrong PIN (text: seconds until the next attempt is possible)
///   R  "<1 = view only, 2 = full access> <1 = a PIN is configured>"
///   I  information (text), "<1 = has a display> <width> <height of the display> <samplerate> <XLR inputs> <XLR outputs> <version>"
///   D  definition of the parameters (text), see WebServer::BuildDefinitions()
///   C  functions of a channel (text), "<index> <EQ-bands> <lowcut> <gate> <dynamics> <sends>"
///   M  meters, see WebServer::BuildMeters()
///   T  spectrum, see WebServer::BuildSpectrum()
///   S  changed tiles of the display, see WebScreen::Encode()
///   N  the pressed button has no function (text: name of the button)
///   F  all connections are in use
///   H  sign of life, once per second
class WebServer : public X32Base
{
    public:

        static constexpr uint MAX_WEB_CLIENTS = 8;

        enum class Role
        {
            NONE,
            VIEW,
            FULL
        };

        // called within Tick10ms()
        std::function<void(SurfaceElementId, bool)> OnButton;
        std::function<void(SurfaceElementId, int)> OnEncoder;

        WebServer(X32BaseParameter* basepar, const WebOptions& options);
        ~WebServer();

        bool Init();
        void Tick10ms();

        /// @brief Processes one command of a browser. The content is not trustworthy, so everything is checked.
        void ProcessCommand(uint clientId, Role role, const std::string& line);

        /// @brief Checks a PIN. After several wrong attempts the address has to wait, starting with 30 seconds.
        /// @param wait seconds until the next attempt is possible
        Role Login(const std::string& address, const std::string& pin, std::chrono::steady_clock::time_point now, uint& wait);

        /// @brief Text with the changed (or all) parameters that are visible in the browser
        std::string BuildParameters(bool all);

        /// @brief Text with the changed (or all) parameters of a single channel
        std::string BuildChannel(uint index, bool all);

        /// @brief Text with the changed (or all) levels of one send of all channels
        std::string BuildSends(uint send, bool all);

        /// @brief Text with the changed (or all) parameters of the routing within FPGA and DSP
        std::string BuildRouting(bool all);

        /// @brief Text with the changed (or all) parameters of the installed effects
        std::string BuildEffects(bool all);

        /// @brief Text with the changed (or all) parameters of the analyzer (RTA): source and tappoint
        std::string BuildAnalyzer(bool all);

        /// @brief Text with the changed (or all) parameters of the expansion-card and its recorder
        std::string BuildRecorder(bool all);

        /// @brief Levels of the analyzer (RTA)
        std::string BuildSpectrum();

        /// @brief Names, limits and options of the parameters
        std::string BuildDefinitions();

    private:

        struct Client;
        struct Command
        {
                uint client;
                std::string line;
        };

        struct LoginState
        {
                uint failures = 0;
                uint lockSeconds = 0;
                std::chrono::steady_clock::time_point lockedUntil;
                std::chrono::steady_clock::time_point lastAttempt;
        };

        WebOptions options;
        std::map<std::string, LoginState> logins; // wrong attempts per address
        std::string definitions;
        std::vector<bool> effectParameters; // index = MP_ID

        mg_context* server = nullptr;
        WebScreen screen;

        std::mutex clientsMutex;
        std::map<uint, std::shared_ptr<Client>> clients;
        uint nextClientId = 1;

        std::mutex commandsMutex;
        std::vector<Command> commands;

        std::map<uint, std::vector<SurfaceElementId>> pressedKeys; // is released if the connection is lost
        uint tickCounter = 0;

        std::string BuildInfo();
        std::string BuildFunctions(uint index);
        void AddParameter(std::string& text, MP_ID id, uint index);
        void AddParameters(std::string& text, MP_ID id, bool all);
        void AddDefinition(std::string& text, const std::string& name, MP_ID id);
        bool IsWritable(uint id);
        std::string BuildMeters();
        std::shared_ptr<Client> GetClient(uint id);
        void ReleaseKeys(uint clientId);

        static SurfaceElementId GetKey(const std::string& name);

        void SendLoop(Client& client);
        void AddCommand(uint clientId, std::string line);

        static int OnHttpRequest(mg_connection* connection, void* arg);
        static int OnConnect(const mg_connection* connection, void* arg);
        static void OnReady(mg_connection* connection, void* arg);
        static int OnData(mg_connection* connection, int flags, char* data, size_t length, void* arg);
        static void OnClose(const mg_connection* connection, void* arg);
};

}
