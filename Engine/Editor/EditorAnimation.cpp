// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Animation workspace: timeline, keyframes, events, preview controls, state machines,
// blend spaces and animation libraries. Logic lives in Animation/AnimationTools.
#include "Editor/EditorApp.h"
#include "Animation/AnimationTools.h"
#include "Components/Component.h"
#include "Scene/GameObject.h"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace strata {

namespace {

struct AnimUi {
    AnimLibrary lib;
    int clip = -1, track = 0, key = -1, event = -1;
    float head = 0, speed = 1.0f;
    bool playing = false, loop = true;
    std::string path = "Assets/Animation/Library.animlib", status, newTrack = "Transform", newClip = "Clip";
    std::vector<std::string> log;
    int machine = -1, bspace = -1, state = -1, trans = -1;
    std::unique_ptr<AnimMachineRuntime> rt;
    std::string newParam = "speed";
    float paramVal = 0;
};
AnimUi g;

AnimClip* CurClip() { return g.clip >= 0 && g.clip < (int)g.lib.clips.size() ? &g.lib.clips[g.clip] : nullptr; }

void Note(const std::string& s) { g.status = s; }

void AddLog(const std::string& s) {
    g.log.push_back(s);
    if (g.log.size() > 40) g.log.erase(g.log.begin());
}

void DrawClipList(EditorApp& app) {
    GameObject* o = app.scene.PrimarySelection();
    Animator* an = o ? o->Get<Animator>() : nullptr;
    ImGui::SetNextItemWidth(160);
    ImGui::InputText("##nc", &g.newClip);
    ImGui::SameLine();
    if (ImGui::Button("New Clip")) {
        AnimClip c; c.name = g.newClip; c.length = 1.0f;
        g.lib.clips.push_back(c); g.clip = (int)g.lib.clips.size() - 1; g.track = 0; g.key = -1;
    }
    ImGui::SameLine();
    if (!an) ImGui::BeginDisabled();
    if (ImGui::Button("Import From Selected Animator")) {
        g.lib.clips.push_back(ClipFromAnimator(*an, o->name + "_anim"));
        g.clip = (int)g.lib.clips.size() - 1; g.track = 0; g.key = -1;
        Note("Imported " + o->name);
    }
    ImGui::SameLine();
    if (ImGui::Button("Apply To Selected Animator") && CurClip()) {
        ApplyClipToAnimator(*CurClip(), *an);
        app.MarkEdited();
        Note("Applied '" + CurClip()->name + "' to " + o->name + " (Transform track)");
    }
    if (!an) ImGui::EndDisabled();
    for (int i = 0; i < (int)g.lib.clips.size(); ++i) {
        if (ImGui::Selectable((g.lib.clips[i].name + "##clip" + std::to_string(i)).c_str(), g.clip == i, 0, ImVec2(180, 0))) {
            g.clip = i; g.track = 0; g.key = -1; g.event = -1; g.head = 0;
        }
        if (i + 1 < (int)g.lib.clips.size()) ImGui::SameLine();
    }
    ImGui::NewLine();
}

void DrawPreviewControls(AnimClip& c) {
    if (ImGui::Button(g.playing ? "Pause" : "Play")) g.playing = !g.playing;
    ImGui::SameLine();
    if (ImGui::Button("Stop")) { g.playing = false; g.head = 0; }
    ImGui::SameLine(); ImGui::Checkbox("Loop", &g.loop);
    ImGui::SameLine(); ImGui::SetNextItemWidth(90); ImGui::DragFloat("Speed", &g.speed, 0.02f, -4.0f, 4.0f);
    ImGui::SameLine(); ImGui::SetNextItemWidth(90); ImGui::DragFloat("Length", &c.length, 0.02f, 0.05f, 600.0f);
    ImGui::SameLine(); ImGui::Checkbox("Clip loops", &c.loop);
    if (g.playing) {
        float t0 = g.head;
        g.head += ImGui::GetIO().DeltaTime * g.speed;
        if (g.head > c.length || g.head < 0) {
            if (g.loop) { g.head = std::fmod(g.head, c.length); if (g.head < 0) g.head += c.length; }
            else { g.head = std::clamp(g.head, 0.0f, c.length); g.playing = false; }
        }
        for (auto& e : CollectEvents(c, t0, g.head)) AddLog("event: " + e.name + (e.arg.empty() ? "" : "(" + e.arg + ")"));
    }
    ImGui::SetNextItemWidth(-1);
    ImGui::SliderFloat("##head", &g.head, 0.0f, c.length, "%.3f s");
}

void DrawTimeline(AnimClip& c) {
    const float rowH = 22, labelW = 110;
    int rows = (int)c.tracks.size() + 1;   // +1 = events row
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = std::max(200.0f, ImGui::GetContentRegionAvail().x);
    float h = rowH * rows + 18;
    ImGui::InvisibleButton("##tl", ImVec2(w, h));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float x0 = p.x + labelW, x1 = p.x + w - 8, len = std::max(0.01f, c.length);
    auto X = [&](float t) { return x0 + (x1 - x0) * (t / len); };
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), IM_COL32(28, 28, 32, 255));
    // time ruler
    float step = len > 20 ? 5.0f : len > 8 ? 1.0f : len > 2 ? 0.5f : 0.1f;
    for (float t = 0; t <= len + 1e-4f; t += step) {
        dl->AddLine(ImVec2(X(t), p.y), ImVec2(X(t), p.y + h), IM_COL32(60, 60, 66, 255));
        char b[16]; snprintf(b, sizeof b, "%.1f", t);
        dl->AddText(ImVec2(X(t) + 2, p.y), IM_COL32(150, 150, 160, 255), b);
    }
    bool hovered = ImGui::IsItemHovered();
    ImVec2 m = ImGui::GetIO().MousePos;
    int pickTrack = -1, pickKey = -1, pickEvent = -1;
    for (int r = 0; r < (int)c.tracks.size(); ++r) {
        float y = p.y + 18 + r * rowH;
        dl->AddText(ImVec2(p.x + 4, y + 3), r == g.track ? IM_COL32(255, 220, 120, 255) : IM_COL32(200, 200, 205, 255), c.tracks[r].bone.c_str());
        for (int k = 0; k < (int)c.tracks[r].keys.size(); ++k) {
            ImVec2 cp(X(c.tracks[r].keys[k].time), y + rowH * 0.5f);
            bool sel = r == g.track && k == g.key;
            dl->AddQuadFilled(ImVec2(cp.x, cp.y - 6), ImVec2(cp.x + 6, cp.y), ImVec2(cp.x, cp.y + 6), ImVec2(cp.x - 6, cp.y),
                              sel ? IM_COL32(255, 200, 60, 255) : IM_COL32(120, 180, 255, 255));
            if (hovered && std::fabs(m.x - cp.x) < 7 && std::fabs(m.y - cp.y) < 8) { pickTrack = r; pickKey = k; }
        }
    }
    float ey = p.y + 18 + (rows - 1) * rowH;
    dl->AddText(ImVec2(p.x + 4, ey + 3), IM_COL32(200, 200, 205, 255), "Events");
    for (int e = 0; e < (int)c.events.size(); ++e) {
        ImVec2 cp(X(c.events[e].time), ey + rowH * 0.5f);
        dl->AddRectFilled(ImVec2(cp.x - 3, cp.y - 7), ImVec2(cp.x + 3, cp.y + 7), e == g.event ? IM_COL32(255, 200, 60, 255) : IM_COL32(240, 110, 110, 255));
        if (hovered && std::fabs(m.x - cp.x) < 6 && std::fabs(m.y - cp.y) < 9) pickEvent = e;
    }
    dl->AddLine(ImVec2(X(g.head), p.y), ImVec2(X(g.head), p.y + h), IM_COL32(255, 80, 80, 255), 2.0f);
    if (hovered && ImGui::IsMouseClicked(0)) {
        if (pickKey >= 0) { g.track = pickTrack; g.key = pickKey; g.event = -1; g.head = c.tracks[pickTrack].keys[pickKey].time; }
        else if (pickEvent >= 0) { g.event = pickEvent; g.key = -1; g.head = c.events[pickEvent].time; }
        else if (m.x >= x0) { g.head = std::clamp((m.x - x0) / (x1 - x0), 0.0f, 1.0f) * len; g.playing = false; }
    }
    // drag selected key / event
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(0) && m.x >= x0) {
        float t = std::clamp((m.x - x0) / (x1 - x0), 0.0f, 1.0f) * len;
        if (g.event >= 0 && g.event < (int)c.events.size()) c.events[g.event].time = t;
        else if (g.track < (int)c.tracks.size() && g.key >= 0 && g.key < (int)c.tracks[g.track].keys.size()) {
            c.tracks[g.track].keys[g.key].time = t; g.head = t;
        }
    }
    if (!ImGui::IsItemActive() && ImGui::IsMouseReleased(0)) {
        // re-sort after a drag; keep selection on the same key by time
        if (g.track < (int)c.tracks.size() && g.key >= 0 && g.key < (int)c.tracks[g.track].keys.size()) {
            float t = c.tracks[g.track].keys[g.key].time;
            c.SortKeys();
            auto& ks = c.tracks[g.track].keys;
            for (int i = 0; i < (int)ks.size(); ++i) if (ks[i].time == t) g.key = i;
        } else c.SortKeys();
    }
}

void DrawKeyInspector(AnimClip& c) {
    ImGui::SetNextItemWidth(160); ImGui::InputText("##nt", &g.newTrack);
    ImGui::SameLine();
    if (ImGui::Button("Add Track") && !g.newTrack.empty() && !c.FindTrack(g.newTrack)) {
        BoneTrack t; t.bone = g.newTrack; c.tracks.push_back(t); g.track = (int)c.tracks.size() - 1; g.key = -1;
    }
    ImGui::SameLine();
    if (ImGui::Button("Remove Track") && g.track >= 0 && g.track < (int)c.tracks.size()) {
        c.tracks.erase(c.tracks.begin() + g.track); g.track = 0; g.key = -1;
    }
    ImGui::SameLine();
    if (ImGui::Button("Fit Length")) c.RecomputeLength();
    if (g.track >= (int)c.tracks.size()) { ImGui::TextDisabled("No track. Add one above."); return; }
    BoneTrack& t = c.tracks[g.track];
    ImGui::Text("Track: %s", t.bone.c_str());
    ImGui::SameLine();
    if (ImGui::Button("Add Key At Playhead")) {
        Keyframe k; BonePose p = SampleTrack(t, g.head);
        k.time = g.head; k.position = p.position; k.scale = p.scale;
        t.keys.push_back(k); c.SortKeys();
        for (int i = 0; i < (int)t.keys.size(); ++i) if (t.keys[i].time == g.head) g.key = i;
    }
    ImGui::SameLine();
    if (ImGui::Button("Delete Key") && g.key >= 0 && g.key < (int)t.keys.size()) { t.keys.erase(t.keys.begin() + g.key); g.key = -1; }
    if (g.key >= 0 && g.key < (int)t.keys.size()) {
        Keyframe& k = t.keys[g.key];
        ImGui::DragFloat("Time", &k.time, 0.01f, 0.0f, c.length);
        ImGui::DragFloat3("Position", &k.position.x, 0.02f);
        ImGui::DragFloat3("Rotation", &k.euler.x, 0.5f);
        ImGui::DragFloat3("Scale", &k.scale.x, 0.01f);
        int ip = (int)k.interp;
        if (ImGui::Combo("Interpolation", &ip, "Step\0Linear\0Smooth\0")) k.interp = (Interp)ip;
    }
    // live readout of the sampled pose at the playhead
    BonePose s = SampleTrack(t, g.head);
    ImGui::TextDisabled("At %.2fs: pos (%.2f, %.2f, %.2f)", g.head, s.position.x, s.position.y, s.position.z);
    ImGui::InputText("Root motion bone", &c.rootBone);
    if (!c.rootBone.empty()) {
        Vec3 d = RootMotionDelta(c, 0.0f, g.head);
        ImGui::TextDisabled("Root motion 0 -> playhead: (%.2f, %.2f, %.2f)", d.x, d.y, d.z);
    }
}

void DrawEvents(AnimClip& c) {
    if (ImGui::Button("Add Event At Playhead")) {
        AnimEvent e; e.time = g.head; e.name = "event";
        c.events.push_back(e); c.SortKeys();
        for (int i = 0; i < (int)c.events.size(); ++i) if (c.events[i].time == g.head) g.event = i;
    }
    ImGui::SameLine();
    if (ImGui::Button("Delete Event") && g.event >= 0 && g.event < (int)c.events.size()) { c.events.erase(c.events.begin() + g.event); g.event = -1; }
    if (g.event >= 0 && g.event < (int)c.events.size()) {
        AnimEvent& e = c.events[g.event];
        ImGui::DragFloat("Event time", &e.time, 0.01f, 0.0f, c.length);
        ImGui::InputText("Event name", &e.name);
        ImGui::InputText("Event arg", &e.arg);
    }
    ImGui::TextDisabled("Fired during preview:");
    ImGui::BeginChild("##evlog", ImVec2(0, 70), true);
    for (auto& l : g.log) ImGui::TextUnformatted(l.c_str());
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();
}

void DrawBlendSpaces() {
    if (ImGui::Button("New Blend Space")) {
        BlendSpace b; b.name = "BlendSpace" + std::to_string(g.lib.blendSpaces.size() + 1);
        g.lib.blendSpaces.push_back(b); g.bspace = (int)g.lib.blendSpaces.size() - 1;
    }
    for (int i = 0; i < (int)g.lib.blendSpaces.size(); ++i) {
        ImGui::SameLine();
        if (ImGui::Selectable((g.lib.blendSpaces[i].name + "##bs" + std::to_string(i)).c_str(), g.bspace == i, 0, ImVec2(110, 0))) g.bspace = i;
    }
    if (g.bspace < 0 || g.bspace >= (int)g.lib.blendSpaces.size()) return;
    BlendSpace& b = g.lib.blendSpaces[g.bspace];
    ImGui::InputText("Name##bs", &b.name);
    ImGui::Checkbox("2D", &b.is2D);
    ImGui::SetNextItemWidth(100); ImGui::InputText("Param X", &b.paramX);
    if (b.is2D) { ImGui::SameLine(); ImGui::SetNextItemWidth(100); ImGui::InputText("Param Y", &b.paramY); }
    if (ImGui::Button("Add Sample")) { BlendSample s; if (!g.lib.clips.empty()) s.clip = g.lib.clips[0].name; b.samples.push_back(s); }
    int del = -1;
    for (int i = 0; i < (int)b.samples.size(); ++i) {
        ImGui::PushID(i);
        BlendSample& s = b.samples[i];
        ImGui::SetNextItemWidth(70); ImGui::DragFloat("x", &s.x, 0.02f);
        if (b.is2D) { ImGui::SameLine(); ImGui::SetNextItemWidth(70); ImGui::DragFloat("y", &s.y, 0.02f); }
        ImGui::SameLine(); ImGui::SetNextItemWidth(140);
        if (ImGui::BeginCombo("clip", s.clip.c_str())) {
            for (auto& cl : g.lib.clips) if (ImGui::Selectable(cl.name.c_str(), cl.name == s.clip)) s.clip = cl.name;
            ImGui::EndCombo();
        }
        ImGui::SameLine(); if (ImGui::SmallButton("X")) del = i;
        ImGui::PopID();
    }
    if (del >= 0) b.samples.erase(b.samples.begin() + del);
    static float px = 0, py = 0;
    ImGui::DragFloat("Preview X", &px, 0.02f);
    if (b.is2D) ImGui::DragFloat("Preview Y", &py, 0.02f);
    for (auto& [idx, w] : BlendSpaceWeights(b, px, py))
        if (idx >= 0 && idx < (int)b.samples.size()) ImGui::Text("%s  weight %.2f", b.samples[idx].clip.c_str(), w);
}

const char* OpName(CondOp o) {
    switch (o) { case CondOp::Greater: return ">"; case CondOp::Less: return "<"; case CondOp::Equal: return "==";
                 case CondOp::NotEqual: return "!="; case CondOp::True: return "is true"; default: return "is false"; }
}

bool StateCombo(const char* label, const AnimStateMachine& m, std::string& v, bool allowAny) {
    bool ch = false;
    if (ImGui::BeginCombo(label, v.c_str())) {
        if (allowAny && ImGui::Selectable("*", v == "*")) { v = "*"; ch = true; }
        for (auto& s : m.states) if (ImGui::Selectable(s.name.c_str(), v == s.name)) { v = s.name; ch = true; }
        ImGui::EndCombo();
    }
    return ch;
}

void DrawMachines() {
    if (ImGui::Button("New Machine")) {
        AnimStateMachine m; m.name = "Machine" + std::to_string(g.lib.machines.size() + 1);
        g.lib.machines.push_back(m); g.machine = (int)g.lib.machines.size() - 1; g.rt.reset();
    }
    for (int i = 0; i < (int)g.lib.machines.size(); ++i) {
        ImGui::SameLine();
        if (ImGui::Selectable((g.lib.machines[i].name + "##m" + std::to_string(i)).c_str(), g.machine == i, 0, ImVec2(110, 0))) { g.machine = i; g.rt.reset(); }
    }
    if (g.machine < 0 || g.machine >= (int)g.lib.machines.size()) return;
    AnimStateMachine& m = g.lib.machines[g.machine];
    ImGui::InputText("Name##m", &m.name);
    StateCombo("Entry state", m, m.entry, false);

    if (ImGui::CollapsingHeader("States", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::Button("Add State")) { AnimState s; s.name = "State" + std::to_string(m.states.size() + 1); m.states.push_back(s); if (m.entry.empty()) m.entry = s.name; }
        int del = -1;
        for (int i = 0; i < (int)m.states.size(); ++i) {
            ImGui::PushID(i);
            AnimState& s = m.states[i];
            ImGui::SetNextItemWidth(110); ImGui::InputText("##n", &s.name);
            ImGui::SameLine(); ImGui::Checkbox("BlendSpace", &s.isBlendSpace);
            ImGui::SameLine(); ImGui::SetNextItemWidth(140);
            if (ImGui::BeginCombo("##c", s.clip.c_str())) {
                if (s.isBlendSpace) { for (auto& b : g.lib.blendSpaces) if (ImGui::Selectable(b.name.c_str(), b.name == s.clip)) s.clip = b.name; }
                else for (auto& cl : g.lib.clips) if (ImGui::Selectable(cl.name.c_str(), cl.name == s.clip)) s.clip = cl.name;
                ImGui::EndCombo();
            }
            ImGui::SameLine(); ImGui::SetNextItemWidth(60); ImGui::DragFloat("spd", &s.speed, 0.01f, 0.0f, 8.0f);
            ImGui::SameLine(); if (ImGui::SmallButton("X")) del = i;
            ImGui::PopID();
        }
        if (del >= 0) m.states.erase(m.states.begin() + del);
    }
    if (ImGui::CollapsingHeader("Parameters", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SetNextItemWidth(120); ImGui::InputText("##np", &g.newParam);
        ImGui::SameLine();
        if (ImGui::Button("Add Param") && !g.newParam.empty()) m.params[g.newParam] = 0;
        std::string rm;
        for (auto& [k, v] : m.params) {
            ImGui::PushID(k.c_str());
            ImGui::SetNextItemWidth(120); ImGui::DragFloat(k.c_str(), &v, 0.02f);
            ImGui::SameLine(); if (ImGui::SmallButton("X")) rm = k;
            ImGui::PopID();
        }
        if (!rm.empty()) m.params.erase(rm);
    }
    if (ImGui::CollapsingHeader("Transitions", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::Button("Add Transition")) { Transition t; t.from = m.entry; if (!m.states.empty()) t.to = m.states.back().name; m.transitions.push_back(t); }
        int del = -1;
        for (int i = 0; i < (int)m.transitions.size(); ++i) {
            ImGui::PushID(i);
            Transition& t = m.transitions[i];
            ImGui::Separator();
            ImGui::SetNextItemWidth(110); StateCombo("from", m, t.from, true);
            ImGui::SameLine(); ImGui::SetNextItemWidth(110); StateCombo("to", m, t.to, false);
            ImGui::SameLine(); ImGui::SetNextItemWidth(60); ImGui::DragFloat("fade", &t.duration, 0.01f, 0.0f, 5.0f);
            ImGui::SameLine(); if (ImGui::SmallButton("X")) del = i;
            ImGui::Checkbox("Exit time", &t.hasExitTime);
            if (t.hasExitTime) { ImGui::SameLine(); ImGui::SetNextItemWidth(80); ImGui::DragFloat("at", &t.exitTime, 0.01f, 0.0f, 1.0f); }
            int dc = -1;
            for (int j = 0; j < (int)t.conditions.size(); ++j) {
                ImGui::PushID(j);
                Condition& c = t.conditions[j];
                ImGui::SetNextItemWidth(100);
                if (ImGui::BeginCombo("##p", c.param.c_str())) {
                    for (auto& [k, v] : m.params) if (ImGui::Selectable(k.c_str(), k == c.param)) c.param = k;
                    ImGui::EndCombo();
                }
                ImGui::SameLine(); ImGui::SetNextItemWidth(80);
                if (ImGui::BeginCombo("##o", OpName(c.op))) {
                    for (CondOp o : {CondOp::Greater, CondOp::Less, CondOp::Equal, CondOp::NotEqual, CondOp::True, CondOp::False})
                        if (ImGui::Selectable(OpName(o), c.op == o)) c.op = o;
                    ImGui::EndCombo();
                }
                if (c.op != CondOp::True && c.op != CondOp::False) { ImGui::SameLine(); ImGui::SetNextItemWidth(70); ImGui::DragFloat("##v", &c.value, 0.02f); }
                ImGui::SameLine(); if (ImGui::SmallButton("x")) dc = j;
                ImGui::PopID();
            }
            if (dc >= 0) t.conditions.erase(t.conditions.begin() + dc);
            if (ImGui::SmallButton("+ Condition")) { Condition c; if (!m.params.empty()) c.param = m.params.begin()->first; t.conditions.push_back(c); }
            ImGui::PopID();
        }
        if (del >= 0) m.transitions.erase(m.transitions.begin() + del);
    }
    // Live runtime preview: drives the real state machine with the params below.
    if (ImGui::CollapsingHeader("Live Preview", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::Button(g.rt ? "Restart" : "Start")) g.rt = std::make_unique<AnimMachineRuntime>(&g.lib, &m);
        if (g.rt) {
            ImGui::SameLine(); if (ImGui::Button("Stop##rt")) g.rt.reset();
        }
        if (g.rt) {
            for (auto& [k, v] : m.params) {
                float cur = g.rt->Param(k);
                ImGui::SetNextItemWidth(160);
                if (ImGui::DragFloat((k + "##live").c_str(), &cur, 0.02f)) g.rt->SetParam(k, cur);
            }
            g.rt->Update(ImGui::GetIO().DeltaTime);
            for (auto& e : g.rt->firedEvents) AddLog("machine event: " + e.name);
            ImGui::Text("State: %s   (from %s, fade %.0f%%)", g.rt->current.c_str(), g.rt->previous.empty() ? "-" : g.rt->previous.c_str(), g.rt->fade * 100);
            ImGui::Text("Root delta: (%.3f, %.3f, %.3f)", g.rt->rootDelta.x, g.rt->rootDelta.y, g.rt->rootDelta.z);
            Pose p = g.rt->CurrentPose();
            for (auto& [bone, bp] : p) ImGui::TextDisabled("%s  pos (%.2f, %.2f, %.2f)", bone.c_str(), bp.position.x, bp.position.y, bp.position.z);
        }
    }
}

void DrawLibrary() {
    ImGui::InputText("Library name", &g.lib.name);
    ImGui::InputText("File", &g.path);
    if (ImGui::Button("Save")) Note(SaveAnimLibrary(g.path, g.lib) ? "Saved " + g.path : "Save failed: " + g.path);
    ImGui::SameLine();
    if (ImGui::Button("Load")) {
        AnimLibrary l;
        if (LoadAnimLibrary(g.path, l)) {
            g.lib = std::move(l); g.clip = g.lib.clips.empty() ? -1 : 0; g.track = 0; g.key = g.event = -1;
            g.machine = g.bspace = -1; g.rt.reset(); g.head = 0;
            Note("Loaded " + g.path);
        } else Note("Load failed: " + g.path);
    }
    ImGui::SameLine();
    if (ImGui::Button("Delete Selected Clip") && CurClip()) { g.lib.clips.erase(g.lib.clips.begin() + g.clip); g.clip = g.lib.clips.empty() ? -1 : 0; g.key = g.event = -1; g.rt.reset(); }
    ImGui::Text("%d clips, %d blend spaces, %d state machines", (int)g.lib.clips.size(), (int)g.lib.blendSpaces.size(), (int)g.lib.machines.size());
}

} // namespace

void EditorApp::DrawAnimationEditor() {
    if (!showAnimationEditor) return;
    ImGui::SetNextWindowSize(ImVec2(760, 640), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Animation", &showAnimationEditor)) { ImGui::End(); return; }
    DrawClipList(*this);
    if (!g.status.empty()) ImGui::TextDisabled("%s", g.status.c_str());
    if (ImGui::BeginTabBar("##animtabs")) {
        if (ImGui::BeginTabItem("Timeline")) {
            if (AnimClip* c = CurClip()) {
                ImGui::InputText("Clip name", &c->name);
                DrawPreviewControls(*c);
                DrawTimeline(*c);
                DrawKeyInspector(*c);
                ImGui::Separator();
                DrawEvents(*c);
            } else ImGui::TextDisabled("Create or import a clip to begin.");
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("State Machines")) { DrawMachines(); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Blend Spaces")) { DrawBlendSpaces(); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Library")) { DrawLibrary(); ImGui::EndTabItem(); }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

} // namespace strata
