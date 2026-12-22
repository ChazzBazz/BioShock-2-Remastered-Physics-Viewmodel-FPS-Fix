// PhysicsAndViewmodelFPSFix.asi for BioShock 2 Remastered / BioShock 2: Legacy Edition (Steam, 32-bit Bioshock2HD.exe):
// hands, weapons, ragdolls and loose objects move at your full frame rate instead of 60 times per second. Needs Ultimate ASI Loader (32-bit).
//
// 1. HANDS. The position, rotation, bob and mouse sway of the first-person hands and weapon are worked out at the end of PlayerController::Tick.
//    The 2010 game does that once per frame, with the real frame time. The Remaster does it in fixed steps of 1/60 second, so the hands only move
//    60 times per second, whatever the frame rate is. The fix: once per frame again, with the real frame time.
//
// 2. PHYSICS (ragdolls, loose objects). Both games move them in fixed steps: 1/30 second in 2010, 1/60 in the Remaster, and nothing is smoothed in
//    between. The fix: every frame gets exactly one physics step, as long as that frame. Below about 50 fps a frame is split into two or more steps,
//    so that no step gets much longer than the game's own. Above 300 fps some frames get no step.
//    Four effects do a fixed amount PER STEP, so more steps would make them stronger: water drag, spin drag, turbulence drag and wake. They are scaled by
//    the length of the step and stay as strong as they are now.
//    PhysicsFPS in the ini can limit this. While the game runs faster than the limit, physics moves in fixed steps of 1/limit second, the way the game
//    itself does it with 60; while it runs slower, every frame gets its own step as above.
//
// 3. POSES. An animated character only gets a new pose if it was drawn in the previous frame, and the game checks that by comparing two clock values
//    to within 0.0001 s. Rounding makes that fail now and then, and then the old pose is kept. Here 0.05 s is good enough.
//
// The code is found by its bytes, not by fixed addresses. If the hands or the physics part does not match, that part does nothing.
// Only in memory; game files are not changed.
//
// Build: build_physicsandviewmodelfpsfix.bat (32-bit, Visual Studio). Setting: PhysicsAndViewmodelFPSFix.ini next to the .asi (can be edited while the game runs).

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef unsigned int u32;

#define PC_ACCUM  0x984      // PlayerController: frame time waiting for the next fixed step
#define PH_ACCUM  0x94       // physics clock: time waiting to be simulated / steps per second / length of a step
#define PH_RATE   0x98
#define PH_STEP   0x9C
#define VT_UPDATE 0x3B0      // PlayerController's "advance the camera animation and place the hands by dt" function

static DWORD g_end = 0;                             // where the game's own code goes on, after its fixed-step loop
static double g_eps = 0.05;                         // read by the game's own code: "drawn in the previous frame" tolerance (0.0001 in the game)
static float *g_drag = 0, *g_turb = 0; static float g_dragBase = 0.0f, g_turbBase = 0.0f, g_spinBase = 0.0f;
static __declspec(align(16)) float g_spin[4];       // read by the game's own code: what is left of the spin after one step in water
static float g_scale = 1.0f;                        // length of this physics step compared with the game's own
static DWORD g_wakeBack = 0;
static volatile LONG g_cap = 0;                     // PhysicsFPS from the ini: 0 = no limit, otherwise 60 to 300 steps per second
static void* g_clock = 0; static float g_left = 0.0f;   // the physics clock, and the time it still had waiting after the previous frame
static float g_avg = 1.0f; static bool g_fast = false;  // average length of a frame, in steps of 1/60 second; do frames come faster than the limit?

static u32 At(u32 obj, u32 off)
{
    if (!obj) return 0;
    __try { return *(const volatile u32*)(size_t)(obj + off); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
typedef void (__fastcall *UpdateFn)(void* self, void* edx, float dt);

// ---------------------------------------------------------------- hands
// runs once per player tick, on the game thread, in place of the game's own fixed-step loop
static void __cdecl OnPlayerTick(BYTE* pc, float dt)
{
    if (dt > 0.1f) dt = 0.1f;                       // the same limit the game uses after a hitch
    if (dt > 0.0f) {
        UpdateFn fn = *(UpdateFn*)(*(BYTE**)pc + VT_UPDATE);
        fn(pc, 0, dt);
    }
    *(float*)(pc + PC_ACCUM) = 0.0f;
}

// At this point of PlayerController::Tick: esi = the PlayerController, [ebx+8] = the frame time, the x87 stack is empty.
static __declspec(naked) void Hook()
{
    __asm {
        push dword ptr [ebx + 8]
        push esi
        call OnPlayerTick
        add  esp, 8
        fldz                                        // the code after the loop throws one x87 value away
        jmp  dword ptr [g_end]
    }
}

// ---------------------------------------------------------------- physics
typedef void (__fastcall *StepFn)(void* self, void* edx, float dt);
static StepFn g_step = 0;

static char g_ini[MAX_PATH];
static void ReadIni()
{
    int n = (int)GetPrivateProfileIntA("Physics", "PhysicsFPS", 0, g_ini);
    g_cap = n <= 0 || n > 300 ? 0 : n < 60 ? 60 : n;       // steps longer than the game's own (60) would make physics less stable
}
// reads the ini when the game starts, and again whenever it was saved, so that it can be edited while the game runs
static DWORD WINAPI WatchIni(LPVOID mod)
{
    GetModuleFileNameA((HMODULE)mod, g_ini, MAX_PATH - 1); g_ini[MAX_PATH - 1] = 0;
    char* s = strrchr(g_ini, '\\'); if (!s || (s - g_ini) + 32 > MAX_PATH) return 0;
    strcpy(s + 1, "PhysicsAndViewmodelFPSFix.ini");
    FILETIME last = { 0, 0 }; bool first = true;
    for (;;) {
        WIN32_FILE_ATTRIBUTE_DATA a; FILETIME t = { 0, 0 };
        if (GetFileAttributesExA(g_ini, GetFileExInfoStandard, &a)) t = a.ftLastWriteTime;
        if (first || t.dwLowDateTime != last.dwLowDateTime || t.dwHighDateTime != last.dwHighDateTime) {
            if (!first) Sleep(200);                 // let the editor finish writing
            ReadIni(); last = t; first = false;
        }
        Sleep(1000);
    }
}

// Takes the place of the world tick's call to "advance the physics". The game has just added this frame's time to PH_ACCUM and set its own rate (60).
static void __fastcall Hook_Step(void* self, void* edx, float dt)
{
    BYTE* ph = (BYTE*)self;
    float accum = *(float*)(ph + PH_ACCUM), rate = *(float*)(ph + PH_RATE), own = *(float*)(ph + PH_STEP);
    float want = accum * rate;                      // waiting time, counted in the game's own steps
    float fresh = self == g_clock ? accum - g_left : accum; if (fresh <= 0.0f || fresh > accum) fresh = accum;      // the length of this frame
    int cap = (int)g_cap; float limit = (float)cap / 60.0f;      // the limit, compared with the game's own 60
    g_avg += (fresh * rate - g_avg) * 0.05f; if (!(g_avg > 0.0f && g_avg < 10.0f)) g_avg = 1.0f;
    g_fast = cap && g_avg * limit < (g_fast ? 0.9f : 0.82f);      // decided on the average, so that a frame rate close to the limit stays smooth
    bool fixed = g_fast && want * limit < 3.0f;     // frames come faster than the limit: not every frame gets a step (after a hitch: as without limit)
    bool plain = cap && cap < 100 && g_avg > 1.2f;      // low limit and below 50 fps: the game's own 60 steps, because splitting frames would cost more
    bool mine = rate > 1.0f && want < 100.0f && !plain && (fixed ? limit > 1.001f : want >= 0.2f);
    float step = own;
    if (mine && fixed) {
        step = own / limit;
        *(float*)(ph + PH_STEP) = step;
        *(float*)(ph + PH_RATE) = rate * limit;
    } else if (mine) {
        int n = (int)ceil((double)want - 0.25); if (n < 1) n = 1;
        step = accum / (float)n; if (n > 1) step *= 0.999999f;      // so that rounding can never drop the last step
        *(float*)(ph + PH_STEP) = step;
        *(float*)(ph + PH_RATE) = 1.0f / step;
    }
    g_scale = mine ? step * rate : 1.0f;
    *g_drag = g_dragBase * g_scale; *g_turb = g_turbBase * g_scale;
    float spin = mine ? (float)pow((double)g_spinBase, (double)g_scale) : g_spinBase;
    g_spin[0] = g_spin[1] = g_spin[2] = g_spin[3] = spin;

    g_step(self, edx, dt);

    g_left = *(float*)(ph + PH_ACCUM); g_clock = self;
    if (mine) { *(float*)(ph + PH_RATE) = rate; *(float*)(ph + PH_STEP) = own; }
}

// Start of the function that lets a body in water drag another one along: [esp+12] = mass of that body; the push is proportional to it.
static __declspec(naked) void Hook_Wake()
{
    __asm {
        fld  dword ptr [esp + 12]
        fmul dword ptr [g_scale]
        fstp dword ptr [esp + 12]
        push ebx                                    // the three instructions replaced by the jump
        mov  ebx, esp
        sub  esp, 8
        jmp  dword ptr [g_wakeBack]
    }
}

static bool Put32(u32 at, u32 v)
{
    DWORD old = 0;
    if (!VirtualProtect((void*)(size_t)at, 4, PAGE_EXECUTE_READWRITE, &old)) return false;
    InterlockedExchange((volatile LONG*)(size_t)at, (LONG)v);
    VirtualProtect((void*)(size_t)at, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)(size_t)at, 4);
    return true;
}
// writes 8 bytes in one step, so the game never runs a half-written jump
static bool PutJump(u32 at, void* to, int replaced)
{
    DWORD old = 0;
    if (!VirtualProtect((void*)(size_t)at, 16, PAGE_EXECUTE_READWRITE, &old)) return false;
    BYTE j[8]; memcpy(j, (const void*)(size_t)at, 8);
    j[0] = 0xE9; *(u32*)(j + 1) = (u32)(size_t)to - (at + 5); for (int i = 5; i < replaced && i < 8; i++) j[i] = 0x90;
    LONGLONG nv; memcpy(&nv, j, 8);
    LONGLONG cur = *(volatile LONGLONG*)(size_t)at;
    InterlockedCompareExchange64((volatile LONGLONG*)(size_t)at, nv, cur);
    VirtualProtect((void*)(size_t)at, 16, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)(size_t)at, 16);
    return true;
}

// the pattern must match exactly `expect` places; returns number `which` of them
static u32 FindPattern(u32 start, u32 size, const char* pat, int which = 0, int expect = 1)
{
    BYTE v[200]; bool any[200]; int n = 0;
    for (const char* p = pat; *p && n < 200; ) {
        if (*p == ' ') { p++; continue; }
        any[n] = (*p == '?'); v[n] = any[n] ? 0 : (BYTE)strtoul(p, 0, 16); n++; p += 2;
    }
    u32 hit = 0; int hits = 0;
    __try {
        const BYTE* t = (const BYTE*)(size_t)start;
        for (u32 i = 0; i + n <= size; i++) {
            if (t[i] != v[0]) continue;
            int k = 1; while (k < n && (any[k] || t[i + k] == v[k])) k++;
            if (k == n) { if (hits == which) hit = start + i; hits++; }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { hits = -1; }
    return hits == expect ? hit : 0;
}

static DWORD WINAPI Worker(LPVOID)
{
    Sleep(1500);
    u32 base = (u32)(size_t)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(size_t)(base + ((IMAGE_DOS_HEADER*)(size_t)base)->e_lfanew);
    u32 t = base + nt->OptionalHeader.BaseOfCode, sz = nt->OptionalHeader.SizeOfCode & ~0xFFFu;
    // the whole fixed-step loop, up to and including the start of the code after it
    u32 at = FindPattern(t, sz, "F3 0F 10 43 08 0F 57 D2 D9 86 84 09 00 00 F3 0F 10 D0 F3 0F 10 05 ?? ?? ?? ?? 0F 57 C9 F3 0F 10 C8 F3 0F 5D D1 0F 29 55 E0 D8 45 E0 D9 5D F8 D9 45 F8 D9 96 84 09 00 00 D9 45 FC D9 C0 DD 55 E8 D9 CA DF F2 DD D9 72 30 8B 06 51 8B CE D9 1C 24 FF 90 B0 03 00 00 D9 86 84 09 00 00 DD 45 E8 DC E9 D9 C9 D9 5D F8 D9 45 F8 D9 96 84 09 00 00 DF F1 DD D8 D9 45 FC 73 D0 83 3D ?? ?? ?? ?? 00 DD D8 0F 84 CC 00 00 00 83");
    if (at) {
        g_end  = at + 0x78;                         // after the loop
        PutJump(at, (void*)Hook, 8);
    }

    // physics: first find everything, then change it, so that it is all or nothing
    u32 call = FindPattern(t, sz, "D9 43 0C 8B 8F 88 42 00 00 D9 1C 24 E8");
    u32 turb = FindPattern(t, sz, "D9 05 ?? ?? ?? ?? D9 E0 D8 4B 0C DC 4D F8 D9 5D FC D9 45 FC E8", 0, 2);
    u32 drag = FindPattern(t, sz, "D9 05 ?? ?? ?? ?? D9 E0 D8 4B 0C DC 4D F8 D9 5D FC D9 45 FC E8", 1, 2);
    u32 spn1 = FindPattern(t, sz, "0F 28 05 ?? ?? ?? ?? 8D 45 E0 0F 59 C1 50 0F 29 45 E0 E8");
    u32 spn2 = FindPattern(t, sz, "0F 28 05 ?? ?? ?? ?? 8D 45 E0 0F 59 C1 8B CF 50 0F 29 45 E0 E8");
    u32 wake = FindPattern(t, sz, "53 8B DC 83 EC 08 83 E4 F0 83 C4 04 55 8B 6B 04 89 6C 24 04 8B EC 83 EC 7C 8B 43 08 0F 28 3D ?? ?? ?? ?? 56 0F 10 28 0F 28 CD 0F 59 CD");
    u32 c1 = FindPattern(t, sz, "D9 5D F4 D9 45 F4 DD 05 ?? ?? ?? ?? DF F1 DD D8 0F 86 C9 00 00 00 D9 86 40 01 00 00");
    u32 c2 = FindPattern(t, sz, "D8 A6 40 01 00 00 D9 5D 08 D9 45 08 D9 E1 D9 5D 08 D9 45 08 DD 05 ?? ?? ?? ?? DF F1 DD D8 0F 87");
    bool ok = call && drag && turb && spn1 && spn2 && wake && c1 && c2;
    if (ok) {
        g_dragBase = *(float*)(size_t)At(drag, 2); g_turbBase = *(float*)(size_t)At(turb, 2); g_spinBase = *(float*)(size_t)At(spn1, 3);
        ok = At(drag, 2) != At(turb, 2) && g_dragBase > 0.0001f && g_dragBase < 1.0f && g_turbBase > 0.0001f && g_turbBase < 1.0f && g_spinBase > 0.1f && g_spinBase < 1.0f && At(spn1, 3) == At(spn2, 3);
    }
    if (ok) {
        g_spin[0] = g_spin[1] = g_spin[2] = g_spin[3] = g_spinBase;
        g_step = (StepFn)(size_t)(call + 17 + At(call, 13)); g_wakeBack = wake + 6;
        g_turb = (float*)(size_t)At(turb, 2); g_drag = (float*)(size_t)At(drag, 2);
        (void)(Put32(spn1 + 3, (u32)(size_t)g_spin) && Put32(spn2 + 3, (u32)(size_t)g_spin) && PutJump(wake, (void*)Hook_Wake, 6)
          && Put32(c1 + 8, (u32)(size_t)&g_eps) && Put32(c2 + 22, (u32)(size_t)&g_eps)
          && Put32(call + 13, (u32)(size_t)Hook_Step - (call + 17)));
    }
    return 0;
}

BOOL APIENTRY DllMain(HMODULE mod, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(mod);
        CreateThread(NULL, 0, Worker, NULL, 0, NULL);
        CreateThread(NULL, 0, WatchIni, (LPVOID)mod, 0, NULL);
    }
    return TRUE;
}
