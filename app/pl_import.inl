// TPM: import your own AutoHotkey v2 scripts (GPL v3). Copies live in ahk\imported.
struct PlImported {
    std::wstring file;            // name inside ahk\imported
    std::string name;             // UTF-8, without .ahk
    bool enabled = false;
    void* job = nullptr;
    void* process = nullptr;
    std::string error;
};
std::vector<PlImported> g_plImports;
int g_plImport = -1;              // selected imported script, -1 = none

#if defined(_WIN32)
std::wstring PlImportDir() { return PlDir() + L"imported\\"; }
void PlImportSave(const PlImported& s) {
    WritePrivateProfileStringW(L"Enabled", s.file.c_str(), s.enabled ? L"1" : L"0", (PlImportDir() + L"imported.ini").c_str());
}
void PlImportStop(PlImported& s) {
    if (s.job) { TerminateJobObject(s.job, 0); CloseHandle(s.job); s.job = nullptr; }
    if (s.process) { CloseHandle(s.process); s.process = nullptr; }
}
void PlImportAdd(const std::wstring& file) {
    PlImported s;
    s.file = file;
    s.name = PlUtf8(std::filesystem::path(file).stem());
    s.enabled = GetPrivateProfileIntW(L"Enabled", file.c_str(), 0, (PlImportDir() + L"imported.ini").c_str()) != 0;
    g_plImports.push_back(s);
}
void PlImportScan() {
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(PlImportDir(), ec))
        if (!_wcsicmp(e.path().extension().c_str(), L".ahk")) PlImportAdd(e.path().filename().wstring());
}
std::wstring PlImportPick() {
    wchar_t file[32768]{};
    OPENFILENAMEW o{};
    o.lStructSize = sizeof(o);
    o.lpstrFilter = L"AutoHotkey scripts (*.ahk)\0*.ahk\0";
    o.lpstrFile = file; o.nMaxFile = 32768;
    o.lpstrTitle = L"Import AutoHotkey script";
    o.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    return GetOpenFileNameW(&o) ? std::wstring(file) : std::wstring();
}
// Copies the script in. Importing the same file name again replaces the old copy.
std::string PlImportFile(const std::wstring& source) {
    std::wstring name = std::filesystem::path(source).filename().wstring();
    for (auto& ch : name) if (ch == L'=' || ch == L'[' || ch == L';') ch = L'_'; // unsafe as .ini keys
    CreateDirectoryW(PlImportDir().c_str(), nullptr);
    int index = -1;
    for (int i = 0; i < static_cast<int>(g_plImports.size()); ++i)
        if (!_wcsicmp(g_plImports[i].file.c_str(), name.c_str())) index = i;
    if (index >= 0) PlImportStop(g_plImports[index]);
    if (!CopyFileW(source.c_str(), (PlImportDir() + name).c_str(), FALSE)) return "Could not copy the script.";
    if (index < 0) {
        index = static_cast<int>(g_plImports.size());
        PlImportAdd(name);
    }
    g_plImports[index].enabled = false; // never runs until you switch it on
    g_plImports[index].error.clear();
    PlImportSave(g_plImports[index]);
    g_plImport = index; g_plScript = -1; selected_section = -1;
    return "";
}
#endif

void PlImportTick() {
#if defined(_WIN32)
    static bool scanned = false;
    if (!scanned) { PlImportScan(); scanned = true; }
    for (auto& s : g_plImports) {
        if (s.process && WaitForSingleObject(s.process, 0) == WAIT_OBJECT_0) {
            PlImportStop(s);
            s.enabled = false; PlImportSave(s);
            s.error = "The script closed, so it was switched off.";
        }
        const bool want = s.enabled && macrotoggled && !g_plBinding;
        if (s.job && !want) PlImportStop(s);
        if (want && !s.job && !PlLaunch(PlImportDir() + s.file, PlImportDir(), s.job, &s.process, s.error)) s.enabled = false;
    }
#endif
}

// Imported scripts listed under the built-in tools, then the import button.
void PlImportCards(float width) {
    const Globals::Theme& t = GetCurrentTheme();
    const float pad = 10.0f, h = ImGui::GetTextLineHeight() * 2 + pad * 2 + 4;
    for (int i = 0; i < static_cast<int>(g_plImports.size()); ++i) {
        const PlImported& s = g_plImports[i];
        ImGui::PushID(1000 + i);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("card", ImVec2(width, h))) {
            g_plImport = i; g_plScript = -1; selected_section = -1;
            g_plBinding = nullptr;
        }
        ImDrawList* d = ImGui::GetWindowDrawList();
        const ImVec4 fill = g_plImport == i ? t.accent_primary : ImGui::IsItemHovered() ? t.bg_light : t.disabled_color;
        d->AddRectFilled(p, ImVec2(p.x + width, p.y + h), ImGui::ColorConvertFloat4ToU32(fill), 9.0f);
        const char* badge = s.enabled ? "ON" : "OFF";
        const float badgeX = p.x + width - pad - ImGui::CalcTextSize(badge).x;
        d->PushClipRect(p, ImVec2(badgeX - 6, p.y + h), true);
        d->AddText(ImVec2(p.x + pad, p.y + pad), IM_COL32_WHITE, s.name.c_str());
        d->AddText(ImVec2(p.x + pad, p.y + pad + ImGui::GetTextLineHeight() + 4), IM_COL32(215, 222, 235, 255), "Imported .ahk script");
        d->PopClipRect();
        d->AddText(ImVec2(badgeX, p.y + pad), ImGui::ColorConvertFloat4ToU32(s.enabled ? t.success_color : t.text_secondary), badge);
        ImGui::PopID();
    }

    static std::wstring pending;
    static std::string error;
#if defined(_WIN32)
    if (ImGui::Button("+ Import .ahk script", ImVec2(width, 0))) {
        pending = PlImportPick();
        error.clear();
        if (!pending.empty()) ImGui::OpenPopup("Import this script?");
    }
    ImGui::SetNextWindowSize(ImVec2(std::min(440.0f, ImGui::GetIO().DisplaySize.x - 32), 0));
    if (ImGui::BeginPopupModal("Import this script?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextWrapped("%s", PlUtf8(std::filesystem::path(pending).filename()).c_str());
        ImGui::TextWrapped("TPM runs as administrator, so this script will too. It can control your whole PC. Only import scripts you have read or that come from someone you trust.");
        ImGui::TextWrapped("AutoHotkey v2 scripts only. It starts switched off, and a script with the same name is replaced.");
        if (ImGui::Button("View file")) {
            const std::wstring arg = L"\"" + pending + L"\"";
            ShellExecuteW(nullptr, L"open", L"notepad.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
        }
        ImGui::SameLine();
        if (ImGui::Button("Import")) { error = PlImportFile(pending); ImGui::CloseCurrentPopup(); }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (!error.empty()) ImGui::TextWrapped("%s", error.c_str());
#endif
}

void PlImportPanel() {
    if (g_plImport < 0 || g_plImport >= static_cast<int>(g_plImports.size())) { g_plImport = -1; return; }
    PlImported& s = g_plImports[g_plImport];
    ImGui::TextWrapped("Settings for %s", s.name.c_str());
    ImGui::Separator();
#if defined(_WIN32)
    if (ImGui::Checkbox("Enable This Macro", &s.enabled)) { s.error.clear(); PlImportSave(s); }
    if (ImGui::Button("View .ahk file")) {
        const std::wstring arg = L"\"" + PlImportDir() + s.file + L"\"";
        ShellExecuteW(nullptr, L"open", L"notepad.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
    }
    ImGui::SameLine();
    if (ImGui::Button("Remove")) ImGui::OpenPopup("Remove script?");
    ImGui::Separator();
    ImGui::TextWrapped("Keys and settings come from the script itself. To change them, edit your original file and import it again.");
    if (!s.error.empty()) ImGui::TextWrapped("%s", s.error.c_str());
    if (ImGui::BeginPopupModal("Remove script?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("This deletes TPM's copy. Your original file is not touched.");
        bool removed = false;
        if (ImGui::Button("Remove")) {
            PlImportStop(s);
            if (DeleteFileW((PlImportDir() + s.file).c_str())) {
                WritePrivateProfileStringW(L"Enabled", s.file.c_str(), nullptr, (PlImportDir() + L"imported.ini").c_str());
                removed = true;
            } else s.error = "Could not delete the script.";
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        if (removed) { g_plImports.erase(g_plImports.begin() + g_plImport); g_plImport = -1; }
    }
#endif
}
