#include "web-server.h"

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <thread>

#include <civetweb.h>

#include "../lib_ext/doctest/doctest/doctest.h"
#include "version.h"

// website, compressed with gzip and converted by the Makefile
extern const unsigned char web_index_html[];
extern const unsigned int web_index_html_size;
extern const unsigned char web_style_css[];
extern const unsigned int web_style_css_size;
extern const unsigned char web_app_js[];
extern const unsigned int web_app_js_size;

namespace OMC
{

using enum MP_ID;

static constexpr size_t MAX_COMMAND_SIZE = 4096;        // of the browser
static constexpr size_t MAX_COMMANDS = 2000;            // waiting for the next tick
static constexpr size_t MAX_PENDING_TEXT = 64 * 1024;   // slow clients get the complete state again instead
static constexpr size_t SCREEN_PART_SIZE = 12 * 1024;
static constexpr int SCREEN_PARTS_IN_FLIGHT = 3;        // not yet confirmed by the browser
static constexpr uint METER_TICKS = 5;                  // 50ms
static constexpr uint SCREEN_TICKS = 7;                 // 70ms

struct WebParameter
{
        MP_ID id;
        bool writable;
};

// all parameters the browser knows. Has to match with web/app.js
static constexpr WebParameter webParameters[] =
    {
        {CARD_TYPE, false},
        {SELECTED_CHANNEL, true},
        {SOLO_ACTIVE, false},
        {CLEAR_SOLO_COMMAND, true},
        {CHANNEL_NAME, false},
        {CHANNEL_COLOR, false},
        {CHANNEL_COLOR_INVERTED, false},
        {CHANNEL_VOLUME, true},
        {CHANNEL_MUTE, true},
        {CHANNEL_SOLO, true},
};

static_assert((uint)CARD_TYPE == 8 && (uint)SELECTED_CHANNEL == 24 && (uint)SOLO_ACTIVE == 42 && (uint)CLEAR_SOLO_COMMAND == 43 && (uint)CHANNEL_NAME == 72 &&
        (uint)CHANNEL_COLOR == 74 && (uint)CHANNEL_COLOR_INVERTED == 75 && (uint)CHANNEL_VOLUME == 78 && (uint)CHANNEL_MUTE == 80 &&
        (uint)CHANNEL_SOLO == 81,
    "adapt the constants at the beginning of web/app.js");

static constexpr uint GROUP_ROUTING = 1;
static constexpr uint GROUP_EFFECTS = 2;
static constexpr uint GROUP_ANALYZER = 4;
static constexpr uint GROUP_RECORDER = 8;

struct NamedParameter
{
        MP_ID id;
        std::string name; // for web/app.js
};

// all parameters of the channel view. They are only sent for the channel that is currently shown
static const std::vector<NamedParameter>& GetChannelParameters()
{
    static const std::vector<NamedParameter> parameters = []
    {
        std::vector<NamedParameter> list =
            {
                {CHANNEL_COLOR, "color"},
                {CHANNEL_COLOR_INVERTED, "inverted"},
                {CHANNEL_GAIN, "gain"},
                {CHANNEL_PHANTOM, "phantom"},
                {CHANNEL_PHASE_INVERT, "phase"},
                {CHANNEL_INSERT_SOURCE, "insert"},
                {CHANNEL_PANORAMA, "pan"},
                {CHANNEL_SEND_LR, "lr"},
                {CHANNEL_SEND_SUB, "sub"},
                {CHANNEL_VOLUME_SUB, "sub.level"},
                {CHANNEL_STEREOLINK, "link"},
                {CHANNEL_LOWCUT_ENABLE, "lowcut"},
                {CHANNEL_LOWCUT_FREQ, "lowcut.freq"},
                {CHANNEL_LOWCUT_SLOPE, "lowcut.slope"},
                {CHANNEL_EQ_ENABLE, "eq"},
                {CHANNEL_GATE_ENABLE, "gate"},
                {CHANNEL_GATE_TRESHOLD, "gate.threshold"},
                {CHANNEL_GATE_RANGE, "gate.range"},
                {CHANNEL_GATE_ATTACK, "gate.attack"},
                {CHANNEL_GATE_HOLD, "gate.hold"},
                {CHANNEL_GATE_RELEASE, "gate.release"},
                {CHANNEL_GATE_MODE, "gate.mode"},
                {CHANNEL_GATE_KEYSOURCE, "gate.key"},
                {CHANNEL_COMPRESSOR_ENABLE, "dyn"},
                {CHANNEL_DYNAMICS_TRESHOLD, "dyn.threshold"},
                {CHANNEL_DYNAMICS_RATIO, "dyn.ratio"},
                {CHANNEL_DYNAMICS_MAKEUP, "dyn.makeup"},
                {CHANNEL_DYNAMICS_ATTACK, "dyn.attack"},
                {CHANNEL_DYNAMICS_HOLD, "dyn.hold"},
                {CHANNEL_DYNAMICS_RELEASE, "dyn.release"},
                {CHANNEL_DYNAMICS_MODE, "dyn.mode"},
                {CHANNEL_DYNAMICS_KNEE, "dyn.knee"},
                {CHANNEL_DYNAMICS_MIX, "dyn.mix"},
        };
        auto add = [&list](MP_ID first, uint count, const std::string& prefix, const std::string& suffix = "")
        {
            for (uint i = 0; i < count; i++)
            {
                list.push_back({(MP_ID)((uint)first + i), prefix + std::to_string(i + 1) + suffix});
            }
        };
        add(CHANNEL_BUS_SEND01, BUS_SENDS, "send");
        add(CHANNEL_BUS_SEND01_TAPPOINT, BUS_SENDS, "send", ".tap");
        add(MUTE_GROUP_1, MUTE_GROUPS, "mutegroup");
        add(DCA_GROUP_1, DCA_GROUPS, "dca");

        // the IDs of band 5 and 6 do not follow the ones of band 1 to 4
        const std::tuple<MP_ID, MP_ID, const char*> bands[] = {{CHANNEL_EQ_TYPE1, CHANNEL_EQ_TYPE5, ".type"}, {CHANNEL_EQ_FREQ1, CHANNEL_EQ_FREQ5, ".freq"},
            {CHANNEL_EQ_GAIN1, CHANNEL_EQ_GAIN5, ".gain"}, {CHANNEL_EQ_Q1, CHANNEL_EQ_Q5, ".q"}};
        for (const auto& [first, fifth, suffix] : bands)
        {
            for (uint i = 0; i < MAX_CHAN_EQS; i++)
            {
                const uint id = i < CHANNEL_EQ_BANDS ? (uint)first + i : (uint)fifth + i - CHANNEL_EQ_BANDS;
                list.push_back({(MP_ID)id, "eq" + std::to_string(i + 1) + suffix});
            }
        }
        return list;
    }();
    return parameters;
}

// index = destination, value = source
static const NamedParameter routingParameters[] =
    {
        {ROUTING_FPGA, "route.fpga"},
        {ROUTING_DSP_INPUT, "route.in"},
        {ROUTING_DSP_INPUT_TAPPOINT, "route.in.tap"},
        {DELAY_DSP_INPUT, "route.in.delay"},
        {ROUTING_DSP_OUTPUT, "route.out"},
        {ROUTING_DSP_OUTPUT_TAPPOINT, "route.out.tap"},
        {DELAY_DSP_OUTPUT, "route.out.delay"},
};

// binaural mixer of DSP2, see page-binaural.h
static const NamedParameter binauralParameters[] =
    {
        {BINAURAL_ENABLE, "3d.on"},
        {BINAURAL_VOLUME, "3d.volume"},
        {BINAURAL_AZIMUTH, "3d.azimuth"},
        {BINAURAL_ELEVATION, "3d.elevation"},
        {BINAURAL_DISTANCE, "3d.distance"},
        {BINAURAL_ROTATION, "3d.rotation"},
        {BINAURAL_ROTATION_VERTICAL, "3d.vertical"},
        {BINAURAL_MASTER, "3d.master"},
        {BINAURAL_REVERB_LEVEL, "3d.reverb"},
        {BINAURAL_REVERB_TIME, "3d.time"},
        {BINAURAL_HEAD_YAW, "3d.yaw"},
        {BINAURAL_HEAD_PITCH, "3d.pitch"},
        {BINAURAL_HEAD_ROLL, "3d.roll"},
};

// expansion-card and recorder of the X-LIVE, see class Card
static const NamedParameter recorderControls[] =
    {
        {CARD_COMMAND, "card.command"},
        {CARD_SEEK, "card.seek"},
        {CARD_SESSION, "card.session"},
        {CARD_SDCARD, "card.slot"},
        {CARD_AUDIO_SOURCE, "card.source"},
        {CARD_NUMBER_OF_CHANNELS, "card.channels"},
};

// can not be changed by the browser
static const NamedParameter recorderStates[] =
    {
        {CARD_TRANSPORT, "card.transport"},
        {CARD_POSITION, "card.position"},
        {CARD_LENGTH, "card.length"},
        {CARD_MESSAGE, "card.message"},
        {CARD_SESSION_COUNT, "card.sessions"},
        {CARD_SESSION_NAME, "card.name"},
        {CARD_SESSION_CHANNELS, "card.tracks"},
        {CARD_MARKER_COUNT, "card.markers"},
        {CARD_SDCARD_STATE, "card.state"},
        {CARD_SDCARD_TOTAL_SPACE, "card.total"},
        {CARD_SDCARD_REMAINING_SPACE, "card.free"},
};

struct WebServer::Client
{
        uint id = 0;
        std::string address;
        mg_connection* connection = nullptr;
        std::thread sender;

        std::mutex mutex; // for everything below
        std::condition_variable wakeup;
        bool stop = false;
        bool needsAll = true;       // send the complete state with the next tick
        Role role = Role::NONE;
        bool askedForPin = false;
        int channel = -1;           // receives all parameters of this channel
        int send = -1;              // receives this send of all channels
        bool needsChannel = false;
        bool needsSend = false;
        uint groups = 0;            // GROUP_ROUTING, GROUP_EFFECTS, GROUP_ANALYZER, GROUP_RECORDER
        uint neededGroups = 0;      // these are sent completely with the next tick
        bool wantsMeters = false;
        bool wantsScreen = false;
        bool restartScreen = false;
        bool screenDue = false;
        int screenPartsInFlight = 0;
        std::vector<std::string> messages;
        std::string parameters;     // collected changes
        std::string meters;         // only the latest values
        std::string spectrum;       // only the latest values
};

WebServer::WebServer(X32BaseParameter* basepar, const WebOptions& webOptions) : X32Base(basepar), options(webOptions), effectParameters((size_t)MP_ID::__ELEMENT_COUNTER_DO_NOT_MOVE, false)
{
    for (uint type = 0; type < (uint)FX_TYPE::__ELEMENT_COUNTER_DO_NOT_MOVE; type++)
    {
        for (int i = 0; i < config->GetFxParameterCountFromType((enum FX_TYPE)type); i++)
        {
            effectParameters[(size_t)config->GetFxParameterFromType((enum FX_TYPE)type, i)] = true;
        }
    }
    for (const NamedParameter& p : binauralParameters)
    {
        effectParameters[(size_t)p.id] = true;
    }
}

WebServer::~WebServer()
{
    if (server)
    {
        mg_stop(server); // closes all connections and calls OnClose()
        mg_exit_library();
    }
}

bool WebServer::Init()
{
    const uint port = options.port;
    if (port == 0 || port > 65535)
    {
        return false;
    }

    const std::string portText = std::to_string(port);
    const std::string threads = std::to_string(MAX_WEB_CLIENTS + 4); // every WebSocket occupies one thread
    const char* settings[] =
        {
            "listening_ports", portText.c_str(),
            "num_threads", threads.c_str(),
            "request_timeout_ms", "10000",
            "websocket_timeout_ms", "3000",         // a ping is sent after this time without any data ...
            "enable_websocket_ping_pong", "yes",    // ... and the connection is closed after five missing answers
            "tcp_nodelay", "1",
            nullptr};

    mg_init_library(0);
    mg_callbacks callbacks = {};
    server = mg_start(&callbacks, this, settings);
    if (!server)
    {
        helper->Log("Webserver could not be started on port %u (already in use?)\n", port);
        mg_exit_library();
        return false;
    }

    mg_set_request_handler(server, "**", OnHttpRequest, this);
    mg_set_websocket_handler(server, "/ws", OnConnect, OnReady, OnData, OnClose, this);

    helper->Log("Webserver is running on port %u %s\n", port, options.pin.empty() ? "without PIN" : "with PIN");
    return true;
}

//#####################################################################################################################
// Main thread
//#####################################################################################################################

void WebServer::Tick10ms()
{
    if (!server)
    {
        return;
    }

    std::vector<Command> received;
    {
        std::lock_guard<std::mutex> lock(commandsMutex);
        received.swap(commands);
    }
    for (const Command& command : received)
    {
        // the role can change with every command
        Role role = Role::NONE;
        if (auto client = GetClient(command.client))
        {
            std::lock_guard<std::mutex> lock(client->mutex);
            role = client->role;
        }
        ProcessCommand(command.client, role, command.line);
    }

    std::vector<std::shared_ptr<Client>> targets;
    {
        std::lock_guard<std::mutex> lock(clientsMutex);
        for (const auto& [id, client] : clients)
        {
            targets.push_back(client);
        }
    }
    if (targets.empty())
    {
        screen.SetActive(false);
        return;
    }

    tickCounter++;

    const bool anyChange = config->HasAnyParameterChanged();
    std::string changes = anyChange ? BuildParameters(false) : "";
    std::string spectrum;
    std::string all;
    std::string meters;
    bool anyScreen = false;

    for (const auto& client : targets)
    {
        std::lock_guard<std::mutex> lock(client->mutex);
        bool wakeup = false;

        if (client->role == Role::NONE)
        {
            // no data without login
            if (!client->askedForPin)
            {
                client->askedForPin = true;
                client->messages.push_back("A");
                client->wakeup.notify_one();
            }
        }
        else if (client->needsAll || client->parameters.size() > MAX_PENDING_TEXT)
        {
            if (all.empty())
            {
                all = BuildParameters(true);
            }
            if (client->needsAll)
            {
                if (definitions.empty())
                {
                    definitions = "D" + BuildDefinitions();
                }
                client->messages.push_back(std::string(client->role == Role::FULL ? "R2 " : "R1 ") + (options.pin.empty() ? "0" : "1"));
                client->messages.push_back(BuildInfo());
                client->messages.push_back(definitions);
            }
            client->parameters = all;
            client->needsAll = false;
            client->needsChannel = client->channel >= 0;
            client->needsSend = client->send >= 0;
            client->neededGroups = client->groups;
            wakeup = true;
        }
        else if (!changes.empty())
        {
            client->parameters += changes;
            wakeup = true;
        }

        if (client->channel >= 0)
        {
            if (client->needsChannel)
            {
                client->messages.push_back(BuildFunctions(client->channel));
            }
            const std::string text = (client->needsChannel || anyChange) ? BuildChannel(client->channel, client->needsChannel) : "";
            client->needsChannel = false;
            client->parameters += text;
            wakeup |= !text.empty();
        }
        if (client->send >= 0)
        {
            const std::string text = (client->needsSend || anyChange) ? BuildSends(client->send, client->needsSend) : "";
            client->needsSend = false;
            client->parameters += text;
            wakeup |= !text.empty();
        }

        for (uint group : {GROUP_ROUTING, GROUP_EFFECTS, GROUP_ANALYZER, GROUP_RECORDER})
        {
            const bool complete = client->neededGroups & group;
            if (!(client->groups & group) || (!complete && !anyChange))
            {
                continue;
            }
            std::string text;
            switch (group)
            {
                case GROUP_ROUTING:
                    text = BuildRouting(complete);
                    break;
                case GROUP_EFFECTS:
                    text = BuildEffects(complete);
                    break;
                case GROUP_ANALYZER:
                    text = BuildAnalyzer(complete);
                    break;
                case GROUP_RECORDER:
                    text = BuildRecorder(complete);
                    break;
            }
            client->parameters += text;
            wakeup |= !text.empty();
        }
        client->neededGroups = 0;

        if (client->wantsMeters && tickCounter % METER_TICKS == 0)
        {
            if (meters.empty())
            {
                meters = BuildMeters();
            }
            client->meters = meters;
            wakeup = true;
        }

        if ((client->groups & GROUP_ANALYZER) && tickCounter % METER_TICKS == 0)
        {
            if (spectrum.empty())
            {
                spectrum = BuildSpectrum();
            }
            client->spectrum = spectrum;
            wakeup = true;
        }

        if (client->wantsScreen)
        {
            anyScreen = true;
            if (tickCounter % SCREEN_TICKS == 0)
            {
                client->screenDue = true;
                wakeup = true;
            }
        }

        if (tickCounter % 100 == 0 && client->messages.size() < 10)
        {
            client->messages.push_back("H");
            wakeup = true;
        }

        if (wakeup)
        {
            client->wakeup.notify_one();
        }
    }

    screen.SetActive(anyScreen && config->HasDisplay());
}

SurfaceElementId WebServer::GetKey(const std::string& name)
{
    static const std::map<std::string, SurfaceElementId> keys =
        {
            {"home", SurfaceElementId::HOME},
            {"meters", SurfaceElementId::METERS},
            {"routing", SurfaceElementId::ROUTING},
            {"library", SurfaceElementId::LIBRARY},
            {"effects", SurfaceElementId::EFFECTS},
            {"setup", SurfaceElementId::SETUP},
            {"monitor", SurfaceElementId::VIEW_MONITOR},
            {"scenes", SurfaceElementId::VIEW_SCENES},
            {"mutegroup", SurfaceElementId::MUTE_GRP},
            {"utility", SurfaceElementId::UTILITY},
            {"up", SurfaceElementId::UP},
            {"down", SurfaceElementId::DOWN},
            {"left", SurfaceElementId::LEFT},
            {"right", SurfaceElementId::RIGHT},
            {"enc1", SurfaceElementId::DISPLAY_ENCODER_BUTTON_1},
            {"enc2", SurfaceElementId::DISPLAY_ENCODER_BUTTON_2},
            {"enc3", SurfaceElementId::DISPLAY_ENCODER_BUTTON_3},
            {"enc4", SurfaceElementId::DISPLAY_ENCODER_BUTTON_4},
            {"enc5", SurfaceElementId::DISPLAY_ENCODER_BUTTON_5},
            {"enc6", SurfaceElementId::DISPLAY_ENCODER_BUTTON_6},
    };
    auto key = keys.find(name);
    return key == keys.end() ? SurfaceElementId::NONE : key->second;
}

WebServer::Role WebServer::Login(const std::string& address, const std::string& pin, std::chrono::steady_clock::time_point now, uint& wait)
{
    using namespace std::chrono;
    static constexpr uint FREE_ATTEMPTS = 5;
    static constexpr uint MAX_LOCK_SECONDS = 600;
    static constexpr size_t MAX_ADDRESSES = 64;

    wait = 0;
    if (options.pin.empty())
    {
        return Role::FULL;
    }

    std::erase_if(logins, [&](const auto& login)
        { return now - login.second.lastAttempt > hours(1); });
    if (!logins.contains(address) && logins.size() >= MAX_ADDRESSES)
    {
        logins.erase(std::ranges::min_element(logins, {}, [](const auto& login)
            { return login.second.lastAttempt; }));
    }

    LoginState& state = logins[address];
    if (now < state.lockedUntil)
    {
        wait = duration_cast<seconds>(state.lockedUntil - now).count() + 1;
        return Role::NONE;
    }
    state.lastAttempt = now;

    const Role role = pin == options.pin ? Role::FULL : (!options.viewPin.empty() && pin == options.viewPin) ? Role::VIEW
                                                                                                             : Role::NONE;
    if (role != Role::NONE)
    {
        logins.erase(address);
        return role;
    }

    if (++state.failures >= FREE_ATTEMPTS)
    {
        state.failures = 0;
        state.lockSeconds = std::clamp(state.lockSeconds * 2, 30u, MAX_LOCK_SECONDS);
        state.lockedUntil = now + seconds(state.lockSeconds);
        wait = state.lockSeconds;
    }
    return Role::NONE;
}

void WebServer::ProcessCommand(uint clientId, Role role, const std::string& line)
{
    uint id = 0;
    uint index = 0;
    float value = 0.0f;
    char name[16] = "";
    int number = 0;

    const char command = line.empty() ? ' ' : line[0];
    if (role == Role::NONE && command != 'p' && command != 'x')
    {
        return;
    }
    if (role == Role::VIEW && !strchr("pxmvcbg", command))
    {
        return;
    }

    switch (command)
    {
        case 'p':
            {
                auto client = GetClient(clientId);
                if (!client || role != Role::NONE)
                {
                    return;
                }

                char pin[16] = "";
                sscanf(line.c_str() + 1, "%15s", pin);
                uint wait = 0;
                const Role newRole = Login(client->address, pin, std::chrono::steady_clock::now(), wait);

                std::lock_guard<std::mutex> lock(client->mutex);
                client->role = newRole;
                client->needsAll = true;
                if (newRole == Role::NONE)
                {
                    client->messages.push_back("W" + std::to_string(wait));
                    client->wakeup.notify_one();
                }
                return;
            }

        case 's':
        case 'r':
        case 't':
            {
                const bool set = command == 's';
                if (sscanf(line.c_str() + 1, "%u %u %f", &id, &index, &value) != (set ? 3 : 2))
                {
                    return;
                }

                if (!IsWritable(id) || !std::isfinite(value) || !config->GetParameter((MP_ID)id)->IsChangeable(index))
                {
                    return;
                }

                // Config takes care of the client-mode and of the change notification
                if (set)
                {
                    config->Set((MP_ID)id, value, index);
                }
                else if (command == 'r')
                {
                    config->Reset((MP_ID)id, index);
                }
                else
                {
                    config->Toggle((MP_ID)id, index);
                }
                return;
            }

        case 'n':
            {
                if (sscanf(line.c_str() + 1, "%u%n", &index, &number) != 1 || line.size() <= (size_t)number + 2)
                {
                    return;
                }

                // same characters and length as with the keyboard of the display
                std::string text = line.substr(number + 2, CHANNEL_NAME_MAX_LENGTH);
                std::ranges::replace_if(text, [](char c)
                    { return c < ' ' || c > '~'; }, '_');
                if (text.find_first_not_of(' ') == std::string::npos || !config->GetParameter(CHANNEL_NAME)->IsChangeable(index))
                {
                    return;
                }
                config->Set(CHANNEL_NAME, String(text.c_str()), index);
                return;
            }

        case 'c':
        case 'b':
            {
                if (sscanf(line.c_str() + 1, "%d", &number) != 1)
                {
                    return;
                }
                auto client = GetClient(clientId);
                if (!client)
                {
                    return;
                }

                std::lock_guard<std::mutex> lock(client->mutex);
                const int count = command == 'c' ? MAX_VCHANNELS : BUS_SENDS;
                if (number < 0 || number >= count)
                {
                    number = -1;
                }
                if (command == 'c')
                {
                    client->channel = number;
                    client->needsChannel = number >= 0;
                }
                else
                {
                    client->send = number;
                    client->needsSend = number >= 0;
                }
                return;
            }

        case 'g':
            {
                if (sscanf(line.c_str() + 1, "%u", &index) != 1)
                {
                    return;
                }
                auto client = GetClient(clientId);
                if (!client)
                {
                    return;
                }

                std::lock_guard<std::mutex> lock(client->mutex);
                client->groups = index & (GROUP_ROUTING | GROUP_EFFECTS | GROUP_ANALYZER | GROUP_RECORDER);
                client->neededGroups = client->groups;
                return;
            }

        case 'k':
            {
                if (sscanf(line.c_str() + 1, "%15s %d", name, &number) != 2)
                {
                    return;
                }
                const SurfaceElementId key = GetKey(name);
                if (key == SurfaceElementId::NONE)
                {
                    return;
                }

                auto& pressed = pressedKeys[clientId];
                const auto position = std::find(pressed.begin(), pressed.end(), key);
                if ((number != 0) == (position != pressed.end()))
                {
                    return;
                } // no change

                if (number)
                {
                    pressed.push_back(key);
                }
                else
                {
                    pressed.erase(position);
                }
                if (OnButton)
                {
                    OnButton(key, number != 0);
                }

                // tell the user if this button has no function (e.g. "Monitor")
                const SurfaceBindingParameter* binding = config->GetSurfaceBinding(key);
                const bool encoder = strncmp(name, "enc", 3) == 0;
                if (number && !encoder && (!binding || binding->mp_action == MixerparameterAction::NONE))
                {
                    if (auto client = GetClient(clientId))
                    {
                        std::lock_guard<std::mutex> lock(client->mutex);
                        client->messages.push_back(std::string("N") + name);
                        client->wakeup.notify_one();
                    }
                }
                return;
            }

        case 'e':
            {
                if (sscanf(line.c_str() + 1, "%u %d", &index, &number) != 2)
                {
                    return;
                }
                if (index < 1 || index > 6 || number == 0)
                {
                    return;
                }
                if (OnEncoder)
                {
                    OnEncoder((SurfaceElementId)((uint)SurfaceElementId::DISPLAY_ENCODER_1 + index - 1), std::clamp(number, -20, 20));
                }
                return;
            }

        case 'm':
        case 'v':
            {
                if (sscanf(line.c_str() + 1, "%d", &number) != 1)
                {
                    return;
                }
                auto client = GetClient(clientId);
                if (!client)
                {
                    return;
                }

                std::lock_guard<std::mutex> lock(client->mutex);
                if (command == 'm')
                {
                    client->wantsMeters = number != 0;
                    return;
                }
                client->wantsScreen = number != 0;
                client->restartScreen = true;
                client->screenPartsInFlight = 0;
                return;
            }

        case 'x': // connection closed, only sent by OnClose()
            ReleaseKeys(clientId);
            return;

        default:
            return;
    }
}

// a button must not stay pressed if the tablet has lost the connection
void WebServer::ReleaseKeys(uint clientId)
{
    auto pressed = pressedKeys.find(clientId);
    if (pressed == pressedKeys.end())
    {
        return;
    }

    for (SurfaceElementId key : pressed->second)
    {
        if (OnButton)
        {
            OnButton(key, false);
        }
    }
    pressedKeys.erase(pressed);
}

bool WebServer::IsWritable(uint id)
{
    auto sameId = [id](const NamedParameter& p)
    { return (uint)p.id == id; };
    return std::ranges::any_of(webParameters, [id](const WebParameter& p)
               { return p.writable && (uint)p.id == id; }) ||
        std::ranges::any_of(GetChannelParameters(), sameId) || std::ranges::any_of(routingParameters, sameId) ||
        std::ranges::any_of(recorderControls, sameId) ||
        id == (uint)MP_ID::FX_TYPE || (id < effectParameters.size() && effectParameters[id]);
}

std::string WebServer::BuildInfo()
{
    // the other XLR-connectors do not exist, see Fpga::fixInputRoutingForDifferentProductTypes()
    uint inputs = 32;
    uint outputs = 16;
    if (config->IsModelX32Core())
    {
        inputs = 0;
        outputs = 0;
    }
    else if (config->IsModelX32ProducerOrRackOrM32R() || config->IsModelX32Compact())
    {
        inputs = 16;
        if (!config->IsModelX32Producer())
        {
            outputs = 8;
        }
    }

    return std::string("I") + (config->HasDisplay() ? "1 " : "0 ") + std::to_string(DISPLAY_RESOLUTION_X) + " " +
        std::to_string(DISPLAY_RESOLUTION_Y) + " " + std::to_string(config->GetUint(SAMPLERATE)) + " " +
        std::to_string(inputs) + " " + std::to_string(outputs) + " " + GIT_VERSION;
}

std::string WebServer::BuildFunctions(uint index)
{
    const bool toMatrix = helper->IsInChannelBlock(index, X32_VCHANNEL_BLOCK::BUS) || helper->IsInChannelBlock(index, X32_VCHANNEL_BLOCK::MAIN) ||
        helper->IsInChannelBlock(index, X32_VCHANNEL_BLOCK::MAINSUB);
    const uint sends = index < (uint)X32_VCHANNEL_BLOCK::BUS ? BUS_SENDS : toMatrix ? MAX_MATRIX
                                                                                    : 0;

    char buffer[64];
    snprintf(buffer, sizeof(buffer), "C%u %u %d %d %d %u", index, helper->GetEqBandCount(index), helper->HasLowcut(index),
        helper->HasGate(index), helper->HasDynamics(index), sends);
    return buffer;
}

// One line per parameter, separated by tabs: name, ID, kind, minimum, maximum, default, decimal places, 1 = logarithmic, title, options ...
void WebServer::AddDefinition(std::string& text, const std::string& name, MP_ID id)
{
    Mixerparameter* parameter = config->GetParameter(id);
    const MP_UOM unit = parameter->GetUOM();
    const char* kind = "";
    switch (unit)
    {
        case MP_UOM::DB: kind = "dB"; break;
        case MP_UOM::HZ: kind = "Hz"; break;
        case MP_UOM::MS: kind = "ms"; break;
        case MP_UOM::SECONDS: kind = "s"; break;
        case MP_UOM::PERCENT: kind = "%"; break;
        case MP_UOM::PANORAMA: kind = "pan"; break;
        case MP_UOM::DB_PER_OCTAVE: kind = "slope"; break;
        case MP_UOM::DEGREE: kind = "°"; break;
        case MP_UOM::DEGREE_LEFT_RIGHT: kind = "°LR"; break;
        case MP_UOM::DEGREE_PER_SECOND: kind = "°/s"; break;
        case MP_UOM::METER: kind = "m"; break;
        default: break;
    }
    const bool hasOptions = std::ranges::contains(std::initializer_list<MP_UOM>{MP_UOM::EQ_TYPE, MP_UOM::GATE_MODE, MP_UOM::DYNAMICS_MODE,
                                                      MP_UOM::KEY_SOURCE, MP_UOM::DSP_CHANNEL, MP_UOM::TAPPOINT, MP_UOM::FPGA_ROUTING, MP_UOM::DSP_ROUTING, MP_UOM::FX_TYPE,
                                                      MP_UOM::CARD_NUMBER_OF_CHANNELS},
        unit);
    if (hasOptions)
    {
        kind = "list";
    }
    if (parameter->GetType() == MP_VALUE_TYPE::BOOL)
    {
        kind = "switch";
    }

    char buffer[96];
    snprintf(buffer, sizeof(buffer), "\t%u\t%s\t%g\t%g\t%g\t%u\t%d\t", (uint)id, kind, (double)parameter->GetMin(), (double)parameter->GetMax(),
        (double)parameter->GetStandard(), parameter->GetType() == MP_VALUE_TYPE::FLOAT ? parameter->GetDecimaPlaces() : 0, parameter->IsLogarithmic());
    text += name + buffer + parameter->GetName().c_str();
    for (uint i = 0; hasOptions && i <= (uint)parameter->GetMax(); i++)
    {
        text += std::string("\t") + parameter->GetOptionName(i).c_str();
    }
    text += "\n";
}

std::string WebServer::BuildDefinitions()
{
    std::string text;
    for (const NamedParameter& p : GetChannelParameters())
    {
        AddDefinition(text, p.name, p.id);
    }
    for (const NamedParameter& p : routingParameters)
    {
        AddDefinition(text, p.name, p.id);
    }
    for (const NamedParameter& p : recorderControls)
    {
        AddDefinition(text, p.name, p.id);
    }
    for (const NamedParameter& p : recorderStates)
    {
        AddDefinition(text, p.name, p.id);
    }

    // parameters of the effects: "fx<type>.<number>"
    AddDefinition(text, "dsp2", DSP2_PROGRAM);
    for (const NamedParameter& p : binauralParameters)
    {
        AddDefinition(text, p.name, p.id);
    }
    AddDefinition(text, "fx", MP_ID::FX_TYPE);
    for (uint type = 0; type < (uint)FX_TYPE::__ELEMENT_COUNTER_DO_NOT_MOVE; type++)
    {
        for (int i = 0; i < config->GetFxParameterCountFromType((enum FX_TYPE)type); i++)
        {
            AddDefinition(text, "fx" + std::to_string(type) + "." + std::to_string(i), config->GetFxParameterFromType((enum FX_TYPE)type, i));
        }
    }
    return text;
}

void WebServer::AddParameter(std::string& text, MP_ID id, uint index)
{
    char buffer[48];
    if (config->GetParameter(id)->GetType() == MP_VALUE_TYPE::STRING)
    {
        snprintf(buffer, sizeof(buffer), "%u %u ", (uint)id, index);
        std::string value = config->GetString(id, index).c_str();
        std::ranges::replace_if(value, [](char c)
            { return (unsigned char)c < ' '; }, ' ');
        text += buffer + value + "\n";
        return;
    }

    const float value = config->GetFloat(id, index);
    if (value == (int)value)
    {
        snprintf(buffer, sizeof(buffer), "%u %u %d\n", (uint)id, index, (int)value);
    }
    else
    {
        snprintf(buffer, sizeof(buffer), "%u %u %.2f\n", (uint)id, index, (double)value);
    }
    text += buffer;
}

// changed (or all) indexes of a parameter
void WebServer::AddParameters(std::string& text, MP_ID id, bool all)
{
    if (all)
    {
        for (uint index = 0; index < config->GetParameter(id)->GetInstances(); index++)
        {
            AddParameter(text, id, index);
        }
        return;
    }

    const auto* changed = config->GetChangedParameterList();
    const auto entry = changed->find(id);
    if (entry == changed->end())
    {
        return;
    }
    for (uint index : entry->second)
    {
        AddParameter(text, id, index);
    }
}

std::string WebServer::BuildChannel(uint index, bool all)
{
    std::string text;
    for (const NamedParameter& p : GetChannelParameters())
    {
        if (all || config->HasParameterChanged(p.id, index))
        {
            AddParameter(text, p.id, index);
        }
    }
    return text;
}

std::string WebServer::BuildSends(uint send, bool all)
{
    std::string text;
    const MP_ID id = config->MpCalcId(CHANNEL_BUS_SEND01, send);
    for (uint index = 0; index < MAX_VCHANNELS; index++)
    {
        if (all || config->HasParameterChanged(id, index))
        {
            AddParameter(text, id, index);
        }
    }
    return text;
}

std::string WebServer::BuildRouting(bool all)
{
    std::string text;
    for (const NamedParameter& p : routingParameters)
    {
        AddParameters(text, p.id, all);
    }
    return text;
}

std::string WebServer::BuildRecorder(bool all)
{
    std::string text;
    for (const NamedParameter& p : recorderControls)
    {
        // these are only used to trigger something
        if (p.id != CARD_COMMAND && p.id != CARD_SEEK)
        {
            AddParameters(text, p.id, all);
        }
    }
    for (const NamedParameter& p : recorderStates)
    {
        AddParameters(text, p.id, all);
    }
    return text;
}

std::string WebServer::BuildAnalyzer(bool all)
{
    std::string text;
    for (MP_ID id : {ROUTING_DSP_OUTPUT, ROUTING_DSP_OUTPUT_TAPPOINT})
    {
        if (all || config->HasParameterChanged(id, DSP_OUTPUT_IDX_RTA))
        {
            AddParameter(text, id, DSP_OUTPUT_IDX_RTA);
        }
    }
    return text;
}

// "T", followed by one byte per band: 0 = -120dBFS ... 240 = 0dBFS, 0.5dB per step
std::string WebServer::BuildSpectrum()
{
    std::string data = "T";
    for (float amplitude : state->rtaData)
    {
        // DSP2 uses a Hann-window without compensation, so a full-scale sine has only half of its amplitude
        const float level = amplitude > 1.0f ? 20.0f * log10f(amplitude / 1073741824.0f) : -120.0f;
        data += (char)(uint8_t)std::clamp((level + 120.0f) * 2.0f + 0.5f, 0.0f, 255.0f);
    }
    return data;
}

std::string WebServer::BuildEffects(bool all)
{
    std::string text;
    for (uint slot = 0; slot < MAX_FX_SLOTS; slot++)
    {
        if (!all && !config->HasParameterChanged(MP_ID::FX_TYPE, slot))
        {
            continue;
        }

        // the browser only knows the parameters of the effects that have been installed up to now
        const enum FX_TYPE type = (enum FX_TYPE)config->GetUint(MP_ID::FX_TYPE, slot);
        for (int i = 0; i < config->GetFxParameterCountFromType(type); i++)
        {
            AddParameter(text, config->GetFxParameterFromType(type, i), slot);
        }
        AddParameter(text, MP_ID::FX_TYPE, slot);
    }
    AddParameters(text, CHANNEL_INSERT_SOURCE, all);
    AddParameters(text, DSP2_PROGRAM, all);
    if (all)
    {
        for (const NamedParameter& p : binauralParameters)
        {
            AddParameters(text, p.id, all);
        }
        return text;
    }

    for (const auto& [id, slots] : *config->GetChangedParameterList())
    {
        if ((size_t)id >= effectParameters.size() || !effectParameters[(size_t)id])
        {
            continue;
        }
        for (uint slot : slots)
        {
            AddParameter(text, id, slot);
        }
    }
    return text;
}

std::string WebServer::BuildParameters(bool all)
{
    std::string text;
    for (const WebParameter& p : webParameters)
    {
        AddParameters(text, p.id, all);
    }
    return text;
}

// "M", main left, main right, sub, followed by three bytes per channel: level, reduction of gate and dynamics.
// At the end the levels without a channel: FX-Insert 1-8, DSP2-Aux 1-8, Monitor L/R and Talkback.
// Level: 0 = -120dBFS ... 120 = 0dBFS, 126 = clip. Reduction: 0.5dB per step
std::string WebServer::BuildMeters()
{
    auto level = [this](MP_ID id, uint index = 0)
    { return (char)std::clamp(config->GetInt(id, index) + 120, 0, 126); };
    auto reduction = [this](MP_ID id, uint index)
    { return (char)std::clamp((int)(config->GetFloat(id, index) * 2.0f), 0, 127); };

    std::string data = "M";
    data += level(MAIN_L_METER_DECAYED_POST_GAIN);
    data += level(MAIN_R_METER_DECAYED_POST_GAIN);
    data += level(SUB_METER_DECAYED_POST_GAIN);
    for (uint i = 0; i < MAX_VCHANNELS; i++)
    {
        data += level(CHANNEL_METER_DECAYED_POST_GAIN, i);
        data += reduction(CHANNEL_GATE_GAINREDUCTION, i);
        data += reduction(CHANNEL_DYNAMICS_GAINREDUCTION, i);
    }
    for (uint32_t peak : state->extraMeterDecay)
    {
        data += (char)std::clamp(helper->get_dbfs_from_peak_arm_opt(peak) + 120, 0, 126);
    }
    return data;
}

std::shared_ptr<WebServer::Client> WebServer::GetClient(uint id)
{
    std::lock_guard<std::mutex> lock(clientsMutex);
    auto client = clients.find(id);
    return client == clients.end() ? nullptr : client->second;
}

//#####################################################################################################################
// Threads of the webserver. No access to config, state or LVGL from here!
//#####################################################################################################################

// one thread per client
void WebServer::SendLoop(Client& client)
{
    std::vector<uint32_t> sentTiles;
    std::vector<uint8_t> part;

    auto send = [&client](int opcode, const char* data, size_t size)
    {
        return mg_websocket_write(client.connection, opcode, data, size) > 0;
    };

    while (true)
    {
        std::vector<std::string> messages;
        std::string parameters;
        std::string meters;
        std::string spectrum;
        bool sendScreen = false;
        {
            std::unique_lock<std::mutex> lock(client.mutex);
            auto screenReady = [&client]
            { return client.wantsScreen && client.screenDue && client.screenPartsInFlight < SCREEN_PARTS_IN_FLIGHT; };
            client.wakeup.wait(lock, [&]
                { return client.stop || !client.messages.empty() || !client.parameters.empty() || !client.meters.empty() || !client.spectrum.empty() || screenReady(); });
            if (client.stop)
            {
                return;
            }

            messages.swap(client.messages);
            parameters.swap(client.parameters);
            meters.swap(client.meters);
            spectrum.swap(client.spectrum);
            if (client.restartScreen)
            {
                client.restartScreen = false;
                sentTiles.clear();
            }
            if (screenReady())
            {
                sendScreen = true;
                client.screenDue = false;
            }
        }

        bool ok = true;
        for (const std::string& message : messages)
        {
            ok = ok && send(MG_WEBSOCKET_OPCODE_BINARY, message.data(), message.size());
        }
        if (!parameters.empty())
        {
            parameters.insert(0, "P");
            ok = ok && send(MG_WEBSOCKET_OPCODE_BINARY, parameters.data(), parameters.size());
        }
        if (!meters.empty())
        {
            ok = ok && send(MG_WEBSOCKET_OPCODE_BINARY, meters.data(), meters.size());
        }
        if (!spectrum.empty())
        {
            ok = ok && send(MG_WEBSOCKET_OPCODE_BINARY, spectrum.data(), spectrum.size());
        }

        if (sendScreen && ok)
        {
            part.assign(1, 'S');
            const bool more = screen.Encode(sentTiles, part, SCREEN_PART_SIZE);
            if (part.size() > 1)
            {
                {
                    std::lock_guard<std::mutex> lock(client.mutex);
                    client.screenPartsInFlight++;
                    if (more)
                    {
                        client.screenDue = true;
                    }
                }
                ok = send(MG_WEBSOCKET_OPCODE_BINARY, (const char*)part.data(), part.size());
            }
        }

        if (!ok)
        {
            return;
        } // the reading thread notices the lost connection as well and calls OnClose()
    }
}

void WebServer::AddCommand(uint clientId, std::string line)
{
    std::lock_guard<std::mutex> lock(commandsMutex);
    if (commands.size() < MAX_COMMANDS || line == "x")
    {
        commands.push_back({clientId, std::move(line)});
    }
}

int WebServer::OnHttpRequest(mg_connection* connection, void* arg)
{
    const mg_request_info* request = mg_get_request_info(connection);
    const std::string method = request->request_method ? request->request_method : "";
    const std::string uri = request->local_uri ? request->local_uri : "";

    const unsigned char* data = nullptr;
    unsigned int size = 0;
    const char* type = "";

    if (uri == "/" || uri == "/index.html")
    {
        data = web_index_html;
        size = web_index_html_size;
        type = "text/html";
    }
    else if (uri == "/style.css")
    {
        data = web_style_css;
        size = web_style_css_size;
        type = "text/css";
    }
    else if (uri == "/app.js")
    {
        data = web_app_js;
        size = web_app_js_size;
        type = "text/javascript";
    }

    if (method != "GET" && method != "HEAD")
    {
        mg_printf(connection, "HTTP/1.1 405 Method Not Allowed\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
        return 405;
    }
    if (!data)
    {
        mg_printf(connection, "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
        return 404;
    }

    mg_printf(connection,
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: %s; charset=utf-8\r\n"
        "Content-Encoding: gzip\r\n"
        "Content-Length: %u\r\n"
        "Cache-Control: no-cache\r\n"
        "X-Content-Type-Options: nosniff\r\n"
        "X-Frame-Options: DENY\r\n"
        "Connection: close\r\n\r\n",
        type, size);
    if (method == "GET")
    {
        mg_write(connection, data, size);
    }
    return 200;
}

// returns 0 to accept the connection
int WebServer::OnConnect(const mg_connection* connection, void* arg)
{
    // a website from somewhere else must not control the mixer via the browser of a user
    const char* origin = mg_get_header(connection, "Origin");
    const char* host = mg_get_header(connection, "Host");
    if (!origin)
    {
        return 0;
    } // not a browser

    const char* originHost = strstr(origin, "://");
    return (originHost && host && strcasecmp(originHost + 3, host) == 0) ? 0 : 1;
}

void WebServer::OnReady(mg_connection* connection, void* arg)
{
    WebServer* self = static_cast<WebServer*>(arg);
    std::lock_guard<std::mutex> lock(self->clientsMutex);

    if (self->clients.size() >= MAX_WEB_CLIENTS)
    {
        mg_set_user_connection_data(connection, nullptr);
        mg_websocket_write(connection, MG_WEBSOCKET_OPCODE_BINARY, "F", 1);
        mg_websocket_write(connection, MG_WEBSOCKET_OPCODE_CONNECTION_CLOSE, "\x03\xE8", 2);
        return;
    }

    auto client = std::make_shared<Client>();
    client->id = self->nextClientId++;
    client->connection = connection;
    client->address = mg_get_request_info(connection)->remote_addr;
    client->role = self->options.pin.empty() ? Role::FULL : Role::NONE;
    client->sender = std::thread([self, target = client.get()]
        { self->SendLoop(*target); });
    mg_set_user_connection_data(connection, client.get());
    self->clients[client->id] = client;
}

// returns 0 to close the connection
int WebServer::OnData(mg_connection* connection, int flags, char* data, size_t length, void* arg)
{
    WebServer* self = static_cast<WebServer*>(arg);
    Client* client = static_cast<Client*>(mg_get_user_connection_data(connection));
    const int opcode = flags & 0x0F;

    if (!client || opcode == MG_WEBSOCKET_OPCODE_CONNECTION_CLOSE || length > MAX_COMMAND_SIZE)
    {
        return 0;
    }
    if (opcode != MG_WEBSOCKET_OPCODE_TEXT)
    {
        return 1;
    }

    const std::string text(data, length);
    for (size_t start = 0; start < text.size();)
    {
        const size_t end = std::min(text.find('\n', start), text.size());
        std::string line = text.substr(start, end - start);
        start = end + 1;

        if (line == "a")
        {
            std::lock_guard<std::mutex> lock(client->mutex);
            client->screenPartsInFlight = std::max(0, client->screenPartsInFlight - 1);
            client->wakeup.notify_one();
        }
        else if (line != "x" && !line.empty())
        {
            self->AddCommand(client->id, std::move(line));
        }
    }
    return 1;
}

void WebServer::OnClose(const mg_connection* connection, void* arg)
{
    WebServer* self = static_cast<WebServer*>(arg);
    Client* data = static_cast<Client*>(mg_get_user_connection_data(connection));
    if (!data)
    {
        return;
    }

    std::shared_ptr<Client> client = self->GetClient(data->id);
    if (!client)
    {
        return;
    }

    {
        std::lock_guard<std::mutex> lock(client->mutex);
        client->stop = true;
        client->wakeup.notify_one();
    }
    client->sender.join(); // must not use the connection anymore

    {
        std::lock_guard<std::mutex> lock(self->clientsMutex);
        self->clients.erase(client->id);
    }
    self->AddCommand(client->id, "x");
}

//#####################################################################################################################
// Tests
//#####################################################################################################################

TEST_CASE("WebServer: commands of the browser are checked")
{
    auto helper = std::make_unique<Helper>();
    auto state = std::make_unique<State>();
    auto testConfig = std::make_unique<Config>("X32C", helper.get(), false);
    Config& config = *testConfig;
    X32BaseParameter basepar(nullptr, testConfig.get(), state.get(), helper.get());
    WebServer web(&basepar, {.pin = "123456", .viewPin = "1111"});
    using Role = WebServer::Role;

    auto send = [&](const std::string& text, Role role = Role::FULL)
    { REQUIRE_NOTHROW(web.ProcessCommand(1, role, text)); };
    const std::string volume = std::to_string((uint)CHANNEL_VOLUME);
    const std::string mute = std::to_string((uint)CHANNEL_MUTE);

    SUBCASE("parameters")
    {
        send("s " + volume + " 3 -12.5");
        CHECK(config.GetFloat(CHANNEL_VOLUME, 3) == doctest::Approx(-12.5));
        CHECK(web.BuildParameters(false).find(volume + " 3 -12.50\n") != std::string::npos);

        send("s " + volume + " 3 5000");
        CHECK(config.GetFloat(CHANNEL_VOLUME, 3) == doctest::Approx(CHANNEL_VOLUME_MAX));

        send("t " + mute + " 5");
        CHECK(config.GetBool(CHANNEL_MUTE, 5));
        send("s " + mute + " 5 0");
        CHECK_FALSE(config.GetBool(CHANNEL_MUTE, 5));
    }

    SUBCASE("invalid commands do not change anything")
    {
        const std::string before = web.BuildParameters(true);
        config.SaveResetAndUnfreezeChangedParameterList();
        for (const char* text : {"", " ", "s", "s 1", "t", "k", "k home", "k xyz 1", "e", "e 0 1", "e 7 1", "e 1 0", "m", "v 1", "?",
                 "s 99999999 0 1", "s -1 0 1", "t 0 0", "s 0 0 0", "k aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa 1"})
        {
            send(text);
        }
        send("s " + volume + " 81 0");
        send("s " + volume + " -1 0");
        send("s " + volume + " 0 nan");
        send("s " + volume + " 0 inf");
        send("s " + std::to_string((uint)CHANNEL_NAME) + " 0 1");
        send("s " + std::to_string((uint)LED_BRIGHTNESS) + " 0 1"); // not available in the browser
        for (const char* text : {"n", "n 1", "n 1 ", "n 1    ", "n 81 abc", "n -1 abc", "c", "b x", "p", "r 0 0"})
        {
            send(text);
        }
        CHECK_FALSE(config.HasAnyParameterChanged());
        CHECK(web.BuildParameters(true) == before);
    }

    SUBCASE("channel parameters")
    {
        const uint threshold = (uint)CHANNEL_GATE_TRESHOLD;
        send("s " + std::to_string(threshold) + " 4 -33.5");
        CHECK(web.BuildChannel(4, false) == std::to_string(threshold) + " 4 -33.50\n");
        CHECK(web.BuildChannel(5, false) == "");
        send("r " + std::to_string(threshold) + " 4");
        CHECK(config.GetFloat(CHANNEL_GATE_TRESHOLD, 4) == doctest::Approx(GATE_THRESHOLD_MIN));

        const uint send3 = (uint)CHANNEL_BUS_SEND03;
        send("s " + std::to_string(send3) + " 7 -6");
        CHECK(web.BuildSends(2, false) == std::to_string(send3) + " 7 -6\n");
        CHECK(web.BuildSends(3, false) == "");

        send("n 2 Vocal \x01 too long");
        CHECK(std::string(config.GetString(CHANNEL_NAME, 2).c_str()) == "Vocal _ ");
    }

    SUBCASE("definitions do not change any value")
    {
        config.Set(CHANNEL_EQ_TYPE1, 3u, 0);
        const std::string before = web.BuildChannel(0, true);
        const std::string definitions = web.BuildDefinitions();
        CHECK(web.BuildChannel(0, true) == before);
        CHECK(definitions.find("eq1.type\t100\tlist\t0\t7\t1\t0\t0\tEQ Type 1\tAllpass\tPEQ\tLShv") != std::string::npos);
        CHECK(definitions.find("eq6.q\t338\t") != std::string::npos);
        CHECK(definitions.find("eq2.freq\t105\tHz\t20\t20000\t500\t0\t1\t") != std::string::npos);
    }

    SUBCASE("routing")
    {
        const std::string fpga = std::to_string((uint)ROUTING_FPGA);
        const std::string all = web.BuildRouting(true);
        CHECK(std::ranges::count(all, '\n') == 208 + 3 * 40 + 2 * 64 + 40);

        config.SaveResetAndUnfreezeChangedParameterList();
        send("s " + fpga + " 207 208");
        send("s " + fpga + " 208 1"); // does not exist
        send("s " + fpga + " 206 999"); // limited to the last source
        send("s " + std::to_string((uint)ROUTING_DSP_OUTPUT) + " 63 92");
        CHECK(config.GetUint(ROUTING_FPGA, 207) == 208);
        CHECK(config.GetUint(ROUTING_FPGA, 206) == 208);
        CHECK(web.BuildRouting(false) == fpga + " 206 208\n" + fpga + " 207 208\n" + std::to_string((uint)ROUTING_DSP_OUTPUT) + " 63 92\n");

        // names of the first and last source
        const std::string definitions = web.BuildDefinitions();
        CHECK(definitions.find("route.fpga\t17\tlist\t0\t208\t0\t0\t0\tRouting FPGA\tOFF\tXLR In 1\t") != std::string::npos);
        CHECK(definitions.find("\tB In 48\n") != std::string::npos);
        CHECK(definitions.find("\tTalkback\n") != std::string::npos);
        CHECK(definitions.find("???") == std::string::npos);
    }

    SUBCASE("analyzer")
    {
        const std::string source = std::to_string((uint)ROUTING_DSP_OUTPUT);
        const std::string tap = std::to_string((uint)ROUTING_DSP_OUTPUT_TAPPOINT);
        config.SaveResetAndUnfreezeChangedParameterList();
        send("s " + source + " 62 5");
        CHECK(web.BuildAnalyzer(false).empty());
        send("s " + source + " 63 5");
        CHECK(web.BuildAnalyzer(false) == source + " 63 5\n");
        send("s " + tap + " 63 2");
        CHECK(web.BuildAnalyzer(true) == source + " 63 5\n" + tap + " 63 2\n");

        state->rtaData[0] = 1073741824.0f;  // full-scale sine
        state->rtaData[1] = 107374182.4f;   // -20dB
        state->rtaData[2] = 4294967296.0f;
        state->rtaData[3] = -1.0f;
        state->rtaData[4] = NAN;
        const std::string data = web.BuildSpectrum();
        REQUIRE(data.size() == 1 + RTA_BANDS);
        CHECK((uint8_t)data[1] == 240);
        CHECK((uint8_t)data[2] == 200);
        CHECK((uint8_t)data[3] == 255);
        CHECK((uint8_t)data[4] == 0);
        CHECK((uint8_t)data[5] == 0);
        CHECK((uint8_t)data[RTA_BANDS] == 0);
    }

    SUBCASE("effects")
    {
        const std::string type = std::to_string((uint)MP_ID::FX_TYPE);
        const std::string roomsize = std::to_string((uint)FX_REVERB_ROOMSIZE);

        config.SaveResetAndUnfreezeChangedParameterList();
        CHECK(web.BuildEffects(false).empty());
        send("s " + type + " 7 1");
        const std::string text = web.BuildEffects(false); // parameters of the new effect
        CHECK(text.find(roomsize + " 7 150\n") != std::string::npos);
        CHECK(text.find(type + " 7 1\n") != std::string::npos);

        config.SaveResetAndUnfreezeChangedParameterList();
        send("s " + roomsize + " 7 200");
        CHECK(web.BuildEffects(false) == roomsize + " 7 200\n");
        send("s " + roomsize + " 8 200"); // slot does not exist
        CHECK(web.BuildEffects(false) == roomsize + " 7 200\n");

        // binaural mixer
        const std::string azimuth = std::to_string((uint)BINAURAL_AZIMUTH);
        config.SaveResetAndUnfreezeChangedParameterList();
        send("s " + azimuth + " 15 -90");
        CHECK(web.BuildEffects(false) == azimuth + " 15 -90\n");
        CHECK(web.BuildEffects(true).find("\n" + azimuth + " 15 -90\n") != std::string::npos);
        config.SaveResetAndUnfreezeChangedParameterList();
        send("s " + std::to_string((uint)DSP2_PROGRAM) + " 0 2"); // loading a program is only possible at the console
        CHECK(config.GetUint(DSP2_PROGRAM) == 0);

        const std::string definitions = web.BuildDefinitions();
        for (uint i = 0; i < (uint)FX_TYPE::__ELEMENT_COUNTER_DO_NOT_MOVE; i++)
        {
            const bool found = definitions.find("\nfx" + std::to_string(i) + ".0\t") != std::string::npos;
            CHECK(found == (i != (uint)FX_TYPE::NONE && i != (uint)FX_TYPE::TRUEEQ));
        }
    }

    SUBCASE("roles")
    {
        for (Role role : {Role::NONE, Role::VIEW})
        {
            int events = 0;
            web.OnButton = [&](SurfaceElementId, bool)
            { events++; };
            web.OnEncoder = [&](SurfaceElementId, int)
            { events++; };
            config.SaveResetAndUnfreezeChangedParameterList();
            for (const std::string& text : {"s " + volume + " 0 0", "t " + mute + " 0", "r " + volume + " 0", std::string("n 0 abc"), std::string("k home 1"), std::string("e 1 1")})
            {
                send(text, role);
            }
            CHECK_FALSE(config.HasAnyParameterChanged());
            CHECK(events == 0);
        }
    }

    SUBCASE("login")
    {
        auto now = std::chrono::steady_clock::now();
        uint wait = 0;
        CHECK(web.Login("a", "123456", now, wait) == Role::FULL);
        CHECK(web.Login("a", "1111", now, wait) == Role::VIEW);
        CHECK(web.Login("a", "", now, wait) == Role::NONE);
        CHECK(web.Login("a", "1234567", now, wait) == Role::NONE);
        CHECK(web.Login("a", "12345", now, wait) == Role::NONE);
        CHECK(web.Login("a", "0", now, wait) == Role::NONE);
        CHECK(wait == 0);
        CHECK(web.Login("a", "0", now, wait) == Role::NONE);
        CHECK(wait == 30);
        CHECK(web.Login("a", "123456", now, wait) == Role::NONE); // locked, even with the correct PIN
        CHECK(web.Login("b", "123456", now, wait) == Role::FULL); // other devices are not affected
        now += std::chrono::seconds(31);
        for (int i = 0; i < 5; i++)
        {
            web.Login("a", "0", now, wait);
        }
        CHECK(wait == 60);
        CHECK(web.Login("a", "123456", now + std::chrono::seconds(61), wait) == Role::FULL);
        for (int i = 0; i < 500; i++)
        {
            web.Login(std::to_string(i), "0", now, wait);
        } // limited memory

        X32BaseParameter open(nullptr, testConfig.get(), state.get(), helper.get());
        WebServer withoutPin(&open, {});
        CHECK(withoutPin.Login("a", "", now, wait) == Role::FULL);
    }

    SUBCASE("buttons and encoders")
    {
        std::vector<std::pair<SurfaceElementId, int>> events;
        web.OnButton = [&](SurfaceElementId id, bool pressed)
        { events.push_back({id, pressed}); };
        web.OnEncoder = [&](SurfaceElementId id, int amount)
        { events.push_back({id, amount}); };

        send("k home 1");
        send("k home 1"); // repeated
        send("k home 0");
        send("k home 0");
        send("e 6 -3");
        send("k enc2 1");
        send("x"); // connection lost
        send("x");

        CHECK(events == std::vector<std::pair<SurfaceElementId, int>>{{SurfaceElementId::HOME, 1}, {SurfaceElementId::HOME, 0}, {SurfaceElementId::DISPLAY_ENCODER_6, -3}, {SurfaceElementId::DISPLAY_ENCODER_BUTTON_2, 1}, {SurfaceElementId::DISPLAY_ENCODER_BUTTON_2, 0}});
    }
}

}
