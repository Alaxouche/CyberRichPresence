#include "Presence.hpp"

#include "DiscordIpc.hpp"
#include "Log.hpp"

#include <algorithm>
#include <set>

namespace
{
constexpr const char* DefaultApplicationId = "1025361016802005022";

int64_t UnixNow()
{
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
        .count();
}

bool Truthy(const std::string& aValue)
{
    if (aValue.empty())
        return false;
    const auto v = Config::Lower(aValue);
    return v != "0" && v != "false" && v != "no" && v != "off";
}

size_t CodePoints(const std::string& aText)
{
    size_t n = 0;
    for (const unsigned char c : aText)
        if ((c & 0xC0) != 0x80)
            ++n;
    return n;
}

std::string Clip(const std::string& aText, size_t aMax)
{
    size_t n = 0;
    for (size_t i = 0; i < aText.size(); ++i)
    {
        if ((static_cast<unsigned char>(aText[i]) & 0xC0) != 0x80)
        {
            if (n == aMax)
                return aText.substr(0, i);
            ++n;
        }
    }
    return aText;
}

std::string JsonEscape(const std::string& aText)
{
    std::string out;
    out.reserve(aText.size() + 8);
    for (const unsigned char c : aText)
    {
        switch (c)
        {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if (c < 0x20)
                out += std::format("\\u{:04x}", c);
            else
                out += static_cast<char>(c);
        }
    }
    return out;
}

std::string TextField(const std::string& aText)
{
    if (CodePoints(aText) < 2)
        return {};
    return Clip(aText, 128);
}

bool IsUrl(const std::string& aText)
{
    const auto v = Config::Lower(aText);
    return v.rfind("https://", 0) == 0 || v.rfind("http://", 0) == 0;
}

int ActivityType(const std::string& aName)
{
    const auto v = Config::Lower(Config::Trim(aName));
    if (v == "listening")
        return 2;
    if (v == "watching")
        return 3;
    if (v == "competing")
        return 5;
    return 0;
}
}

Presence& Presence::Get()
{
    static Presence instance;
    return instance;
}

void Presence::Start(const std::filesystem::path& aIniPath)
{
    {
        std::scoped_lock lock(m_mutex);
        m_iniPath = aIniPath;
        m_launchTime = UnixNow();
        m_sessionTime = m_launchTime;
        m_contextTime = m_launchTime;
        m_flags["main_menu"] = "1";
        ReloadIfChanged(true);
    }
    m_thread = std::jthread([this](std::stop_token aStop) { Run(aStop); });
}

void Presence::Stop()
{
    if (m_thread.joinable())
    {
        m_thread.request_stop();
        m_wake.notify_all();
        m_thread.join();
    }
}

void Presence::BeginSnapshot()
{
    std::scoped_lock lock(m_mutex);
    m_staging.clear();
}

void Presence::SetVar(const std::string& aKey, const std::string& aValue)
{
    std::scoped_lock lock(m_mutex);
    m_staging[Config::Lower(aKey)] = aValue;
}

void Presence::CommitSnapshot()
{
    {
        std::scoped_lock lock(m_mutex);
        const bool wasInGame = Truthy(m_live["in_game"]);
        m_live = m_staging;
        if (!wasInGame && Truthy(m_live["in_game"]))
            m_sessionTime = UnixNow();
    }
    m_wake.notify_all();
}

void Presence::SetFlag(const std::string& aKey, bool aValue)
{
    {
        std::scoped_lock lock(m_mutex);
        if (aValue)
            m_flags[Config::Lower(aKey)] = "1";
        else
            m_flags.erase(Config::Lower(aKey));
    }
    m_wake.notify_all();
}

void Presence::ShowMessage(const std::string& aText)
{
    {
        std::scoped_lock lock(m_mutex);
        if (!m_config.GetBool("Messages", "Enabled", true))
            return;
        m_message = aText;
        const auto seconds = m_config.GetNumber("Messages", "Duration", 6.0);
        m_messageUntil = Clock::now() + std::chrono::milliseconds(static_cast<int64_t>(seconds * 1000));
    }
    m_wake.notify_all();
}

void Presence::RequestReload()
{
    {
        std::scoped_lock lock(m_mutex);
        m_reloadRequested = true;
    }
    m_wake.notify_all();
}

bool Presence::IsConnected() const
{
    std::scoped_lock lock(m_mutex);
    return m_connected;
}

bool Presence::ReloadIfChanged(bool aForce)
{
    std::error_code ec;
    const auto time = std::filesystem::last_write_time(m_iniPath, ec);
    if (ec)
    {
        if (aForce)
            Log::Error("Cannot read {}: the presence uses built-in defaults", m_iniPath.string());
        return false;
    }
    if (!aForce && !m_reloadRequested && time == m_iniTime)
        return false;
    m_reloadRequested = false;
    m_iniTime = time;
    if (!m_config.Load(m_iniPath))
    {
        Log::Error("Cannot open {}", m_iniPath.string());
        return false;
    }
    Log::Info("Loaded {}", m_iniPath.string());
    return true;
}

bool Presence::ConditionHolds(const std::string& aCondition, const Vars& aVars) const
{
    auto lookup = [&](const std::string& aKey) {
        const auto it = aVars.find(Config::Lower(Config::Trim(aKey)));
        return it == aVars.end() ? std::string() : it->second;
    };

    for (const auto& term : Config::SplitList(aCondition))
    {
        if (const auto ne = term.find("!="); ne != std::string::npos)
        {
            if (Config::Lower(lookup(term.substr(0, ne))) == Config::Lower(Config::Trim(term.substr(ne + 2))))
                return false;
        }
        else if (const auto eq = term.find('='); eq != std::string::npos)
        {
            if (Config::Lower(lookup(term.substr(0, eq))) != Config::Lower(Config::Trim(term.substr(eq + 1))))
                return false;
        }
        else if (term[0] == '!')
        {
            if (Truthy(lookup(term.substr(1))))
                return false;
        }
        else if (!Truthy(lookup(term)))
        {
            return false;
        }
    }
    return true;
}

std::string Presence::PickContext(const Vars& aVars) const
{
    for (const auto& name : Config::SplitList(m_config.Get("Contexts", "Order")))
    {
        const auto section = "Context." + name;
        if (!m_config.HasSection(section) || !m_config.GetBool(section, "Enabled", true))
            continue;
        if (ConditionHolds(m_config.Get(section, "When"), aVars))
            return name;
    }
    return {};
}

std::string Presence::Field(const std::string& aContext, const std::string& aKey) const
{
    if (!aContext.empty())
        if (auto value = m_config.Find("Context." + aContext, aKey))
            return *value;
    if (auto value = m_config.Find("Default", aKey))
        return *value;
    return m_config.Get("Buttons", aKey);
}

Presence::Built Presence::Build()
{
    Built out;
    if (!m_config.GetBool("Options", "Enabled", true))
    {
        out.json = "null";
        return out;
    }

    Vars vars = m_live;
    for (const auto& [key, value] : m_flags)
        vars[key] = value;
    vars["game_version"] = CRP_GAME_LABEL;
    vars["mod_version"] = CRP_VERSION_STRING;

    out.context = PickContext(vars);
    vars["context"] = out.context;
    if (out.context != m_lastContext)
    {
        m_lastContext = out.context;
        m_contextTime = UnixNow();
        m_statUntil = {};
    }

    const auto ctx = out.context;
    if (!ctx.empty() && m_config.GetBool("Context." + ctx, "Hide", false))
    {
        out.json = "null";
        return out;
    }

    std::set<std::string> known;
    for (const auto& key : Config::SplitList(m_config.Get("Images", "Known")))
        known.insert(Config::Lower(key));
    const Template::Accept acceptImage = [&known](const std::string& aKey) {
        return known.empty() || IsUrl(aKey) || known.contains(Config::Lower(aKey));
    };

    auto text = [&](const char* aKey) { return Template::Render(Field(ctx, aKey), vars, m_config); };
    auto image = [&](const char* aKey) { return Template::Render(Field(ctx, aKey), vars, m_config, acceptImage); };

    std::string details = text("Details");
    std::string state = text("State");
    const std::string largeImage = image("LargeImage");
    const std::string largeText = text("LargeText");
    const std::string smallImage = image("SmallImage");
    const std::string smallText = text("SmallText");

    if (!m_message.empty() && Clock::now() < m_messageUntil)
    {
        vars["message"] = m_message;
        vars["current_details"] = details;
        vars["current_state"] = state;
        details = Template::Render(m_config.Get("Messages", "Details", "{current_state} || {current_details}"), vars,
                                   m_config);
        state = Template::Render(m_config.Get("Messages", "State", "{message}"), vars, m_config);
    }

    std::string label1 = text("Button1Label");
    std::string url1 = Template::Render(Field(ctx, "Button1Url"), vars, m_config);
    const std::string label2 = text("Button2Label");
    const std::string url2 = Template::Render(Field(ctx, "Button2Url"), vars, m_config);

    const auto statsDefault = m_config.GetBool("Stats", "Enabled", false);
    const auto statsHere = Config::Lower(Field(ctx, "Stats"));
    const bool showStats = statsHere.empty() ? statsDefault : Truthy(statsHere);
    if (showStats)
    {
        std::vector<std::string> lines;
        for (int i = 1; i <= 20; ++i)
            if (auto tmpl = m_config.Find("Stats", "Stat" + std::to_string(i)))
                if (auto line = Template::Render(*tmpl, vars, m_config); !line.empty())
                    lines.push_back(line);

        if (!lines.empty())
        {
            if (Clock::now() >= m_statUntil)
            {
                m_statIndex = (m_statIndex + 1) % lines.size();
                const auto seconds = std::max(1.0, m_config.GetNumber("Stats", "Duration", 6.0));
                m_statUntil = Clock::now() + std::chrono::milliseconds(static_cast<int64_t>(seconds * 1000));
            }
            label1 = lines[m_statIndex % lines.size()];
            const auto statsUrl = Template::Render(m_config.Get("Stats", "Url"), vars, m_config);
            if (!statsUrl.empty())
                url1 = statsUrl;
        }
    }

    int64_t start = 0;
    const auto timer = Config::Lower(Field(ctx, "Timer"));
    if (timer == "launch")
        start = m_launchTime;
    else if (timer == "session" || timer.empty())
        start = m_sessionTime;
    else if (timer == "context")
        start = m_contextTime;

    std::string json = "{";
    auto add = [&json](const std::string& aKey, const std::string& aValue) {
        if (aValue.empty())
            return;
        if (json.size() > 1 && json.back() != '{')
            json += ',';
        json += "\"" + aKey + "\":\"" + JsonEscape(aValue) + "\"";
    };
    auto comma = [&json]() {
        if (json.size() > 1 && json.back() != '{' && json.back() != '[')
            json += ',';
    };

    if (!m_nameRejected)
    {
        const auto name = Clip(Template::Render(m_config.Get("Application", "Name"), vars, m_config), 128);
        if (!name.empty())
        {
            add("name", name);
            out.hasName = true;
        }
    }

    add("details", TextField(details));
    add("state", TextField(state));

    if (const int type = ActivityType(Field(ctx, "ActivityType")); type != 0)
    {
        comma();
        json += "\"type\":" + std::to_string(type);
    }

    if (start > 0)
    {
        comma();
        json += "\"timestamps\":{\"start\":" + std::to_string(start) + "}";
    }

    if (!largeImage.empty() || !smallImage.empty())
    {
        comma();
        json += "\"assets\":{";
        add("large_image", Clip(largeImage, 256));
        if (!largeImage.empty())
            add("large_text", TextField(largeText));
        add("small_image", Clip(smallImage, 256));
        if (!smallImage.empty())
            add("small_text", TextField(smallText));
        json += "}";
    }

    std::vector<std::pair<std::string, std::string>> buttons;
    if (!label1.empty() && IsUrl(url1))
        buttons.emplace_back(Clip(label1, 32), Clip(url1, 512));
    if (!label2.empty() && IsUrl(url2))
        buttons.emplace_back(Clip(label2, 32), Clip(url2, 512));
    if (!buttons.empty())
    {
        comma();
        json += "\"buttons\":[";
        for (size_t i = 0; i < buttons.size(); ++i)
        {
            if (i)
                json += ',';
            json += "{\"label\":\"" + JsonEscape(buttons[i].first) + "\",\"url\":\"" + JsonEscape(buttons[i].second) +
                    "\"}";
        }
        json += "]";
    }

    comma();
    json += "\"instance\":false}";
    out.json = json;
    return out;
}

void Presence::Run(std::stop_token aStop)
{
    DiscordIpc ipc;
    std::string sent;
    std::string connectedAppId;
    auto lastSend = Clock::time_point{};
    auto nextConnect = Clock::time_point{};
    auto nextReloadCheck = Clock::time_point{};
    int failures = 0;

    while (!aStop.stop_requested())
    {
        try
        {
            Built built;
            std::string appId;
            bool enabled = true;
            bool logUpdates = false;
            double interval = 4.0;
            {
                std::scoped_lock lock(m_mutex);
                if (m_reloadRequested || Clock::now() >= nextReloadCheck)
                {
                    ReloadIfChanged(false);
                    nextReloadCheck = Clock::now() + std::chrono::seconds(1);
                }
                built = Build();
                appId = Config::Trim(m_config.Get("Application", "ApplicationID", DefaultApplicationId));
                enabled = m_config.GetBool("Options", "Enabled", true);
                interval = std::max(1.0, m_config.GetNumber("Options", "UpdateInterval", 4.0));
                logUpdates = m_config.GetBool("Options", "LogUpdates", false);
            }

            if (ipc.IsConnected() && appId != connectedAppId)
            {
                ipc.SetActivity("null");
                ipc.Disconnect();
            }

            if (!enabled)
            {
                if (ipc.IsConnected())
                {
                    ipc.SetActivity("null");
                    ipc.Disconnect();
                }
            }
            else
            {
                if (!ipc.IsConnected() && Clock::now() >= nextConnect)
                {
                    if (ipc.Connect(appId))
                    {
                        {
                            std::scoped_lock lock(m_mutex);
                            m_nameRejected = false;
                        }
                        connectedAppId = appId;
                        sent.clear();
                        failures = 0;
                    }
                    else
                    {
                        if (failures == 0)
                            Log::Info("Discord is not reachable, retrying in the background");
                        ++failures;
                        nextConnect = Clock::now() + std::chrono::seconds(std::min(60, 5 * failures));
                    }
                }

                if (ipc.IsConnected())
                {
                    ipc.Poll();
                    if (const auto error = ipc.TakeError(); !error.empty() && built.hasName)
                    {
                        std::scoped_lock lock(m_mutex);
                        if (!m_nameRejected)
                        {
                            m_nameRejected = true;
                            Log::Warn("Discord refused [Application] Name ({}); the application name is used instead",
                                      error);
                            built = Build();
                            sent.clear();
                            lastSend = {};
                        }
                    }
                    const auto due = lastSend + std::chrono::milliseconds(static_cast<int64_t>(interval * 1000));
                    if (ipc.IsConnected() && built.json != sent && Clock::now() >= due)
                    {
                        if (ipc.SetActivity(built.json))
                        {
                            sent = built.json;
                            lastSend = Clock::now();
                            if (logUpdates)
                                Log::Info("[{}] {}", built.context, built.json);
                        }
                    }
                }
            }

            {
                std::scoped_lock lock(m_mutex);
                m_connected = ipc.IsConnected();
            }
        }
        catch (const std::exception& e)
        {
            Log::Error("Presence worker error: {}", e.what());
        }

        std::unique_lock lock(m_mutex);
        m_wake.wait_for(lock, aStop, std::chrono::milliseconds(250), [] { return false; });
    }

    if (ipc.IsConnected())
    {
        ipc.SetActivity("null");
        ipc.Disconnect();
    }
}
