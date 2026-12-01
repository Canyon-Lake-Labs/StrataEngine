// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <string>
#include <functional>
#include <cstdint>

struct GLFWwindow;

namespace strata {

struct WindowDesc {
    std::string title = "Strata Engine";
    int width = 1600;
    int height = 900;
    bool vsync = true;
    bool maximized = false;
    bool resizable = true;
    int samples = 4;
};

class Window {
public:
    Window() = default;
    ~Window();

    bool Create(const WindowDesc& desc);
    void Destroy();

    void PollEvents();
    void SwapBuffers();
    bool ShouldClose() const;
    void RequestClose();

    void SetTitle(const std::string& title);
    void SetVSync(bool enabled);
    bool GetVSync() const { return m_vsync; }
    void SetFullscreen(bool fullscreen);
    bool IsFullscreen() const { return m_fullscreen; }
    // Resizes the window client area (windowed mode only; ignored while fullscreen).
    void SetWindowedSize(int width, int height);
    void Maximize();
    void SetCursorMode(int mode); // 0 normal, 1 hidden, 2 disabled (mapped to GLFW internally)
    int GetCursorMode() const { return m_cursorMode; }

    int Width() const { return m_width; }
    int Height() const { return m_height; }
    int FramebufferWidth() const { return m_fbWidth; }
    int FramebufferHeight() const { return m_fbHeight; }
    float ContentScale() const { return m_contentScale; }
    float Aspect() const { return m_fbHeight > 0 ? (float)m_fbWidth / (float)m_fbHeight : 1.0f; }
    GLFWwindow* Handle() const { return m_window; }
    double Time() const;

    static bool InitializePlatform();
    static void ShutdownPlatform();
    static bool IsPlatformInitialized();

    std::function<void(int, int)> OnFramebufferResize;
    std::function<void(int, int)> OnWindowResize;
    std::function<void(bool)> OnFocusChanged;

private:
    static void FramebufferCallback(GLFWwindow*, int, int);
    static void WindowSizeCallback(GLFWwindow*, int, int);
    static void FocusCallback(GLFWwindow*, int);
    static void ErrorCallback(int, const char*);

    GLFWwindow* m_window = nullptr;
    int m_width = 0, m_height = 0, m_fbWidth = 0, m_fbHeight = 0;
    float m_contentScale = 1.0f;
    bool m_vsync = true;
    bool m_fullscreen = false;
    int m_cursorMode = 0;
    int m_savedX = 0, m_savedY = 0, m_savedW = 0, m_savedH = 0;
};

} // namespace strata
