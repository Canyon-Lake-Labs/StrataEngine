// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// In-game developer console for compiled games: toggled with ~, Source-style commands.
// Cheat commands (noclip, god, notarget, ...) need `sv_cheats 1`.
#pragma once

#include <string>
#include <vector>

namespace strata {

class Runtime;
class Scene;

class GameConsole {
public:
    bool Open() const { return m_open; }
    void Toggle() { m_open = !m_open; m_focus = m_open; }
    void Draw(Runtime& rt, Scene& scene);
    void Exec(Runtime& rt, Scene& scene, const std::string& line);
    bool ConsumeRestart() { bool r = m_restart; m_restart = false; return r; }
    bool ShowFps() const { return m_showFps; }
    void Print(const std::string& s) { m_lines.push_back(s); m_scroll = true; }

private:
    bool m_open = false, m_focus = false, m_scroll = false, m_showFps = false, m_restart = false;
    std::string m_input;
    std::vector<std::string> m_lines;
    std::vector<std::string> m_history;
    int m_histPos = -1;
};

} // namespace strata
