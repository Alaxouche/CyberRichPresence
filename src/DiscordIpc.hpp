#pragma once

#include <cstdint>
#include <string>

class DiscordIpc
{
public:
    ~DiscordIpc();

    bool Connect(const std::string& aApplicationId);
    void Disconnect();
    bool IsConnected() const;

    bool SetActivity(const std::string& aActivityJson);

    bool Poll();

    std::string TakeError();

private:
    enum class Opcode : uint32_t
    {
        Handshake = 0,
        Frame = 1,
        Close = 2,
        Ping = 3,
        Pong = 4,
    };

    bool Write(Opcode aOpcode, const std::string& aPayload);
    bool Read(Opcode& aOpcode, std::string& aPayload, uint32_t aBlockMs);
    void HandleMessage(Opcode aOpcode, const std::string& aPayload);

    void* m_pipe = reinterpret_cast<void*>(static_cast<intptr_t>(-1));
    uint32_t m_nonce = 0;
    std::string m_lastError;
};
