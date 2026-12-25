#pragma once

#include "SettingsOptions.h"

#include <string>
#include <vector>

// Keeps the options in HitboxTest.ini, in the same folder as the .asi.
class SettingsFile {
public:
    SettingsFile();

    // Options that are missing from the file keep their value.
    void Load(const std::vector<SettingsOption>& options) const;
    void Save(const std::vector<SettingsOption>& options) const;

private:
    std::string m_path;
};
