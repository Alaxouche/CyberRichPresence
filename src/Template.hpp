#pragma once

#include <functional>
#include <string>
#include <unordered_map>

class Config;

using Vars = std::unordered_map<std::string, std::string>;

namespace Template
{
using Accept = std::function<bool(const std::string&)>;

std::string Render(const std::string& aTemplate, const Vars& aVars, const Config& aConfig, const Accept& aAccept = {});
std::string ToId(const std::string& aText);
}
