#include "Tips.h"

#include "MapDrawing.h"
#include "ModFolder.h"
#include "Navigator.h"
#include "ScopedRenderState.h"

#include <common.h>
#include <CControllerConfigManager.h>
#include <CFont.h>
#include <CGame.h>
#include <CMenuManager.h>
#include <CPad.h>
#include <CRadar.h>
#include <CSprite2d.h>
#include <CTheScripts.h>
#include <CTimer.h>
#include <CVehicle.h>
#include <CWanted.h>
#include <CWeaponInfo.h>
#include <CWorld.h>

#include <algorithm>
#include <optional>

namespace {

// On the 448-line screen layout. The game draws the wanted stars from line 114 on.
constexpr float BOX_TOP = 142.0f, BOX_WIDTH = 190.0f, BOX_RIGHT = 29.0f; // the last one from the right edge, like the stars
constexpr float PADDING = 6.0f, LINE_HEIGHT = 13.0f;
constexpr float SPEAKER_GAP = 42.0f, SPEAKER_LINE = 128.0f;

constexpr double LOOK_GAP     = 0.5;    // seconds between two looks around
constexpr double QUIET_TIME   = 25.0;   // seconds without a tip that is not urgent
constexpr double QUIET_START  = 20.0;   // the same after the start of the game
constexpr double NO_MISSION   = 15 * 60.0;
constexpr float  BURNING      = 250.0f; // of 1000. The game sets vehicles on fire below this
constexpr float  DAMAGED      = 450.0f, REPAIRED = 900.0f;
constexpr float  HURT         = 0.3f, HEALTHY = 0.7f; // of the full health
constexpr int    HUNGRY_HOURS = 36;     // the game starts to take health at 48
constexpr float  HIDDEN_NEAR  = 60.0f;  // metres, like all below
constexpr float  LONG_WALK    = 500.0f;
constexpr float  ARRIVED      = 12.0f;
constexpr int    LAST_ONES    = 5;

const std::vector<int> SPRAY{ RADAR_SPRITE_SPRAY };
const std::vector<int> FOOD{ RADAR_SPRITE_BURGERSHOT, RADAR_SPRITE_CHICKEN, RADAR_SPRITE_PIZZA, RADAR_SPRITE_DINER };
const std::vector<int> GUNS{ RADAR_SPRITE_AMMUGUN, RADAR_SPRITE_EMMETGUN };
const std::vector<int> MISSIONS{ RADAR_SPRITE_BIGSMOKE, RADAR_SPRITE_CATALINAPINK, RADAR_SPRITE_CESARVIAPANDO, RADAR_SPRITE_CJ,
    RADAR_SPRITE_CRASH1, RADAR_SPRITE_LOGOSYNDICATE, RADAR_SPRITE_MADDOG, RADAR_SPRITE_MAFIACASINO, RADAR_SPRITE_MCSTRAP,
    RADAR_SPRITE_OGLOC, RADAR_SPRITE_RYDER, RADAR_SPRITE_SWEET, RADAR_SPRITE_THETRUTH, RADAR_SPRITE_TORENORANCH,
    RADAR_SPRITE_TRIADS, RADAR_SPRITE_TRIADSCASINO, RADAR_SPRITE_WOOZIE, RADAR_SPRITE_ZERO };

float BoxRight() { return RsGlobal.maximumWidth * (1.0f - BOX_RIGHT / 640.0f); }
float BoxLeft() { return BoxRight() - BOX_WIDTH * ScreenUnit(); }

unsigned HornKey(int slot) { return ControlsManager.m_actions[VEHICLE_HORN].keys[slot].keyCode; }

// The game knows the horn only in vehicles. On foot, its key is asked directly.
bool IsHornPressed() {
    if (FindPlayerVehicle(-1, false)) return CPad::GetPad(0)->HornJustDown();
    return ControlsManager.GetIsKeyboardKeyJustDown(static_cast<RsKeyCodes>(HornKey(CONTROLLER_KEYBOARD1)))
        || ControlsManager.GetIsKeyboardKeyJustDown(static_cast<RsKeyCodes>(HornKey(CONTROLLER_KEYBOARD2)));
}

std::string HornName() {
    const unsigned key = HornKey(CONTROLLER_KEYBOARD1);
    const bool isLetter = (key >= 'A' && key <= 'Z') || (key >= 'a' && key <= 'z') || (key >= '0' && key <= '9');
    return isLetter ? std::string("Horn (") + static_cast<char>(toupper(static_cast<int>(key))) + ")" : "Horn";
}

// Inside buildings, this is the position of the entrance.
CVector FindPlayerOutside() { return FindPlayerCentreOfWorld_NoInteriorShift(0); }

// From the game's own map icons, so only those that are open.
std::optional<CVector> FindIcon(const std::vector<int>& sprites) {
    const CVector player = FindPlayerOutside();
    std::optional<CVector> best;
    for (unsigned i = 0; i < MAX_RADAR_TRACES; ++i) {
        const tRadarTrace& trace = CRadar::ms_RadarTrace[i];
        if (!trace.m_bInUse || std::find(sprites.begin(), sprites.end(), trace.m_nRadarSprite) == sprites.end()) continue;
        if (!best || (trace.m_vecPos - player).Magnitude2D() < (*best - player).Magnitude2D()) best = trace.m_vecPos;
    }
    return best;
}

// Also the types that are switched off on the map.
std::vector<Collectible> ListAllRemaining() { return ListRemaining(Settings{}); }

template <class Filter> std::optional<Collectible> FindClosest(const std::vector<Collectible>& items, Filter filter) {
    const CVector player = FindPlayerOutside();
    std::optional<Collectible> best;
    for (const Collectible& item : items)
        if (filter(item) && (!best || (item.position - player).Magnitude() < (best->position - player).Magnitude())) best = item;
    return best;
}

bool IsCollected(const CVector& place) {
    const auto items = ListAllRemaining();
    return std::none_of(items.begin(), items.end(), [&](const Collectible& item) { return (item.position - place).Magnitude() < 0.5f; });
}

std::string NameOf(CollectibleType type) {
    std::string name = TYPE_LOOKS[static_cast<int>(type)].label;
    name[0] = static_cast<char>(tolower(name[0]));
    return name;
}

float HealthPart(const CPed* player) { return player->m_fMaxHealth > 0 ? player->m_fHealth / player->m_fMaxHealth : 1.0f; }

// Warnings also come during missions, and do not wait for the quiet time.
bool IsWarning(TipKind kind) { return kind <= TipKind::Ammo; }

} // namespace

Tips::Tips(Navigator& navigator) : m_navigator(navigator), m_texts(GetModFolder() + "NaviTips.ini"), m_quietUntil(QUIET_START) {
    m_texts.CreateIfMissing();
}

Point Tips::GetSpeakerPlace() {
    return { BoxLeft() - SPEAKER_GAP * ScreenUnit(), SPEAKER_LINE * ScreenUnit() };
}

void Tips::Update(bool isEnabled) {
    const CPed* player = FindPlayerPed();
    if (!player) return;
    const float seconds = CTimer::ms_fTimeStep / 50.0f;
    m_clock += seconds;
    m_secondsLeft = isEnabled ? std::max(m_secondsLeft - seconds, 0.0f) : 0.0f;
    if (CTheScripts::IsPlayerOnAMission()) m_lastMission = m_clock;
    WatchErrand();
    if (!isEnabled || player->m_fHealth <= 0) {
        m_secondsLeft = 0;
        return;
    }
    WatchWantedLevel();
    if (m_clock >= m_nextLook) {
        m_nextLook = m_clock + LOOK_GAP;
        LookAround();
    }
    if (IsTalking() && m_offered.isDone && IsHornPressed()) AcceptOffer();
}

void Tips::WatchWantedLevel() {
    const CWanted* wanted = FindPlayerWanted();
    const unsigned before = m_wantedLevel;
    m_wantedLevel = wanted ? wanted->m_nWantedLevel : 0;
    if (!before && m_wantedLevel)
        SayWithIcon(TipKind::Wanted, SPRAY, [this] { return !m_wantedLevel; });
    else if (before && !m_wantedLevel && m_kind == TipKind::Wanted)
        m_secondsLeft = 0;
}

// The most urgent first. Once one of them speaks, the others have to wait.
void Tips::LookAround() {
    CheckVehicle();
    CheckPlayer();
    if (CGame::currArea != 0) return;
    CheckCollectibles();
    CheckWalk();
    CheckMissions();
}

void Tips::CheckVehicle() {
    const CVehicle* vehicle = FindPlayerVehicle(-1, false);
    if (!vehicle || vehicle->m_nVehicleSubClass == VEHICLE_BMX || vehicle->m_fHealth <= 0) return;
    if (vehicle->m_fHealth < BURNING) return Say(TipKind::VehicleFire);
    const auto type = vehicle->m_nVehicleSubClass;
    const bool fitsInGarage = type == VEHICLE_AUTOMOBILE || type == VEHICLE_MTRUCK || type == VEHICLE_QUAD || type == VEHICLE_BIKE;
    if (!fitsInGarage || vehicle->m_fHealth > DAMAGED) return;
    SayWithIcon(TipKind::VehicleDamage, SPRAY, [] {
        const CVehicle* current = FindPlayerVehicle(-1, false);
        return current && current->m_fHealth > REPAIRED;
    });
}

void Tips::CheckPlayer() {
    const CPed* player = FindPlayerPed();
    if (HealthPart(player) < HURT)
        SayWithIcon(TipKind::Health, FOOD, [] { return HealthPart(FindPlayerPed()) > HEALTHY; });

    // Pistols, shotguns, submachine guns, rifles and sniper rifles.
    const int slot = player->m_nSelectedWepSlot;
    if (slot >= 2 && slot <= 6) {
        const CWeapon& weapon = player->m_aWeapons[slot];
        const CWeaponInfo* info = CWeaponInfo::GetWeaponInfo(weapon.m_eWeaponType, 1);
        const unsigned few = std::clamp<unsigned>(info ? info->m_nAmmoClip : 0, 10, 30);
        if (weapon.m_nAmmoTotal > 0 && weapon.m_nAmmoTotal < few)
            SayWithIcon(TipKind::Ammo, GUNS, [] { return false; });
    }
    if (CWorld::Players[0].m_nNumHoursDidntEat >= HUNGRY_HOURS)
        SayWithIcon(TipKind::Hunger, FOOD, [] { return CWorld::Players[0].m_nNumHoursDidntEat < HUNGRY_HOURS; });
}

void Tips::CheckCollectibles() {
    const bool mayTellNear = MaySay(TipKind::Collectible), mayTellLast = MaySay(TipKind::LastOnes);
    if ((!mayTellNear && !mayTellLast) || m_navigator.HasTarget()) return;
    const auto items = ListAllRemaining();
    const auto errandTo = [](const Collectible& item) {
        return Errand{ item.position, true, [place = item.position] { return IsCollected(place); } };
    };
    const CVector player = FindPlayerOutside();
    const auto hidden = FindClosest(items, [](const Collectible& item) { return item.type != CollectibleType::StuntJump; });
    if (mayTellNear && hidden && (hidden->position - player).Magnitude() < HIDDEN_NEAR) {
        const Errand errand = errandTo(*hidden);
        return Say(TipKind::Collectible, &errand, NameOf(hidden->type));
    }
    if (!mayTellLast) return;
    const auto counts = CountRemaining();
    const auto last = FindClosest(items, [&](const Collectible& item) { return counts[static_cast<int>(item.type)] <= LAST_ONES; });
    if (!last) return;
    const Errand errand = errandTo(*last);
    Say(TipKind::LastOnes, &errand, NameOf(last->type), counts[static_cast<int>(last->type)]);
}

void Tips::CheckWalk() {
    if (!m_navigator.HasMarker() || FindPlayerVehicle(-1, false)) return;
    const float distance = (m_navigator.GetTarget() - FindPlayerOutside()).Magnitude2D();
    if (distance > LONG_WALK) Say(TipKind::LongWalk, nullptr, "", static_cast<int>(distance / 50.0f) * 50);
}

void Tips::CheckMissions() {
    if (m_clock - m_lastMission < NO_MISSION || m_navigator.HasTarget() || !FindIcon(MISSIONS)) return;
    SayWithIcon(TipKind::Mission, MISSIONS, [] { return CTheScripts::IsPlayerOnAMission(); });
}

bool Tips::MaySay(TipKind kind) const {
    if (m_clock < m_nextTime[static_cast<int>(kind)]) return false;
    if (IsTalking() && kind >= m_kind) return false; // only something more urgent may interrupt
    return IsWarning(kind) || (m_clock >= m_quietUntil && !m_wantedLevel && !CTheScripts::IsPlayerOnAMission());
}

void Tips::Say(TipKind kind, const Errand* errand, const std::string& type, int number) {
    if (kind != TipKind::FollowMe && !MaySay(kind)) return;
    const TipText tip = m_texts.Load(kind);
    double& nextTime = m_nextTime[static_cast<int>(kind)];
    if (!tip.isOn) {
        nextTime = m_clock + 10; // looks at the file again then
        return;
    }
    nextTime = m_clock + tip.seconds + tip.repeat * 60.0;
    m_quietUntil = m_clock + tip.seconds + QUIET_TIME;
    m_kind = kind;
    m_secondsLeft = tip.seconds;
    m_text = FillIn(FillIn(FillIn(tip.text, "type", type), "count", std::to_string(number)), "distance", std::to_string(number));
    m_offer = errand ? tip.offer : "";
    m_offered = errand ? *errand : Errand{};
}

void Tips::SayWithIcon(TipKind kind, const std::vector<int>& sprites, Check isDone) {
    if (!MaySay(kind)) return;
    const auto place = FindIcon(sprites);
    const Errand errand{ place.value_or(CVector()), false, std::move(isDone) };
    Say(kind, place ? &errand : nullptr);
}

void Tips::AcceptOffer() {
    m_errand = m_offered;
    m_marker = m_navigator.SetMarker(m_errand.place, m_errand.isExact);
    Say(TipKind::FollowMe);
    m_offered = {};
    m_offer.clear();
    // Without that text, for example because it is switched off, the box closes.
    if (m_kind != TipKind::FollowMe) m_secondsLeft = 0;
}

// Removes the marker once it has served its purpose. Leaves it alone if the player has set another one since.
void Tips::WatchErrand() {
    if (!m_marker) return;
    if (m_marker != FrontEndMenuManager.m_nTargetBlipIndex) {
        m_marker = 0;
        return;
    }
    const bool isThere = !m_errand.isExact && (m_errand.place - FindPlayerOutside()).Magnitude2D() < ARRIVED;
    if (!isThere && !m_errand.isDone()) return;
    m_navigator.ClearMarker();
    m_marker = 0;
}

void Tips::Draw(Point speaker, const CRGBA& colour) const {
    if (!IsTalking()) return;
    const float unit = ScreenUnit(), padding = PADDING * unit, lineHeight = LINE_HEIGHT * unit;
    const float left = BoxLeft(), right = BoxRight(), top = BOX_TOP * unit;

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetFontStyle(FONT_SUBTITLES);
    CFont::SetScale(0.30f * unit, 0.72f * unit);
    CFont::SetDropShadowPosition(1);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetOrientation(ALIGN_LEFT);
    CFont::SetWrapx(right - padding);

    const std::string offer = m_offer.empty() ? "" : HornName() + ": " + m_offer;
    const float x = left + padding, textTop = top + padding + lineHeight;
    const int textLines = CFont::GetNumberLines(x, textTop, m_text.c_str());
    const float offerTop = textTop + textLines * lineHeight + padding * 0.5f;
    const int offerLines = offer.empty() ? 0 : CFont::GetNumberLines(x, offerTop, offer.c_str());
    const float bottom = (offerLines ? offerTop + offerLines * lineHeight : textTop + textLines * lineHeight) + padding;

    ScopedRenderState depthTest(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(FALSE));
    ScopedRenderState blending(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(TRUE));
    ScopedRenderState sourceBlend(rwRENDERSTATESRCBLEND, reinterpret_cast<void*>(rwBLENDSRCALPHA));
    ScopedRenderState destBlend(rwRENDERSTATEDESTBLEND, reinterpret_cast<void*>(rwBLENDINVSRCALPHA));
    CSprite2d::DrawRect(CRect(left, top, right, bottom), CRGBA(0, 0, 0, 175));
    {
        ShapeBatch lines;
        const Point corners[] = { { left, top }, { right, top }, { right, bottom }, { left, bottom } };
        for (int i = 0; i < 4; ++i) lines.AddLine(corners[i], corners[(i + 1) % 4], 1.0f * unit, colour);
        lines.AddLine(speaker, corners[0], 1.0f * unit, colour);
        lines.AddLine(speaker, corners[3], 1.0f * unit, colour);
    }
    CFont::SetColor(colour);
    CFont::PrintString(x, top + padding, "NaviTheNavi");
    CFont::SetColor(CRGBA(235, 235, 235, 255));
    CFont::PrintString(x, textTop, m_text.c_str());
    if (offerLines) {
        CFont::SetColor(CRGBA(255, 200, 90, 255));
        CFont::PrintString(x, offerTop, offer.c_str());
    }
    CFont::DrawFonts(); // flush the text now, while our render states are set
    CFont::SetDropShadowPosition(0);
}
