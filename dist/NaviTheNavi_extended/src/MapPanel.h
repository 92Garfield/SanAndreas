#pragma once

#include "KeyPress.h"
#include "Settings.h"
#include "SettingsFile.h"

#include <array>

// The list of collectible types and automatic route targets on the map screen, and the number keys that switch them.
class MapPanel {
public:
    explicit MapPanel(Settings& settings);

    // Call once per frame while the menu is drawn. Does nothing outside the map screen.
    void UpdateAndDraw();

private:
    void HandleKeys();
    void Draw() const;

    Settings& m_settings;
    SettingsFile m_file;
    std::array<KeyPress, TYPE_COUNT> m_typeKeys{ KeyPress('1'), KeyPress('2'), KeyPress('3'), KeyPress('4'), KeyPress('5') };
    KeyPress m_allKey{ '0' };
    std::array<KeyPress, AUTO_COUNT> m_autoKeys{ KeyPress('6'), KeyPress('7'), KeyPress('8') };
    KeyPress m_companionKey{ '9' };
};
