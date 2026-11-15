#include "Config.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <sstream>

std::string Config::Lower(std::string aText)
{
    std::transform(aText.begin(), aText.end(), aText.begin(),
                   [](unsigned char c) { return static_cast<char>(c < 0x80 ? std::tolower(c) : c); });
    return aText;
}

std::string Config::Trim(const std::string& aText)
{
    const auto first = aText.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return {};
    const auto last = aText.find_last_not_of(" \t\r\n");
    return aText.substr(first, last - first + 1);
}

std::vector<std::string> Config::SplitList(const std::string& aValue)
{
    std::vector<std::string> out;
    std::string item;
    std::istringstream stream(aValue);
    while (std::getline(stream, item, ','))
    {
        item = Trim(item);
        if (!item.empty())
            out.push_back(item);
    }
    return out;
}

bool Config::Load(const std::filesystem::path& aPath)
{
    std::ifstream file(aPath, std::ios::binary);
    if (!file)
        return false;

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string text = buffer.str();
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF && static_cast<unsigned char>(text[1]) == 0xBB &&
        static_cast<unsigned char>(text[2]) == 0xBF)
        text.erase(0, 3);

    m_sections.clear();
    std::string section;
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line))
    {
        line = Trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#')
            continue;
        if (line.front() == '[' && line.back() == ']')
        {
            section = Lower(Trim(line.substr(1, line.size() - 2)));
            m_sections[section];
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        m_sections[section][Lower(Trim(line.substr(0, eq)))] = Trim(line.substr(eq + 1));
    }
    return true;
}

std::optional<std::string> Config::Find(const std::string& aSection, const std::string& aKey) const
{
    const auto sec = m_sections.find(Lower(aSection));
    if (sec == m_sections.end())
        return std::nullopt;
    const auto it = sec->second.find(Lower(aKey));
    if (it == sec->second.end())
        return std::nullopt;
    return it->second;
}

std::string Config::Get(const std::string& aSection, const std::string& aKey, const std::string& aDefault) const
{
    return Find(aSection, aKey).value_or(aDefault);
}

bool Config::GetBool(const std::string& aSection, const std::string& aKey, bool aDefault) const
{
    const auto value = Find(aSection, aKey);
    if (!value || value->empty())
        return aDefault;
    const auto v = Lower(*value);
    if (v == "1" || v == "true" || v == "yes" || v == "on")
        return true;
    if (v == "0" || v == "false" || v == "no" || v == "off")
        return false;
    return aDefault;
}

double Config::GetNumber(const std::string& aSection, const std::string& aKey, double aDefault) const
{
    const auto value = Find(aSection, aKey);
    if (!value || value->empty())
        return aDefault;
    double out = aDefault;
    const auto res = std::from_chars(value->data(), value->data() + value->size(), out);
    return res.ec == std::errc() ? out : aDefault;
}

bool Config::HasSection(const std::string& aSection) const
{
    return m_sections.contains(Lower(aSection));
}
