// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Platform/Window.h"
#include "Platform/Input.h"
#include "Core/Log.h"

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <vector>
#include <cstring>

namespace strata {

static bool g_platformInitialized = false;
static Window* g_windowInstance = nullptr;

bool Window::InitializePlatform() {
    if (g_platformInitialized) return true;
    glfwSetErrorCallback(ErrorCallback);
    if (!glfwInit()) {
        STRATA_FATAL("Failed to initialize GLFW platform layer");
        return false;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
    g_platformInitialized = true;
    return true;
}

void Window::ShutdownPlatform() {
    if (g_platformInitialized) {
        glfwTerminate();
        g_platformInitialized = false;
    }
}

bool Window::IsPlatformInitialized() { return g_platformInitialized; }

void Window::ErrorCallback(int code, const char* description) {
    STRATA_ERROR("GLFW error {}: {}", code, description ? description : "unknown");
}

Window::~Window() { Destroy(); }

bool Window::Create(const WindowDesc& desc) {
    if (!InitializePlatform()) return false;
    m_vsync = desc.vsync;

    glfwDefaultWindowHints();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_SAMPLES, desc.samples);
    glfwWindowHint(GLFW_RESIZABLE, desc.resizable ? GLFW_TRUE : GLFW_FALSE);
    glfwWindowHint(GLFW_MAXIMIZED, desc.maximized ? GLFW_TRUE : GLFW_FALSE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_TRUE);
#ifndef NDEBUG
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
#endif

    m_window = glfwCreateWindow(desc.width, desc.height, desc.title.c_str(), nullptr, nullptr);
    if (!m_window) {
        STRATA_FATAL("Failed to create Strata Engine window");
        return false;
    }

    g_windowInstance = this;
    glfwSetWindowUserPointer(m_window, this);
    glfwMakeContextCurrent(m_window);

    int version = gladLoadGL(glfwGetProcAddress);
    if (!version) {
        STRATA_FATAL("Failed to load OpenGL functions");
        return false;
    }
    STRATA_INFO("OpenGL {}.{} loaded", GLAD_VERSION_MAJOR(version), GLAD_VERSION_MINOR(version));
    STRATA_INFO("Renderer: {}", (const char*)glGetString(GL_RENDERER));
    STRATA_INFO("Graphics driver: {}", (const char*)glGetString(GL_VERSION));

    glfwSwapInterval(m_vsync ? 1 : 0);
    glfwGetFramebufferSize(m_window, &m_fbWidth, &m_fbHeight);
    glfwGetWindowSize(m_window, &m_width, &m_height);
    float sx = 1, sy = 1;
    glfwGetWindowContentScale(m_window, &sx, &sy);
    m_contentScale = sx;

    glfwSetFramebufferSizeCallback(m_window, FramebufferCallback);
    glfwSetWindowSizeCallback(m_window, WindowSizeCallback);
    glfwSetWindowFocusCallback(m_window, FocusCallback);

    Input::Attach(this);

    // Generate an original Strata window icon (orange strata bands) at runtime.
    {
        const int S = 32;
        std::vector<uint32_t> pixels(S * S, 0xFF212124u);
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                float fx = (x + 0.5f) / S, fy = (y + 0.5f) / S;
                int band = (int)(fy * 7);
                if (fx > 0.18f && fx < 0.82f && (band == 2 || band == 4 || band == 6)) {
                    pixels[y * S + x] = 0xFFE87942u;
                }
            }
        }
        GLFWimage img{S, S, (unsigned char*)pixels.data()};
        glfwSetWindowIcon(m_window, 1, &img);
    }

    STRATA_INFO("Window created: {}x{} (framebuffer {}x{}, scale {:.2f})", m_width, m_height, m_fbWidth, m_fbHeight, m_contentScale);
    return true;
}

void Window::Destroy() {
    if (m_window) {
        if (g_windowInstance == this) g_windowInstance = nullptr;
        glfwDestroyWindow(m_window);
        m_window = nullptr;
    }
}

void Window::PollEvents() { glfwPollEvents(); }
void Window::SwapBuffers() { if (m_window) glfwSwapBuffers(m_window); }
bool Window::ShouldClose() const { return m_window ? glfwWindowShouldClose(m_window) : true; }
void Window::RequestClose() { if (m_window) glfwSetWindowShouldClose(m_window, GLFW_TRUE); }

void Window::SetTitle(const std::string& title) {
    if (m_window) glfwSetWindowTitle(m_window, title.c_str());
}

void Window::SetVSync(bool enabled) {
    m_vsync = enabled;
    if (m_window) { glfwMakeContextCurrent(m_window); glfwSwapInterval(enabled ? 1 : 0); }
}

void Window::SetFullscreen(bool fullscreen) {
    if (!m_window || fullscreen == m_fullscreen) return;
    if (fullscreen) {
        glfwGetWindowPos(m_window, &m_savedX, &m_savedY);
        glfwGetWindowSize(m_window, &m_savedW, &m_savedH);
        GLFWmonitor* monitor = glfwGetPrimaryMonitor();
        const GLFWvidmode* mode = monitor ? glfwGetVideoMode(monitor) : nullptr;
        if (mode) glfwSetWindowMonitor(m_window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
    } else {
        glfwSetWindowMonitor(m_window, nullptr, m_savedX, m_savedY, m_savedW, m_savedH, 0);
        SetVSync(m_vsync);
    }
    m_fullscreen = fullscreen;
}

void Window::Maximize() { if (m_window) glfwMaximizeWindow(m_window); }
void Window::SetCursorMode(int mode) {
    m_cursorMode = mode;
    if (m_window) glfwSetInputMode(m_window, GLFW_CURSOR, mode);
}
double Window::Time() const { return glfwGetTime(); }

void Window::FramebufferCallback(GLFWwindow* w, int width, int height) {
    Window* self = (Window*)glfwGetWindowUserPointer(w);
    if (!self) return;
    self->m_fbWidth = width;
    self->m_fbHeight = height;
    if (self->OnFramebufferResize) self->OnFramebufferResize(width, height);
}
void Window::WindowSizeCallback(GLFWwindow* w, int width, int height) {
    Window* self = (Window*)glfwGetWindowUserPointer(w);
    if (!self) return;
    self->m_width = width;
    self->m_height = height;
    if (self->OnWindowResize) self->OnWindowResize(width, height);
}
void Window::FocusCallback(GLFWwindow* w, int focused) {
    Window* self = (Window*)glfwGetWindowUserPointer(w);
    if (!self) return;
    Input::OnWindowFocus(focused != 0);
    if (self->OnFocusChanged) self->OnFocusChanged(focused != 0);
}

} // namespace strata
