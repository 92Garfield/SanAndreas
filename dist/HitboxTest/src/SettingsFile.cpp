#include "SettingsFile.h"

#include <algorithm>

namespace {

constexpr char FILE_NAME[] = "HitboxTest.ini";
constexpr char SECTION[]   = "Settings";

std::string DepthKey(const SettingsOption& option) { return std::string(option.label) + " depth"; }
std::string FillKey(const SettingsOption& option) { return std::string(option.label) + " fill"; }

} // namespace

SettingsFile::SettingsFile() {
    HMODULE module = nullptr; // the .asi that contains this code
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, FILE_NAME, &module);
    char path[MAX_PATH] = {};
    GetModuleFileNameA(module, path, MAX_PATH);
    m_path = path;
    m_path.erase(m_path.find_last_of('\\') + 1);
    m_path += FILE_NAME;
}

void SettingsFile::Load(const std::vector<SettingsOption>& options) const {
    const auto read = [this](const char* key, int fallback) {
        return static_cast<int>(GetPrivateProfileIntA(SECTION, key, fallback, m_path.c_str()));
    };
    for (const SettingsOption& option : options) {
        // The file can be edited by hand, so keep the values in range.
        *option.value = std::clamp(read(option.label, *option.value), option.min, option.max);
        if (option.depthTest) *option.depthTest = read(DepthKey(option).c_str(), *option.depthTest) != 0;
        if (option.fill) *option.fill = std::clamp(read(FillKey(option).c_str(), *option.fill), option.min, option.max);
    }
}

void SettingsFile::Save(const std::vector<SettingsOption>& options) const {
    std::string lines; // "key=value" entries, each ending in a zero
    const auto add = [&lines](const std::string& key, int value) {
        lines += key + "=" + std::to_string(value);
        lines += '\0';
    };
    for (const SettingsOption& option : options) {
        add(option.label, *option.value);
        if (option.depthTest) add(DepthKey(option), *option.depthTest);
        if (option.fill) add(FillKey(option), *option.fill);
    }
    // Mod Loader redirects this function in every .asi to another folder while the file does not exist yet.
    // Looking it up by name gets the original.
    const auto write = reinterpret_cast<decltype(&WritePrivateProfileSectionA)>(
        GetProcAddress(GetModuleHandleA("kernel32.dll"), "WritePrivateProfileSectionA"));
    if (write) write(SECTION, lines.c_str(), m_path.c_str());
}
