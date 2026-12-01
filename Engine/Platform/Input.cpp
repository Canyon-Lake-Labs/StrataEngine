// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Platform/Input.h"
#include "Platform/Window.h"
#include <GLFW/glfw3.h>
#include <cstring>

namespace strata {

std::array<bool, (size_t)Key::Count> Input::s_down{};
std::array<bool, (size_t)Key::Count> Input::s_prev{};
std::array<bool, (size_t)MouseButton::Count> Input::s_mouseDown{};
std::array<bool, (size_t)MouseButton::Count> Input::s_mouseButtonPrev{};
float Input::s_mouseSensitivity = 1.0f;
Vec2 Input::s_mouse;
Vec2 Input::s_mousePrev;
Vec2 Input::s_scroll;
bool Input::s_focused = true;
bool Input::s_captured = false;
bool Input::s_gameplayBlocked = false;
bool Input::s_firstMouse = true;
Window* Input::s_window = nullptr;

void Input::Attach(Window* window) {
    s_window = window;
    s_down.fill(false);
    s_prev.fill(false);
    s_mouseDown.fill(false);
    s_mouseButtonPrev.fill(false);
    s_mouse = s_mousePrev = Vec2();
    s_scroll = Vec2();
    s_firstMouse = true;
    InstallCallbacks();
}

void Input::InstallCallbacks() {
    if (!s_window || !s_window->Handle()) return;
    GLFWwindow* w = s_window->Handle();
    glfwSetKeyCallback(w, [](GLFWwindow*, int key, int sc, int action, int mods) {
        Input::OnKey(key, sc, action, mods);
    });
    glfwSetMouseButtonCallback(w, [](GLFWwindow*, int button, int action, int mods) {
        Input::OnMouseButton(button, action, mods);
    });
    glfwSetCursorPosCallback(w, [](GLFWwindow*, double x, double y) {
        Input::OnCursorPos(x, y);
    });
    glfwSetScrollCallback(w, [](GLFWwindow*, double dx, double dy) {
        Input::OnScroll(dx, dy);
    });
}

void Input::BeginFrame() {
    // Input states are carried from the event pump; previous-frame state is
    // committed in EndFrame so press/release edges survive the whole frame.
}

void Input::EndFrame() {
    s_prev = s_down;
    s_mouseButtonPrev = s_mouseDown;
    s_mousePrev = s_mouse;
    s_scroll = Vec2();
}

void Input::Reset() {
    s_down.fill(false);
    s_prev.fill(false);
    s_mouseDown.fill(false);
    s_mouseButtonPrev.fill(false);
    s_scroll = Vec2();
}

bool Input::IsKeyDown(Key key) { return !s_gameplayBlocked && s_down[(size_t)key]; }
bool Input::IsKeyPressed(Key key) { return !s_gameplayBlocked && s_down[(size_t)key] && !s_prev[(size_t)key]; }
bool Input::IsKeyReleased(Key key) { return !s_gameplayBlocked && !s_down[(size_t)key] && s_prev[(size_t)key]; }
bool Input::IsMouseDown(MouseButton b) { return !s_gameplayBlocked && s_mouseDown[(size_t)b]; }
bool Input::IsMousePressed(MouseButton b) { return !s_gameplayBlocked && s_mouseDown[(size_t)b] && !s_mouseButtonPrev[(size_t)b]; }
bool Input::IsMouseReleased(MouseButton b) { return !s_gameplayBlocked && !s_mouseDown[(size_t)b] && s_mouseButtonPrev[(size_t)b]; }
Vec2 Input::MousePosition() { return s_mouse; }
Vec2 Input::MouseDelta() { return s_gameplayBlocked ? Vec2() : (s_mouse - s_mousePrev) * s_mouseSensitivity; }
void Input::SetMouseSensitivity(float s) { s_mouseSensitivity = s < 0.05f ? 0.05f : (s > 8.0f ? 8.0f : s); }
float Input::MouseSensitivity() { return s_mouseSensitivity; }
Vec2 Input::ScrollDelta() { return s_gameplayBlocked ? Vec2() : s_scroll; }
float Input::MouseX() { return s_mouse.x; }
float Input::MouseY() { return s_mouse.y; }
bool Input::IsWindowFocused() { return s_focused; }
bool Input::IsMouseCaptured() { return s_captured; }
bool Input::AnyKeyDown() {
    if (s_gameplayBlocked) return false;
    for (bool d : s_down) if (d) return true;
    return false;
}

void Input::SetGameplayBlocked(bool blocked) { s_gameplayBlocked = blocked; }
bool Input::GameplayBlocked() { return s_gameplayBlocked; }

void Input::SetMouseCaptured(bool captured) {
    s_captured = captured;
    if (s_window) s_window->SetCursorMode(captured ? 2 : 0);
    s_firstMouse = true;
}

void Input::OnKey(int key, int, int action, int) {
    if (key < 0 || key >= (int)Key::Count) return;
    if (action == GLFW_PRESS) s_down[(size_t)key] = true;
    else if (action == GLFW_RELEASE) s_down[(size_t)key] = false;
}

void Input::OnMouseButton(int button, int action, int) {
    if (button < 0 || button >= (int)MouseButton::Count) return;
    if (action == GLFW_PRESS) s_mouseDown[(size_t)button] = true;
    else if (action == GLFW_RELEASE) s_mouseDown[(size_t)button] = false;
}

void Input::OnCursorPos(double x, double y) {
    s_mouse = Vec2((float)x, (float)y);
    if (s_firstMouse) { s_mousePrev = s_mouse; s_firstMouse = false; }
}

void Input::OnScroll(double dx, double dy) { s_scroll = s_scroll + Vec2((float)dx, (float)dy); }
void Input::OnWindowFocus(bool focused) {
    s_focused = focused;
    if (!focused) { s_down.fill(false); s_mouseDown.fill(false); }
}

const char* Input::KeyName(Key key) {
    switch (key) {
        case Key::Space: return "Space";
        case Key::Escape: return "Esc";
        case Key::Enter: return "Enter";
        case Key::Tab: return "Tab";
        case Key::Backspace: return "Backspace";
        case Key::Delete: return "Delete";
        case Key::LeftShift: return "LShift";
        case Key::LeftControl: return "LCtrl";
        case Key::LeftAlt: return "LAlt";
        case Key::Up: return "Up"; case Key::Down: return "Down";
        case Key::Left: return "Left"; case Key::Right: return "Right";
        case Key::GraveAccent: return "~";
        default: break;
    }
    static thread_local char buf[16];
    int k = (int)key;
    if (k >= 32 && k < 128) { buf[0] = (char)k; buf[1] = 0; return buf; }
    if (k >= (int)Key::F1 && k <= (int)Key::F12) {
        snprintf(buf, sizeof(buf), "F%d", k - (int)Key::F1 + 1);
        return buf;
    }
    snprintf(buf, sizeof(buf), "Key%d", k);
    return buf;
}

std::string Input::KeyChordName(Key key) { return KeyName(key); }

} // namespace strata
