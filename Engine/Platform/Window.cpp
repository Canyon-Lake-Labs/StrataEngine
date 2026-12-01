// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Platform/Window.h"
#include "Platform/Input.h"
#include "Core/Log.h"
#include "Core/FileSystem.h"

#include <glad/gl.h>
#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif
#include <GLFW/glfw3.h>
#include <vector>
#include <cstring>
#include <cmath>
#include "third_party/stb/stb_image.h"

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
#ifdef __EMSCRIPTEN__
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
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
#ifdef __EMSCRIPTEN__
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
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

#ifdef __EMSCRIPTEN__
    int version = 30;   // WebGL2; functions are linked directly
    emscripten_webgl_enable_extension(emscripten_webgl_get_current_context(), "EXT_color_buffer_float");
    emscripten_webgl_enable_extension(emscripten_webgl_get_current_context(), "OES_texture_float_linear");
#else
    int version = gladLoadGL(glfwGetProcAddress);
    if (!version) {
        STRATA_FATAL("Failed to load OpenGL functions");
        return false;
    }
#endif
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

#ifndef __EMSCRIPTEN__
    // Window icon: Resources/Branding/strata-icon-32.png when present (editor build copies
    // Resources next to the binary); otherwise a runtime fallback with the same geometry.
    {
        int iw = 0, ih = 0, ic = 0;
        unsigned char* png = nullptr;
        const fs::Path exeDir = fs::ExecutableDirectory();
        const fs::Path candidates[] = {
            exeDir / "Resources/Branding/strata-icon-32.png",
            fs::Path("Resources/Branding/strata-icon-32.png"),
        };
        for (const auto& c : candidates) {
            if (!fs::IsFile(c)) continue;
            png = stbi_load(c.string().c_str(), &iw, &ih, &ic, 4);
            if (png) break;
        }
        std::vector<uint32_t> pixels;
        GLFWimage img{};
        if (png) {
            img = GLFWimage{iw, ih, png};
        } else {
            // Mirrors Resources/Branding/strata-mark.svg: two flat triangular
            // strata wedges (red above, blue below) on a transparent background.
            const int S = 32;
            pixels.assign(S * S, 0u);
            struct Tri { float ax, ay, bx, by, cx, cy; uint32_t c; };
            const Tri tris[2] = {   // 84-unit design grid (1.28x, 15deg); ABGR colours
                {34.11f, 5.44f, 81.09f, 18.03f, 28.48f, 26.46f, 0xFF4D48E5u},
                {4.54f, 40.95f, 51.52f, 53.54f, 57.16f, 32.52f, 0xFFED6F2Fu}};
            auto inside = [](const Tri& t, float px, float py) {
                auto edge = [](float ax, float ay, float bx, float by, float px, float py) {
                    return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
                };
                float e0 = edge(t.ax, t.ay, t.bx, t.by, px, py);
                float e1 = edge(t.bx, t.by, t.cx, t.cy, px, py);
                float e2 = edge(t.cx, t.cy, t.ax, t.ay, px, py);
                return (e0 >= 0 && e1 >= 0 && e2 >= 0) || (e0 <= 0 && e1 <= 0 && e2 <= 0);
            };
            for (int y = 0; y < S; ++y) {
                for (int x = 0; x < S; ++x) {
                    float fx = (x + 0.5f) * (84.0f / S), fy = (y + 0.5f) * (84.0f / S);
                    for (const Tri& t : tris)
                        if (inside(t, fx, fy)) pixels[y * S + x] = t.c;
                }
            }
            img = GLFWimage{S, S, (unsigned char*)pixels.data()};
        }
        glfwSetWindowIcon(m_window, 1, &img);
        if (png) stbi_image_free(png);
        STRATA_INFO("Window icon: {}", png ? "Resources/Branding/strata-icon-32.png" : "built-in fallback");
    }
#endif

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

void Window::SetWindowedSize(int w, int h) {
    if (!m_window || m_fullscreen || w <= 0 || h <= 0) return;
    glfwSetWindowSize(m_window, w, h);
}

void Window::Maximize() { if (m_window) glfwMaximizeWindow(m_window); }
void Window::SetCursorMode(int mode) {
    // Accept the portable Window contract (0 normal, 1 hidden, 2 disabled)
    // and translate it to GLFW's cursor-mode constants.
    if (mode < 0 || mode > 2) mode = 0;
    m_cursorMode = mode;
    if (!m_window) return;
    int glfwMode = mode == 2 ? GLFW_CURSOR_DISABLED : mode == 1 ? GLFW_CURSOR_HIDDEN : GLFW_CURSOR_NORMAL;
    glfwSetInputMode(m_window, GLFW_CURSOR, glfwMode);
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
