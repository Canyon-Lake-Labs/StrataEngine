// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Dockable bottom panels: Output, Profiler, Build Log.
#include "Editor/EditorApp.h"
#include "Core/Log.h"
#include "Core/DebugTools.h"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <cstdio>

namespace strata {

static ImVec4 LevelColor(int level) {
    if (level >= 4) return {0.92f, 0.33f, 0.29f, 1.0f};
    if (level == 3) return {0.92f, 0.71f, 0.24f, 1.0f};
    if (level <= 1) return {0.55f, 0.55f, 0.58f, 1.0f};
    return {0.82f, 0.84f, 0.86f, 1.0f};
}

static const char* LevelTag(int level) {
    switch (level) {
        case 0: return "TRACE"; case 1: return "DEBUG"; case 2: return "INFO ";
        case 3: return "WARN "; case 4: return "ERROR"; default: return "FATAL";
    }
}

void EditorApp::DrawOutput() {
    if (!showOutput) return;
    if (!ImGui::Begin("Output", &showOutput)) { ImGui::End(); return; }
    if (ImGui::Button("Clear")) Log::ClearHistory();
    ImGui::SameLine(); ImGui::Checkbox("Info", &outputShowInfo);
    ImGui::SameLine(); ImGui::Checkbox("Warn", &outputShowWarn);
    ImGui::SameLine(); ImGui::Checkbox("Error", &outputShowError);
    ImGui::SameLine(); ImGui::Checkbox("Auto-scroll", &outputAutoScroll);
    ImGui::SameLine(); ImGui::SetNextItemWidth(180);
    ImGui::InputTextWithHint("##outfilter", "filter", &outputFilter);
    ImGui::SameLine();
    bool copy = ImGui::Button("Copy");
    ImGui::BeginChild("##outlog", {0, 0}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    std::string copied;
    for (const auto& e : Log::History()) {
        int lv = (int)e.level;
        if (lv >= 4 ? !outputShowError : lv == 3 ? !outputShowWarn : !outputShowInfo) continue;
        if (!outputFilter.empty() && e.message.find(outputFilter) == std::string::npos) continue;
        ImGui::PushStyleColor(ImGuiCol_Text, LevelColor(lv));
        ImGui::Text("%s  %s  %s", e.timestamp.c_str(), LevelTag(lv), e.message.c_str());
        ImGui::PopStyleColor();
        if (copy) copied += e.timestamp + "  " + LevelTag(lv) + "  " + e.message + "\n";
    }
    if (copy) ImGui::SetClipboardText(copied.c_str());
    if (outputAutoScroll && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 4.0f) ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();
    ImGui::End();
}

void EditorApp::DrawProfiler() {
    if (!showProfiler) return;
    if (!ImGui::Begin("Profiler", &showProfiler)) { ImGui::End(); return; }
    ImGui::TextDisabled("CPU time per editor frame (vsync / swap wait excluded). Last %zu frames.", profiler.Frames());
    if (ImGui::BeginTable("##prof", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("Phase");
        ImGui::TableSetupColumn("Last ms");
        ImGui::TableSetupColumn("Avg ms");
        ImGui::TableSetupColumn("Max ms");
        ImGui::TableHeadersRow();
        for (int ph = 0; ph < PhaseCount; ++ph) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn(); ImGui::TextUnformatted(ProfilePhaseName(ph));
            ImGui::TableNextColumn(); ImGui::Text("%.2f", profiler.Last(ph));
            ImGui::TableNextColumn(); ImGui::Text("%.2f", profiler.Average(ph));
            ImGui::TableNextColumn(); ImGui::Text("%.2f", profiler.Max(ph));
        }
        ImGui::EndTable();
    }
    ImGui::Text("Frame rate: %.0f FPS (smoothed)   Entities: %d", fps, (int)scene.ObjectCount());
    static float buf[FrameProfiler::kHistory];
    size_t n = profiler.Copy(PhaseTotal, buf, FrameProfiler::kHistory);
    float top = profiler.Max(PhaseTotal);
    char overlay[48];
    std::snprintf(overlay, sizeof overlay, "%.2f ms", profiler.Last(PhaseTotal));
    ImGui::PlotLines("##frametime", buf, (int)n, 0, overlay, 0.0f, top > 1.0f ? top * 1.1f : 1.0f,
                     {ImGui::GetContentRegionAvail().x, 70});

    ImGui::SeparatorText("Renderer / memory");
    const PerfCounters& pc = Perf();
    ImGui::Text("Draw calls: %d   Triangles: %lld", pc.drawCalls, (long long)pc.triangles);
    ImGui::Text("Textures: %d (%s GPU est.)   Process memory: %s", pc.textureCount,
                FormatBytes(pc.textureBytes).c_str(), FormatBytes(ProcessMemoryBytes()).c_str());
    if (pc.gpuMs >= 0) ImGui::Text("GPU frame: %.2f ms", pc.gpuMs);
    else ImGui::TextDisabled("GPU frame: n/a (timer queries unsupported here, e.g. WebGL)");
    ImGui::Text("Asset loads: %d, %.1f ms total", pc.assetLoads, pc.assetLoadMsTotal);

    ImGui::SeparatorText("Runtime timers (ms/frame)");
    if (ImGui::BeginTable("##timers", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("Timer"); ImGui::TableSetupColumn("Last");
        ImGui::TableSetupColumn("Avg");   ImGui::TableSetupColumn("p95");
        ImGui::TableHeadersRow();
        for (const auto& [name, ser] : Timers().All()) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn(); ImGui::TextUnformatted(name.c_str());
            ImGui::TableNextColumn(); ImGui::Text("%.3f", ser.Last());
            ImGui::TableNextColumn(); ImGui::Text("%.3f", ser.Average());
            ImGui::TableNextColumn(); ImGui::Text("%.3f", ser.Percentile(0.95f));
        }
        ImGui::EndTable();
    }
    if (const Series* ph = Timers().Find("physics")) {
        static float pb[Series::kCap];
        int n2 = ph->Copy(pb, Series::kCap);
        ImGui::PlotLines("physics", pb, n2, 0, nullptr, 0.0f, FLT_MAX, {0, 40});
    }
    ImGui::End();
}

void EditorApp::DrawBuildLog() {
    if (!showBuildLog) return;
    if (!ImGui::Begin("Build Log", &showBuildLog)) { ImGui::End(); return; }
    bool active = buildLog.Active();
    std::string title = buildLog.Title();
    if (title.empty()) {
        ImGui::TextDisabled("No build has run yet. Use Project > Export Standalone, Compile Game, or the Build button.");
        ImGui::End();
        return;
    }
    if (active) ImGui::TextColored({0.92f, 0.71f, 0.24f, 1.0f}, "%s: running (%.1fs)", title.c_str(), buildLog.Seconds());
    else if (buildLog.Failed()) ImGui::TextColored({0.92f, 0.33f, 0.29f, 1.0f}, "%s: FAILED (%.1fs)", title.c_str(), buildLog.Seconds());
    else ImGui::TextColored({0.40f, 0.80f, 0.45f, 1.0f}, "%s: succeeded (%.1fs)", title.c_str(), buildLog.Seconds());
    ImGui::SameLine();
    if (ImGui::Button("Clear")) buildLog.Clear();
    if (!lastExportDir.empty()) { ImGui::SameLine(); ImGui::TextDisabled("Output: %s", lastExportDir.c_str()); }
    ImGui::BeginChild("##buildlines", {0, 0}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    for (const auto& l : buildLog.Lines()) {
        ImGui::PushStyleColor(ImGuiCol_Text, LevelColor(l.level));
        ImGui::TextUnformatted(l.text.c_str());
        ImGui::PopStyleColor();
    }
    if (active) ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();
    ImGui::End();
}

} // namespace strata
