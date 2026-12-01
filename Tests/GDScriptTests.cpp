// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Assets/Project.h"
#include "Core/FileSystem.h"
#include "Editor/EditorApp.h"
#include "Scripting/GDScript.h"
#include "Scripting/ScriptSystem.h"
#include <string>

using namespace strata;

TEST(gdscript_callbacks_and_blocks) {
    const char* src =
        "extends Node\n"
        "@export var speed: float = 45.0\n"
        "func _ready():\n"
        "    print(\"ready\")\n"
        "func _process(delta):\n"
        "    var turn = speed * delta\n"
        "    if turn > 0:\n"
        "        self.rotate_y(turn)\n";
    std::string err;
    std::string lua = GDScriptToLua(src, &err);
    CHECK(err.empty());
    CHECK(lua.find("speed = 45.0") != std::string::npos);
    CHECK(lua.find("function init(self)") != std::string::npos);
    CHECK(lua.find("function update(self, dt)") != std::string::npos);
    CHECK(lua.find("local turn = speed * dt") != std::string::npos);
    CHECK(lua.find("if turn > 0 then") != std::string::npos);
    CHECK(lua.find("self:rotate_y(turn)") != std::string::npos);
    CHECK(lua.find("end") != std::string::npos);
}

TEST(gdscript_range_and_else) {
    const char* src =
        "func _physics_process(delta):\n"
        "    for i in range(3):\n"
        "        if i == 1:\n"
        "            print(i)\n"
        "        else:\n"
        "            print(-i)\n";
    std::string err;
    std::string lua = GDScriptToLua(src, &err);
    CHECK(err.empty());
    CHECK(lua.find("for i = 0, (3)-1 do") != std::string::npos);
    CHECK(lua.find("else") != std::string::npos);
}

TEST(gdscript_translated_script_runs_in_lua) {
    const char* src =
        "func _ready():\n"
        "    print(\"ready\")\n"
        "func _process(delta):\n"
        "    var x = 1 + 1\n";
    std::string err;
    std::string lua = GDScriptToLua(src, &err);
    CHECK(err.empty());
    ScriptSystem sys;
    CHECK(sys.RunString(lua, &err));
    CHECK(err.empty());
}

TEST(gdscript_template_project) {
    fs::Path dir = fs::Path("/tmp") / "strata_gdscript_template_test";
    fs::RemoveRecursive(dir);
    fs::CreateDirectories(dir);
    Project p;
    std::string err;
    CHECK(Project::Create(dir, "GdDemo", p, &err));
    CHECK(PopulateTemplate("gdscript", p, &err));
    CHECK(fs::IsFile(p.AssetsDir() / "Scripts" / "spin.gd"));
    CHECK(fs::IsFile(p.AssetsDir() / "Scenes" / "Main.strscene"));
    fs::RemoveRecursive(dir);
}

TEST(gdscript_input_mapping) {
    const char* src =
        "func _process(delta):\n"
        "    if Input.is_key_pressed(KEY_W):\n"
        "        print(\"forward\")\n";
    std::string err;
    std::string lua = GDScriptToLua(src, &err);
    CHECK(err.empty());
    CHECK(lua.find("Input.keyDown(\"w\")") != std::string::npos);
}

TEST(gdscript_operators_continue_and_arrays) {
    const char* src =
        "func _ready():\n"
        "    var total = 0\n"
        "    for x in items:\n"
        "        if x != 2 && !skip:\n"
        "            continue\n"
        "        total += x\n";
    std::string err;
    std::string lua = GDScriptToLua(src, &err);
    CHECK(err.empty());
    CHECK(lua.find("for _, x in ipairs(items) do") != std::string::npos);
    CHECK(lua.find("x ~= 2 and not skip") != std::string::npos);
    CHECK(lua.find("goto continue_1") != std::string::npos);
    CHECK(lua.find("::continue_1::") != std::string::npos);
    CHECK(lua.find("total = total + (x)") != std::string::npos);
}
