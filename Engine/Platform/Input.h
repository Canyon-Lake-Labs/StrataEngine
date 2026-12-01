// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/Math.h"
#include <string>
#include <array>
#include <vector>

namespace strata {

class Window;

enum class Key : int {
    Unknown = -1,
    Space = 32, Apostrophe = 39, Comma = 44, Minus = 45, Period = 46, Slash = 47,
    Num0 = 48, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
    Semicolon = 59, Equal = 61,
    A = 65, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    LeftBracket = 91, Backslash = 92, RightBracket = 93, GraveAccent = 96,
    Escape = 256, Enter = 257, Tab = 258, Backspace = 259, Insert = 260, Delete = 261,
    Right = 262, Left = 263, Down = 264, Up = 265, PageUp = 266, PageDown = 267,
    Home = 268, End = 269, CapsLock = 280, ScrollLock = 281, NumLock = 282,
    PrintScreen = 283, Pause = 284, F1 = 290, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    LeftShift = 340, LeftControl = 341, LeftAlt = 342, LeftSuper = 343,
    RightShift = 344, RightControl = 345, RightAlt = 346, RightSuper = 347,
    Menu = 348, Count = 512
};

enum class MouseButton : int { Left = 0, Right = 1, Middle = 2, Count = 8 };

class Input {
public:
    static void Attach(Window* window);
    static void BeginFrame();
    static void EndFrame();
    static void Reset();

    static bool IsKeyDown(Key key);
    static bool IsKeyPressed(Key key);
    static bool IsKeyReleased(Key key);
    static bool IsMouseDown(MouseButton button);
    static bool IsMousePressed(MouseButton button);
    static bool IsMouseReleased(MouseButton button);
    static Vec2 MousePosition();
    static Vec2 MouseDelta();   // scaled by SetMouseSensitivity()
    static void SetMouseSensitivity(float s);   // player option; 1 = unscaled
    static float MouseSensitivity();
    static Vec2 ScrollDelta();
    static float MouseX();
    static float MouseY();
    static void SetMouseCaptured(bool captured);
    static bool IsMouseCaptured();
    static bool IsWindowFocused();
    static bool AnyKeyDown();

    // Gameplay gate. While blocked, every gameplay-facing query (keys, buttons,
    // mouse delta, scroll) reports nothing, so Lua bindings and WeaponSystem see
    // no input. Raw state keeps updating so unblocking is seamless. The editor
    // sets this from the Game View hover/focus state; StrataPlayer never does.
    static void SetGameplayBlocked(bool blocked);
    static bool GameplayBlocked();

    static void OnKey(int key, int scancode, int action, int mods);
    static void OnMouseButton(int button, int action, int mods);
    static void OnCursorPos(double x, double y);
    static void OnScroll(double dx, double dy);
    static void OnWindowFocus(bool focused);

    static const char* KeyName(Key key);
    static std::string KeyChordName(Key key);

private:
    static void InstallCallbacks();
    static float s_mouseSensitivity;
    static std::array<bool, (size_t)Key::Count> s_down;
    static std::array<bool, (size_t)Key::Count> s_prev;
    static std::array<bool, (size_t)MouseButton::Count> s_mouseDown;
    static std::array<bool, (size_t)MouseButton::Count> s_mouseButtonPrev;
    static Vec2 s_mouse;
    static Vec2 s_mousePrev;
    static Vec2 s_scroll;
    static bool s_focused;
    static bool s_captured;
    static bool s_gameplayBlocked;
    static bool s_firstMouse;
    static Window* s_window;
};

} // namespace strata
