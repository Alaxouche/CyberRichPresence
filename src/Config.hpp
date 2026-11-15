#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

class Config
{
public:
    bool Load(const std::filesystem::path& aPath);

    std::optional<std::string> Find(const std::string& aSection, const std::string& aKey) const;
    std::string Get(const std::string& aSection, const std::string& aKey, const std::string& aDefault = {}) const;
    bool GetBool(const std::string& aSection, const std::string& aKey, bool aDefault) const;
    double GetNumber(const std::string& aSection, const std::string& aKey, double aDefault) const;
    bool HasSection(const std::string& aSection) const;

    static std::vector<std::string> SplitList(const std::string& aValue);
    static std::string Lower(std::string aText);
    static std::string Trim(const std::string& aText);

private:
    std::map<std::string, std::map<std::string, std::string>> m_sections;
};
