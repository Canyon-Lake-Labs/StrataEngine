// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Editor/EditorPrefs.h"
#include <cstdlib>
#include <sstream>

namespace strata {

namespace {
// Parses a float and only accepts it when the whole value is numeric and in range.
void ReadFloat(const std::string& v, float lo, float hi, float& out) {
    char* end = nullptr;
    double d = std::strtod(v.c_str(), &end);
    if (end == v.c_str() || *end != '\0') return;
    if (d >= lo && d <= hi) out = (float)d;
}
void ReadBool(const std::string& v, bool& out) {
    if (v == "1" || v == "true") out = true;
    else if (v == "0" || v == "false") out = false;
}
} // namespace

EditorPrefs ParseEditorPrefs(const std::string& text) {
    EditorPrefs p;
    std::istringstream ss(text);
    std::string line;
    while (std::getline(ss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        if (k == "arrowLookSpeed") ReadFloat(v, 0.1f, 5.0f, p.arrowLookSpeed);
        else if (k == "theme") { float t = -1; ReadFloat(v, 0, 2, t); if (t == 0 || t == 1 || t == 2) p.theme = (int)t; }
        else if (k == "accentR") ReadFloat(v, 0, 1, p.accent[0]);
        else if (k == "accentG") ReadFloat(v, 0, 1, p.accent[1]);
        else if (k == "accentB") ReadFloat(v, 0, 1, p.accent[2]);
        else if (k == "hideTooltips") ReadBool(v, p.hideTooltips);
        else if (k == "showFps") ReadBool(v, p.showFps);
        else if (k == "snapEnabled") ReadBool(v, p.snapEnabled);
        else if (k == "snapStep") ReadFloat(v, 0.001f, 1000.0f, p.snapStep);
        else if (k == "angleStep") ReadFloat(v, 0.1f, 180.0f, p.angleStep);
        else if (k == "uiScale") ReadFloat(v, 0.5f, 3.0f, p.uiScale);
        else if (k == "workspace") { if (!v.empty() && v.size() <= 64) p.workspace = v; }
        else if (k == "showHierarchy") ReadBool(v, p.showHierarchy);
        else if (k == "showInspector") ReadBool(v, p.showInspector);
        else if (k == "showBrowser") ReadBool(v, p.showBrowser);
        else if (k == "showViewportTools") ReadBool(v, p.showViewportTools);
    }
    return p;
}

std::string SerializeEditorPrefs(const EditorPrefs& p) {
    std::ostringstream o;
    auto b = [](bool v) { return v ? "1" : "0"; };
    o << "arrowLookSpeed=" << p.arrowLookSpeed << "\n"
      << "theme=" << p.theme << "\n"
      << "accentR=" << p.accent[0] << "\naccentG=" << p.accent[1] << "\naccentB=" << p.accent[2] << "\n"
      << "hideTooltips=" << b(p.hideTooltips) << "\n"
      << "showFps=" << b(p.showFps) << "\n"
      << "snapEnabled=" << b(p.snapEnabled) << "\n"
      << "snapStep=" << p.snapStep << "\n"
      << "angleStep=" << p.angleStep << "\n"
      << "uiScale=" << p.uiScale << "\n"
      << "workspace=" << p.workspace << "\n"
      << "showHierarchy=" << b(p.showHierarchy) << "\n"
      << "showInspector=" << b(p.showInspector) << "\n"
      << "showBrowser=" << b(p.showBrowser) << "\n"
      << "showViewportTools=" << b(p.showViewportTools) << "\n";
    return o.str();
}

} // namespace strata
