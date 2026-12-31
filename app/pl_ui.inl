// TPM look: theme, background, header and tool cards.
bool g_tpmAdvanced = false;

int g_tpmStep = -1;           // -1 = tutorial closed
bool g_tpmChecked = false, g_tpmSettings = false;

void TpmTutorial() {
#if defined(_WIN32)
    const std::wstring marker = PlDir() + L"tutorial_done.ini";
    if (!g_tpmChecked) { g_tpmChecked = true; if (!PlExists(marker)) g_tpmStep = 0; }
#endif
    if (g_tpmStep < 0) return;
    static const char* steps[] = {
        "Click \"Advanced settings\" at the top of the app.",
        "Set Roblox Sensitivity to match the number in Roblox's settings menu.\n\nPressure Jump has its own Sensitivity slider in its tab. Set that too.",
        "Set Your Roblox FPS to the FPS cap chosen in Roblox's settings.\n\nUse the cap, NOT the FPS you are actually getting.",
        "Click the blue SETTINGS button near the top left of this app.",
        "Enter your current Windows display scale.\n\nFind it in Windows: Settings > System > Display > Scale."};
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(screen.x - 16, screen.y - 50), ImGuiCond_Appearing, ImVec2(1, 1));
    ImGui::SetNextWindowSize(ImVec2(std::min(420.0f, screen.x - 32), 0));
    ImGui::SetNextWindowBgAlpha(1.0f);
    ImGui::Begin("Quick setup", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::TextColored(GetCurrentTheme().accent_secondary, "Step %d of 5", g_tpmStep + 1);
    ImGui::PushTextWrapPos(390);
    ImGui::TextUnformatted(steps[g_tpmStep]);
    ImGui::PopTextWrapPos();
    bool close = false;
    if (g_tpmStep > 0) { if (ImGui::Button("Back")) --g_tpmStep; ImGui::SameLine(); }
    if (ImGui::Button(g_tpmStep == 4 ? "Done" : "Next")) { if (g_tpmStep == 4) close = true; else ++g_tpmStep; }
    ImGui::SameLine();
    if (ImGui::Button("Skip tutorial")) close = true;
    ImGui::End();
    if (close) {
        g_tpmStep = -1;
#if defined(_WIN32)
        WritePrivateProfileStringW(L"T", L"done", L"1", marker.c_str());
#endif
    }
}

void TpmStyle() {
    static bool done = false;
    if (!done) {
        Globals::Theme t{"Prison Life",
            {0.05f,0.07f,0.10f,1.00f}, {0.07f,0.09f,0.13f,0.88f}, {0.16f,0.20f,0.27f,1.00f},
            {0.18f,0.42f,0.82f,1.00f}, {0.28f,0.56f,0.95f,1.00f}, {0.95f,0.96f,0.98f,1.00f}, {0.68f,0.73f,0.80f,1.00f},
            {0.35f,0.82f,0.50f,1.00f}, {0.98f,0.70f,0.25f,1.00f}, {0.95f,0.38f,0.38f,1.00f}, {0.30f,0.38f,0.52f,0.60f},
            {0.20f,0.23f,0.30f,1.00f}, 10.0f, 7.0f, 7.0f};
        Globals::themes.assign(1, t);
        Globals::custom_theme = t;
        done = true;
    }
    Globals::current_theme_index = 0;
    ApplySharedTheme();
    ImGuiStyle& st = ImGui::GetStyle();
    st.ItemSpacing = ImVec2(10, 9);
    st.FramePadding = ImVec2(9, 5);
    st.WindowPadding = ImVec2(12, 10);
}

void TpmBackground() {
#if defined(_WIN32)
    static GLuint tex = 0;
    if (!tex) {
        HRSRC r = FindResourceW(nullptr, L"TPM_BG", MAKEINTRESOURCEW(10));
        if (!r) return;
        const void* px = LockResource(LoadResource(nullptr, r));
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TPM_BG_W, TPM_BG_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    }
    const ImVec2 p = ImGui::GetWindowPos(), s = ImGui::GetWindowSize();
    const ImVec2 end(p.x + s.x, p.y + s.y);
    // Crop to fill the window without stretching.
    const float win = s.x / s.y, img = static_cast<float>(TPM_BG_W) / TPM_BG_H;
    const float u = win < img ? (1 - win / img) / 2 : 0, v = win > img ? (1 - img / win) / 2 : 0;
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddImage((ImTextureID)(intptr_t)tex, p, end, ImVec2(u, v), ImVec2(1 - u, 1 - v));
    d->AddRectFilled(p, end, IM_COL32(5, 10, 20, 90));
#endif
}

float TpmHeaderHeight(float windowHeight) {
    const float line = ImGui::GetFrameHeightWithSpacing();
    return g_tpmAdvanced ? std::min(line * 8.0f, windowHeight * 0.45f) : line * 3.0f + 14.0f;
}

void TpmHeader(AppContext& context, ImVec2 displaySize) {
    RefreshProcessStatus(context);
    const Globals::Theme& t = GetCurrentTheme();
    ImGui::SetWindowFontScale(1.35f);
    ImGui::TextUnformatted("The Prison Life Macro v1.3");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::SameLine();
    ImGui::TextColored(t.text_secondary, "build 010");

    ImGui::PushStyleColor(ImGuiCol_Button, macrotoggled ? ImVec4(0.12f,0.52f,0.28f,1) : ImVec4(0.62f,0.18f,0.18f,1));
    if (ImGui::Button(macrotoggled ? "TPM is ON" : "TPM is OFF", ImVec2(130, 0))) macrotoggled = !macrotoggled;
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::TextColored(processFound ? t.success_color : t.warning_color, "%s", processFound ? "Roblox found" : "Open Roblox to start");
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.10f, 0.50f, 1.00f, 1.0f));
    if (ImGui::Button("SETTINGS", ImVec2(120, 0))) g_tpmSettings = !g_tpmSettings;
    ImGui::PopStyleColor();
    ImGui::SameLine();
    if (ImGui::Button(g_tpmAdvanced ? "Hide advanced settings" : "Advanced settings")) g_tpmAdvanced = !g_tpmAdvanced;
    ImGui::TextColored(t.text_secondary, "1. Pick a tool   2. Turn it on   3. Press its key in Roblox");
    ImGui::SameLine();
    if (ImGui::SmallButton("Show tutorial")) g_tpmStep = 0;
    RenderSettingsMenu(context, &g_tpmSettings);
    TpmTutorial();
    if (g_tpmAdvanced) {
        ImGui::Separator();
        RenderGlobalSettings(context, displaySize);
        ImGui::TextDisabled("Unofficial GPL v3 fork of Spencer Macro Utilities by Spencer0187.");
    }
}

void TpmAutoSave() {
    // Save as soon as a tool is switched on or off, not only on exit.
    static int last = -1;
    const int now = section_toggles[15] | section_toggles[13] << 1 |
        (!wallhop_instances.empty() && wallhop_instances[0].section_enabled) << 2 | macrotoggled << 3;
    if (last >= 0 && now != last) SaveSharedProfilesNow();
    last = now;
}

void TpmCards(float width) {
    TpmAutoSave();
    const Globals::Theme& t = GetCurrentTheme();
    const float pad = 10.0f, w = width - ImGui::GetStyle().WindowPadding.x * 2;
    auto card = [&](int n) {
        const int section = n == 0 ? 15 : n == 1 ? 6 : n == 2 ? 13 : -1;
        const int script = n - 3;
        const char* title = section >= 0 ? sections[section].title.c_str() : g_pl[script].title;
        const char* desc = section >= 0 ? sections[section].description.c_str() : g_pl[script].desc;
        bool on = section >= 0 ? section_toggles[section] : g_pl[script].enabled && (script != 8 || PlCrouchReady());
        if (section == 6) on = !wallhop_instances.empty() && wallhop_instances[0].section_enabled;
        const bool selected = section >= 0 ? selected_section == section : g_plScript == script;
        const float textH = ImGui::CalcTextSize(desc, nullptr, false, w - pad * 2).y;
        const float h = textH + ImGui::GetTextLineHeight() + pad * 2 + 4;
        ImGui::PushID(n);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("card", ImVec2(w, h))) {
            selected_section = section;
            g_plScript = script >= 0 ? script : -1;
            g_selected_imported_script = -1;
            g_plImport = -1;
            g_plBinding = nullptr;
        }
        ImDrawList* d = ImGui::GetWindowDrawList();
        const ImVec4 fill = selected ? t.accent_primary : ImGui::IsItemHovered() ? t.bg_light : t.disabled_color;
        d->AddRectFilled(p, ImVec2(p.x + w, p.y + h), ImGui::ColorConvertFloat4ToU32(fill), 9.0f);
        d->AddText(ImVec2(p.x + pad, p.y + pad), ImGui::GetColorU32(ImVec4(1, 1, 1, 1)), title);
        const char* badge = on ? "ON" : "OFF";
        d->AddText(ImVec2(p.x + w - pad - ImGui::CalcTextSize(badge).x, p.y + pad),
            ImGui::ColorConvertFloat4ToU32(on ? t.success_color : t.text_secondary), badge);
        d->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(p.x + pad, p.y + pad + ImGui::GetTextLineHeight() + 4),
            ImGui::GetColorU32(ImVec4(0.84f, 0.87f, 0.92f, 1.0f)), desc, nullptr, w - pad * 2);
        ImGui::PopID();
    };
    for (int n = 0; n < 9; ++n) card(n);
    PlImportCards(w);
    ImGui::SeparatorText("Experimental / Unsupported");
    card(9); // g_pl[6], Aim Assist
    card(10); // g_pl[7], Visual Assist
    const bool ready = PlCrouchReady();
    ImGui::BeginDisabled(!ready);
    card(11); // g_pl[8], Intelligent crouch
    ImGui::EndDisabled();
    if (!ready && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("Turn on Smart Bunnyhop, Smart Sprint and Auto Shoot first.");
}
