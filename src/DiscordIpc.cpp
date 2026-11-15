#include "DiscordIpc.hpp"

#include "Log.hpp"

#include <Windows.h>

#include <chrono>
#include <utility>
#include <thread>

namespace
{
struct Header
{
    uint32_t opcode;
    uint32_t length;
};

constexpr uint32_t MaxFrame = 64 * 1024;

std::string JsonField(const std::string& aJson, const std::string& aKey)
{
    const auto keyPos = aJson.find("\"" + aKey + "\"");
    if (keyPos == std::string::npos)
        return {};
    auto pos = aJson.find(':', keyPos);
    if (pos == std::string::npos)
        return {};
    pos = aJson.find_first_not_of(" \t", pos + 1);
    if (pos == std::string::npos)
        return {};
    if (aJson[pos] != '"')
    {
        const auto end = aJson.find_first_of(",}", pos);
        return aJson.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
    }
    std::string out;
    for (size_t i = pos + 1; i < aJson.size(); ++i)
    {
        if (aJson[i] == '\\' && i + 1 < aJson.size())
        {
            out += aJson[++i];
            continue;
        }
        if (aJson[i] == '"')
            break;
        out += aJson[i];
    }
    return out;
}
}

DiscordIpc::~DiscordIpc()
{
    Disconnect();
}

bool DiscordIpc::IsConnected() const
{
    return m_pipe != INVALID_HANDLE_VALUE;
}

bool DiscordIpc::Connect(const std::string& aApplicationId)
{
    Disconnect();
    for (int i = 0; i < 10; ++i)
    {
        const auto name = L"\\\\?\\pipe\\discord-ipc-" + std::to_wstring(i);
        HANDLE pipe = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (pipe == INVALID_HANDLE_VALUE)
            continue;
        m_pipe = pipe;
        break;
    }
    if (!IsConnected())
        return false;

    if (!Write(Opcode::Handshake, R"({"v":1,"client_id":")" + aApplicationId + "\"}"))
    {
        Disconnect();
        return false;
    }

    Opcode op{};
    std::string payload;
    if (!Read(op, payload, 5000))
    {
        Log::Warn("Discord did not answer the handshake");
        Disconnect();
        return false;
    }
    if (op == Opcode::Frame && JsonField(payload, "evt") == "READY")
    {
        Log::Info("Connected to Discord as {} (application {})", JsonField(payload, "username"), aApplicationId);
        return true;
    }

    Log::Warn("Discord refused the connection: {} {}", JsonField(payload, "code"), JsonField(payload, "message"));
    Disconnect();
    return false;
}

void DiscordIpc::Disconnect()
{
    if (!IsConnected())
        return;
    CloseHandle(m_pipe);
    m_pipe = INVALID_HANDLE_VALUE;
}

bool DiscordIpc::SetActivity(const std::string& aActivityJson)
{
    const auto payload = std::string(R"({"cmd":"SET_ACTIVITY","args":{"pid":)") + std::to_string(GetCurrentProcessId()) +
                         R"(,"activity":)" + aActivityJson + R"(},"nonce":")" + std::to_string(++m_nonce) + "\"}";
    if (!Write(Opcode::Frame, payload))
    {
        Disconnect();
        return false;
    }
    return true;
}

bool DiscordIpc::Poll()
{
    Opcode op{};
    std::string payload;
    while (IsConnected() && Read(op, payload, 0))
        HandleMessage(op, payload);
    return IsConnected();
}

std::string DiscordIpc::TakeError()
{
    return std::exchange(m_lastError, {});
}

void DiscordIpc::HandleMessage(Opcode aOpcode, const std::string& aPayload)
{
    switch (aOpcode)
    {
    case Opcode::Ping:
        Write(Opcode::Pong, aPayload);
        break;
    case Opcode::Close:
        Log::Warn("Discord closed the connection: {}", JsonField(aPayload, "message"));
        Disconnect();
        break;
    case Opcode::Frame:
        if (JsonField(aPayload, "evt") == "ERROR")
        {
            m_lastError = JsonField(aPayload, "message");
            Log::Warn("Discord rejected the presence: {} (check the INI values)", m_lastError);
        }
        break;
    default:
        break;
    }
}

bool DiscordIpc::Write(Opcode aOpcode, const std::string& aPayload)
{
    if (!IsConnected() || aPayload.size() + sizeof(Header) > MaxFrame)
        return false;
    std::string buffer(sizeof(Header) + aPayload.size(), '\0');
    const Header header{static_cast<uint32_t>(aOpcode), static_cast<uint32_t>(aPayload.size())};
    memcpy(buffer.data(), &header, sizeof(header));
    memcpy(buffer.data() + sizeof(header), aPayload.data(), aPayload.size());

    DWORD written = 0;
    if (!WriteFile(m_pipe, buffer.data(), static_cast<DWORD>(buffer.size()), &written, nullptr) ||
        written != buffer.size())
    {
        Disconnect();
        return false;
    }
    return true;
}

bool DiscordIpc::Read(Opcode& aOpcode, std::string& aPayload, uint32_t aBlockMs)
{
    if (!IsConnected())
        return false;

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(aBlockMs);
    DWORD available = 0;
    while (true)
    {
        if (!PeekNamedPipe(m_pipe, nullptr, 0, nullptr, &available, nullptr))
        {
            Disconnect();
            return false;
        }
        if (available >= sizeof(Header))
            break;
        if (std::chrono::steady_clock::now() >= deadline)
            return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    Header header{};
    DWORD read = 0;
    if (!ReadFile(m_pipe, &header, sizeof(header), &read, nullptr) || read != sizeof(header) ||
        header.length > MaxFrame)
    {
        Disconnect();
        return false;
    }

    aPayload.assign(header.length, '\0');
    DWORD total = 0;
    while (total < header.length)
    {
        if (!ReadFile(m_pipe, aPayload.data() + total, header.length - total, &read, nullptr) || read == 0)
        {
            Disconnect();
            return false;
        }
        total += read;
    }
    aOpcode = static_cast<Opcode>(header.opcode);
    return true;
}
