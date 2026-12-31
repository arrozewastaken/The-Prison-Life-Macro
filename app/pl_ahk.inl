// Prison Life fork: the two AutoHotkey scripts as sidebar boxes (GPL v3).
#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#include <commdlg.h>
#endif
#include <filesystem>
std::string PlUtf8(const std::filesystem::path& p) { const auto u = p.u8string(); return std::string(u.begin(), u.end()); }
std::wstring PlWide(const std::string& s) { return std::filesystem::u8path(s).wstring(); }
int g_plScript = -1;               // 0 = Pressure Jump, 1 = AutoSR
struct PlScript {
    const char* title; const char* desc; const wchar_t* file; char key[32];
    bool enabled; bool dirty; void* job; std::string error;
};
PlScript g_pl[9] = {
    {"Pressure Jump v3", "Crouch under a part, then press the keybind to stand, jump, and spin out.", L"PressureJump", "q", false, false, nullptr, ""},
    {"Auto Shoot", "Hold a key to cycle slots and fire.", L"AutoSR", "LButton", false, false, nullptr, ""},
    {"Wall Clip", "Walk against a wall and press the keybind to glitch.", L"WallClip", "F3", false, false, nullptr, ""},
    {"Smart Sprint", "Press your sprint key to sprint, again or C to stop. Auto Shoot's ON key starts it too.", L"SmartSprint", "LShift", false, false, nullptr, ""},
    {"Shuffle Reload", "Press the keybind to switch through your slots and reload each one.", L"ShuffleReload", "F2", false, false, nullptr, ""},
    {"Quick Reset", "Press the keybind to reset your character (Esc, R, Enter).", L"QuickReset", "F4", false, false, nullptr, ""},
    {"Aim Assist", "Floats toward Visual Assist boxes while the Auto Shoot key is held.", L"AimAssist", "", false, false, nullptr, ""},
    {"Player Highlight", "Highlight players using an AI tool", L"VisualAssist", "", false, false, nullptr, ""},
    {"Intelligent Crouch (PVP)", "Automatically crouch, uncrouch and weave through players for you.", L"IntelligentCrouch", "", false, false, nullptr, ""}};
int g_icHold = 1500, g_icJumps = 3, g_icWindow = 1500, g_icCrouch = 150;
bool g_icReequip = true;
bool g_slotOwn[10] = {};
int g_slotTap[10] = {}, g_slotHold[10] = {}, g_slotWait[10] = {};
// Intelligent crouch builds on three other tools.
bool PlCrouchReady() { return section_toggles[13] && g_pl[3].enabled && g_pl[1].enabled; }
int g_vaTurn = 8, g_vaSense = 50, g_vaMin = 15, g_vaPersist = 1, g_vaThick = 2, g_vaDetail = 22, g_vaTop = 8, g_vaBottom = 8, g_vaSides = 0;
bool g_vaSelf = false, g_vaPercent = true, g_vaMoving = false, g_vaPauseKeys = true, g_vaWarp = true;
int g_vaGroup = 22, g_vaConf = 85;
void* g_vaProcess = nullptr;     // to notice if the helper closes by itself
void* g_pjProcess = nullptr;
bool g_pjStopping = false;
int g_aimWindow = 20, g_aimBox = 15, g_aimShake = 10, g_aimStraight = 85, g_aimPush = 20;
int g_aimPushMin = 5, g_aimPushEvery = 90, g_aimReversals = 2, g_aimPull = 20, g_aimMaxPull = 8;
int g_aimFloatSpeed = 20, g_aimTrackStrength = 100;
bool g_aimStillOnly = true;
int g_resetDelay = 121;
bool g_pjFreeze = true;          // Pressure Jump freezes right after the jump
int g_pjFreezeMs = 100;
bool g_shootRepeat = false;                      // play the gun sound on a fixed interval
int g_shootInterval = 81;
bool g_shootChat = true, g_sprintChat = true, g_reloadChat = true;    // Intelligent Chat
bool g_shootSound = true, g_reloadSound = true;
int g_shootVolume = 50, g_reloadVolume = 50;
std::string g_shootSoundName = "M9", g_reloadSoundName = "Standard";
int g_reloadDelay = 30;
int g_clipFreeze = 750;
bool g_plFreeze = false, g_plShift = true;
float g_plCS = 1.20f;
char g_plOn[32] = "[", g_plOff[32] = "]";
int g_plD = 0, g_plHold = 10, g_plGap = 0, g_plSlots = 2;

#if defined(_WIN32)
std::wstring PlDir() {
    wchar_t p[MAX_PATH]{}; GetModuleFileNameW(nullptr, p, MAX_PATH);
    std::wstring s(p); return s.substr(0, s.find_last_of(L"\\/") + 1) + L"ahk\\";
}
bool PlExists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
std::wstring PlAhk() {
    wchar_t b[MAX_PATH]{};
    for (const wchar_t* v : {L"ProgramW6432", L"ProgramFiles", L"LOCALAPPDATA"}) {
        if (!GetEnvironmentVariableW(v, b, MAX_PATH)) continue;
        std::wstring p = std::wstring(b) + (wcscmp(v, L"LOCALAPPDATA") ? L"" : L"\\Programs") + L"\\AutoHotkey\\v2\\AutoHotkey64.exe";
        if (PlExists(p)) return p;
    }
    return L"";
}
void PlStop(PlScript& s) {
    if (!s.job) return;
    if (&s == &g_pl[0]) {
        const bool firstStop = !g_pjStopping;
        if (firstStop) {
            const std::wstring ini = PlDir() + L"PressureJump.ini";
            if (!WritePrivateProfileStringW(L"Settings", L"Stop", L"1", ini.c_str())) {
                s.error = "Could not safely stop Pressure Jump.";
                return;
            }
            g_pjStopping = true;
        }
        if (!g_pjProcess) {
            s.error = "Could not safely stop Pressure Jump.";
            return;
        }
        const DWORD wait = WaitForSingleObject(static_cast<HANDLE>(g_pjProcess), firstStop ? 5000 : 0);
        if (wait != WAIT_OBJECT_0) {
            s.error = wait == WAIT_TIMEOUT
                ? "Pressure Jump is still finishing; it was not force-stopped to avoid leaving Roblox suspended."
                : "Could not safely stop Pressure Jump (Windows error " + std::to_string(GetLastError()) + ").";
            return;
        }
        CloseHandle(static_cast<HANDLE>(g_pjProcess));
        g_pjProcess = nullptr;
        g_pjStopping = false;
        s.error.clear();
    }
    TerminateJobObject(s.job, 0); CloseHandle(s.job); s.job = nullptr;
    if (&s == &g_pl[7] && g_vaProcess) { CloseHandle(g_vaProcess); g_vaProcess = nullptr; }
    if (&s == &g_pl[3] && (GetAsyncKeyState(VK_LSHIFT) & 0x8000)) keybd_event(VK_LSHIFT, 0x2A, KEYEVENTF_KEYUP, 0);
    if (&s == &g_pl[2] && (GetAsyncKeyState(VK_MBUTTON) & 0x8000)) mouse_event(MOUSEEVENTF_MIDDLEUP, 0, 0, 0, 0);
}
// Runs one .ahk file in a job; Pressure Jump gets a chance to finish its resume path on shutdown.
bool PlLaunch(const std::wstring& script, const std::wstring& dir, void*& job, void** process, std::string& error, bool killOnClose = true) {
    const bool exe = script.size() > 4 && script.substr(script.size() - 4) == L".exe";
    const std::wstring ahk = exe ? L"" : PlAhk();
    if ((!exe && ahk.empty()) || !PlExists(script)) { error = "Need AutoHotkey v2 installed and the ahk folder next to the app."; return false; }
    std::wstring cmd = exe ? L"\"" + script + L"\"" : L"\"" + ahk + L"\" \"" + script + L"\"";
    STARTUPINFOW si{}; si.cb = sizeof(si); PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, dir.c_str(), &si, &pi)) {
        error = "Could not start the script."; return false;
    }
    job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
    // Pressure Jump exits after its freeze/resume path rather than being killed with the app.
    info.BasicLimitInformation.LimitFlags = killOnClose ? JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE : 0;
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof(info));
    AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread); CloseHandle(pi.hThread);
    if (process) *process = pi.hProcess; else CloseHandle(pi.hProcess);
    error.clear(); return true;
}
// The chat key from the app's settings, as an AutoHotkey key name.
std::string PlChatKey() {
    char b[8];
    std::snprintf(b, sizeof(b), "vk%02X", static_cast<unsigned>((chatoverride ? 0xBF : vk_chatkey) & 0xFF));
    return b;
}
bool PlStart(PlScript& s) {
    const std::wstring dir = PlDir(), ini = dir + s.file + L".ini";
    auto put = [&](const wchar_t* k, const std::string& v) {
        WritePrivateProfileStringW(L"Settings", k, std::wstring(v.begin(), v.end()).c_str(), ini.c_str());
    };
    put(L"Key", s.key);
    put(L"Parent", std::to_string(GetCurrentProcessId())); // script exits when TPM does
    if (&s == &g_pl[0]) {
        g_pjStopping = false;
        put(L"Stop", "0");
        put(L"CS", std::to_string(g_plCS));
        put(L"Freeze", std::to_string(g_pjFreeze ? g_pjFreezeMs : 0));
    } else if (&s == &g_pl[1]) {
        put(L"On", g_plOn); put(L"Off", g_plOff);
        put(L"D", std::to_string(g_plD)); put(L"Hold", std::to_string(g_plHold)); put(L"Gap", std::to_string(g_plGap));
        put(L"Slots", std::to_string(g_plSlots)); put(L"Shift", g_plShift ? "1" : "0");
        WritePrivateProfileStringW(L"Settings", L"Sound", g_shootSound ? PlWide(g_shootSoundName).c_str() : L"", ini.c_str());
        put(L"Volume", std::to_string(g_shootVolume));
        put(L"Interval", std::to_string(g_shootRepeat ? g_shootInterval : 0));
        put(L"Chat", g_shootChat ? PlChatKey() : "");
        for (int n = 1; n <= 9; ++n) {
            auto slot = [&](const wchar_t* what, int v) { // no key = use the default
                const std::wstring k = L"S" + std::to_wstring(n) + what, t = std::to_wstring(v);
                WritePrivateProfileStringW(L"Settings", k.c_str(), g_slotOwn[n] ? t.c_str() : nullptr, ini.c_str());
            };
            slot(L"D", g_slotTap[n]); slot(L"Hold", g_slotHold[n]); slot(L"Wait", g_slotWait[n]);
        }
    } else if (&s == &g_pl[8]) {
        put(L"HoldMs", std::to_string(g_icHold)); put(L"Jumps", std::to_string(g_icJumps));
        put(L"WindowMs", std::to_string(g_icWindow)); put(L"CrouchMs", std::to_string(g_icCrouch));
        put(L"Reequip", g_icReequip ? "1" : "0");
        put(L"Sprint", g_pl[3].key); put(L"Chat", g_sprintChat ? PlChatKey() : "");
    } else if (&s == &g_pl[3]) {
        put(L"On", g_pl[1].enabled ? g_plOn : ""); put(L"Shoot", g_pl[1].enabled ? g_pl[1].key : "");
        put(L"Chat", g_sprintChat ? PlChatKey() : "");
    } else if (&s == &g_pl[4]) {
        put(L"Slots", std::to_string(g_plSlots)); put(L"Delay", std::to_string(g_reloadDelay));
        WritePrivateProfileStringW(L"Settings", L"Sound", g_reloadSound ? PlWide(g_reloadSoundName).c_str() : L"", ini.c_str());
        put(L"Volume", std::to_string(g_reloadVolume));
        put(L"Chat", g_reloadChat ? PlChatKey() : "");
    } else if (&s == &g_pl[5]) {
        put(L"Delay", std::to_string(g_resetDelay));
    } else if (&s == &g_pl[6]) {
        put(L"Key", g_pl[1].key); // always follows the Auto Shoot key
        put(L"Window", std::to_string(g_aimWindow)); put(L"BoxSize", std::to_string(g_aimBox));
        put(L"ShakePct", std::to_string(g_aimShake)); put(L"StraightMin", std::to_string(g_aimStraight));
        put(L"PushPct", std::to_string(g_aimPush)); put(L"PushMin", std::to_string(g_aimPushMin));
        put(L"PushEvery", std::to_string(g_aimPushEvery)); put(L"Reversals", std::to_string(g_aimReversals));
        put(L"Pull", std::to_string(g_aimPull)); put(L"MaxPull", std::to_string(g_aimMaxPull));
        put(L"FloatSpeed", std::to_string(g_aimFloatSpeed));
        put(L"TrackingStrength", std::to_string(g_aimTrackStrength));
        put(L"OnlyWhenStill", g_aimStillOnly ? "1" : "0");
        put(L"Chat", g_shootChat ? PlChatKey() : "");
    } else if (&s == &g_pl[7]) {
        put(L"Sensitivity", std::to_string(g_vaSense)); put(L"MinSize", std::to_string(g_vaMin));
        put(L"Persist", std::to_string(g_vaPersist)); put(L"Thickness", std::to_string(g_vaThick));
        put(L"Detail", std::to_string(g_vaDetail)); put(L"Top", std::to_string(g_vaTop));
        put(L"Bottom", std::to_string(g_vaBottom)); put(L"Sides", std::to_string(g_vaSides));
        put(L"IgnoreSelf", g_vaSelf ? "1" : "0"); put(L"TurnLimit", std::to_string(g_vaTurn));
        put(L"Group", std::to_string(g_vaGroup)); put(L"Confidence", std::to_string(g_vaConf)); put(L"Percent", g_vaPercent ? "1" : "0"); put(L"FindMoving", g_vaMoving ? "1" : "0");
        put(L"PauseKeys", g_vaPauseKeys ? "1" : "0");
        put(L"FrameWarp", g_vaWarp ? "1" : "0");
        return PlLaunch(dir + L"VisualAssist.exe", dir, s.job, &g_vaProcess, s.error);
    } else if (&s == &g_pl[2]) put(L"Freeze", std::to_string(g_clipFreeze));
    void** process = &s == &g_pl[0] ? &g_pjProcess : nullptr;
    return PlLaunch(dir + s.file + L".ahk", dir, s.job, process, s.error, &s != &g_pl[0]);
}
#else
void PlStop(PlScript&) {}
bool PlStart(PlScript& s) { s.error = "Windows only."; return false; }
#endif

char* g_plBinding = nullptr; bool g_plArmed = false, g_plLoaded = false;

std::string PlKeyLabel(const char* k) {
    const std::string s = k;
    if (s == "LButton") return "LMB";
    if (s == "RButton") return "RMB";
    if (s == "MButton") return "Middle Mouse";
#if defined(_WIN32)
    if (s.rfind("vk", 0) == 0) {
        const UINT vk = std::strtoul(k + 2, nullptr, 16);
        char name[32]{};
        if (GetKeyNameTextA(static_cast<LONG>(MapVirtualKeyA(vk, MAPVK_VK_TO_VSC) << 16), name, sizeof(name))) return name;
    }
#endif
    return s;
}

int PlVk(const char* k) {
    const std::string s = k;
    if (s == "LShift") return 0xA0;
    if (s == "LButton") return 1;
    if (s == "RButton") return 2;
    if (s == "MButton") return 4;
    if (s == "XButton1") return 5;
    if (s == "XButton2") return 6;
    if (s == "[") return 0xDB;
    if (s == "]") return 0xDD;
    return s.rfind("vk", 0) == 0 ? static_cast<int>(std::strtoul(k + 2, nullptr, 16)) : 0;
}

// Checkbox, sound list and volume for a script that plays a sound.
bool PlSoundControls(const char* label, const wchar_t* folder, bool& on, std::string& name, int& volume) {
    bool c = ImGui::Checkbox(label, &on);
    ImGui::BeginDisabled(!on);
    if (ImGui::BeginCombo("Sound", name.c_str())) {
#if defined(_WIN32)
        // Any 16-bit .wav dropped into the folder shows up here.
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(PlDir() + L"sounds\\" + folder, ec)) {
            if (_wcsicmp(e.path().extension().c_str(), L".wav")) continue;
            const std::string item = PlUtf8(e.path().stem());
            if (ImGui::Selectable(item.c_str(), item == name)) { name = item; c = true; }
        }
#else
        (void)folder;
#endif
        ImGui::EndCombo();
    }
#if defined(_WIN32)
    if (ImGui::Button("Import sound...")) {
        wchar_t file[1024]{};
        OPENFILENAMEW o{};
        o.lStructSize = sizeof(o);
        o.lpstrFilter = L"16-bit WAV sounds (*.wav)\0*.wav\0";
        o.lpstrFile = file; o.nMaxFile = 1024;
        o.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
        if (GetOpenFileNameW(&o)) {
            const std::filesystem::path from(file);
            const std::wstring to = PlDir() + L"sounds\\" + folder + L"\\" + from.stem().wstring() + L".wav";
            // Picking a file that is already in the folder just selects it.
            if (CopyFileW(file, to.c_str(), FALSE) || PlExists(to)) { name = PlUtf8(from.stem()); c = true; }
        }
    }
#endif
    c |= ImGui::SliderInt("Volume", &volume, 0, 100, "%d%%");
    ImGui::EndDisabled();
    return c;
}

// Click the button, release everything, then the next key or mouse button is bound.
bool PlBindKey(const char* label, char* target) {
    bool changed = false;
    ImGui::PushID(label);
    ImGui::TextUnformatted(label);
    ImGui::SameLine();
    if (ImGui::Button(g_plBinding == target ? "Press a key... (Esc cancels)" : "Click to Bind Key")) {
        g_plBinding = target; g_plArmed = false;
    }
    ImGui::SameLine();
    ImGui::TextUnformatted(PlKeyLabel(target).c_str());
    ImGui::PopID();
#if defined(_WIN32)
    if (g_plBinding != target) return false;
    int down = 0;
    for (int vk = 1; vk < 255 && !down; ++vk)
        if (!(vk >= 0x10 && vk <= 0x12) && (GetAsyncKeyState(vk) & 0x8000)) down = vk;
    if (!g_plArmed) { g_plArmed = !down; return false; }
    if (!down) return false;
    // The script presses 1-9 and left Shift itself, and the three binds must differ.
    if ((down >= '1' && down <= '9') || (down == 0xA0 && target != g_pl[3].key)) return false;
    for (const char* other : {static_cast<const char*>(g_pl[1].key), static_cast<const char*>(g_plOn), static_cast<const char*>(g_plOff)})
        if (other != target && PlVk(other) == down) return false;
    g_plBinding = nullptr;
    if (down != VK_ESCAPE) {
        const char* mouse = down == 0xA0 ? "LShift" : down == 1 ? "LButton" : down == 2 ? "RButton" : down == 4 ? "MButton"
            : down == 5 ? "XButton1" : down == 6 ? "XButton2" : nullptr;
        if (mouse) std::snprintf(target, 32, "%s", mouse);
        else std::snprintf(target, 32, "vk%02X", down);
        changed = true;
    }
#endif
    return changed;
}

void PlPersist(bool save) {
#if defined(_WIN32)
    const std::wstring f = PlDir() + L"pl_saved.ini";
    auto str = [&](const wchar_t* k, char* v) {
        std::wstring w(v, v + std::strlen(v));
        if (save) { WritePrivateProfileStringW(L"A", k, w.c_str(), f.c_str()); return; }
        wchar_t b[32]{}; GetPrivateProfileStringW(L"A", k, w.c_str(), b, 32, f.c_str());
        int i = 0; for (; b[i] && i < 31; ++i) v[i] = static_cast<char>(b[i]);
        v[i] = 0;
    };
    auto num = [&](const wchar_t* k, auto& v) {
        char b[32]; std::snprintf(b, sizeof(b), "%g", static_cast<double>(v));
        str(k, b);
        if (!save) v = static_cast<std::remove_reference_t<decltype(v)>>(std::atof(b));
    };
    num(L"E8", g_pl[8].enabled); num(L"IcHold", g_icHold); num(L"IcJumps", g_icJumps); num(L"IcWindow", g_icWindow); num(L"IcCrouch", g_icCrouch); num(L"IcReequip", g_icReequip);
    for (int n = 1; n <= 9; ++n) {
        const std::wstring k = L"Slot" + std::to_wstring(n);
        num((k + L"Own").c_str(), g_slotOwn[n]); num((k + L"D").c_str(), g_slotTap[n]);
        num((k + L"Hold").c_str(), g_slotHold[n]); num((k + L"Wait").c_str(), g_slotWait[n]);
    }
    num(L"D", g_plD); num(L"Hold", g_plHold); num(L"Gap", g_plGap); num(L"Slots", g_plSlots); num(L"Shift", g_plShift);
    str(L"Key", g_pl[1].key); str(L"On", g_plOn); str(L"Off", g_plOff); str(L"PJKey", g_pl[0].key); str(L"ClipKey", g_pl[2].key); str(L"SprintKey", g_pl[3].key);
    num(L"ClipFreeze", g_clipFreeze);
    num(L"E0", g_pl[0].enabled); num(L"E1", g_pl[1].enabled); num(L"E2", g_pl[2].enabled); num(L"E3", g_pl[3].enabled);
    str(L"ReloadKey", g_pl[4].key); num(L"E4", g_pl[4].enabled); num(L"ReloadDelay", g_reloadDelay);
    num(L"CS", g_plCS);
    str(L"ResetKey", g_pl[5].key); num(L"E5", g_pl[5].enabled); num(L"ResetDelay", g_resetDelay);
    num(L"ShootSound", g_shootSound); num(L"ShootVolume", g_shootVolume);
    num(L"ReloadSound", g_reloadSound); num(L"ReloadVolume", g_reloadVolume);
    num(L"ShootRepeat", g_shootRepeat); num(L"ShootInterval", g_shootInterval);
    num(L"ShootChat", g_shootChat); num(L"SprintChat", g_sprintChat); num(L"ReloadChat", g_reloadChat);
    num(L"PjFreeze", g_pjFreeze); num(L"PjFreezeMs", g_pjFreezeMs);
    num(L"E6", g_pl[6].enabled); num(L"AimWindow", g_aimWindow); num(L"AimBox", g_aimBox); num(L"AimShake", g_aimShake);
    num(L"AimStraight", g_aimStraight); num(L"AimPush", g_aimPush); num(L"AimPushMin", g_aimPushMin);
    num(L"AimPushEvery", g_aimPushEvery); num(L"AimReversals", g_aimReversals); num(L"AimPull", g_aimPull); num(L"AimMaxPull", g_aimMaxPull);
    num(L"AimFloatSpeed", g_aimFloatSpeed); num(L"AimTrackStrength", g_aimTrackStrength); num(L"AimStillOnly", g_aimStillOnly);
    num(L"E7", g_pl[7].enabled); num(L"VaSense", g_vaSense); num(L"VaMin2", g_vaMin); num(L"VaPersist", g_vaPersist);
    num(L"VaThick", g_vaThick); num(L"VaDetail2", g_vaDetail); num(L"VaGroup", g_vaGroup); num(L"VaConf2", g_vaConf); num(L"VaPercent", g_vaPercent); num(L"VaMoving", g_vaMoving); num(L"VaTop", g_vaTop); num(L"VaBottom", g_vaBottom);
    num(L"VaSides", g_vaSides); num(L"VaTurn", g_vaTurn); num(L"VaSelf", g_vaSelf); num(L"VaPauseKeys", g_vaPauseKeys); num(L"VaWarp", g_vaWarp);
    auto text = [&](const wchar_t* k, std::string& v) {
        if (save) { WritePrivateProfileStringW(L"A", k, PlWide(v).c_str(), f.c_str()); return; }
        wchar_t b[MAX_PATH]{};
        GetPrivateProfileStringW(L"A", k, PlWide(v).c_str(), b, MAX_PATH, f.c_str());
        v = PlUtf8(b);
    };
    text(L"ShootSoundName", g_shootSoundName); text(L"ReloadSoundName", g_reloadSoundName);
#else
    (void)save;
#endif
}

void PlReset(int which) {
    static const char* keys[] = {"q", "LButton", "F3", "LShift", "F2", "F4", "", "", ""};
    std::snprintf(g_pl[which].key, 32, "%s", keys[which]);
    if (which == 0) { g_pjFreeze = true; g_pjFreezeMs = 100; g_plCS = 1.20f; }
    if (which == 1) {
        g_plD = 0; g_plHold = 10; g_plGap = 0; g_plSlots = 2; g_plShift = true;
        g_shootSound = true; g_shootVolume = 50; g_shootSoundName = "M9";
        g_shootRepeat = false; g_shootInterval = 81; g_shootChat = true;
        std::snprintf(g_plOn, 32, "["); std::snprintf(g_plOff, 32, "]");
    }
    if (which == 1) for (bool& own : g_slotOwn) own = false;
    if (which == 8) { g_icHold = 1500; g_icJumps = 3; g_icWindow = 1500; g_icCrouch = 150; g_icReequip = true; }
    if (which == 2) g_clipFreeze = 750;
    if (which == 4) { g_reloadDelay = 30; g_reloadSound = true; g_reloadVolume = 50; g_reloadSoundName = "Standard"; g_reloadChat = true; }
    if (which == 5) g_resetDelay = 121;
    if (which == 3) g_sprintChat = true;
    if (which == 7) {
        g_vaTurn = 8; g_vaSense = 50; g_vaMin = 15; g_vaPersist = 1; g_vaThick = 2; g_vaDetail = 22; g_vaGroup = 22; g_vaConf = 85; g_vaPercent = true; g_vaMoving = false; g_vaPauseKeys = true; g_vaWarp = true;
        g_vaTop = 8; g_vaBottom = 8; g_vaSides = 0; g_vaSelf = false;
    }
    if (which == 6) {
        g_aimWindow = 20; g_aimBox = 15; g_aimShake = 10; g_aimStraight = 85; g_aimPush = 20;
        g_aimPushMin = 5; g_aimPushEvery = 90; g_aimReversals = 2; g_aimPull = 20; g_aimMaxPull = 8;
        g_aimFloatSpeed = 20; g_aimTrackStrength = 100; g_aimStillOnly = true;
    }
}

#include "pl_import.inl"

void PlTick() {
    if (!g_plLoaded) { PlPersist(false); g_plLoaded = true; }
    // Keep removed macros off, even if an old settings file enabled them.
    for (int i = 0; i < static_cast<int>(section_amounts); ++i)
        if (i != 0 && i != 6 && i != 13 && i != 15) section_toggles[i] = false;
    // Wall Clip holds Middle Mouse, which drives the built-in Freeze.
    section_toggles[0] = g_pl[2].enabled;
    // Restart the scripts that watch for chat if the chat key setting changes.
    static std::string chatKey;
#if defined(_WIN32)
    if (chatKey != PlChatKey()) { chatKey = PlChatKey(); g_pl[1].dirty = g_pl[3].dirty = g_pl[4].dirty = g_pl[6].dirty = true; }
#endif
    if (section_toggles[0]) { vk_mbutton = 0x04; isfreezeswitch = false; }
    for (auto& p : presskey_instances) p.section_enabled = false;
    for (auto& p : spamkey_instances) p.section_enabled = false;
    for (auto& s : g_pl) {
        const bool want = s.enabled && macrotoggled && !g_plBinding && (&s != &g_pl[8] || PlCrouchReady());
        if (s.job && (!want || (s.dirty && !ImGui::IsAnyItemActive()))) { PlStop(s); s.dirty = false; }
        if (want && !s.job && !ImGui::IsAnyItemActive() && !PlStart(s)) s.enabled = false;
    }
#if defined(_WIN32)
    if (g_vaProcess && WaitForSingleObject(g_vaProcess, 0) == WAIT_OBJECT_0) {
        PlStop(g_pl[7]); g_pl[7].enabled = false;
        g_pl[7].error = "Player Highlight closed, so it was switched off. It needs Windows 10 version 2004 or newer.";
    }
#endif
    PlImportTick();
}

void PlSidebar(float width) {
    for (int i = 0; i < 2; ++i) {
        std::string label = std::string(g_pl[i].title) + "\n" + g_pl[i].desc + "##pl" + std::to_string(i);
        ImGui::PushTextWrapPos(width - 10);
        ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.0f, 0.5f));
        ImGui::PushStyleColor(ImGuiCol_Button, g_pl[i].enabled ? GetCurrentTheme().accent_primary : GetCurrentTheme().disabled_color);
        if (ImGui::Button(label.c_str(), ImVec2(width - ImGui::GetStyle().FramePadding.x * 2, ImGui::GetTextLineHeight() * 3 + 10))) {
            g_plScript = i; g_plBinding = nullptr; selected_section = -1;
        }
        ImGui::PopStyleColor(); ImGui::PopStyleVar(); ImGui::PopTextWrapPos();
    }
}

void PlPanel() {
    PlScript& s = g_pl[g_plScript];
    ImGui::Text("Settings for %s", s.title);
    ImGui::Separator();
    bool c = false;
    if (ImGui::Checkbox("Enable This Macro", &s.enabled)) c = true;
    if (ImGui::Button("Reset to Defaults")) { PlReset(g_plScript); g_plBinding = nullptr; c = true; }
#if defined(_WIN32)
    if (g_plScript != 7) ImGui::SameLine();
    if (g_plScript != 7 && ImGui::Button("View .ahk file")) {
        // Opens in Notepad, so viewing never runs the script.
        const std::wstring arg = L"\"" + PlDir() + s.file + L".ahk\"";
        if (reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", L"notepad.exe", arg.c_str(), nullptr, SW_SHOWNORMAL)) <= 32)
            s.error = "Could not open the script.";
    }
#endif
    ImGui::Separator();
    ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.45f);
    if (g_plScript == 0) {
        c |= PlBindKey("Keybind:", s.key);
        c |= ImGui::SliderFloat("Sensitivity", &g_plCS, 0.05f, 4.0f, "%.2f");
        ImGui::TextWrapped("Match Roblox. Spin distance adjusts to sensitivity; v3 spins for 200 ms.");
        ImGui::Separator();
        c |= ImGui::Checkbox("Freeze Roblox after jump", &g_pjFreeze);
        ImGui::BeginDisabled(!g_pjFreeze);
        c |= ImGui::SliderInt("Freeze length (ms)", &g_pjFreezeMs, 100, 2000);
        ImGui::EndDisabled();
        ImGui::TextWrapped("Suspends Roblox briefly after the jump. Turn this off if process suspension causes issues.");
        if (g_plCS < 0.05f) g_plCS = 0.05f;
    } else if (g_plScript == 1) {
        c |= PlBindKey("Hold to shoot:", s.key);
        ImGui::Separator();
        ImGui::TextWrapped("Auto Shoot only works after you switch it on in game. Press ON, then hold your shoot key. Press OFF to use that key normally again.");
        c |= PlBindKey("Turn ON:", g_plOn);
        c |= PlBindKey("Turn OFF:", g_plOff);
        ImGui::TextWrapped("These are separate from the shoot key so that binding it to an important button like LMB doesn't start Auto Shoot every time you click.");
        ImGui::Separator();
        c |= ImGui::Checkbox("Intelligent Chat", &g_shootChat);
        ImGui::TextWrapped("Pauses Auto Shoot when you press your chat key, until you press Enter.");
        ImGui::Separator();
        c |= ImGui::InputInt("D (ms per tap)", &g_plD, 0);
        c |= ImGui::InputInt("Hold (ms)", &g_plHold, 0);
        c |= ImGui::InputInt("Gap (ms)", &g_plGap, 0);
        c |= ImGui::SliderInt("Slots", &g_plSlots, 2, 9);
        c |= ImGui::Checkbox("Tap Shift each loop", &g_plShift);
        if (ImGui::TreeNode("Settings for each slot")) {
            for (int n = 1; n <= g_plSlots && n <= 9; ++n) {
                ImGui::PushID(n);
                const std::string label = "Custom slot " + std::to_string(n);
                if (ImGui::Checkbox(label.c_str(), &g_slotOwn[n])) { // start from the current defaults
                    if (g_slotOwn[n]) { g_slotTap[n] = g_plD; g_slotHold[n] = n == 1 ? g_plD : g_plHold; g_slotWait[n] = 0; }
                    c = true;
                }
                if (g_slotOwn[n]) {
                    const auto f = ImGuiSliderFlags_AlwaysClamp;
                    c |= ImGui::SliderInt("D (ms per tap)", &g_slotTap[n], 0, 200, "%d", f);
                    c |= ImGui::SliderInt("Hold (ms)", &g_slotHold[n], 0, 1000, "%d", f);
                    c |= ImGui::SliderInt("Wait after (ms)", &g_slotWait[n], 0, 1000, "%d", f);
                }
                ImGui::PopID();
            }
            ImGui::TreePop();
        }
        ImGui::Separator();
        c |= PlSoundControls("Play custom gun sound", L"fire", g_shootSound, g_shootSoundName, g_shootVolume);
        ImGui::BeginDisabled(!g_shootSound);
        c |= ImGui::Checkbox("Custom play interval", &g_shootRepeat);
        ImGui::BeginDisabled(!g_shootRepeat);
        c |= ImGui::SliderInt("Play every (ms)", &g_shootInterval, 1, 500);
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        ImGui::TextWrapped("Repeats while you hold the shoot key and Auto Shoot is ON.");
    } else if (g_plScript == 8) {
        ImGui::TextWrapped("Experimental and unsupported. Needs Smart Bunnyhop, Smart Sprint and Auto Shoot switched on.");
        ImGui::Separator();
        const auto f = ImGuiSliderFlags_AlwaysClamp;
        c |= ImGui::SliderInt("Hold Space (ms)", &g_icHold, 500, 4000, "%d", f);
        c |= ImGui::SliderInt("Jumps needed", &g_icJumps, 2, 6, "%d", f);
        c |= ImGui::SliderInt("Jumps within (ms)", &g_icWindow, 500, 4000, "%d", f);
        c |= ImGui::SliderInt("Crouch time (ms)", &g_icCrouch, 30, 1000, "%d", f);
        ImGui::TextWrapped("Only triggers while you're sprinting and moving.");
        c |= ImGui::Checkbox("Equip weapon again", &g_icReequip);
        ImGui::TextWrapped("Expects a weapon to already be out. Takes out the last slot you pressed, or slot 1.");
    } else if (g_plScript == 6) {
        ImGui::TextWrapped("Experimental and unsupported. Works while you hold your Auto Shoot key (%s) in Roblox.", PlKeyLabel(g_pl[1].key).c_str());
        ImGui::Separator();
        const auto f = ImGuiSliderFlags_AlwaysClamp;
        c |= ImGui::SliderInt("Samples", &g_aimWindow, 5, 60, "%d", f);
        ImGui::TextWrapped("How much recent movement is looked at. 20 is about 0.3 s.");
        ImGui::Separator();
        c |= ImGui::SliderInt("Still box (px)", &g_aimBox, 1, 100, "%d", f);
        c |= ImGui::SliderInt("Shake size", &g_aimShake, 1, 50, "%d%% of box", f);
        ImGui::TextWrapped("Movement inside the box counts as still and gets a small shake.");
        ImGui::Separator();
        c |= ImGui::SliderInt("Straightness", &g_aimStraight, 50, 100, "%d%%", f);
        c |= ImGui::SliderInt("Push strength", &g_aimPush, 0, 50, "%d%%", f);
        c |= ImGui::SliderInt("Minimum push (px)", &g_aimPushMin, 0, 30, "%d", f);
        c |= ImGui::SliderInt("Push every (ms)", &g_aimPushEvery, 15, 500, "%d", f);
        ImGui::TextWrapped("Used when you move in one direction.");
        ImGui::Separator();
        c |= ImGui::SliderInt("Turns needed", &g_aimReversals, 1, 6, "%d", f);
        c |= ImGui::SliderInt("Pull strength", &g_aimPull, 0, 100, "%d%%", f);
        c |= ImGui::SliderInt("Max pull (px)", &g_aimMaxPull, 1, 50, "%d", f);
        ImGui::TextWrapped("Used when you move side to side.");
        ImGui::Separator();
        c |= ImGui::SliderInt("Float speed", &g_aimFloatSpeed, 20, 100, "%d%%", f);
        ImGui::TextWrapped("20% keeps the default float; 100% moves the full remaining offset instantly.");
        c |= ImGui::SliderInt("Tracking help", &g_aimTrackStrength, 5, 100, "%d%%", f);
        ImGui::TextWrapped("100% tracks the box center; 5% provides under 10% help.");
        c |= ImGui::Checkbox("Only while standing still (no WASD)", &g_aimStillOnly);
        ImGui::TextWrapped("When enabled, Aim Assist pauses while any WASD key is held.");
    } else if (g_plScript == 7) {
        ImGui::TextWrapped("Experimental and unsupported. Outlines movement only, so anything standing still is not marked. It sends no input.");
        ImGui::Separator();
        const auto f = ImGuiSliderFlags_AlwaysClamp;
        c |= ImGui::Checkbox("Frame warping", &g_vaWarp);
        ImGui::TextWrapped("Moves outlines with your mouse every screen refresh, between checks.");
        c |= ImGui::Checkbox("Turn off while I press WASD", &g_vaPauseKeys);
        ImGui::TextWrapped("Hides outlines and stops checking while you walk, which saves performance.");
        c |= ImGui::SliderInt("Sensitivity", &g_vaSense, 0, 100, "%d%%", f);
        c |= ImGui::SliderInt("Smallest object", &g_vaMin, 5, 200, "%d", f);
        c |= ImGui::SliderInt("Frames before outline", &g_vaPersist, 1, 8, "%d", f);
        ImGui::TextWrapped("Raise this if outlines flicker.");
        c |= ImGui::SliderInt("Camera turn limit", &g_vaTurn, 2, 40, "%d", f);
        ImGui::TextWrapped("Past this, the camera counts as moving and objects need stronger evidence.");
        c |= ImGui::SliderInt("Player likelihood", &g_vaConf, 0, 100, "%d%%", f);
        ImGui::TextWrapped("Lower shows more players, higher shows less terrain.");
        c |= ImGui::SliderInt("Group distance", &g_vaGroup, 0, 40, "%d", f);
        c |= ImGui::Checkbox("Show likelihood %", &g_vaPercent);
        c |= ImGui::Checkbox("Find new players while I move", &g_vaMoving);
        ImGui::TextWrapped("Turn off for the fewest false outlines. Players found while you're still are followed either way.");
        c |= ImGui::SliderInt("Outline thickness", &g_vaThick, 1, 12, "%d px", f);
        c |= ImGui::SliderInt("Detail", &g_vaDetail, 15, 60, "%d%%", f);
        ImGui::TextWrapped("Lower is faster, higher finds smaller things.");
        ImGui::Separator();
        c |= ImGui::SliderInt("Ignore top", &g_vaTop, 0, 30, "%d%%", f);
        c |= ImGui::SliderInt("Ignore bottom", &g_vaBottom, 0, 30, "%d%%", f);
        c |= ImGui::SliderInt("Ignore sides", &g_vaSides, 0, 30, "%d%%", f);
        c |= ImGui::Checkbox("Ignore my own character", &g_vaSelf);
        ImGui::TextWrapped("Skips the lower middle of the screen. Turn off in first person.");
    } else {
        c |= PlBindKey("Keybind:", s.key);
        if (g_plScript == 3)
            ImGui::TextWrapped("Press again or press C to stop. If Auto Shoot is enabled, its Turn ON key also starts sprinting.");
        if (g_plScript == 3) {
            c |= ImGui::Checkbox("Intelligent Chat", &g_sprintChat);
            ImGui::TextWrapped("Pauses Smart Sprint when you press your chat key, until you press Enter.");
        }
        if (g_plScript == 4) {
            c |= ImGui::SliderInt("Delay between presses (ms)", &g_reloadDelay, 0, 200);
            ImGui::TextWrapped("Goes through slots 1 to %d (set by Slots in Auto Shoot). Raise the delay if a slot gets skipped.", g_plSlots);
            ImGui::Separator();
            c |= ImGui::Checkbox("Intelligent Chat", &g_reloadChat);
            ImGui::TextWrapped("Pauses Shuffle Reload when you press your chat key, until you press Enter.");
            ImGui::Separator();
            c |= PlSoundControls("Play reload sound", L"reload", g_reloadSound, g_reloadSoundName, g_reloadVolume);
            ImGui::TextWrapped("Plays once each time you reload.");
        }
        if (g_plScript == 5) {
            c |= ImGui::SliderInt("Delay between keys (ms)", &g_resetDelay, 0, 200);
            ImGui::TextWrapped("Only works while Roblox is the active window. Raise the delay if the menu misses a key.");
        }
        if (g_plScript == 2) {
            c |= ImGui::SliderInt("Freeze length (ms)", &g_clipFreeze, 100, 2000);
            ImGui::TextWrapped("Uses Middle Mouse to freeze Roblox, so don't press it yourself while this is on.");
        }
    }
    ImGui::PopItemWidth();
    g_shootInterval = g_shootInterval < 1 ? 1 : g_shootInterval;
    g_plD = g_plD < 0 ? 0 : g_plD; g_plHold = g_plHold < 0 ? 0 : g_plHold; g_plGap = g_plGap < 0 ? 0 : g_plGap;
    if (c) { s.dirty = true; if (g_plScript == 1) g_pl[3].dirty = g_pl[4].dirty = g_pl[6].dirty = g_pl[8].dirty = true; if (g_plScript == 3) g_pl[8].dirty = true; PlPersist(true); }
    if (!s.error.empty()) ImGui::TextWrapped("%s", s.error.c_str());
}
