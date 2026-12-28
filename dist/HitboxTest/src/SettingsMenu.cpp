#include "SettingsMenu.h"

#include "ScopedRenderState.h"

#include <CFont.h>
#include <CPad.h>
#include <CSprite2d.h>

#include <algorithm>
#include <cstdio>

namespace {

constexpr int   MENU_KEY        = VK_F8;
constexpr int   DEPTH_KEY       = VK_F7; // while the menu is open
constexpr int   FILL_KEY        = VK_F6; // while the menu is open
constexpr DWORD REPEAT_DELAY_MS = 400;   // holding an arrow key: wait, then repeat
constexpr DWORD REPEAT_RATE_MS  = 50;
constexpr DWORD SAVE_DELAY_MS   = 1000;  // save once this long after the last change

} // namespace

SettingsMenu::SettingsMenu(Settings& settings)
    : m_rows(ListOptions(settings)), m_menuKey(MENU_KEY), m_depthKey(DEPTH_KEY), m_fillKey(FILL_KEY) {
    m_file.Load(m_rows);
}

void SettingsMenu::Update() {
    HandleKeys();
    SaveWhenSettled();
}

void SettingsMenu::HandleKeys() {
    if (m_menuKey.IsNew()) m_open = !m_open;
    const bool isDepthKeyNew = m_depthKey.IsNew(), isFillKeyNew = m_fillKey.IsNew();
    if (!m_open) return;
    if (isFillKeyNew) m_isEditingFill = !m_isEditingFill;
    if (bool* depthTest = m_rows[m_selected].depthTest; depthTest && isDepthKeyNew) {
        *depthTest = !*depthTest;
        MarkChanged();
    }

    CKeyboardState& keys = CPad::NewKeyState;
    const Arrow held = keys.up ? Arrow::Up : keys.down ? Arrow::Down
                     : keys.left ? Arrow::Left : keys.right ? Arrow::Right : Arrow::None;
    // The game reads this state next frame, so clearing it stops the arrows from moving CJ.
    keys.up = keys.down = keys.left = keys.right = 0;

    const DWORD now = GetTickCount();
    if (held != m_held) {
        m_held = held;
        m_nextRepeat = now + REPEAT_DELAY_MS;
        Apply(held);
    } else if (held != Arrow::None && static_cast<int>(now - m_nextRepeat) >= 0) {
        m_nextRepeat = now + REPEAT_RATE_MS;
        Apply(held);
    }
}

void SettingsMenu::Apply(Arrow arrow) {
    const SettingsOption& row = m_rows[m_selected];
    int& value = m_isEditingFill && row.fill ? *row.fill : *row.value;
    const int before = value;
    const int rowCount = static_cast<int>(m_rows.size());
    switch (arrow) {
    case Arrow::Up:    m_selected = (m_selected + rowCount - 1) % rowCount; break;
    case Arrow::Down:  m_selected = (m_selected + 1) % rowCount; break;
    case Arrow::Left:  value = std::max(value - row.step, row.min); break;
    case Arrow::Right: value = std::min(value + row.step, row.max); break;
    case Arrow::None:  break;
    }
    if (value != before) MarkChanged();
}

void SettingsMenu::MarkChanged() {
    m_hasUnsavedChanges = true;
    m_lastChange = GetTickCount();
}

// Waiting a moment avoids writing the file on every step while a key is held.
void SettingsMenu::SaveWhenSettled() {
    if (!m_hasUnsavedChanges || GetTickCount() - m_lastChange < SAVE_DELAY_MS) return;
    m_file.Save(m_rows);
    m_hasUnsavedChanges = false;
}

void SettingsMenu::Draw() const {
    if (!m_open) return;
    const int rowCount = static_cast<int>(m_rows.size());
    const float unit = RsGlobal.maximumHeight / 448.0f; // the game's HUD is laid out for 448 lines
    const float left = 20.0f * unit, top = 20.0f * unit, rowHeight = 16.0f * unit;
    const float width = 230.0f * unit, padding = 8.0f * unit;
    const float height = rowHeight * (rowCount + 4) + padding * 2; // plus the title and three hints

    ScopedRenderState depthTest(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(FALSE));
    ScopedRenderState blending(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(TRUE));
    ScopedRenderState sourceBlend(rwRENDERSTATESRCBLEND, reinterpret_cast<void*>(rwBLENDSRCALPHA));
    ScopedRenderState destBlend(rwRENDERSTATEDESTBLEND, reinterpret_cast<void*>(rwBLENDINVSRCALPHA));
    CSprite2d::DrawRect(CRect(left, top, left + width, top + height), CRGBA(0, 0, 0, 170));

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetFontStyle(FONT_SUBTITLES);
    CFont::SetScale(0.32f * unit, 0.75f * unit);
    CFont::SetDropShadowPosition(1);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));

    float y = top + padding;
    const auto print = [&](const char* label, const char* value, const CRGBA& colour) {
        CFont::SetColor(colour);
        CFont::SetOrientation(ALIGN_LEFT);
        CFont::SetWrapx(left + width);
        CFont::PrintString(left + padding, y, label);
        CFont::SetOrientation(ALIGN_RIGHT);
        CFont::SetRightJustifyWrap(left);
        CFont::PrintString(left + width - padding, y, value);
        y += rowHeight;
    };

    const CRGBA normal(200, 200, 200, 255), selected(255, 220, 40, 255), hint(140, 140, 140, 255);
    print("Hitboxes", "F8", CRGBA(255, 255, 255, 255));
    for (int i = 0; i < rowCount; ++i) {
        const SettingsOption& row = m_rows[i];
        char value[48];
        if (row.fill && row.depthTest)
            std::snprintf(value, sizeof(value), "%d%s / %d%s  %s", *row.value, row.unit, *row.fill, row.unit,
                          *row.depthTest ? "depth" : "x-ray");
        else
            std::snprintf(value, sizeof(value), "%d%s", *row.value, row.unit);
        print(row.label, value, i == m_selected ? selected : normal);
    }
    print(m_isEditingFill ? "Left/Right: lines / FILL" : "Left/Right: LINES / fill", "F6", hint);
    print("X-ray / depth for this row", "F7", hint);
    print("Wireframes on/off", "F9", hint);
    CFont::DrawFonts(); // flush the text now, while our render states are set
    CFont::SetOrientation(ALIGN_LEFT);
    CFont::SetDropShadowPosition(0);
}
