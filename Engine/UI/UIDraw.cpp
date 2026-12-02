// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "UI/UIDraw.h"
#include "Renderer/Texture.h"
#include <imgui.h>
#include <map>
#include <memory>

namespace strata {

namespace {
std::map<std::string, std::unique_ptr<Texture>>& Cache() {
    static std::map<std::string, std::unique_ptr<Texture>> c;
    return c;
}
const Texture* ImageFor(const std::string& path) {
    if (path.empty()) return nullptr;
    auto& c = Cache();
    auto it = c.find(path);
    if (it == c.end()) {
        auto t = std::make_unique<Texture>();
        if (!t->LoadFromFile(path)) t.reset();   // cached as missing so we do not retry every frame
        it = c.emplace(path, std::move(t)).first;
    }
    return it->second.get();
}
ImU32 Col(const UIColor& c) { return ImGui::ColorConvertFloat4ToU32(ImVec4(c.r, c.g, c.b, c.a)); }
} // namespace

void UIClearImageCache() { Cache().clear(); }

void UIDrawToImGui(ImDrawList* dl, const std::vector<UIDraw>& draws, float ox, float oy, float w, float h) {
    if (!dl || draws.empty()) return;
    dl->PushClipRect(ImVec2(ox, oy), ImVec2(ox + w, oy + h), true);
    int clips = 0;
    for (const UIDraw& d : draws) {
        ImVec2 a(ox + d.r.x, oy + d.r.y), b(a.x + d.r.w, a.y + d.r.h);
        switch (d.kind) {
            case UIDraw::Kind::ClipPush:
                dl->PushClipRect(a, b, true); ++clips; break;
            case UIDraw::Kind::ClipPop:
                if (clips > 0) { dl->PopClipRect(); --clips; }
                break;
            case UIDraw::Kind::Rect:
                if (d.fill.a > 0) dl->AddRectFilled(a, b, Col(d.fill), d.rounding);
                if (d.borderSize > 0 && d.border.a > 0) dl->AddRect(a, b, Col(d.border), d.rounding, 0, d.borderSize);
                break;
            case UIDraw::Kind::Image: {
                const Texture* t = ImageFor(d.image);
                if (t && t->Id()) dl->AddImage((ImTextureID)(intptr_t)t->Id(), a, b, ImVec2(0, 0), ImVec2(1, 1), Col(d.fill));
                else {   // missing image: visible placeholder so it is noticed
                    dl->AddRectFilled(a, b, IM_COL32(60, 60, 70, 180), d.rounding);
                    dl->AddLine(a, b, IM_COL32(200, 80, 80, 200)); dl->AddLine(ImVec2(a.x, b.y), ImVec2(b.x, a.y), IM_COL32(200, 80, 80, 200));
                }
                break;
            }
            case UIDraw::Kind::Text: {
                if (d.text.empty()) break;
                ImFont* font = ImGui::GetFont();
                ImVec2 sz = font->CalcTextSizeA(d.fontSize, 1e9f, 0.0f, d.text.c_str());
                float x = a.x;
                if (d.align == 1) x = a.x + (d.r.w - sz.x) * 0.5f;
                else if (d.align == 2) x = b.x - sz.x;
                float y = a.y + (d.r.h - sz.y) * 0.5f;
                dl->AddText(font, d.fontSize, ImVec2(x, y), Col(d.fill), d.text.c_str());
                break;
            }
        }
    }
    while (clips-- > 0) dl->PopClipRect();
    dl->PopClipRect();
}

UIInput UIGatherInput(float ox, float oy, bool active, bool allowKeys) {
    UIInput in;
    ImGuiIO& io = ImGui::GetIO();
    if (active) {
        in.mx = io.MousePos.x - ox; in.my = io.MousePos.y - oy;
        in.down = ImGui::IsMouseDown(0);
        in.pressed = ImGui::IsMouseClicked(0);
        in.released = ImGui::IsMouseReleased(0);
        in.wheel = io.MouseWheel;
    }
    if (allowKeys) {
        for (int i = 0; i < io.InputQueueCharacters.Size; ++i) {
            ImWchar c = io.InputQueueCharacters[i];
            if (c >= 32 && c < 127) in.typed += (char)c;
        }
        in.backspace = ImGui::IsKeyPressed(ImGuiKey_Backspace);
        in.enter = ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);
    }
    return in;
}

} // namespace strata
