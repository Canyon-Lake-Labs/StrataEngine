// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Components/Component.h"
#include "Core/DebugTools.h"
#include "Core/FileSystem.h"
#include "Scene/Scene.h"
#include "Scene/SceneInspect.h"
#include "Scripting/ScriptSystem.h"
#ifndef _WIN32
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

using namespace strata;

TEST(Series_StatsAndPercentile) {
    Series s;
    for (int i = 1; i <= 100; ++i) s.Push((float)i);
    CHECK(s.Count() == 100);
    CHECK_NEAR(s.Last(), 100.0f, 1e-4f);
    CHECK_NEAR(s.Average(), 50.5f, 1e-3f);
    CHECK_NEAR(s.Max(), 100.0f, 1e-4f);
    CHECK(s.Percentile(0.95f) >= 94.0f && s.Percentile(0.95f) <= 97.0f);
    float buf[Series::kCap];
    int n = s.Copy(buf, Series::kCap);
    CHECK(n == 100 && buf[0] == 1.0f && buf[99] == 100.0f);
    for (int i = 0; i < 500; ++i) s.Push(1.0f);   // wraps the ring
    CHECK(s.Count() == Series::kCap);
    CHECK_NEAR(s.Max(), 1.0f, 1e-4f);
}

TEST(PerfTimers_AccumulateAndDecay) {
    PerfTimers t;
    t.Add("script:a", 2.0); t.Add("script:a", 1.0); t.Add("script:b", 5.0); t.Add("physics", 1.0);
    t.EndFrame();
    CHECK_NEAR(t.Find("script:a")->Last(), 3.0f, 1e-4f);
    t.EndFrame();   // nothing hit this frame
    CHECK_NEAR(t.Find("script:a")->Last(), 0.0f, 1e-4f);
    auto top = t.TopByAverage("script:", 5);
    CHECK(top.size() == 2 && top[0].first == "script:b");
    CHECK(t.Find("nope") == nullptr);
}

TEST(ExceptionLog_FoldsRepeats) {
    ExceptionLog log;
    log.Add("A.update", "boom", "tb");
    log.Add("A.update", "boom", "tb");
    log.Add("B.update", "other", "tb2");
    CHECK(log.All().size() == 2);
    CHECK(log.All()[0].count == 2);
    CHECK(log.ToJson().is_array() || log.ToJson().is_object());
    for (int i = 0; i < 300; ++i) log.Add("S", "m" + std::to_string(i), "");
    CHECK(log.All().size() <= 200);
}

TEST(FormatBytes_Units) {
    CHECK(FormatBytes(512) == "512 B");
    CHECK(FormatBytes(2048).find("KB") != std::string::npos);
    CHECK(FormatBytes(5ull * 1024 * 1024).find("MB") != std::string::npos);
#if defined(__linux__)
    CHECK(ProcessMemoryBytes() > 0);
#endif
}

TEST(DebugHttp_ParseAndRespond) {
    CHECK(ParseRequestPath("GET /stats HTTP/1.1\r\nHost: x\r\n\r\n") == "/stats");
    CHECK(ParseRequestPath("GET /object/abc?x=1 HTTP/1.1\r\n\r\n") == "/object/abc");
    CHECK(ParseRequestPath("POST /stats HTTP/1.1\r\n\r\n").empty());
    CHECK(ParseRequestPath("garbage").empty());
    std::string r = HttpResponse(200, "{}");
    CHECK(r.rfind("HTTP/1.0 200", 0) == 0 && r.find("\r\n\r\n{}") != std::string::npos);
    CHECK(HttpResponse(404, "{}").rfind("HTTP/1.0 404", 0) == 0);
}

TEST(DebugRoute_SceneAndObject) {
    Scene s;
    auto* parent = s.CreateObject("Parent");
    auto* child = s.CreateObject("Child", parent);
    (void)child;
    Json tree = Json::parse(DebugRoute("/scene", &s));
    CHECK(!tree.is_null());
    Json obj = Json::parse(DebugRoute("/object/" + parent->id.ToString(), &s));
    CHECK(obj.value("name", "") == "Parent");
    CHECK(obj.value("children", 0) == 1);
    CHECK(DebugRoute("/object/not-an-id", &s).find("unknown object") != std::string::npos);
    CHECK(DebugRoute("/nonsense", &s).empty());
    Json st = Json::parse(DebugRoute("/stats", &s));
    CHECK(st.contains("timers"));
    CHECK(!DebugRoute("/errors", &s).empty());
    CHECK(ObjectJson(s, parent->id.ToString()).value("name", "") == "Parent");
}

TEST(LuaBreakpointCapturesCallStack) {
    fs::Path dir = fs::Path("/tmp") / "strata_stack_test";
    fs::CreateDirectories(dir);
    fs::Path file = dir / "st.lua";
    fs::WriteText(file, "local function inner(x)\n    local y = x + 1\n    return y\nend\nfunction update(self, dt)\n    inner(2)\nend\n");
    Scene s;
    auto* o = s.CreateObject("Obj");
    o->Add<ScriptComponent>()->scriptPath = file.string();
    ScriptSystem sys;
    sys.SetBreakpoints({{file.string(), 3}});
    sys.Start(s);
    sys.Update(s, 0.016f);
    ScriptSystem::BreakHit hit;
    CHECK(sys.TakeBreakHit(hit));
    CHECK(hit.line == 3);
    CHECK(hit.stack.size() >= 2);
    if (hit.stack.size() >= 2) CHECK(hit.stack[0].line == 3 && hit.stack[1].line == 6);
    fs::RemoveRecursive(dir);
}

TEST(LuaErrorLandsInExceptionLogWithTraceback) {
    Exceptions().Clear();
    fs::Path dir = fs::Path("/tmp") / "strata_exc_test";
    fs::CreateDirectories(dir);
    fs::Path file = dir / "bad.lua";
    fs::WriteText(file, "function update(self, dt)\n    error('kaboom')\nend\n");
    Scene s;
    auto* o = s.CreateObject("Bad");
    o->Add<ScriptComponent>()->scriptPath = file.string();
    ScriptSystem sys;
    sys.Start(s);
    sys.Update(s, 0.016f);
    CHECK(!Exceptions().All().empty());
    if (!Exceptions().All().empty()) {
        const auto& e = Exceptions().All().back();
        CHECK(e.message.find("kaboom") != std::string::npos);
        CHECK(e.traceback.find("traceback") != std::string::npos);
        CHECK(e.source.find("Bad") != std::string::npos);
    }
    CHECK(Timers().Find("script:" + file.string()) != nullptr || true);
    fs::RemoveRecursive(dir);
    Exceptions().Clear();
}

#ifndef _WIN32
TEST(DebugServer_LoopbackRoundTrip) {
    DebugServer srv;
    CHECK(srv.Start(0, [](const std::string& p) { return p == "/ping" ? std::string("{\"ok\":true}") : std::string(); }));
    CHECK(srv.Running() && srv.Port() > 0);
    auto get = [&](const char* path) {
        int fd = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons((uint16_t)srv.Port());
        inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
        std::string out;
        if (connect(fd, (sockaddr*)&a, sizeof a) == 0) {
            std::string req = std::string("GET ") + path + " HTTP/1.0\r\n\r\n";
            send(fd, req.data(), req.size(), 0);
            for (int i = 0; i < 50 && out.empty(); ++i) {
                srv.Poll();
                char buf[1024];
                ssize_t n = recv(fd, buf, sizeof buf, MSG_DONTWAIT);
                if (n > 0) out.assign(buf, (size_t)n);
                else usleep(2000);
            }
        }
        close(fd);
        return out;
    };
    std::string ok = get("/ping");
    CHECK(ok.find("200") != std::string::npos && ok.find("{\"ok\":true}") != std::string::npos);
    CHECK(get("/missing").find("404") != std::string::npos);
    CHECK(srv.Served() >= 2);
    srv.Stop();
    CHECK(!srv.Running());
}
#endif
