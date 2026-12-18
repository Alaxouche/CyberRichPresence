#include "Log.hpp"
#include "Presence.hpp"

#include <RED4ext/RED4ext.hpp>

#include <Windows.h>

namespace
{
RED4ext::v1::PluginHandle g_handle = nullptr;
const RED4ext::v1::Sdk* g_sdk = nullptr;

std::filesystem::path ModuleDirectory()
{
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&ModuleDirectory), &module);
    std::wstring path(MAX_PATH, L'\0');
    while (true)
    {
        const auto len = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
        if (len < path.size())
        {
            path.resize(len);
            break;
        }
        path.resize(path.size() * 2);
    }
    return std::filesystem::path(path).parent_path();
}

#if CRP_NATIVE_TYPE_PARAM
using NativeExtra = const RED4ext::rtti::IType*;
#else
using NativeExtra = int64_t;
#endif

std::string ReadString(RED4ext::CStackFrame* aFrame)
{
    RED4ext::CString value;
    RED4ext::GetParameter(aFrame, &value);
    return value.c_str();
}

void CRP_Clear(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, void*, NativeExtra)
{
    aFrame->code++;
    Presence::Get().BeginSnapshot();
}

void CRP_Set(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, void*, NativeExtra)
{
    const auto key = ReadString(aFrame);
    const auto value = ReadString(aFrame);
    aFrame->code++;
    Presence::Get().SetVar(key, value);
}

void CRP_Commit(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, void*, NativeExtra)
{
    aFrame->code++;
    Presence::Get().CommitSnapshot();
}

void CRP_SetFlag(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, void*, NativeExtra)
{
    const auto key = ReadString(aFrame);
    bool value = false;
    RED4ext::GetParameter(aFrame, &value);
    aFrame->code++;
    Presence::Get().SetFlag(key, value);
}

void CRP_Message(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, void*, NativeExtra)
{
    const auto text = ReadString(aFrame);
    aFrame->code++;
    Presence::Get().ShowMessage(text);
}

void CRP_Reload(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, void*, NativeExtra)
{
    aFrame->code++;
    Presence::Get().RequestReload();
}

void CRP_IsConnected(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, void* aOut, NativeExtra)
{
    aFrame->code++;
    if (aOut)
        *static_cast<bool*>(aOut) = Presence::Get().IsConnected();
}

template<typename F>
RED4ext::CGlobalFunction* Register(const char* aName, F aFunc)
{
    auto func = RED4ext::CGlobalFunction::Create(aName, aName, aFunc);
    func->flags = {.isNative = true, .isStatic = true};
    return func;
}

void PostRegisterTypes()
{
    auto rtti = RED4ext::CRTTISystem::Get();

    rtti->RegisterFunction(Register("CRP_Clear", &CRP_Clear));

    auto set = Register("CRP_Set", &CRP_Set);
    set->AddParam("String", "key");
    set->AddParam("String", "value");
    rtti->RegisterFunction(set);

    rtti->RegisterFunction(Register("CRP_Commit", &CRP_Commit));

    auto flag = Register("CRP_SetFlag", &CRP_SetFlag);
    flag->AddParam("String", "key");
    flag->AddParam("Bool", "value");
    rtti->RegisterFunction(flag);

    auto message = Register("CRP_Message", &CRP_Message);
    message->AddParam("String", "text");
    rtti->RegisterFunction(message);

    rtti->RegisterFunction(Register("CRP_Reload", &CRP_Reload));

    auto connected = Register("CRP_IsConnected", &CRP_IsConnected);
    connected->SetReturnType("Bool");
    rtti->RegisterFunction(connected);
}

void RegisterTypes()
{
}
}

void Log::Init(const void* aHandle, const void* aSdk)
{
    g_handle = static_cast<RED4ext::v1::PluginHandle>(const_cast<void*>(aHandle));
    g_sdk = static_cast<const RED4ext::v1::Sdk*>(aSdk);
}

void Log::Write(int aLevel, const std::string& aMessage)
{
    if (!g_sdk || !g_sdk->logger)
        return;
    switch (aLevel)
    {
    case 0:
        g_sdk->logger->Info(g_handle, aMessage.c_str());
        break;
    case 1:
        g_sdk->logger->Warn(g_handle, aMessage.c_str());
        break;
    default:
        g_sdk->logger->Error(g_handle, aMessage.c_str());
        break;
    }
}

RED4EXT_C_EXPORT bool RED4EXT_CALL Main(RED4ext::v1::PluginHandle aHandle, RED4ext::v1::EMainReason aReason,
                                        const RED4ext::v1::Sdk* aSdk)
{
    switch (aReason)
    {
    case RED4ext::v1::EMainReason::Load:
    {
        Log::Init(aHandle, aSdk);
        Log::Info("Cyber Rich Presence {} for game {}", CRP_VERSION_STRING, CRP_GAME_LABEL);

        auto rtti = RED4ext::CRTTISystem::Get();
        rtti->AddRegisterCallback(RegisterTypes);
        rtti->AddPostRegisterCallback(PostRegisterTypes);

        Presence::Get().Start(ModuleDirectory() / "CyberRichPresence.ini");
        break;
    }
    case RED4ext::v1::EMainReason::Unload:
    {
        Presence::Get().Stop();
        break;
    }
    }
    return true;
}

RED4EXT_C_EXPORT void RED4EXT_CALL Query(RED4ext::v1::PluginInfo* aInfo)
{
    aInfo->name = L"CyberRichPresence";
    aInfo->author = L"Alaxouche";
    aInfo->version = RED4EXT_V1_SEMVER(CRP_VERSION_MAJOR, CRP_VERSION_MINOR, CRP_VERSION_PATCH);
    aInfo->runtime = CRP_RUNTIME;
    aInfo->sdk = RED4EXT_V1_SDK_VERSION_CURRENT;
}

RED4EXT_C_EXPORT uint32_t RED4EXT_CALL Supports()
{
    return RED4EXT_API_VERSION_1;
}
