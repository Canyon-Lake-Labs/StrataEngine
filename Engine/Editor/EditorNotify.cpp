// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Editor/EditorApp.h"
#include "Core/Log.h"
#include <imgui.h>

namespace strata {

void EditorApp::InstallNotifications() {
    if (notesSink >= 0) return;
    // Sinks may fire from job threads and must not log; NotificationCenter has its own lock.
    notesSink = Log::AddSink([this](const LogEntry& e) {
        if (e.level >= LogLevel::Warn) notes.Push((int)e.level, e.message, ImGui::GetCurrentContext() ? ImGui::GetTime() : 0.0);
    });
}

static ImU32 LevelColor(int level) {
    if (level >= 4) return IM_COL32(230, 80, 70, 255);
    if (level == 3) return IM_COL32(235, 180, 60, 255);
    return IM_COL32(150, 190, 240, 255);
}

void EditorApp::DrawNotifications() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    double now = ImGui::GetTime();
    auto active = notes.Active(now);
    float y = vp->WorkPos.y + vp->WorkSize.y - 12.0f;
    int i = 0;
    for (auto it = active.rbegin(); it != active.rend(); ++it, ++i) {
        char id[32];
        std::snprintf(id, sizeof id, "##toast%d", i);
        ImGui::SetNextWindowBgAlpha(0.88f);
        ImGui::SetNextWindowPos({vp->WorkPos.x + vp->WorkSize.x - 12.0f, y}, ImGuiCond_Always, {1.0f, 1.0f});
        ImGui::SetNextWindowSizeConstraints({0, 0}, {420, 200});
        ImGui::Begin(id, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoFocusOnAppearing |
                     ImGuiWindowFlags_NoNav);
        ImGui::PushStyleColor(ImGuiCol_Text, LevelColor(it->level));
        ImGui::TextUnformatted(it->level >= 4 ? "Error" : "Warning");
        ImGui::PopStyleColor();
        ImGui::PushTextWrapPos(400.0f);
        ImGui::TextUnformatted(it->text.c_str());
        ImGui::PopTextWrapPos();
        y -= ImGui::GetWindowHeight() + 6.0f;
        ImGui::End();
    }

    if (!showNotifications) return;
    if (ImGui::Begin("Notifications", &showNotifications)) {
        if (ImGui::Button("Clear")) notes.Clear();
        ImGui::SameLine();
        if (ImGui::Button("Mark read")) notes.MarkAllRead();
        ImGui::Separator();
        auto hist = notes.History();
        if (hist.empty()) ImGui::TextDisabled("No warnings or errors this session.");
        for (auto it = hist.rbegin(); it != hist.rend(); ++it) {
            ImGui::PushStyleColor(ImGuiCol_Text, LevelColor(it->level));
            ImGui::TextWrapped("%s", it->text.c_str());
            ImGui::PopStyleColor();
        }
        notes.MarkAllRead();
    }
    ImGui::End();
}

} // namespace strata
