// Wager Fight Club: a ladder of five fighters at one venue, fists only, then title defences against ever harder
// challengers. Each fight has an entry fee and a purse in the game's money, and a crowd. Stand at the venue and use
// the prompt (E or A) or PAGEUP to fight. PAGEDOWN forfeits, or clears the ring between fights. Each visit starts the
// ladder afresh: leaving the venue behind, or starting the game, goes back to the first fighter. Wins, losses and
// titles are kept in FightClub\fightclub.ini beside the .asi. With debug=1 there, HOME moves the venue to the player.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "natives.h"  // includes main.h, types.h and nativecaller.h

namespace {

// toughness: your damage to them is divided by it. power: their damage to you is multiplied by it.
// fee: what you stake. purse: what a win pays back, the stake included.
struct Fighter {
    const char* name;
    uint64_t model;
    float toughness, power;
    int ability, fee, purse;
};
constexpr Fighter kFighters[] = {
    // a_m_x_aa_touristbeachpop_mixed_mixed_low_00
    {"Rookie Ray", 0x85F69C3C3D65AC85ull, 2.f, 1.f, 0, 100, 250},
    // a_m_x_aa_vagrantshirtless_mixed_mixed_low_00
    {"Shirtless Sal", 0xF1F759215C74173Aull, 2.5f, 1.25f, 1, 250, 600},
    // a_m_x_aa_urbanredneck_mixed_mixed_mid_00
    {"Rusty", 0xD224E0DA84676162ull, 3.f, 1.5f, 1, 500, 1250},
    // a_m_x_aa_fitness_sport_xxl_mid_00
    {"Big Tony", 0x522BD429401B50A5ull, 4.f, 1.75f, 2, 1000, 2500},
    // g_m_m_penthouse_security_00
    {"The Bouncer", 0x0CF7D6E42B585A9Full, 5.f, 2.f, 2, 2000, 5000},
};
constexpr int kFighterCount = static_cast<int>(sizeof(kFighters) / sizeof(kFighters[0]));
constexpr int kHardestDefence = 10;  // challengers stop getting harder, and purses larger, here

// The spectators, standing in a circle around the venue.
constexpr uint64_t kCrowd[] = {
    0x2D0764B63AE0CB7Eull,  // a_m_y_aa_streetwear_casual_mixed_mid_00
    0x09BA59DF13C72376ull,  // a_f_y_aa_hiphop_casual_mixed_mid_00
    0x005EECF9D1881384ull,  // a_m_y_aa_hiphopbeachparty_mixed_mixed_mid_00
    0xCC485E52964117DDull,  // a_f_y_aa_localbeachpop_sexy_mixed_mid_00
    0x7C560DE7DD8B77C6ull,  // a_m_x_aa_streetartist_casual_mixed_mid_00
    0xDA38B803052ADE88ull,  // a_f_y_aa_streetwear_casual_mixed_mid_00
    0x32F1634AE46FB05Cull,  // a_m_x_aa_partyredneck_mixed_mixed_mid_00
    0xB54CFC21ABEA6939ull,  // a_f_y_aa_hiphopbeachparty_mixed_mixed_mid_00
};
constexpr int kCrowdSize = static_cast<int>(sizeof(kCrowd) / sizeof(kCrowd[0]));
constexpr float kCrowdRadius = 8.5f, kCrowdNear = 30.f, kCrowdFar = 50.f;
constexpr Hash kCheerScenario = 0x739EC644u;  // "stand cheer male average" in ViceMenu's scenario list
constexpr float kPi = 3.14159265f;

// A fighter is knocked out at this share of their full health.
constexpr float kOpponentKoAt = 0.6f, kPlayerKoAt = 0.4f;
constexpr Vector3 kVenue{-235.696960f, -240.804230f, 4.185072f};  // where the club is unless it has been moved
constexpr float kStartRange = 4.f, kRingRadius = 10.f, kForgetRange = 40.f;
constexpr uint64_t kCountdownMs = 3000, kResultMs = 8000;
constexpr uint64_t kPopMs = 180, kBannerFadeMs = 250;
constexpr float kTrailPerMs = 0.00025f;  // how fast the pale part of a health bar drains after a hit
// Colours are 0xRRGGBBAA.
constexpr uint32_t kWhite = 0xFFFFFFFF, kMuted = 0xD9CFE6FF, kPink = 0xFF4FA3FF, kOrange = 0xFF9A4AFF,
                   kGold = 0xFFD36BFF, kPurple = 0x8A4FFFFF, kTeal = 0x3FE0D0FF, kGreen = 0x7CE38BFF,
                   kRed = 0xFF3B5CFF, kInk = 0x140B1FFF, kPanel = 0x140B1FC0;
constexpr int kImpact = 1, kCondensed = 2;  // drawTextFont's fonts: Impact and Bahnschrift Bold Condensed
constexpr uint64_t kUnarmedNative = 0x12D191DEF700EF66ull, kHeldNative = 0xA8FED2547BDA3A0Full;

enum class State { Idle, Countdown, Fighting, Over };

HMODULE g_module;
std::wstring g_dir;  // FightClub\ beside the .asi: sounds and fightclub.ini

State g_state = State::Idle;
Ped g_opponent;
Fighter g_fighter = kFighters[0];
Ped g_crowd[kCrowdSize];
int g_crowdTried = 0;  // spectators asked for so far, so a refused one isn't asked for every frame
int g_savedWanted = -1, g_prompt = 0, g_marker = 0, g_cheer = 0;
int g_stake = 0;  // money taken for the fight under way
bool g_inMission = false;
bool g_visiting = false;  // the player has been near the venue and not yet left it behind
uint64_t g_since = 0;
struct {
    int mine = 0, mineMax = 0, theirs = 0, theirsMax = 0;
} g_bout;
struct {
    bool won = false;
    std::string line, money;  // money: what was paid or lost, empty when nothing was staked
} g_result;
struct {
    float mine = 1.f, theirs = 1.f;  // what the pale part of each health bar still shows
    uint64_t at = 0;
} g_trail;
bool g_pageUp = false, g_pageDown = false, g_missionStarted = false, g_missionEnded = false;
bool g_home = false;
Vector3 g_venue = kVenue;

// ---- the saved file ----------------------------------------------------------------------------------------------

std::wstring iniPath() { return g_dir + L"\\fightclub.ini"; }

std::wstring readText(const wchar_t* key) {
    wchar_t text[64] = L"";
    GetPrivateProfileStringW(L"fightclub", key, L"", text, 64, iniPath().c_str());
    return text;
}
int readInt(const wchar_t* key, int fallback) {
    const std::wstring text = readText(key);
    return text.empty() ? fallback : static_cast<int>(wcstol(text.c_str(), nullptr, 10));
}
void writeText(const wchar_t* key, const std::wstring& value) {
    if (!WritePrivateProfileStringW(L"fightclub", key, value.c_str(), iniPath().c_str()))
        logLine("Fight Club: can't write FightClub\\fightclub.ini");
}
void writeInt(const wchar_t* key, int value) { writeText(key, std::to_wstring(value)); }
void count(const wchar_t* key) { writeInt(key, readInt(key, 0) + 1); }
float readFloat(const wchar_t* key, float fallback) {
    const std::wstring text = readText(key);
    return text.empty() ? fallback : wcstof(text.c_str(), nullptr);
}
// Not "x", "y", "z": a fightclub.ini from before may hold the old spot under those.
void loadVenue() {
    g_venue = {readFloat(L"venue_x", kVenue.x), readFloat(L"venue_y", kVenue.y), readFloat(L"venue_z", kVenue.z)};
}

int rung() { return std::max(1, std::min(readInt(L"rung", 1), kFighterCount)); }
// A file from before title defences has no "champion": whoever had won the title still holds it.
bool champion() { return readInt(L"champion", readInt(L"titles", 0) > 0 ? 1 : 0) != 0; }

// Back to the first fighter. Wins, losses, titles and the best run of defences stay.
void restartLadder() {
    writeInt(L"rung", 1);
    writeInt(L"champion", 0);
    writeInt(L"defences", 0);
}

// The ladder's next fighter, or for the champion the next challenger: The Bouncer first, then the others again.
Fighter nextFighter() {
    if (!champion()) return kFighters[rung() - 1];
    const int defences = std::max(0, readInt(L"defences", 0));
    const int hard = std::min(defences, kHardestDefence);
    Fighter f = kFighters[(defences + kFighterCount - 1) % kFighterCount];
    f.toughness = 5.f + 0.5f * hard;
    f.power = 2.f + 0.1f * hard;
    f.ability = 2;
    f.fee = 2000;
    f.purse = 5000 + 1000 * hard;
    return f;
}

// ---- the game ----------------------------------------------------------------------------------------------------

constexpr uint32_t joaat(const char* s) {
    uint32_t h = 0;
    for (; *s; ++s) {
        h += static_cast<unsigned char>(*s);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}

constexpr const char* kName = "Wager Fight Club";
constexpr uint32_t kNameLabel = joaat("fightclub_venue_name");  // a text label of our own, holding kName
constexpr uint32_t kFistIcon = joaat("blip_emoji_fist");

Ped me() { return PLAYER::PLAYER_PED_ID(); }
bool exists(Ped p) { return p.valid() && ENTITY::DOES_ENTITY_EXIST(p); }
bool dead(Ped p) { return ENTITY::IS_ENTITY_DEAD(p) != FALSE; }
int health(Ped p) { return ENTITY::GET_ENTITY_HEALTH(p); }
int maxHealth(Ped p) { return ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE); }
void setHealth(Ped p, int value) { ENTITY::SET_ENTITY_HEALTH(p, value, Entity{}, FALSE, FALSE); }
int knockoutAt(int max, float share) { return static_cast<int>(max * share); }

float distance(Ped p, const Vector3& at) {
    const Vector3 q = ENTITY::GET_ENTITY_COORDS(p, TRUE);
    return std::sqrt((q.x - at.x) * (q.x - at.x) + (q.y - at.y) * (q.y - at.y) + (q.z - at.z) * (q.z - at.z));
}

// The two "_" weapon natives are only guide-named for this build: they are used only when the game has them.
Hash unarmedHash(Ped p) {
    const Hash h = nativeExists(kUnarmedNative) ? WEAPON::_GET_DEFAULT_UNARMED_WEAPON_HASH(p) : 0;
    return h ? h : joaat("weapon_unarmed");
}
void holster(Ped p) { WEAPON::SET_CURRENT_PED_WEAPON(p, unarmedHash(p), TRUE, 0, FALSE, FALSE, 0); }
bool armed(Ped p) {
    if (!nativeExists(kHeldNative)) return false;
    const Hash held = WEAPON::_GET_PED_CURRENT_HELD_WEAPON(p);
    return held != 0 && held != unarmedHash(p);
}

void holdPolice() {
    if (g_savedWanted >= 0) return;
    g_savedWanted = PLAYER::GET_MAX_WANTED_LEVEL();
    PLAYER::SET_MAX_WANTED_LEVEL(0);
}
void releasePolice() {
    if (g_savedWanted >= 0) PLAYER::SET_MAX_WANTED_LEVEL(g_savedWanted);
    g_savedWanted = -1;
}

void deletePed(Ped& p) {
    if (exists(p)) {
        alignas(16) Ped gone = p;  // the game writes through it with aligned stores
        ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&gone));
    }
    p = Ped{};
}
void removeOpponent() { deletePed(g_opponent); }

// ---- the crowd ---------------------------------------------------------------------------------------------------

float crowdAngle(int i) { return 2.f * kPi * i / kCrowdSize; }
float crowdHeading(int i) { return crowdAngle(i) + kPi / 2.f; }  // facing the middle

// One more spectator a tick: each spawn waits a few frames.
void gatherCrowd() {
    if (g_crowdTried >= kCrowdSize) return;
    const int i = g_crowdTried++;
    const Vector3 at{g_venue.x + kCrowdRadius * std::cos(crowdAngle(i)),
                     g_venue.y + kCrowdRadius * std::sin(crowdAngle(i)), g_venue.z};
    Ped p;
    if (!spawnPed(kCrowd[i], at, crowdHeading(i), &p)) return;
    g_crowd[i] = p;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE);
    PED::SET_PED_KEEP_TASK(p, TRUE);
    TASK::TASK_STAND_STILL(p, -1);
}

void dismissCrowd() {
    for (Ped& p : g_crowd) deletePed(p);
    g_crowdTried = 0;
}

void crowdCheers(bool cheering) {
    for (int i = 0; i < kCrowdSize; ++i) {
        if (!exists(g_crowd[i])) continue;
        if (cheering)
            TASK::TASK_START_SCENARIO_IN_PLACE_HASH(g_crowd[i], kCheerScenario, -1, TRUE, 0, crowdHeading(i), FALSE);
        else
            TASK::TASK_STAND_STILL(g_crowd[i], -1);
    }
}

void stopCheering() {
    if (g_cheer) audioStop(g_cheer);
    g_cheer = 0;
}

// ---- money -------------------------------------------------------------------------------------------------------

// A wallet ViceHook can't read (-1) counts as empty: the fight is then free, with no purse.
bool canAfford(int fee) { return moneyGet(VH_MONEY_WALLET) >= fee; }

void takeStake() {
    g_stake = canAfford(g_fighter.fee) && moneyAdd(VH_MONEY_WALLET, -g_fighter.fee) ? g_fighter.fee : 0;
}

// For a fight that ends with no winner.
void refund() {
    if (g_stake && !moneyAdd(VH_MONEY_WALLET, g_stake)) logLine("Fight Club: the entry fee could not be paid back");
    g_stake = 0;
}

void hidePrompt() {
    if (g_prompt) hudPromptDelete(g_prompt);
    g_prompt = 0;
}

void clearRing() {
    hidePrompt();
    removeOpponent();
    releasePolice();
    refund();
    stopCheering();
    crowdCheers(false);
    g_state = State::Idle;
}

void stopOpponent() {
    TASK::CLEAR_PED_TASKS(g_opponent, TRUE, FALSE);
    TASK::TASK_STAND_STILL(g_opponent, -1);
}

void playSound(const wchar_t* name) { audioPlay((g_dir + L"\\" + name).c_str(), 1.f, FALSE); }

// The game's own toast, or ViceHook's message where the game can't show one.
void notify(const char* text) {
    if (!hudNotice(VH_NOTICE_TOAST, text, 4.f)) showNotification(text);
}

// 12500 as "$12,500".
std::string dollars(int amount) {
    std::string digits = std::to_string(amount);
    for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) digits.insert(i, ",");
    return "$" + digits;
}

// ---- the fight ---------------------------------------------------------------------------------------------------

bool spawnOpponent(Ped player) {
    const Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(player, Vector3{0.f, 3.f, 0.f});
    const float heading = ENTITY::GET_ENTITY_HEADING(player) + kPi;  // facing the player
    if (!spawnPed(g_fighter.model, at, heading, &g_opponent)) {
        g_opponent = Ped{};
        notify("Fight Club: the game refused the opponent. See ViceHook.log");
        return false;
    }
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(g_opponent, TRUE, TRUE);
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(g_opponent, TRUE);
    PED::SET_PED_KEEP_TASK(g_opponent, TRUE);
    PED::SET_PED_COMBAT_ABILITY(g_opponent, g_fighter.ability);
    TASK::TASK_STAND_STILL(g_opponent, -1);
    return true;
}

void start(uint64_t now) {
    if (g_state != State::Idle) return;
    const Ped player = me();
    if (!PED::IS_PED_ON_FOOT(player)) return notify("Get out of the vehicle first");
    if (distance(player, g_venue) > kStartRange) return notify("Go to the Wager Fight Club first (see your map)");
    if (PLAYER::GET_PLAYER_WANTED_LEVEL(player) > 0) return notify("Lose your wanted level first");
    hidePrompt();
    removeOpponent();
    g_fighter = nextFighter();
    if (!spawnOpponent(player)) return;
    holdPolice();
    setHealth(player, maxHealth(player));  // every fight starts fresh
    g_state = State::Countdown;
    g_since = now;
}

void engage(uint64_t now) {
    const Ped player = me();
    if (!exists(g_opponent) || dead(g_opponent) || dead(player)) {
        clearRing();
        return notify("Fight cancelled");
    }
    holster(player);
    holster(g_opponent);
    g_bout = {health(player), maxHealth(player), health(g_opponent), maxHealth(g_opponent)};
    g_trail = {1.f, 1.f, now};
    TASK::CLEAR_PED_TASKS(g_opponent, TRUE, FALSE);
    TASK::TASK_COMBAT_PED(g_opponent, player, 0, 16, 0, 0);
    takeStake();
    playSound(L"bell.wav");
    g_cheer = audioPlayAt((g_dir + L"\\cheer.wav").c_str(), g_venue, 40.f, 0.6f, TRUE);
    crowdCheers(true);
    g_state = State::Fighting;
    g_since = now;
}

void finish(bool won, std::string line, uint64_t now) {
    if (g_state != State::Fighting) return;
    g_state = State::Over;
    g_since = now;
    if (exists(g_opponent) && !dead(g_opponent)) stopOpponent();
    stopCheering();
    playSound(L"end.wav");
    if (won) playSound(L"cheer.wav");
    const int place = rung();
    const bool defending = champion();
    count(won ? L"wins" : L"losses");
    if (defending && won) {
        const int defences = readInt(L"defences", 0) + 1;
        writeInt(L"defences", defences);
        writeInt(L"best", std::max(defences, readInt(L"best", 0)));
        line = "Title defended (" + std::to_string(defences) + " in a row)";
    } else if (defending) {
        writeInt(L"champion", 0);
        writeInt(L"defences", 0);
        writeInt(L"rung", kFighterCount);
        line += ". You lost the title";
    } else if (won && place == kFighterCount) {
        count(L"titles");
        writeInt(L"champion", 1);
        writeInt(L"defences", 0);
        line = "You are the Wager Fight Club champion";
    } else if (won) {
        writeInt(L"rung", place + 1);
        line += std::string(". Next: ") + kFighters[place].name;
    }
    std::string money;
    if (g_stake && won)
        money = moneyAdd(VH_MONEY_WALLET, g_fighter.purse) ? "+" + dollars(g_fighter.purse) : "The purse could not be paid";
    else if (g_stake)
        money = "-" + dollars(g_stake);
    g_stake = 0;
    g_result = {won, line, money};
    if (!money.empty()) line += "   " + money;
    logLine((std::string("Fight Club: ") + (won ? "won" : "lost") + " against " + g_fighter.name + ": " + line).c_str());
}

// Scales what the game's punches just did: yours are softened, theirs are made harder, never past the knockout mark.
void scaleDamage(Ped player) {
    int theirs = health(g_opponent);
    if (theirs < g_bout.theirs) {
        const int taken = std::max(1L, std::lround((g_bout.theirs - theirs) / g_fighter.toughness));
        theirs = g_bout.theirs - taken;
        setHealth(g_opponent, theirs);
    }
    int mine = health(player);
    if (mine < g_bout.mine) {
        const int extra = static_cast<int>(std::lround((g_bout.mine - mine) * (g_fighter.power - 1.f)));
        const int harder = std::max(mine - extra, std::min(mine, knockoutAt(g_bout.mineMax, kPlayerKoAt)));
        if (harder != mine) {
            mine = harder;
            setHealth(player, mine);
        }
    }
    g_bout.mine = mine;
    g_bout.theirs = theirs;
}

void fight(uint64_t now) {
    const Ped player = me();
    if (!exists(g_opponent)) {
        clearRing();
        return notify("Fight cancelled: the opponent is gone");
    }
    if (dead(player)) return finish(false, "You were knocked out", now);
    if (dead(g_opponent)) return finish(true, "Knockout", now);
    if (distance(player, g_venue) > kRingRadius) return finish(false, "You left the ring", now);
    if (armed(player)) return finish(false, "Fists only: you drew a weapon", now);
    if (armed(g_opponent)) holster(g_opponent);
    scaleDamage(player);
    if (g_bout.theirs <= knockoutAt(g_bout.theirsMax, kOpponentKoAt)) finish(true, "Knockout", now);
    else if (g_bout.mine <= knockoutAt(g_bout.mineMax, kPlayerKoAt)) finish(false, "You were knocked out", now);
}

// ---- the screen --------------------------------------------------------------------------------------------------

// Sunset colours, condensed capitals with a dark edge and slanted bars, after the look of GTA VI.

uint32_t fade(uint32_t colour, float alpha) {
    return (colour & 0xFFFFFF00u) | static_cast<uint32_t>((colour & 0xFFu) * alpha);
}
uint32_t mix(uint32_t a, uint32_t b, float t) {
    uint32_t out = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        const float from = static_cast<float>((a >> shift) & 0xFFu), to = static_cast<float>((b >> shift) & 0xFFu);
        out |= static_cast<uint32_t>(from + (to - from) * t) << shift;
    }
    return out;
}

// Capitals with a dark edge and a drop shadow, so they read over any background.
void text(std::string s, float x, float y, float size, uint32_t colour, int align, int font = kCondensed) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    const uint32_t edge = fade(kInk, 0.7f * (colour & 0xFFu) / 255.f);
    const float dx = size * 0.025f, dy = size * 0.04f;
    drawTextFont(s.c_str(), x - dx, y, size, edge, align, font);
    drawTextFont(s.c_str(), x + dx, y, size, edge, align, font);
    drawTextFont(s.c_str(), x, y - dy, size, edge, align, font);
    drawTextFont(s.c_str(), x + dx * 1.5f, y + dy * 1.5f, size, edge, align, font);
    drawTextFont(s.c_str(), x, y, size, colour, align, font);
}

// A centred headline with a second colour behind it, which lands a little large and settles.
void title(const std::string& s, float y, float size, uint32_t colour, uint32_t behind, uint64_t age) {
    const float early = 1.f - std::min(age, kPopMs) / static_cast<float>(kPopMs);
    const float grown = size * (1.f + 0.35f * early * early);
    y -= (grown - size) / 2.f;
    text(s, 0.5f + grown * 0.035f, y + grown * 0.055f, grown, behind, 1, kImpact);
    text(s, 0.5f, y, grown, colour, 1, kImpact);
}

// A slanted block: skew moves its top edge sideways.
void quad(float x, float y, float w, float h, float skew, uint32_t colour) {
    const float xy[] = {x + skew, y, x + w + skew, y, x + w, y + h, x, y + h};
    drawPoly(xy, 4, colour);
}
void gradient(float x, float y, float w, float h, float skew, uint32_t left, uint32_t right) {
    constexpr int kSteps = 24;
    const float step = w / kSteps;
    for (int i = 0; i < kSteps; ++i)  // each slice runs a little under the next, so no seams show
        quad(x + step * i, y, i + 1 < kSteps ? step * 1.5f : step, h, skew, mix(left, right, i / (kSteps - 1.f)));
}

// A bar holds what is left before the knockout, so an empty bar is a knockout. The opponent's mirrors yours.
void bar(bool mine, const char* name, int hp, int max, float koAt, float& trail, float drained, uint64_t time) {
    const float share = std::max(0.f, std::min(1.f, (hp - max * koAt) / (max * (1.f - koAt))));
    trail = std::max(share, trail - drained);
    constexpr float y = 0.172f, w = 0.33f, h = 0.024f, bx = 0.0025f, by = 0.004f;
    const float x = mine ? 0.06f : 0.61f, skew = mine ? 0.008f : -0.008f;
    const auto from = [&](float part) { return mine ? x : x + w * (1.f - part); };  // drains towards the outer end

    text(name, mine ? x : x + w, 0.12f, 0.042f, kWhite, mine ? 0 : 2);
    const long percent = std::max(share > 0.f ? 1L : 0L, std::lround(share * 100.f));
    text(std::to_string(percent) + "%", mine ? x + w : x, 0.132f, 0.03f, mine ? kPink : kTeal, mine ? 2 : 0);

    quad(x - bx - skew * by / h, y - by, w + 2.f * bx, h + 2.f * by, skew * (h + 2.f * by) / h, fade(kWhite, 0.85f));
    quad(x, y, w, h, skew, kInk);
    if (trail > share) quad(from(trail), y, w * trail, h, skew, fade(kWhite, 0.75f));
    if (share <= 0.f) return;
    uint32_t left = mine ? kPink : kTeal, right = mine ? kOrange : kPurple;
    if (share < 0.25f) left = right = (time / 200) % 2 ? kRed : kOrange;  // nearly out: it flashes
    gradient(from(share), y, w * share, h, skew, left, right);
}
void drawBars(uint64_t now) {
    const float drained = (now - g_trail.at) * kTrailPerMs;
    g_trail.at = now;
    bar(true, "You", g_bout.mine, g_bout.mineMax, kPlayerKoAt, g_trail.mine, drained, now);
    bar(false, g_fighter.name, g_bout.theirs, g_bout.theirsMax, kOpponentKoAt, g_trail.theirs, drained, now);
    text("vs", 0.5f, 0.155f, 0.05f, kGold, 1, kImpact);
}

void venuePanel(const Fighter& next) {
    constexpr float x = 0.29f, y = 0.755f, w = 0.42f, left = x + 0.015f, right = x + w - 0.015f;
    drawRect(x, y, w, 0.14f, kPanel);
    gradient(x, y, w, 0.006f, 0.f, kPink, kOrange);
    text(kName, left, y + 0.015f, 0.028f, kPink, 0);
    text(std::to_string(readInt(L"wins", 0)) + " wins   " + std::to_string(readInt(L"losses", 0)) + " losses", right,
         y + 0.015f, 0.028f, kMuted, 2);
    text(next.name, left, y + 0.043f, 0.052f, kWhite, 0);
    const std::string place = champion()
                                  ? "Title defence " + std::to_string(readInt(L"defences", 0) + 1)
                                  : "Fighter " + std::to_string(rung()) + " of " + std::to_string(kFighterCount);
    text(place, right, y + 0.058f, 0.03f, kTeal, 2);
    if (canAfford(next.fee)) {
        text("Entry " + dollars(next.fee), left, y + 0.101f, 0.03f, kWhite, 0);
        text("Purse " + dollars(next.purse), left + 0.11f, y + 0.101f, 0.03f, kGreen, 0);
    } else {
        text("Short of " + dollars(next.fee) + ": fight for pride", left, y + 0.101f, 0.03f, kOrange, 0);
    }
    text("E / A or Page Up", right, y + 0.101f, 0.03f, kMuted, 2);
}

void resultBanner(uint64_t age) {
    const float shown = std::min(1.f, age / static_cast<float>(kBannerFadeMs));
    drawRect(0.f, 0.27f, 1.f, 0.25f, fade(kPanel, shown));
    gradient(0.f, 0.27f, 1.f, 0.005f, 0.f, fade(kPink, shown), fade(kOrange, shown));
    gradient(0.f, 0.515f, 1.f, 0.005f, 0.f, fade(kOrange, shown), fade(kPink, shown));
    if (g_result.won) title("You win", 0.285f, 0.11f, kGold, kPink, age);
    else title("You lose", 0.285f, 0.11f, kRed, kPurple, age);
    text(g_result.line, 0.5f, 0.423f, 0.036f, fade(kWhite, shown), 1);
    if (!g_result.money.empty())
        text(g_result.money, 0.5f, 0.465f, 0.04f, fade(g_result.money[0] == '+' ? kGreen : kRed, shown), 1);
}

void waitAtVenue(uint64_t now) {
    if (!g_marker) {
        // The objective style and no mapMarkerColour: a safehouse's style, or a colour, hides it from the full map.
        g_marker = mapMarkerAdd(g_venue, VH_MARKER_OBJECTIVE);
        if (g_marker) {
            mapMarkerSprite(g_marker, kFistIcon);
            mapMarkerName(g_marker, kNameLabel);  // after the sprite, which names the marker after itself
        }
    }
    const Ped player = me();
    const float away = distance(player, g_venue);
    if (g_opponent.valid() && away > kForgetRange) removeOpponent();
    if (away > kCrowdFar) {
        dismissCrowd();
        if (g_visiting) restartLadder();
        g_visiting = false;
    } else if (away < kCrowdNear) {
        gatherCrowd();
        g_visiting = true;
    }
    if (away > kStartRange || !PED::IS_PED_ON_FOOT(player)) return hidePrompt();
    const Fighter next = nextFighter();
    venuePanel(next);
    if (!g_prompt) g_prompt = hudPrompt((std::string("Fight ") + next.name).c_str());
    if (g_prompt && hudPromptPressed(g_prompt)) start(now);
}

// Debug (debug=1 in fightclub.ini): the club moves to where the player stands, and stays there.
void moveVenue() {
    if (g_state != State::Idle || g_inMission) return notify("Finish the fight or mission first");
    const Ped player = me();
    if (!PED::IS_PED_ON_FOOT(player)) return notify("Get out of the vehicle first");
    g_venue = ENTITY::GET_ENTITY_COORDS(player, TRUE);
    writeText(L"venue_x", std::to_wstring(g_venue.x));
    writeText(L"venue_y", std::to_wstring(g_venue.y));
    writeText(L"venue_z", std::to_wstring(g_venue.z));
    removeOpponent();
    dismissCrowd();  // they gather again around the new spot
    if (g_marker) mapMarkerMove(g_marker, g_venue);
    char line[96];
    snprintf(line, sizeof(line), "Fight Club: venue set to %f, %f, %f", g_venue.x, g_venue.y, g_venue.z);
    logLine(line);
    notify("Wager Fight Club moved here");
}

void tick(uint64_t now) {
    if (g_missionStarted) {
        g_missionStarted = false;
        g_inMission = true;
        clearRing();
        dismissCrowd();
    }
    if (g_missionEnded) {
        g_missionEnded = false;
        g_inMission = false;
    }
    if (g_pageDown) {
        g_pageDown = false;
        if (g_state == State::Fighting) finish(false, "You forfeited", now);
        else clearRing();
    }
    if (g_pageUp) {
        g_pageUp = false;
        if (!g_inMission) start(now);
    }
    if (g_home) {
        g_home = false;
        if (readInt(L"debug", 0)) moveVenue();
    }
    // So that no save keeps a stake that may still be refunded or won back.
    if (g_stake) holdGameSaves(2000);
    switch (g_state) {
    case State::Idle:
        if (!g_inMission) waitAtVenue(now);
        break;
    case State::Countdown:
        if (distance(me(), g_venue) > kRingRadius) {
            clearRing();
            notify("Fight cancelled: you left the ring");
        } else if (now - g_since >= kCountdownMs) {
            engage(now);
        } else {
            const uint64_t elapsed = now - g_since;
            title(std::string("vs ") + g_fighter.name, 0.27f, 0.065f, kWhite, kPink, elapsed);
            title(std::to_string((kCountdownMs - elapsed + 999) / 1000), 0.36f, 0.14f, kGold, kPink, elapsed % 1000);
        }
        break;
    case State::Fighting:
        fight(now);
        if (g_state == State::Idle) break;
        drawBars(now);
        if (g_state == State::Fighting && now - g_since < 1000)
            title("Fight!", 0.33f, 0.13f, kGold, kPink, now - g_since);
        break;
    case State::Over:
        drawBars(now);
        resultBanner(now - g_since);
        if (now - g_since >= kResultMs) {
            releasePolice();
            crowdCheers(false);
            g_state = State::Idle;
        }
        break;
    }
}

// ---- hooks -------------------------------------------------------------------------------------------------------

void onKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL wasDown, BOOL isUp) {
    if (isUp || wasDown) return;
    if (key == VK_PRIOR) g_pageUp = true;
    if (key == VK_NEXT) g_pageDown = true;
    if (key == VK_HOME) g_home = true;
}
void onMissionStarted(const char*, const char*, void*) { g_missionStarted = true; }
void onMissionEnded(const char*, const char*, void*) { g_missionEnded = true; }

// Before a reload (Insert): the fighters and crowd go, a stake is paid back and the police come back. The marker goes
// by itself.
void onUnload() {
    clearRing();
    dismissCrowd();
}

void setUpFolder() {
    wchar_t path[MAX_PATH] = L"";
    GetModuleFileNameW(g_module, path, MAX_PATH);
    const std::wstring file = path;
    g_dir = file.substr(0, file.find_last_of(L"\\/")) + L"\\FightClub";
    CreateDirectoryW(g_dir.c_str(), nullptr);
}

void scriptMain() {
    setUpFolder();
    loadVenue();
    restartLadder();
    textLabelSet(kNameLabel, kName);
    eventSubscribe(g_module, "mission_started", onMissionStarted, nullptr);
    eventSubscribe(g_module, "mission_ended", onMissionEnded, nullptr);
    logLine("Fight Club 1.4: ready");
    for (;;) {
        tick(GetTickCount64());
        WAIT(0);
    }
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        keyboardHandlerRegister(onKey);
        unloadHandlerRegister(module, onUnload);
        scriptRegister(module, scriptMain);
    } else if (reason == DLL_PROCESS_DETACH) {
        keyboardHandlerUnregister(onKey);
        scriptUnregister(module);
    }
    return TRUE;
}
