#pragma once

#include "Config.hpp"
#include "Template.hpp"

#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>

class Presence
{
public:
    static Presence& Get();

    void Start(const std::filesystem::path& aIniPath);
    void Stop();

    void BeginSnapshot();
    void SetVar(const std::string& aKey, const std::string& aValue);
    void CommitSnapshot();
    void SetFlag(const std::string& aKey, bool aValue);
    void ShowMessage(const std::string& aText);
    void RequestReload();
    bool IsConnected() const;

private:
    using Clock = std::chrono::steady_clock;

    struct Built
    {
        std::string json;
        std::string context;
        bool hasName = false;
    };

    void Run(std::stop_token aStop);
    bool ReloadIfChanged(bool aForce);
    Built Build();
    std::string PickContext(const Vars& aVars) const;
    bool ConditionHolds(const std::string& aCondition, const Vars& aVars) const;
    std::string Field(const std::string& aContext, const std::string& aKey) const;

    mutable std::mutex m_mutex;
    Config m_config;
    std::filesystem::path m_iniPath;
    std::filesystem::file_time_type m_iniTime{};
    bool m_reloadRequested = false;

    Vars m_staging;
    Vars m_live;
    Vars m_flags;

    std::string m_message;
    Clock::time_point m_messageUntil{};

    int64_t m_launchTime = 0;
    int64_t m_sessionTime = 0;
    int64_t m_contextTime = 0;
    std::string m_lastContext;

    size_t m_statIndex = static_cast<size_t>(-1);
    Clock::time_point m_statUntil{};

    bool m_connected = false;
    bool m_nameRejected = false;
    std::condition_variable_any m_wake;
    std::jthread m_thread;
};
