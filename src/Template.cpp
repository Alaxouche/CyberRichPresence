#include "Template.hpp"

#include "Config.hpp"

#include <optional>
#include <vector>

namespace
{
std::vector<std::string> SplitAlternatives(const std::string& aTemplate)
{
    std::vector<std::string> out;
    std::string current;
    int depth = 0;
    for (size_t i = 0; i < aTemplate.size(); ++i)
    {
        const char c = aTemplate[i];
        if (c == '{')
            ++depth;
        else if (c == '}' && depth > 0)
            --depth;

        if (depth == 0 && c == '|' && i + 1 < aTemplate.size() && aTemplate[i + 1] == '|')
        {
            out.push_back(Config::Trim(current));
            current.clear();
            ++i;
            continue;
        }
        current += c;
    }
    out.push_back(Config::Trim(current));
    return out;
}

std::string ApplyFilter(const std::string& aValue, const std::string& aFilter, const Config& aConfig)
{
    const auto filter = Config::Lower(Config::Trim(aFilter));
    if (filter == "lower")
        return Config::Lower(aValue);
    if (filter == "upper")
    {
        std::string out = aValue;
        for (auto& c : out)
            if (static_cast<unsigned char>(c) < 0x80)
                c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return out;
    }
    if (filter == "id")
        return Template::ToId(aValue);
    if (filter.rfind("map=", 0) == 0)
    {
        const auto table = Config::Trim(aFilter.substr(aFilter.find('=') + 1));
        if (auto mapped = aConfig.Find("Map." + table, aValue))
            return *mapped;
        if (auto mapped = aConfig.Find("Map." + table, Template::ToId(aValue)))
            return *mapped;
        return aValue;
    }
    return aValue;
}

std::optional<std::string> RenderOne(const std::string& aText, const Vars& aVars, const Config& aConfig)
{
    std::string out;
    for (size_t i = 0; i < aText.size(); ++i)
    {
        const char c = aText[i];
        if (c == '{' && i + 1 < aText.size() && aText[i + 1] == '{')
        {
            out += '{';
            ++i;
            continue;
        }
        if (c == '}' && i + 1 < aText.size() && aText[i + 1] == '}')
        {
            out += '}';
            ++i;
            continue;
        }
        if (c != '{')
        {
            out += c;
            continue;
        }

        const auto close = aText.find('}', i + 1);
        if (close == std::string::npos)
        {
            out += aText.substr(i);
            break;
        }

        std::string expr = Config::Trim(aText.substr(i + 1, close - i - 1));
        i = close;

        bool optional = false;
        if (!expr.empty() && expr.back() == '?')
        {
            optional = true;
            expr.pop_back();
        }

        std::vector<std::string> parts;
        size_t start = 0;
        while (true)
        {
            const auto colon = expr.find(':', start);
            parts.push_back(expr.substr(start, colon == std::string::npos ? std::string::npos : colon - start));
            if (colon == std::string::npos)
                break;
            start = colon + 1;
        }

        std::string value;
        if (const auto it = aVars.find(Config::Lower(Config::Trim(parts[0]))); it != aVars.end())
            value = it->second;

        if (value.empty())
        {
            if (!optional)
                return std::nullopt;
            continue;
        }

        for (size_t f = 1; f < parts.size(); ++f)
            value = ApplyFilter(value, parts[f], aConfig);
        out += value;
    }
    return out;
}
}

std::string Template::ToId(const std::string& aText)
{
    std::string out;
    bool pendingSep = false;
    for (const unsigned char c : aText)
    {
        const bool keep = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
        const bool upper = c >= 'A' && c <= 'Z';
        if (keep || upper)
        {
            if (pendingSep && !out.empty())
                out += '_';
            pendingSep = false;
            out += upper ? static_cast<char>(c - 'A' + 'a') : static_cast<char>(c);
        }
        else if (c != '\'')
        {
            pendingSep = true;
        }
    }
    return out;
}

std::string Template::Render(const std::string& aTemplate, const Vars& aVars, const Config& aConfig,
                             const Accept& aAccept)
{
    for (const auto& alternative : SplitAlternatives(aTemplate))
    {
        auto rendered = RenderOne(alternative, aVars, aConfig);
        if (!rendered)
            continue;
        auto text = Config::Trim(*rendered);
        if (text.empty())
            continue;
        if (aAccept && !aAccept(text))
            continue;
        return text;
    }
    return {};
}
