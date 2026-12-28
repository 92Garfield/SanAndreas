#pragma once

#include "KeyPress.h"
#include "SettingsFile.h"
#include "SettingsOptions.h"

#include <vector>

// The in-game menu. Changes the settings it is given and keeps them in the settings file.
class SettingsMenu {
public:
    // Loads the saved settings.
    explicit SettingsMenu(Settings& settings);

    // Call once per frame, after the game has processed input.
    void Update();
    // Call while the game draws its HUD.
    void Draw() const;

private:
    enum class Arrow { None, Up, Down, Left, Right };

    void HandleKeys();
    void Apply(Arrow arrow);
    void MarkChanged();
    void SaveWhenSettled();

    std::vector<SettingsOption> m_rows;
    SettingsFile m_file;
    KeyPress m_menuKey, m_depthKey, m_fillKey;
    bool m_open = false;
    bool m_isEditingFill = false; // left and right change the fill instead of the lines
    int m_selected = 0;
    Arrow m_held = Arrow::None;
    DWORD m_nextRepeat = 0;
    bool m_hasUnsavedChanges = false;
    DWORD m_lastChange = 0;
};
