#pragma once

#include <format>
#include <string>

namespace Log
{
void Init(const void* aHandle, const void* aSdk);
void Write(int aLevel, const std::string& aMessage);

template<typename... Args>
void Info(std::format_string<Args...> aFmt, Args&&... aArgs)
{
    Write(0, std::format(aFmt, std::forward<Args>(aArgs)...));
}

template<typename... Args>
void Warn(std::format_string<Args...> aFmt, Args&&... aArgs)
{
    Write(1, std::format(aFmt, std::forward<Args>(aArgs)...));
}

template<typename... Args>
void Error(std::format_string<Args...> aFmt, Args&&... aArgs)
{
    Write(2, std::format(aFmt, std::forward<Args>(aArgs)...));
}
}
