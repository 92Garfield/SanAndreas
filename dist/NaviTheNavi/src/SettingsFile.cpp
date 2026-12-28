#include "SettingsFile.h"

#include <windows.h>

namespace {

constexpr char FILE_NAME[] = "NaviTheNavi.ini";
constexpr char SECTION[]   = "Show";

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
    for (int i = 0; i < TYPE_COUNT; ++i)
        settings.isShown[i] = GetPrivateProfileIntA(SECTION, TYPE_LOOKS[i].label, settings.isShown[i], m_path.c_str()) != 0;
}

void SettingsFile::Save(const Settings& settings) const {
    std::string lines; // "key=value" entries, each ending in a zero
    for (int i = 0; i < TYPE_COUNT; ++i) {
        lines += std::string(TYPE_LOOKS[i].label) + (settings.isShown[i] ? "=1" : "=0");
        lines += '\0';
    }
    // Mod Loader redirects this function in every .asi to another folder while the file does not exist yet.
    // Looking it up by name gets the original.
    const auto write = reinterpret_cast<decltype(&WritePrivateProfileSectionA)>(
        GetProcAddress(GetModuleHandleA("kernel32.dll"), "WritePrivateProfileSectionA"));
    if (write) write(SECTION, lines.c_str(), m_path.c_str());
}
