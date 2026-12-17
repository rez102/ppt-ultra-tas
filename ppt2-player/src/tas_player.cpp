#include <windows.h>
#include <xinput.h>
#include <array>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include "movie.h"

namespace {

uintptr_t g_base = 0;
FILE* g_log = nullptr;
wchar_t g_movie_path[MAX_PATH];

constexpr size_t kLines = 1 << 16;
char (*g_lines)[192] = nullptr;
std::atomic<size_t> g_head{0};
std::atomic<size_t> g_ready[kLines];

void logf(const char* fmt, ...) {
    size_t i = g_head.fetch_add(1);
    if (i >= kLines) return;
    va_list ap; va_start(ap, fmt);
    vsnprintf(g_lines[i], 192, fmt, ap);
    va_end(ap);
    g_ready[i].store(1, std::memory_order_release);
}

DWORD WINAPI writer(void*) {
    size_t done = 0;
    for (;;) {
        Sleep(100);
        while (done < kLines && g_ready[done].load(std::memory_order_acquire)) {
            fprintf(g_log, "%s\n", g_lines[done]);
            ++done;
        }
        fflush(g_log);
    }
}

template <class T> bool rd(uintptr_t a, T& out) {
    SIZE_T n = 0;
    return a && ReadProcessMemory(GetCurrentProcess(), (void*)a, &out, sizeof(T), &n) && n == sizeof(T);
}
template <class T = uintptr_t> T get(uintptr_t a) { T v{}; rd(a, v); return v; }
template <class T> bool put(uintptr_t a, const T& v) {
    SIZE_T n = 0;
    return WriteProcessMemory(GetCurrentProcess(), (void*)a, &v, sizeof(T), &n) && n == sizeof(T) && get<T>(a) == v;
}

struct U { uintptr_t match{}, player{}, field{}; bool operator==(const U&) const = default; };
bool locate(U& u) {
    uintptr_t m = get(g_base + 0x1d9edf8);
    if (!m || get(m) != g_base + 0x7d3e48 || get<uint32_t>(m + 0x204) != 14) return false;
    uintptr_t p = get(m + 0x210);
    if (!p || get(p) != g_base + 0x7f0398) return false;
    uintptr_t f = get(p + 0x88);
    if (!f || get(f) != g_base + 0x7ee6c0) return false;
    u = {m, p, f};
    return true;
}
uint32_t clockOf(const U& u) { return get<uint32_t>(u.player + 0x6c); }
uint32_t cursorOf(const U& u) { return get<uint32_t>(u.field + 0x1ce0); }
BagPair bagsOf(const U& u) { return get<BagPair>(u.field + 0x1afc); }
unsigned countCells(const U& u) {
    auto board = get(u.field + 0x1cb8);
    auto columns = get<std::array<uintptr_t, 10>>(get(board + 0x18));
    unsigned n = 0;
    for (auto col : columns)
        for (auto c : get<std::array<uint32_t, 40>>(col)) n += (c & 255) != 255;
    return n;
}

enum class St { Idle, Armed, Playing, Failed, Done };
St g_st = St::Idle;
U g_u{};
Movie g_movie;
BagPair g_pair{};
uint32_t g_seed = 0, g_tick = 0, g_cursor = 5, g_cells = 0, g_locks = 0, g_drops = 0;
bool g_dropHeld = false;
volatile bool g_noPlay = false;

void fail(const char* why) {
    logf("ERROR clock=%u: %s -- pad neutral from now on", g_tick, why);
    g_st = St::Failed;
}

bool loadMovie() {
    std::ifstream in(g_movie_path);
    if (!in.good()) { logf("no movie file"); return false; }
    try {
        g_movie = parse(in);
    } catch (const std::exception& e) { logf("movie parse error: %s", e.what()); return false; }
    g_seed = g_movie.seed;
    g_pair = generateSolo(g_seed);
    logf("replay seed=0x%08X frames=%zu pieces=%s", g_movie.seed, g_movie.frames.size(), names(g_pair).c_str());
    return true;
}

bool prepareQueue(const U& u) {
    if (clockOf(u) != 0 || cursorOf(u) != 5) return false;
    auto next = get(u.player + 0x98);
    if (!next) return false;
    auto old = bagsOf(u);
    auto items = get<std::array<uint64_t, 5>>(next + 0x168);
    if (!isBag(old)) return false;
    for (int i = 0; i < 5; i++) {
        if ((items[i] & 255) != old[i]) return false;
        items[i] = (items[i] & ~uint64_t(255)) | g_pair[i];
    }
    if (!put(u.field + 0x1afc, g_pair) || !put(next + 0x168, items) || !put(u.player + 0x60, g_seed)) {
        fail("queue write failed");
        return false;
    }
    return true;
}

WORD toPad(uint8_t m) {
    WORD b = 0;
    if (m & 0x01) b |= XINPUT_GAMEPAD_DPAD_LEFT;
    if (m & 0x02) b |= XINPUT_GAMEPAD_DPAD_RIGHT;
    if (m & 0x04) b |= XINPUT_GAMEPAD_DPAD_UP;
    if (m & 0x08) b |= XINPUT_GAMEPAD_DPAD_DOWN;
    if (m & 0x10) b |= XINPUT_GAMEPAD_A;
    if (m & 0x20) b |= XINPUT_GAMEPAD_B;
    if (m & 0x40) b |= XINPUT_GAMEPAD_LEFT_SHOULDER;
    return b;
}

uint8_t step() {
    if (g_noPlay) return 0;
    U u{};
    bool live = locate(u);
    if (!live) {
        if (g_st == St::Playing) fail("Ultra ended during playback");
        if (g_st != St::Idle) logf("Ultra closed; waiting for the next one");
        g_st = St::Idle;
        return 0;
    }
    uint32_t now = clockOf(u);
    switch (g_st) {
    case St::Idle:
        if (now != 0) return 0;
        if (!loadMovie()) { g_st = St::Failed; return 0; }
        g_u = u; g_tick = 0; g_cursor = 5; g_cells = 0; g_locks = 0; g_drops = 0; g_dropHeld = false;
        g_st = St::Armed;
        logf("Ultra found at clock 0, cursor=%u", cursorOf(u));
        [[fallthrough]];
    case St::Armed:
        if (!(u == g_u)) { fail("Ultra changed"); return 0; }
        if (now != 0) { fail("clock left 0 before the queue could be set"); return 0; }
        if (!prepareQueue(u)) return 0;
        logf("queue set: %s seed=0x%08X", names(g_pair).c_str(), g_seed);
        g_st = St::Playing;
        break;
    case St::Playing: break;
    default: return 0;
    }
    if (!(u == g_u)) { fail("Ultra changed"); return 0; }
    if (now != g_tick) {
        if (now != g_tick + 1) { fail("clock skipped"); return 0; }
        g_tick = now;
        uint32_t c = cursorOf(u);
        if (c != g_cursor) {
            if (c < g_cursor) slide(g_pair, g_seed);
            if (c != (g_cursor + 1) % 7) { fail("skipped a piece"); return 0; }
            g_cursor = c;
        }
        if (bagsOf(u) != g_pair || get<uint32_t>(u.player + 0x60) != g_seed) { fail("bag or RNG differs from the movie"); return 0; }
        unsigned cells = countCells(u);
        if ((cells + 400 - g_cells) % 10 == 4) ++g_locks;
        if (cells != g_cells || c != g_cursor || (g_tick <= g_movie.frames.size() && g_tick && g_movie.frames[g_tick - 1]))
            logf("clock=%u applied=%02X cursor=%u cells=%u locks=%u", g_tick,
                 g_tick && g_tick <= g_movie.frames.size() ? g_movie.frames[g_tick - 1] : 0, c, cells, g_locks);
        g_cells = cells;
        if (g_tick == g_movie.frames.size() + 4) {
            logf("DONE frames=%zu hard_drops=%u locks_observed=%u cells=%u %s", g_movie.frames.size(), g_drops,
                 g_locks, cells, g_locks >= g_drops ? "OK" : "MISMATCH");
            g_st = St::Done;
            return 0;
        }
    }
    if (now >= g_movie.frames.size()) return 0;
    uint8_t m = g_movie.frames[now];
    return m;
}

using XInputGetState_t = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
XInputGetState_t o_xinput = nullptr;
DWORD g_packet = 1;
uint32_t g_lastDropClock = UINT32_MAX;

DWORD WINAPI h_xinput(DWORD idx, XINPUT_STATE* s) {
    DWORD r = o_xinput(idx, s);
    if (idx != 0 || !s) return r;
    uint8_t m = step();
    if (g_st == St::Playing) {
        uint32_t now = g_tick;
        bool d = (m & 4) != 0;
        if (d && !g_dropHeld && g_lastDropClock != now) { ++g_drops; g_lastDropClock = now; }
        g_dropHeld = d;
    }
    WORD buttons = toPad(m);
    static WORD last = 0xffff;
    if (buttons != last) ++g_packet;
    last = buttons;
    ZeroMemory(s, sizeof *s);
    s->dwPacketNumber = g_packet;
    s->Gamepad.wButtons = buttons;
    return ERROR_SUCCESS;
}

bool patch_ptr(void** slot, void* hook, void** orig) {
    DWORD old;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) return false;
    *orig = *slot;
    InterlockedExchangePointer(slot, hook);
    VirtualProtect(slot, sizeof(void*), old, &old);
    return true;
}

int hook_iat(const char* dll, const char* func, void* hook, void** orig) {
    auto base = (BYTE*)g_base;
    auto nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    int n = 0;
    for (auto imp = (IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress); imp->Name; ++imp) {
        if (_stricmp((char*)(base + imp->Name), dll) != 0) continue;
        auto names_ = (IMAGE_THUNK_DATA*)(base + (imp->OriginalFirstThunk ? imp->OriginalFirstThunk : imp->FirstThunk));
        auto slots = (IMAGE_THUNK_DATA*)(base + imp->FirstThunk);
        for (; names_->u1.AddressOfData; ++names_, ++slots) {
            if (IMAGE_SNAP_BY_ORDINAL(names_->u1.Ordinal)) continue;
            if (strcmp((char*)((IMAGE_IMPORT_BY_NAME*)(base + names_->u1.AddressOfData))->Name, func) != 0) continue;
            void* prev = nullptr;
            if (patch_ptr((void**)&slots->u1.Function, hook, &prev)) { if (!*orig) *orig = prev; ++n; }
        }
    }
    return n;
}

using SteamAPICall_t = uint64_t;
bool firstTime(const char* name) {
    static char seen[64][64];
    static int n = 0;
    if (!name) name = "(null)";
    for (int i = 0; i < n; i++) if (!strncmp(seen[i], name, 63)) return false;
    if (n < 64) { strncpy(seen[n], name, 63); seen[n][63] = 0; ++n; }
    return true;
}
SteamAPICall_t __fastcall h_findOrCreate(void*, const char* name, int sort, int display) {
    if (firstTime(name)) logf("BLOCKED FindOrCreateLeaderboard name=%s sort=%d display=%d (further calls not logged)", name ? name : "(null)", sort, display);
    return 0;
}
SteamAPICall_t __fastcall h_find(void*, const char* name) {
    if (firstTime(name)) logf("BLOCKED FindLeaderboard name=%s (further calls not logged)", name ? name : "(null)");
    return 0;
}
SteamAPICall_t __fastcall h_upload(void*, uint64_t board, int method, int score, const int* details, int count) {
    logf("BLOCKED UploadLeaderboardScore board=%llu method=%d score=%d details=%d",
         (unsigned long long)board, method, score, count);
    return 0;
}

bool block_leaderboards() {
    HMODULE steam = GetModuleHandleW(L"steam_api64.dll");
    if (!steam) { logf("steam_api64.dll not loaded"); return false; }
    using GetUser_t = int(__cdecl*)();
    using Find_t = void*(__cdecl*)(int, const char*);
    auto getUser = (GetUser_t)(void*)GetProcAddress(steam, "SteamAPI_GetHSteamUser");
    auto findIf = (Find_t)(void*)GetProcAddress(steam, "SteamInternal_FindOrCreateUserInterface");
    if (!getUser || !findIf) { logf("steam exports missing"); return false; }
    void* stats = findIf(getUser(), "STEAMUSERSTATS_INTERFACE_VERSION012");
    if (!stats) { logf("ISteamUserStats012 unavailable"); return false; }
    void** vt = *(void***)stats;
    void* dummy = nullptr;
    bool ok = patch_ptr(&vt[22], (void*)h_findOrCreate, &dummy) &&
              patch_ptr(&vt[23], (void*)h_find, &dummy) &&
              patch_ptr(&vt[31], (void*)h_upload, &dummy);
    logf("leaderboard block %s (stats=%p vtable=%p)", ok ? "ON" : "FAILED", stats, (void*)vt);
    return ok;
}

DWORD WINAPI init(void*) {
    g_base = (uintptr_t)GetModuleHandleW(nullptr);
    g_lines = (char(*)[192])VirtualAlloc(nullptr, kLines * 192, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    wchar_t path[MAX_PATH]; GetTempPathW(MAX_PATH, path);
    wcscpy_s(g_movie_path, path); wcscat_s(g_movie_path, L"ppt2_tas_movie.tas");
    wcscat_s(path, L"ppt2_tas_player.log");
    g_log = _wfopen(path, L"w");
    if (!g_lines || !g_log) return 1;
    CreateThread(nullptr, 0, writer, nullptr, 0, nullptr);
    logf("tas_player loaded pid=%lu", GetCurrentProcessId());
    if (!block_leaderboards()) {
        logf("ERROR leaderboard block failed -- TAS playback disabled");
        g_st = St::Failed;
        g_noPlay = true;
    }
    logf("iat XInputGetState %d", hook_iat("XINPUT9_1_0.dll", "XInputGetState", (void*)h_xinput, (void**)&o_xinput));
    logf("ready: start a new offline 1P Ultra");
    return 0;
}

}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        HMODULE self; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCWSTR)&DllMain, &self);
        CreateThread(nullptr, 0, init, nullptr, 0, nullptr);
    }
    return TRUE;
}
