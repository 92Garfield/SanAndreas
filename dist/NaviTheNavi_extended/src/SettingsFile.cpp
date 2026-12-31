#include "SettingsFile.h"

#include <windows.h>

namespace {

constexpr char FILE_NAME[]    = "NaviTheNavi.ini";
constexpr char SHOW_SECTION[] = "Show";
constexpr char AUTO_SECTION[] = "Auto route";
constexpr char COMPANION_SECTION[] = "Companion", COMPANION_KEY[] = "Dash";

void AddEntry(std::string& lines, const char* key, bool value) {
    lines += std::string(key) + (value ? "=1" : "=0");
    lines += '\0';
}

// Takes "key=value" entries, each ending in a zero.
void WriteSection(const char* section, const std::string& lines, const std::string& path) {
    // Mod Loader redirects this function in every .asi to another folder while the file does not exist yet.
    // Looking it up by name gets the original.
    const auto write = reinterpret_cast<decltype(&WritePrivateProfileSectionA)>(
        GetProcAddress(GetModuleHandleA("kernel32.dll"), "WritePrivateProfileSectionA"));
    if (write) write(section, lines.c_str(), path.c_str());
}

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

void SettingsFile::Load(Settings& settings) const {
    const auto read = [this](const char* section, const char* key, bool& value) {
        value = GetPrivateProfileIntA(section, key, value, m_path.c_str()) != 0;
    };
    for (int i = 0; i < TYPE_COUNT; ++i) read(SHOW_SECTION, TYPE_LOOKS[i].label, settings.isShown[i]);
    for (int i = 0; i < AUTO_COUNT; ++i) read(AUTO_SECTION, AUTO_NAMES[i], settings.isAuto[i]);
    read(COMPANION_SECTION, COMPANION_KEY, settings.hasCompanion);
}

void SettingsFile::Save(const Settings& settings) const {
    std::string shown, automatic, companion;
    for (int i = 0; i < TYPE_COUNT; ++i) AddEntry(shown, TYPE_LOOKS[i].label, settings.isShown[i]);
    for (int i = 0; i < AUTO_COUNT; ++i) AddEntry(automatic, AUTO_NAMES[i], settings.isAuto[i]);
    AddEntry(companion, COMPANION_KEY, settings.hasCompanion);
    WriteSection(SHOW_SECTION, shown, m_path);
    WriteSection(AUTO_SECTION, automatic, m_path);
    WriteSection(COMPANION_SECTION, companion, m_path);
}
