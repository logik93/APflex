// SPDX-License-Identifier: AGPL-3.0-only
#include <clap/clap.h>
#include <pluginterfaces/base/ipluginbase.h>
#include <pluginterfaces/vst/ivstaudioprocessor.h>
#include <pluginterfaces/vst/ivsteditcontroller.h>
#include <pluginterfaces/vst/ivstmessage.h>
#include <pluginterfaces/vst/ivstprocesscontext.h>
#include <pluginterfaces/vst/vstspeaker.h>

#include <X11/Xlib.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <iostream>
#include <poll.h>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace
{
constexpr int blockSize = 256, blocks = 42;
constexpr double sampleRate = 48000, bpm = 120;

void require(bool condition, const char* message)
{
    if (condition) return;
    std::cerr << message << '\n';
    std::exit(1);
}

struct Library
{
    explicit Library(const char* path) : handle(dlopen(path, RTLD_LOCAL | RTLD_NOW))
    {
        if (!handle) require(false, dlerror());
    }
    ~Library() { dlclose(handle); }
    template<typename T> T get(const char* name) const
    {
        auto value = reinterpret_cast<T>(dlsym(handle, name));
        require(value != nullptr, name);
        return value;
    }
    void* handle;
};

struct Audio
{
    void reset() { l.fill(.4f); r.fill(-.3f); }
    std::array<float, blockSize> l {}, r {};
    std::array<float*, 2> channels {l.data(), r.data()};
};

void checkDry(const Audio& audio, bool mono)
{
    require(std::all_of(audio.l.begin(), audio.l.end(), [](float sample) { return sample == .4f; }),
            "Init leaves the left input dry");
    if (!mono)
        require(std::all_of(audio.r.begin(), audio.r.end(), [](float sample) { return sample == -.3f; }),
                "Init leaves the right input dry");
}

void guiTest(const clap_plugin_t* plugin, Display* display, const std::vector<pollfd>& fds, int hold)
{
    const auto* gui = static_cast<const clap_plugin_gui_t*>(plugin->get_extension(plugin, CLAP_EXT_GUI));
    require(gui && gui->is_api_supported(plugin, CLAP_WINDOW_API_X11, false), "Missing CLAP X11 editor");

    const auto parent = XCreateSimpleWindow(display, DefaultRootWindow(display), 10, 10, 1160, 746, 0, 0, 0);
    XStoreName(display, parent, "APflex format test");
    XMapWindow(display, parent);
    XSync(display, False);

    require(gui->create(plugin, CLAP_WINDOW_API_X11, false), "Unable to create the editor");
    uint32_t width = 0, height = 0;
    require(gui->get_size(plugin, &width, &height) && width >= 570 && width <= 1710
            && std::abs(static_cast<double>(height) - width * 812.0 / 1140.0) <= 1.0,
            "The editor uses the compact aspect ratio at the remembered width");
    uint32_t resizedWidth = width == 798 ? 684 : 798;
    uint32_t resizedHeight = static_cast<uint32_t>(std::lround(resizedWidth * 812.0 / 1140.0));
    require(gui->adjust_size(plugin, &resizedWidth, &resizedHeight)
            && gui->set_size(plugin, resizedWidth, resizedHeight), "Resize the embedded editor");
    // Save the resized instance, replace its size, then reload into a new editor.
    const auto* state = static_cast<const clap_plugin_state_t*>(plugin->get_extension(plugin, CLAP_EXT_STATE));
    std::vector<std::uint8_t> saved;
    clap_ostream_t output {&saved, [](const clap_ostream_t* stream, const void* data, uint64_t size) -> int64_t
    {
        auto& bytes = *static_cast<std::vector<std::uint8_t>*>(stream->ctx);
        const auto* begin = static_cast<const std::uint8_t*>(data);
        bytes.insert(bytes.end(), begin, begin + size);
        return static_cast<int64_t>(size);
    }};
    require(state && state->save(plugin, &output), "Save resized editor state");
    require(gui->set_size(plugin, width, height), "Replace saved editor size");
    gui->destroy(plugin);
    struct SavedReader { const std::vector<std::uint8_t>& bytes; std::size_t position = 0; } reader {saved};
    clap_istream_t input {&reader, [](const clap_istream_t* stream, void* data, uint64_t size) -> int64_t
    {
        auto& source = *static_cast<SavedReader*>(stream->ctx);
        const auto length = std::min<std::size_t>(size, source.bytes.size() - source.position);
        std::memcpy(data, source.bytes.data() + source.position, length);
        source.position += length;
        return static_cast<int64_t>(length);
    }};
    require(state->load(plugin, &input) && gui->create(plugin, CLAP_WINDOW_API_X11, false), "Reload resized editor");
    uint32_t rememberedWidth = 0, rememberedHeight = 0;
    require(gui->get_size(plugin, &rememberedWidth, &rememberedHeight)
            && rememberedWidth == resizedWidth && rememberedHeight == resizedHeight,
            "Editor dimensions survive state save, replacement, and reopening");
    gui->destroy(plugin);
    require(gui->create(plugin, CLAP_WINDOW_API_X11, false)
            && gui->get_size(plugin, &rememberedWidth, &rememberedHeight)
            && rememberedWidth == resizedWidth && rememberedHeight == resizedHeight,
            "Closing and reopening retains the resized dimensions");
    require(gui->set_size(plugin, width, height), "Restore the embedded editor size");
    XResizeWindow(display, parent, width, height);
    clap_window_t window {};
    window.api = CLAP_WINDOW_API_X11;
    window.x11 = parent;
    require(gui->set_parent(plugin, &window) && gui->show(plugin), "Could not attach and show the editor");
    XSync(display, False);

    Window root = 0, queriedParent = 0, *children = nullptr;
    unsigned childCount = 0;
    require(XQueryTree(display, parent, &root, &queriedParent, &children, &childCount) && childCount > 0,
            "No embedded editor window");
    XFree(children);
    const auto* fdExtension = static_cast<const clap_plugin_posix_fd_support_t*>(
        plugin->get_extension(plugin, CLAP_EXT_POSIX_FD_SUPPORT));
    require(gui->can_resize(plugin) && fdExtension && !fds.empty(), "CLAP editor resize and X11 event support");
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(250 + hold * 1000);
    while (std::chrono::steady_clock::now() < end)
    {
        auto ready = fds;
        if (poll(ready.data(), ready.size(), 10) > 0)
            for (const auto& fd : ready)
                if (fd.revents & POLLIN)
                    fdExtension->on_fd(plugin, fd.fd, CLAP_POSIX_FD_READ);
    }
    gui->destroy(plugin);
    XDestroyWindow(display, parent);
}

void clapTest(const char* path, bool gui, int hold)
{
    auto* display = gui ? XOpenDisplay(nullptr) : nullptr;
    if (gui)
    {
        require(display != nullptr, "DISPLAY required to test the plug-in editor");
        // Normally created by the X11 window manager, which Xvfb does not supply.
        for (const char* atom : {"WM_PROTOCOLS", "WM_TAKE_FOCUS", "WM_DELETE_WINDOW", "_NET_WM_PING",
                                 "WM_CHANGE_STATE", "WM_STATE", "_NET_WM_WINDOW_TYPE",
                                 "_NET_WM_STATE", "_NET_WM_STATE_HIDDEN"})
            XInternAtom(display, atom, False);
        XSync(display, False);
    }

    Library library(path);
    const auto* entry = library.get<const clap_plugin_entry_t*>("clap_entry");
    require(entry->init(path), "CLAP entry initialisation");
    const auto* factory = static_cast<const clap_plugin_factory_t*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    require(factory && factory->get_plugin_count(factory) == 1, "One CLAP entry");
    const auto* descriptor = factory->get_plugin_descriptor(factory, 0);
    require(descriptor && std::strcmp(descriptor->id, "org.apflex.apflex") == 0, "CLAP identifier");

    clap_host_t host {};
    host.clap_version = CLAP_VERSION;
    host.name = "APflex smoke test";
    host.vendor = "APflex";
    host.version = "1";
    std::vector<pollfd> fds;
    host.host_data = gui ? &fds : nullptr;
    host.get_extension = [](const clap_host_t* h, const char* id) -> const void*
    {
        static const clap_host_posix_fd_support_t support
        {
            [](const clap_host_t* host, int fd, clap_posix_fd_flags_t) {
                static_cast<std::vector<pollfd>*>(host->host_data)->push_back({fd, POLLIN, 0});
                return true;
            },
            [](const clap_host_t*, int, clap_posix_fd_flags_t) { return true; },
            [](const clap_host_t* host, int fd) {
                auto& active = *static_cast<std::vector<pollfd>*>(host->host_data);
                active.erase(std::remove_if(active.begin(), active.end(), [fd](const pollfd& entry)
                             { return entry.fd == fd; }), active.end());
                return true;
            }
        };
        return h->host_data && std::strcmp(id, CLAP_EXT_POSIX_FD_SUPPORT) == 0 ? &support : nullptr;
    };
    host.request_restart = host.request_process = host.request_callback = [](const auto*) {};
    const auto unixSeconds = []
    {
        return std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
    };
    const auto earliestSeed = unixSeconds();
    const auto* plugin = factory->create_plugin(factory, &host, descriptor->id);
    require(plugin && plugin->init(plugin), "CLAP plugin instance");
    const auto latestSeed = unixSeconds();

    const auto* ports = static_cast<const clap_plugin_audio_ports_t*>(plugin->get_extension(plugin, CLAP_EXT_AUDIO_PORTS));
    clap_audio_port_info_t info {};
    require(ports && ports->count(plugin, true) == 1 && ports->get(plugin, 0, true, &info) && info.channel_count == 2,
            "CLAP stereo input");
    const auto* params = static_cast<const clap_plugin_params_t*>(plugin->get_extension(plugin, CLAP_EXT_PARAMS));
    require(params && params->count(plugin) > 300, "CLAP automation includes sequencer steps");
    bool muteTextVerified = false;
    int unitLabelsVerified = 0;
    for (uint32_t i = 0; i < params->count(plugin); ++i)
    {
        clap_param_info_t parameter {};
        if (!params->get_info(plugin, i, &parameter))
            continue;
        const std::string_view name(parameter.name);
        if (name == "Output")
        {
            double muted = -1;
            char label[64] {};
            require(params->text_to_value(plugin, parameter.id, "-inf dB", &muted) && muted == 0.0
                    && params->value_to_text(plugin, parameter.id, muted, label, sizeof(label))
                    && std::strcmp(label, "-inf dB") == 0, "CLAP master mute text round-trips");
            muteTextVerified = true;
        }
        if (name == "Filter Cutoff" || name == "Filter Mod Depth")
        {
            char label[64] {};
            require(params->value_to_text(plugin, parameter.id, parameter.default_value, label, sizeof(label)),
                    "CLAP Cutoff and Depth expose their value text");
            const std::string_view text(label);
            const std::string_view unit = name == "Filter Cutoff" ? " Hz" : "%";
            require(text.size() > unit.size() && text.find(unit) == text.size() - unit.size(),
                    "CLAP value text retains one unit suffix");
            ++unitLabelsVerified;
        }
    }
    require(muteTextVerified, "CLAP exposes the master output parameter");
    require(unitLabelsVerified == 2, "CLAP exposes Filter Cutoff and Filter Mod Depth");
    const auto* state = static_cast<const clap_plugin_state_t*>(plugin->get_extension(plugin, CLAP_EXT_STATE));
    require(state != nullptr, "CLAP state extension");

    std::vector<std::uint8_t> bytes;
    clap_ostream_t stream {};
    stream.ctx = &bytes;
    stream.write = [](const clap_ostream_t* out, const void* data, uint64_t size) -> int64_t
    {
        auto& storage = *static_cast<std::vector<std::uint8_t>*>(out->ctx);
        const auto* source = static_cast<const std::uint8_t*>(data);
        storage.insert(storage.end(), source, source + size);
        return static_cast<int64_t>(size);
    };
    require(state->save(plugin, &stream) && !bytes.empty(), "CLAP project state save");
    clap_param_info_t bypassInfo {}, flangeDelayInfo {}, flangeRateInfo {}, panRateInfo {}, stepInfo {}, leftTiming {}, rightTiming {};
    for (uint32_t i = 0; i < params->count(plugin); ++i)
    {
        clap_param_info_t candidate {};
        if (!params->get_info(plugin, i, &candidate))
            continue;
        if (std::strcmp(candidate.name, "Bypass") == 0)
            bypassInfo = candidate;
        if (std::strcmp(candidate.name, "Flange Delay") == 0)
            flangeDelayInfo = candidate;
        if (std::strcmp(candidate.name, "Flange Rate") == 0)
            flangeRateInfo = candidate;
        if (std::strcmp(candidate.name, "Pan Rate") == 0)
            panRateInfo = candidate;
        if (std::strcmp(candidate.name, "Step 1") == 0)
            stepInfo = candidate;
        if (std::strcmp(candidate.name, "Delay Timing") == 0)
            leftTiming = candidate;
        if (std::strcmp(candidate.name, "Delay Right Timing") == 0)
            rightTiming = candidate;
    }
    require(std::strcmp(bypassInfo.name, "Bypass") == 0, "CLAP host sees bypass");
    require(std::strcmp(flangeDelayInfo.name, "Flange Delay") == 0, "CLAP host sees Flange Delay");
    require(std::strcmp(flangeRateInfo.name, "Flange Rate") == 0, "CLAP host sees Flange Rate");
    clap_event_param_value_t bypass {};
    bypass.header = {sizeof(bypass), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0};
    bypass.param_id = bypassInfo.id;
    bypass.value = 0;
    bypass.note_id = bypass.port_index = bypass.channel = bypass.key = -1;
    clap_input_events_t events {};
    events.ctx = &bypass;
    events.size = [](const auto* list) -> uint32_t { return list->ctx ? 1u : 0u; };
    events.get = [](const auto* list, uint32_t index) -> const clap_event_header_t*
    {
        return index == 0 && list->ctx ? &static_cast<clap_event_param_value_t*>(list->ctx)->header : nullptr;
    };
    const clap_output_events_t outputEvents {nullptr, [](const auto*, const auto*) { return true; }};
    params->flush(plugin, &events, &outputEvents);
    double value = 0;
    require(params->get_value(plugin, bypassInfo.id, &value) && value == 0, "CLAP bypass receives host automation");

    char rightLabel[32] {};
    double rightFeel = 0;
    require(rightTiming.name[0] && params->get_value(plugin, rightTiming.id, &rightFeel)
            && params->value_to_text(plugin, rightTiming.id, rightFeel, rightLabel, sizeof(rightLabel))
            && std::strcmp(rightLabel, "Straight") == 0, "Init has independent straight timing on the right");
    auto leftFeel = bypass;
    leftFeel.param_id = leftTiming.id;
    require(leftTiming.name[0] && params->text_to_value(plugin, leftTiming.id, "Dotted", &leftFeel.value),
            "CLAP exposes left delay timing");
    events.ctx = &leftFeel;
    params->flush(plugin, &events, &outputEvents);
    require(params->get_value(plugin, leftTiming.id, &value) && value == leftFeel.value
            && params->get_value(plugin, rightTiming.id, &value) && value == rightFeel,
            "Changing left delay feel leaves the right timing independent in Init");

    auto flangeDelay = bypass;
    flangeDelay.param_id = flangeDelayInfo.id;
    flangeDelay.value = std::log(6.535 / .1) / std::log(15.0 / .1);
    events.ctx = &flangeDelay;
    params->flush(plugin, &events, &outputEvents);
    require(params->get_value(plugin, flangeDelayInfo.id, &value)
            && std::abs(value - flangeDelay.value) < .000001,
            "CLAP Flange Delay preserves automation precision across the parameter range");

    auto flangeRate = bypass;
    flangeRate.param_id = flangeRateInfo.id;
    flangeRate.value = .058132652;
    events.ctx = &flangeRate;
    params->flush(plugin, &events, &outputEvents);
    require(params->get_value(plugin, flangeRateInfo.id, &value)
            && std::abs(value - flangeRate.value) < .000001,
            "CLAP Flange Rate preserves sub-grid automation values");

    // A Free Auto Pan dial of 0.0667 maps to 0.5336 on the host's 0–25 Hz range.
    auto panRate = bypass;
    panRate.param_id = panRateInfo.id;
    panRate.value = 8.0 * .0667 / 25.0;
    events.ctx = &panRate;
    require(panRateInfo.name[0], "CLAP host sees Pan Rate");
    params->flush(plugin, &events, &outputEvents);
    require(params->get_value(plugin, panRateInfo.id, &value)
            && std::abs(value - panRate.value) < .000001,
            "Free Auto Pan keeps the exact rate between hundredths of a hertz");

    require(std::strcmp(stepInfo.name, "Step 1") == 0, "CLAP host sees the sequencer step");
    auto step = bypass;
    step.param_id = stepInfo.id;
    step.value = .50273;
    events.ctx = &step;
    params->flush(plugin, &events, &outputEvents);
    require(params->get_value(plugin, stepInfo.id, &value) && std::abs(value - step.value) < .000001,
            "CLAP sequencer levels preserve sub-grid values");

    struct Reader { const std::vector<std::uint8_t>& storage; std::size_t offset = 0; } reader {bytes};
    clap_istream_t input {};
    input.ctx = &reader;
    input.read = [](const clap_istream_t* in, void* dest, uint64_t size) -> int64_t
    {
        auto& r = *static_cast<Reader*>(in->ctx);
        const auto length = std::min<std::size_t>(r.storage.size() - r.offset, size);
        std::memcpy(dest, r.storage.data() + r.offset, length);
        r.offset += length;
        return static_cast<int64_t>(length);
    };
    require(state->load(plugin, &input)
            && params->get_value(plugin, bypassInfo.id, &value) && value == 1., "CLAP state restores bypass");

    if (gui) guiTest(plugin, display, fds, hold);
    require(plugin->activate(plugin, sampleRate, 1, blockSize), "Activate CLAP");
    require(plugin->start_processing(plugin), "Start CLAP processing");

    Audio audio;
    clap_audio_buffer_t bus {audio.channels.data(), nullptr, 2, 0, 0};
    clap_event_transport_t clock {};
    clock.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE
                | CLAP_TRANSPORT_HAS_TIME_SIGNATURE | CLAP_TRANSPORT_IS_PLAYING;
    clock.tempo = bpm;
    clock.tsig_num = clock.tsig_denom = 4;
    events.ctx = nullptr;
    clap_process_t process {};
    process.frames_count = blockSize;
    process.transport = &clock;
    process.audio_inputs = process.audio_outputs = &bus;
    process.audio_inputs_count = process.audio_outputs_count = 1;
    process.in_events = &events;
    process.out_events = &outputEvents;
    for (int i = 0; i < blocks; ++i)
    {
        audio.reset();
        process.steady_time = i * blockSize;
        clock.song_pos_beats = static_cast<clap_beattime>(i * blockSize * bpm / (60.0 * sampleRate) * CLAP_BEATTIME_FACTOR);
        require(plugin->process(plugin, &process) != CLAP_PROCESS_ERROR, "CLAP processing");
        checkDry(audio, false);
    }
    plugin->stop_processing(plugin);
    plugin->deactivate(plugin);

    const auto setControls = [&](const auto& controls)
    {
        std::size_t controlsSet = 0;
        for (uint32_t i = 0; i < params->count(plugin); ++i)
        {
            clap_param_info_t info {};
            if (!params->get_info(plugin, i, &info))
                continue;
            const auto control = std::find_if(controls.begin(), controls.end(),
                [&info](const auto& entry) { return entry.first == info.name; });
            if (control == controls.end())
                continue;
            auto change = bypass;
            change.param_id = info.id;
            require(params->text_to_value(plugin, info.id, control->second, &change.value), "Set CLAP control");
            events.ctx = &change;
            params->flush(plugin, &events, &outputEvents);
            ++controlsSet;
        }
        events.ctx = nullptr;
        require(controlsSet == controls.size(), "CLAP exposes the controls for this probe");
    };

    // Both free delay times sit just below a whole-sample boundary at 48 kHz.
    setControls(std::array<std::pair<std::string_view, const char*>, 5> {{
        {"Bypass", "Off"}, {"Stereo Delay", "On"}, {"Delay Clock", "Free"},
        {"Delay Left", "704.16656 ms"}, {"Delay Right", "346.24985 ms"}
    }});
    require(plugin->activate(plugin, sampleRate, 1, blockSize) && plugin->start_processing(plugin),
            "Restart CLAP for the free delay impulse");
    events.ctx = nullptr;
    std::array<int, 2> firstEcho {-1, -1};
    for (int position = 0; position < 34000; position += blockSize)
    {
        audio.l.fill(0.f);
        audio.r.fill(0.f);
        if (position == 0)
            audio.l[0] = audio.r[0] = .5f;
        process.steady_time = position;
        clock.song_pos_beats = static_cast<clap_beattime>(position * bpm / (60.0 * sampleRate) * CLAP_BEATTIME_FACTOR);
        require(plugin->process(plugin, &process) != CLAP_PROCESS_ERROR, "Render the CLAP delay impulse");
        for (std::size_t channel = 0; channel < firstEcho.size(); ++channel)
            for (int frame = position == 0 ? 1 : 0; firstEcho[channel] < 0 && frame < blockSize; ++frame)
                if (std::abs(audio.channels[channel][frame]) > 1.e-7f)
                    firstEcho[channel] = position + frame;
    }
    require(firstEcho == std::array<int, 2> {33799, 16619}, "CLAP free delay retains both echo sample positions");

    // Match the settings of the free-running CamelSpace Random Square capture.
    setControls(std::array<std::pair<std::string_view, const char*>, 7> {{
        {"Stereo Delay", "Off"}, {"Auto Pan", "On"}, {"Pan Source", "LFO"},
        {"Pan Shape", "Random Square"}, {"Pan Clock", "Free"}, {"Pan Rate", "4 Hz"}, {"Pan Depth", "80%"}
    }});
    plugin->reset(plugin);
    constexpr std::array drawFrames {9000, 15000, 21000};
    std::array<float, drawFrames.size()> observed {};
    for (int position = 0; position <= drawFrames.back(); position += blockSize)
    {
        audio.l.fill(.13f);
        audio.r.fill(.13f);
        process.steady_time += blockSize;
        clock.song_pos_beats = static_cast<clap_beattime>(position * bpm / (60.0 * sampleRate) * CLAP_BEATTIME_FACTOR);
        require(plugin->process(plugin, &process) != CLAP_PROCESS_ERROR, "Render the CLAP Random Square probe");
        for (std::size_t i = 0; i < drawFrames.size(); ++i)
            if (drawFrames[i] >= position && drawFrames[i] < position + blockSize)
                observed[i] = audio.l[drawFrames[i] - position];
    }
    bool matchesClockSeed = false;
    for (auto seed = earliestSeed; seed <= latestSeed && !matchesClockSeed; ++seed)
    {
        auto generator = static_cast<std::uint32_t>(seed);
        matchesClockSeed = true;
        for (const auto actual : observed)
        {
            generator = 214013u * generator + 2531011u;
            const auto draw = (generator >> 16) & 32767u;
            const auto expected = .13f * (1.f - .8f * (1.f - 2.f * static_cast<float>(draw) / 32767.f));
            matchesClockSeed = matchesClockSeed && std::abs(actual - expected) < 2.e-6f;
        }
    }
    require(matchesClockSeed, "CLAP Random Square follows the reference draws from its wall-clock seed");
    plugin->stop_processing(plugin);
    plugin->deactivate(plugin);
    plugin->destroy(plugin);
    entry->deinit();
    if (display) XCloseDisplay(display);
}

void checkVstParameterUnits(Steinberg::IPluginFactory& factory, Steinberg::Vst::IComponent& component)
{
    using namespace Steinberg;
    using namespace Steinberg::Vst;
    TUID controllerId {};
    IEditController* controller = nullptr;
    require(component.getControllerClassId(controllerId) == kResultOk
            && factory.createInstance(controllerId, INLINE_UID_OF(IEditController),
                                      reinterpret_cast<void**>(&controller)) == kResultOk
            && controller && controller->initialize(nullptr) == kResultOk, "VST3 edit controller");

    IConnectionPoint* componentConnection = nullptr;
    IConnectionPoint* controllerConnection = nullptr;
    require(component.queryInterface(INLINE_UID_OF(IConnectionPoint), reinterpret_cast<void**>(&componentConnection)) == kResultOk
            && controller->queryInterface(INLINE_UID_OF(IConnectionPoint), reinterpret_cast<void**>(&controllerConnection)) == kResultOk
            && componentConnection->connect(controllerConnection) == kResultOk
            && controllerConnection->connect(componentConnection) == kResultOk, "Connect the VST3 controller");

    int checked = 0;
    for (int32 i = 0; i < controller->getParameterCount(); ++i)
    {
        ParameterInfo info {};
        require(controller->getParameterInfo(i, info) == kResultOk, "VST3 parameter metadata");
        const std::u16string_view title(info.title);
        if (title != u"Filter Cutoff" && title != u"Filter Mod Depth")
            continue;
        const std::u16string_view unit = title == u"Filter Cutoff" ? u"Hz" : u"%";
        String128 value {};
        require(std::u16string_view(info.units) == unit
                && controller->getParamStringByValue(info.id, info.defaultNormalizedValue, value) == kResultOk
                && std::u16string_view(value).find_first_not_of(u"0123456789.-") == std::u16string_view::npos
                && value[0] != 0, "VST3 Cutoff and Depth expose their unit only through parameter metadata");
        ++checked;
    }
    require(checked == 2, "VST3 exposes Filter Cutoff and Filter Mod Depth");
    controllerConnection->disconnect(componentConnection);
    componentConnection->disconnect(controllerConnection);
    controllerConnection->release();
    componentConnection->release();
    controller->terminate();
    controller->release();
}

void vstTest(const char* path, bool mono)
{
    using namespace Steinberg;
    using namespace Steinberg::Vst;
    Library library(path);
    require(library.get<bool (*)(void*)>("ModuleEntry")(library.handle), "VST3 ModuleEntry");
    auto* factory = library.get<IPluginFactory* (*)()>("GetPluginFactory")();
    require(factory != nullptr, "VST3 factory");

    IComponent* component = nullptr;
    for (int32 index = 0; index < factory->countClasses(); ++index)
    {
        PClassInfo info {};
        if (factory->getClassInfo(index, &info) == kResultOk && std::strcmp(info.category, kVstAudioEffectClass) == 0)
            factory->createInstance(info.cid, INLINE_UID_OF(IComponent), reinterpret_cast<void**>(&component));
    }
    require(component && component->initialize(nullptr) == kResultOk, "VST3 audio component");
    if (!mono)
        checkVstParameterUnits(*factory, *component);
    IAudioProcessor* processor = nullptr;
    require(component->queryInterface(INLINE_UID_OF(IAudioProcessor), reinterpret_cast<void**>(&processor)) == kResultOk,
            "VST3 audio processor interface");
    SpeakerArrangement arrangement = mono ? SpeakerArr::kMono : SpeakerArr::kStereo;
    require(processor->setBusArrangements(&arrangement, 1, &arrangement, 1) == kResultOk, "VST3 bus arrangement");
    require(component->activateBus(kAudio, kInput, 0, true) == kResultOk
            && component->activateBus(kAudio, kOutput, 0, true) == kResultOk, "Activate VST3 audio buses");
    ProcessSetup setup {kRealtime, kSample32, blockSize, sampleRate};
    require(processor->setupProcessing(setup) == kResultOk && component->setActive(true) == kResultOk
            && processor->setProcessing(true) == kResultOk, "Start VST3 processing");

    Audio audio;
    AudioBusBuffers bus;
    bus.numChannels = mono ? 1 : 2;
    bus.channelBuffers32 = audio.channels.data();
    ProcessContext clock {};
    clock.state = ProcessContext::kTempoValid | ProcessContext::kProjectTimeMusicValid
                  | ProcessContext::kTimeSigValid | ProcessContext::kPlaying;
    clock.sampleRate = sampleRate;
    clock.tempo = bpm;
    clock.timeSigNumerator = clock.timeSigDenominator = 4;
    ProcessData process;
    process.numSamples = blockSize;
    process.numInputs = process.numOutputs = 1;
    process.inputs = process.outputs = &bus;
    process.processContext = &clock;
    for (int i = 0; i < blocks; ++i)
    {
        audio.reset();
        bus.silenceFlags = 0;
        clock.projectTimeSamples = i * blockSize;
        clock.projectTimeMusic = i * blockSize * bpm / (60.0 * sampleRate);
        require(processor->process(process) == kResultOk, "VST3 processing");
        checkDry(audio, mono);
    }

    processor->setProcessing(false);
    component->setActive(false);
    processor->release();
    component->terminate();
    component->release();
    factory->release();
    require(library.get<bool (*)()>("ModuleExit")(), "VST3 ModuleExit");
}
}

int main(int argc, char** argv)
{
    require(argc >= 3, "Usage: apflex_format_test CLAP_FILE VST3_SO [--gui [hold_seconds]]");
    clapTest(argv[1], argc > 3, argc > 4 ? std::stoi(argv[4]) : 0);
    vstTest(argv[2], false);
    vstTest(argv[2], true);
    std::cout << "CLAP state, automation and stereo signal plus VST3 mono and stereo signal passed.\n";
}
