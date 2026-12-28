#pragma once

#include "Settings.h"

#include <string>

// Keeps the settings in NaviTheNavi.ini, in the same folder as the .asi.
class SettingsFile {
public:
    SettingsFile();

    // Entries that are missing from the file keep their value.
    void Load(Settings& settings) const;
    void Save(const Settings& settings) const;

private:
    std::string m_path;
};
