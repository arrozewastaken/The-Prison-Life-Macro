// Prison Life fork: the two AutoHotkey scripts as sidebar boxes (GPL v3).
#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#endif
int g_plScript = -1;               // 0 = Pressure Jump, 1 = AutoSR
struct PlScript {
    const char* title; const char* desc; const wchar_t* file; char key[32];
    bool enabled; bool dirty; void* job; std::string error;
};
PlScript g_pl[2] = {
    {"Pressure Jump V2", "Crouch with your head under a part to glitch.", L"PressureJumpV2", "q", false, false, nullptr, ""},
    {"Auto Shoot", "Hold a key to cycle slots and fire.", L"AutoSR", "LButton", false, false, nullptr, ""}};
bool g_plFreeze = false, g_plShift = true;
float g_plCS = 1.20f, g_plFactor = 2.5f;
int g_plAngle = 180, g_plJump = 50, g_plFreezeJump = 20, g_plFreezeHold = 100, g_plPre = 14, g_plSpins = 20, g_plSpinDelay = 8;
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
    if (s.job) { TerminateJobObject(s.job, 0); CloseHandle(s.job); s.job = nullptr; }
}
bool PlStart(PlScript& s) {
    const std::wstring dir = PlDir(), ini = dir + s.file + L".ini";
    auto put = [&](const wchar_t* k, const std::string& v) {
        WritePrivateProfileStringW(L"Settings", k, std::wstring(v.begin(), v.end()).c_str(), ini.c_str());
    };
    put(L"Key", s.key);
    if (&s == &g_pl[0]) { put(L"CS", std::to_string(g_plCS)); put(L"Freeze", g_plFreeze ? "1" : "0");
        put(L"Factor", std::to_string(g_plFactor)); put(L"Angle", std::to_string(g_plAngle)); put(L"Jump", std::to_string(g_plJump));
        put(L"FreezeJump", std::to_string(g_plFreezeJump)); put(L"FreezeHold", std::to_string(g_plFreezeHold));
        put(L"Pre", std::to_string(g_plPre)); put(L"Spins", std::to_string(g_plSpins)); put(L"SpinDelay", std::to_string(g_plSpinDelay));
    }
    else {
        put(L"On", g_plOn); put(L"Off", g_plOff);
        put(L"D", std::to_string(g_plD)); put(L"Hold", std::to_string(g_plHold)); put(L"Gap", std::to_string(g_plGap));
        put(L"Slots", std::to_string(g_plSlots)); put(L"Shift", g_plShift ? "1" : "0");
    }
    const std::wstring script = dir + s.file + L".ahk", ahk = PlAhk();
    if (ahk.empty() || !PlExists(script)) { s.error = "Need AutoHotkey v2 installed and the ahk folder next to the app."; return false; }
    std::wstring cmd = L"\"" + ahk + L"\" \"" + script + L"\"";
    STARTUPINFOW si{}; si.cb = sizeof(si); PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, dir.c_str(), &si, &pi)) {
        s.error = "Could not start the script."; return false;
    }
    s.job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
    info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; // dies with the app
    SetInformationJobObject(s.job, JobObjectExtendedLimitInformation, &info, sizeof(info));
    AssignProcessToJobObject(s.job, pi.hProcess);
    ResumeThread(pi.hThread); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    s.error.clear(); return true;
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
    if (s == "LButton") return 1;
    if (s == "RButton") return 2;
    if (s == "MButton") return 4;
    if (s == "XButton1") return 5;
    if (s == "XButton2") return 6;
    if (s == "[") return 0xDB;
    if (s == "]") return 0xDD;
    return s.rfind("vk", 0) == 0 ? static_cast<int>(std::strtoul(k + 2, nullptr, 16)) : 0;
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
    if ((down >= '1' && down <= '9') || down == 0xA0) return false;
    for (const char* other : {static_cast<const char*>(g_pl[1].key), static_cast<const char*>(g_plOn), static_cast<const char*>(g_plOff)})
        if (other != target && PlVk(other) == down) return false;
    g_plBinding = nullptr;
    if (down != VK_ESCAPE) {
        const char* mouse = down == 1 ? "LButton" : down == 2 ? "RButton" : down == 4 ? "MButton"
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
    num(L"D", g_plD); num(L"Hold", g_plHold); num(L"Gap", g_plGap); num(L"Slots", g_plSlots); num(L"Shift", g_plShift);
    str(L"Key", g_pl[1].key); str(L"On", g_plOn); str(L"Off", g_plOff); str(L"PJKey", g_pl[0].key);
    num(L"Freeze", g_plFreeze); num(L"CS", g_plCS); num(L"Factor", g_plFactor); num(L"Angle", g_plAngle);
    num(L"Jump", g_plJump); num(L"FreezeJump", g_plFreezeJump); num(L"FreezeHold", g_plFreezeHold);
    num(L"Pre", g_plPre); num(L"Spins", g_plSpins); num(L"SpinDelay", g_plSpinDelay);
#else
    (void)save;
#endif
}

void PlReset(int which) {
    std::snprintf(g_pl[which].key, 32, "%s", which == 0 ? "q" : "LButton");
    if (which == 0) {
        g_plFreeze = false; g_plCS = 1.20f; g_plFactor = 2.5f; g_plAngle = 180; g_plJump = 50; g_plFreezeJump = 20;
        g_plFreezeHold = 100; g_plPre = 14; g_plSpins = 20; g_plSpinDelay = 8;
    } else {
        g_plD = 0; g_plHold = 10; g_plGap = 0; g_plSlots = 2; g_plShift = true;
        std::snprintf(g_plOn, 32, "["); std::snprintf(g_plOff, 32, "]");
    }
}

void PlTick() {
    if (!g_plLoaded) { PlPersist(false); g_plLoaded = true; }
    // Keep removed macros off, even if an old settings file enabled them.
    for (int i = 0; i < static_cast<int>(section_amounts); ++i)
        if (i != 6 && i != 13 && i != 15) section_toggles[i] = false;
    for (auto& p : presskey_instances) p.section_enabled = false;
    for (auto& p : spamkey_instances) p.section_enabled = false;
    for (auto& s : g_pl) {
        const bool want = s.enabled && macrotoggled && !g_plBinding;
        if (s.job && (!want || (s.dirty && !ImGui::IsAnyItemActive()))) { PlStop(s); s.dirty = false; }
        if (want && !s.job && !ImGui::IsAnyItemActive() && !PlStart(s)) s.enabled = false;
    }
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
    ImGui::Checkbox("Enable This Macro", &s.enabled);
    if (ImGui::Button("Reset to Defaults")) { PlReset(g_plScript); g_plBinding = nullptr; c = true; }
#if defined(_WIN32)
    ImGui::SameLine();
    if (ImGui::Button("View .ahk file")) {
        // Opens in Notepad, so viewing never runs the script.
        const std::wstring arg = L"\"" + PlDir() + s.file + L".ahk\"";
        if (reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", L"notepad.exe", arg.c_str(), nullptr, SW_SHOWNORMAL)) <= 32)
            s.error = "Could not open the script.";
    }
#endif
    ImGui::Separator();
    ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.45f);
    if (g_plScript == 0) {
        c |= ImGui::InputText("Key (AHK name)", s.key, sizeof(s.key));
        c |= ImGui::SliderFloat("Sensitivity", &g_plCS, 0.05f, 4.0f, "%.2f");
        ImGui::TextWrapped("Lower sensitivity = bigger flick. Ctrl+click any slider to type a number.");
        c |= ImGui::SliderInt("Jump hold (ms)", &g_plJump, 0, 200);
        c |= ImGui::SliderInt("Delay before spin (ms)", &g_plPre, 0, 200);
        c |= ImGui::Checkbox("Freeze (experimental, holds middle click)", &g_plFreeze);
        c |= ImGui::SliderInt("Freeze jump hold (ms)", &g_plFreezeJump, 0, 200);
        c |= ImGui::SliderInt("Freeze length (ms)", &g_plFreezeHold, 0, 500);
        ImGui::Separator();
        ImGui::TextWrapped("DON'T CHANGE unless you know what you're doing:");
        c |= ImGui::SliderInt("Spins", &g_plSpins, 1, 60);
        c |= ImGui::SliderInt("Delay between spins (ms)", &g_plSpinDelay, 0, 50);
        c |= ImGui::SliderInt("Spin angle (degrees)", &g_plAngle, 0, 360);
        c |= ImGui::SliderFloat("Turn multiplier", &g_plFactor, 0.5f, 5.0f, "%.2f");
        if (g_plCS < 0.01f) g_plCS = 0.01f;
    } else {
        c |= PlBindKey("Hold to shoot:", s.key);
        ImGui::Separator();
        ImGui::TextWrapped("Auto Shoot only works after you switch it on in game. Press ON, then hold your shoot key. Press OFF to use that key normally again.");
        c |= PlBindKey("Turn ON:", g_plOn);
        c |= PlBindKey("Turn OFF:", g_plOff);
        ImGui::TextWrapped("These are separate from the shoot key so that binding it to an important button like LMB doesn't start Auto Shoot every time you click.");
        ImGui::Separator();
        c |= ImGui::InputInt("D (ms per tap)", &g_plD, 0);
        c |= ImGui::InputInt("Hold (ms)", &g_plHold, 0);
        c |= ImGui::InputInt("Gap (ms)", &g_plGap, 0);
        c |= ImGui::SliderInt("Slots", &g_plSlots, 2, 9);
        c |= ImGui::Checkbox("Tap Shift each loop", &g_plShift);
    }
    ImGui::PopItemWidth();
    g_plD = g_plD < 0 ? 0 : g_plD; g_plHold = g_plHold < 0 ? 0 : g_plHold; g_plGap = g_plGap < 0 ? 0 : g_plGap;
    if (c) { s.dirty = true; PlPersist(true); }
    if (!s.error.empty()) ImGui::TextWrapped("%s", s.error.c_str());
}
