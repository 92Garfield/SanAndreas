#include "MapPanel.h"

#include "Collectibles.h"
#include "MapDrawing.h"
#include "ScopedRenderState.h"

#include <common.h>
#include <CFont.h>
#include <CMenuManager.h>
#include <CSprite2d.h>

#include <algorithm>
#include <cstdio>

namespace {

constexpr std::array<const char*, AUTO_COUNT> AUTO_LABELS{ "Route: mission", "Route: taxi", "Route: collectible" };

} // namespace

MapPanel::MapPanel(Settings& settings) : m_settings(settings) { m_file.Load(m_settings); }

void MapPanel::UpdateAndDraw() {
    const CMenuManager& menu = FrontEndMenuManager;
    if (!menu.m_bMenuActive || menu.m_nCurrentMenuPage != MENUPAGE_MAP || !FindPlayerPed()) return;
    HandleKeys();
    Draw();
}

void MapPanel::HandleKeys() {
    const Settings before = m_settings;
    for (int i = 0; i < TYPE_COUNT; ++i)
        if (m_typeKeys[i].IsNew()) m_settings.isShown[i] = !m_settings.isShown[i];
    if (m_allKey.IsNew()) {
        const auto& shown = m_settings.isShown;
        const bool areAllShown = std::all_of(shown.begin(), shown.end(), [](bool isShown) { return isShown; });
        m_settings.isShown.fill(!areAllShown);
    }
    for (int i = 0; i < AUTO_COUNT; ++i)
        if (m_autoKeys[i].IsNew()) m_settings.isAuto[i] = !m_settings.isAuto[i];
    if (m_companionKey.IsNew()) m_settings.hasCompanion = !m_settings.hasCompanion;
    if (m_settings.isShown != before.isShown || m_settings.isAuto != before.isAuto
        || m_settings.hasCompanion != before.hasCompanion) m_file.Save(m_settings);
}

void MapPanel::Draw() const {
    const float unit = ScreenUnit();
    const float width = 118.0f * unit, rowHeight = 13.0f * unit, padding = 5.0f * unit;
    const float height = rowHeight * (TYPE_COUNT + 1 + AUTO_COUNT + 1) + padding * 2;
    // The top right corner of the map's frame, which the game stretches with the screen.
    const float left = RsGlobal.maximumWidth * 574.0f / 640.0f - width, top = 66.0f * unit;

    ScopedRenderState depthTest(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(FALSE));
    ScopedRenderState blending(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(TRUE));
    ScopedRenderState sourceBlend(rwRENDERSTATESRCBLEND, reinterpret_cast<void*>(rwBLENDSRCALPHA));
    ScopedRenderState destBlend(rwRENDERSTATEDESTBLEND, reinterpret_cast<void*>(rwBLENDINVSRCALPHA));
    CSprite2d::DrawRect(CRect(left, top, left + width, top + height), CRGBA(0, 0, 0, 170));

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetFontStyle(FONT_SUBTITLES);
    CFont::SetScale(0.27f * unit, 0.62f * unit);
    CFont::SetDropShadowPosition(1);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));

    float y = top + padding;
    const auto print = [&](const char* key, const char* label, const char* value, const CRGBA& colour) {
        CFont::SetColor(colour);
        CFont::SetOrientation(ALIGN_LEFT);
        CFont::SetWrapx(left + width);
        CFont::PrintString(left + padding, y, key);
        CFont::PrintString(left + padding + 24.0f * unit, y, label);
        CFont::SetOrientation(ALIGN_RIGHT);
        CFont::SetRightJustifyWrap(left);
        CFont::PrintString(left + width - padding, y, value);
        y += rowHeight;
    };

    const CRGBA on(225, 225, 225, 255), off(115, 115, 115, 255);
    const std::array<int, TYPE_COUNT> counts = CountRemaining();
    {
        ShapeBatch shapes;
        for (int i = 0; i < TYPE_COUNT; ++i) {
            if (m_settings.isShown[i])
                shapes.AddMarker(static_cast<CollectibleType>(i), { left + padding + 15.0f * unit, y + rowHeight * 0.45f });
            const std::string value = std::to_string(counts[i]) + " left";
            print(std::to_string(i + 1).c_str(), TYPE_LOOKS[i].label, m_settings.isShown[i] ? value.c_str() : "off",
                  m_settings.isShown[i] ? on : off);
        }
    }
    print("0", "All on / off", "", on);
    for (int i = 0; i < AUTO_COUNT; ++i)
        print(std::to_string(TYPE_COUNT + 1 + i).c_str(), AUTO_LABELS[i], m_settings.isAuto[i] ? "on" : "off",
              m_settings.isAuto[i] ? on : off);
    print("9", "Companion", m_settings.hasCompanion ? "on" : "off", m_settings.hasCompanion ? on : off);
    CFont::DrawFonts(); // flush the text now, while our render states are set
    CFont::SetOrientation(ALIGN_LEFT);
    CFont::SetDropShadowPosition(0);
}
