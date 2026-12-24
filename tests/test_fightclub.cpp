// Offline tests: the plugin's source built into an .exe, with stand-ins for the ViceHook functions it uses and a small
// pretend game behind the natives. VICEHOOK_BUILDING makes main.h's declarations ours to define.
#include "../src/fightclub.cpp"

#include <cstring>
#include <map>
#include <vector>

namespace fake {
struct World {
    std::map<uint64_t, int> hp;
    std::map<uint64_t, bool> gone;
    Vector3 player{}, markerAt{};
    uint64_t nextPed = 100;
    int maxWanted = 5, fights = 0, prompts = 0, cheers = 0, saveHolds = 0, toast = 1, messages = 0;
    int64_t wallet = 10000;
    Hash held = 0;
    uint32_t icon = 0;
    bool promptPressed = false;
} w;
uint64_t id, args[32], ret[16];
int argc;
}  // namespace fake

void scriptRegister(HMODULE, void (*)()) {}
void scriptUnregister(HMODULE) {}
void scriptWait(DWORD) {}
void nativeInit(uint64_t id) { fake::id = id, fake::argc = 0; }
void nativePush64(uint64_t cell) { fake::args[fake::argc++] = cell; }
BOOL nativeExists(uint64_t) { return TRUE; }
uint64_t* nativeCall() {
    using namespace fake;
    memset(ret, 0, sizeof(ret));
    switch (id) {
    case 0x6471F11FF69D8A77ull: ret[0] = 1; break;                                     // PLAYER_PED_ID
    case 0xD1F0E9882BD42914ull: ret[0] = !w.gone[args[0]]; break;                      // DOES_ENTITY_EXIST
    case 0x158C3F087DC97878ull: ret[0] = w.hp[args[0]]; break;                         // GET_ENTITY_HEALTH
    case 0x92E8F3C3EA28A89Full: ret[0] = 150; break;                                   // GET_ENTITY_MAX_HEALTH
    case 0x742054EA53D89812ull: w.hp[args[0]] = static_cast<int>(args[2]); break;      // SET_ENTITY_HEALTH
    case 0x6C660BB25792A0F9ull: memcpy(ret, &w.player, sizeof(Vector3)); break;        // GET_ENTITY_COORDS
    case 0x4C80A64DFE011982ull: ret[0] = 1; break;                                     // IS_PED_ON_FOOT
    case 0x1D4867B52FB3052Eull: ret[0] = w.maxWanted; break;                           // GET_MAX_WANTED_LEVEL
    case 0x11DC91E6D75B42D3ull: w.maxWanted = static_cast<int>(args[0]); break;        // SET_MAX_WANTED_LEVEL
    case 0xF8453B7B0E991B7Bull: w.fights++; break;                                     // TASK_COMBAT_PED
    case 0xEDD6EAB0ADB4ABC9ull: w.cheers++; break;  // TASK_START_SCENARIO_IN_PLACE_HASH
    case 0xA8FED2547BDA3A0Full: ret[0] = args[0] == 1 ? w.held : 0; break;             // held weapon
    case 0x42E65B68B32C7387ull: w.gone[reinterpret_cast<Entity*>(args[0])->a] = true; break;  // DELETE_ENTITY
    default: break;
    }
    return ret;
}
void keyboardHandlerRegister(KeyboardHandler) {}
void keyboardHandlerUnregister(KeyboardHandler) {}
void unloadHandlerRegister(HMODULE, void (*)()) {}
int eventSubscribe(HMODULE, const char*, VhEventHandler, void*) { return 1; }
void drawRect(float, float, float, float, uint32_t) {}
void drawPoly(const float*, int, uint32_t) {}
void drawTextFont(const char*, float, float, float, uint32_t, int, int) {}
int hudNotice(int, const char*, float) { return fake::w.toast; }
void showNotification(const char*) { fake::w.messages++; }
void logLine(const char*) {}
int audioPlay(const wchar_t*, float, BOOL) { return 1; }
int audioPlayAt(const wchar_t*, Vector3, float, float, BOOL) { return 2; }
BOOL audioStop(int) { return TRUE; }
int64_t moneyGet(int) { return fake::w.wallet; }
BOOL moneyAdd(int, int64_t amount) {
    if (fake::w.wallet + amount < 0) return FALSE;
    fake::w.wallet += amount;
    return TRUE;
}
uint32_t holdGameSaves(DWORD) { return fake::w.saveHolds++, 0; }
int mapMarkerAdd(Vector3, uint32_t) { return 1; }
BOOL mapMarkerSprite(int, uint32_t sprite) { return fake::w.icon = sprite, TRUE; }
BOOL mapMarkerName(int, uint32_t) { return TRUE; }
BOOL mapMarkerMove(int, Vector3 pos) { return fake::w.markerAt = pos, TRUE; }
BOOL textLabelSet(uint32_t, const char*) { return TRUE; }
int hudPrompt(const char*) { return ++fake::w.prompts; }
BOOL hudPromptPressed(int) { return fake::w.promptPressed; }
void hudPromptDelete(int) {}
BOOL spawnPed(uint64_t, Vector3, float, Ped* out) {
    *out = Ped{fake::w.nextPed++, 0};
    fake::w.hp[out->a] = 150;
    return TRUE;
}

// ---- the tests -----------------------------------------------------------------------------------------------------

static int failures = 0;
#define CHECK(x) \
    do { \
        if (!(x)) printf("FAIL line %d: %s\n", __LINE__, #x), failures++; \
    } while (0)

static uint64_t now = 0;
static uint64_t opponent() { return g_opponent.a; }
static void run(uint64_t ms = 16) { tick(now += ms); }
static void key(DWORD vk) {
    onKey(vk, 0, 0, FALSE, FALSE, FALSE, FALSE);
    run();
}

// A fresh game and save folder, with the player standing at the venue.
static void setup(const wchar_t* name) {
    wchar_t temp[MAX_PATH];
    GetTempPathW(MAX_PATH, temp);
    g_dir = std::wstring(temp) + L"fightclub_test_" + std::to_wstring(GetCurrentProcessId()) + L"_" + name;
    CreateDirectoryW(g_dir.c_str(), nullptr);
    fake::w = {};
    fake::w.hp[1] = 150;
    fake::w.player = kVenue;
    g_state = State::Idle, g_opponent = Ped{}, g_savedWanted = -1, g_prompt = 0, g_marker = 0;
    g_stake = 0, g_cheer = 0, g_crowdTried = 0, g_inMission = false, g_visiting = false;
    g_venue = kVenue;
    for (Ped& p : g_crowd) p = Ped{};
    run();
}
static void fightNow() {
    key(VK_PRIOR);
    run(kCountdownMs);
}
static void winNow() {
    fake::w.hp[opponent()] = -2000;  // far past the knockout mark, however tough they are
    run();
    run(kResultMs);
}
static void walkAway() { fake::w.player = Vector3{kVenue.x + 30.f, kVenue.y, kVenue.z}; }
static void tearDown() {
    DeleteFileW(iniPath().c_str());
    RemoveDirectoryW(g_dir.c_str());
}

int main() {
    setup(L"ladder");
    CHECK(fake::w.prompts == 1);
    CHECK(fake::w.icon == kFistIcon);
    fake::w.promptPressed = true;
    run();
    fake::w.promptPressed = false;
    run(kCountdownMs);
    CHECK(fake::w.fights == 1 && fake::w.maxWanted == 0);
    fake::w.hp[opponent()] = 110;
    run();
    CHECK(fake::w.hp[opponent()] == 130);  // a 40 point hit on toughness 2
    fake::w.hp[opponent()] = 40;
    run();
    CHECK(rung() == 2 && readInt(L"wins", 0) == 1);
    run(kResultMs);
    CHECK(fake::w.maxWanted == 5);
    tearDown();

    setup(L"power");
    writeInt(L"rung", 5);
    key(VK_PRIOR);
    run(kCountdownMs);
    fake::w.hp[1] = 140;
    run();
    CHECK(fake::w.hp[1] == 130);  // a 10 point hit at power 2
    fake::w.hp[1] = 80;
    run();
    CHECK(fake::w.hp[1] == 60);  // made harder, but not past the knockout mark
    CHECK(readInt(L"losses", 0) == 1 && rung() == 5);
    tearDown();

    setup(L"rules");
    key(VK_PRIOR);
    run(kCountdownMs);
    fake::w.held = 12345;
    run();
    CHECK(readInt(L"losses", 0) == 1);  // a weapon
    fake::w.held = 0;
    run(kResultMs);
    key(VK_PRIOR);
    run(kCountdownMs);
    walkAway();
    run();
    CHECK(readInt(L"losses", 0) == 2);  // out of the ring
    tearDown();

    setup(L"cleanup");
    walkAway();
    key(VK_PRIOR);
    CHECK(!g_opponent.valid());  // no fight away from the venue
    CHECK(fake::w.messages == 0);  // told by the game's toast
    fake::w.toast = 0;
    key(VK_PRIOR);
    CHECK(fake::w.messages == 1);  // no toast: ViceHook's message instead
    fake::w.player = kVenue;
    key(VK_PRIOR);
    const uint64_t spawned = opponent();
    CHECK(spawned != 0 && fake::w.maxWanted == 0);
    onUnload();
    CHECK(fake::w.gone[spawned] && fake::w.maxWanted == 5);
    tearDown();

    setup(L"money");
    fake::w.wallet = 1000;
    fightNow();
    CHECK(fake::w.wallet == 900 && fake::w.saveHolds == 0);  // staked
    run();
    CHECK(fake::w.saveHolds == 1);
    winNow();
    CHECK(fake::w.wallet == 1150);  // the $250 purse
    CHECK(g_result.money == "+$250");
    CHECK(dollars(1250) == "$1,250" && dollars(15000) == "$15,000");
    fightNow();
    CHECK(fake::w.wallet == 900);  // Sal's $250 entry
    onMissionStarted("mission_started", "{}", nullptr);
    run();
    CHECK(fake::w.wallet == 1150);  // a mission cancels the fight: paid back
    onMissionEnded("mission_ended", "{}", nullptr);
    fake::w.wallet = 50;
    fightNow();
    winNow();
    CHECK(fake::w.wallet == 50 && rung() == 3);  // too poor: no stake and no purse, but the win counts
    tearDown();

    setup(L"title");
    writeInt(L"rung", 5);
    CHECK(!champion());
    fightNow();
    winNow();
    CHECK(champion() && nextFighter().purse == 5000);
    fightNow();
    winNow();
    CHECK(readInt(L"defences", 0) == 1 && nextFighter().purse == 6000);
    CHECK(nextFighter().toughness == 5.5f);
    fightNow();
    fake::w.hp[1] = 1;
    run();
    CHECK(!champion() && rung() == 5 && readInt(L"best", 0) == 1);
    tearDown();

    setup(L"crowd");
    for (int i = 0; i < kCrowdSize; ++i) run();
    const uint64_t spectator = g_crowd[kCrowdSize - 1].a;
    CHECK(spectator != 0);
    fightNow();
    CHECK(fake::w.cheers == kCrowdSize);
    key(VK_NEXT);
    run(kResultMs);
    walkAway();
    run();
    CHECK(!fake::w.gone[spectator]);  // still near enough to see
    fake::w.player = Vector3{kVenue.x + 60.f, kVenue.y, kVenue.z};
    run();
    CHECK(fake::w.gone[spectator]);
    tearDown();

    setup(L"visit");
    writeInt(L"rung", 5);
    fightNow();
    winNow();
    CHECK(champion());
    walkAway();  // not far enough to end the visit
    run();
    CHECK(champion());
    fake::w.player = Vector3{kVenue.x + 60.f, kVenue.y, kVenue.z};
    run();
    CHECK(!champion() && rung() == 1);
    CHECK(readInt(L"titles", 0) == 1 && readInt(L"wins", 0) == 1);
    tearDown();

    setup(L"move");
    writeText(L"x", L"1");  // left by an older version: ignored
    loadVenue();
    CHECK(g_venue.x == kVenue.x);
    const Vector3 spot{kVenue.x + 500.f, kVenue.y, kVenue.z};
    fake::w.player = spot;
    key(VK_HOME);
    CHECK(g_venue.x == kVenue.x);  // only with debug=1
    writeInt(L"debug", 1);
    key(VK_HOME);
    CHECK(g_venue.x == spot.x && fake::w.markerAt.x == spot.x);
    g_venue = kVenue;
    loadVenue();
    CHECK(g_venue.x == spot.x && g_venue.y == spot.y);  // kept for next time
    key(VK_PRIOR);
    CHECK(g_opponent.valid());  // fights happen at the new spot
    fake::w.player = kVenue;
    key(VK_HOME);
    CHECK(g_venue.x == spot.x);  // not during a fight
    tearDown();

    printf(failures ? "FAILED: %d\n" : "PASS\n", failures);
    return failures ? 1 : 0;
}
