// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Map/Fgd.h"
#include "Core/FileSystem.h"
#include <algorithm>
#include <cctype>
#include <sstream>

namespace strata {
namespace {

std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) ++a;
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

std::vector<std::string> SplitBases(const std::string& s) {
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, ',')) {
        item = Trim(item);
        if (!item.empty()) out.push_back(item);
    }
    return out;
}

} // namespace

bool LoadFgdText(const std::string& text, std::vector<FgdEntity>& out, std::string* error) {
    if (error) error->clear();
    std::stringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        std::string t = Trim(line);
        bool point = t.rfind("@PointClass", 0) == 0;
        bool solid = t.rfind("@SolidClass", 0) == 0;
        if (!point && !solid) continue;
        size_t eq = t.find('=');
        if (eq == std::string::npos) continue;
        std::string rest = Trim(t.substr(eq + 1));
        size_t colon = rest.find(':');
        std::string classname = Trim(colon == std::string::npos ? rest : rest.substr(0, colon));
        size_t space = classname.find_first_of(" \t");
        if (space != std::string::npos) classname = classname.substr(0, space);
        if (classname.empty()) continue;
        FgdEntity e;
        e.classname = classname;
        e.point = point;
        e.solid = solid;
        size_t base = t.find("base(");
        if (base != std::string::npos) {
            size_t close = t.find(')', base);
            if (close != std::string::npos) e.bases = SplitBases(t.substr(base + 5, close - base - 5));
        }
        if (colon != std::string::npos) {
            std::string desc = Trim(rest.substr(colon + 1));
            if (desc.size() >= 2 && desc.front() == '"' && desc.back() == '"') desc = desc.substr(1, desc.size() - 2);
            e.description = desc;
        }
        out.push_back(std::move(e));
    }
    if (out.empty()) {
        if (error) *error = "no @PointClass or @SolidClass declarations found";
        return false;
    }
    return true;
}

bool LoadFgdFile(const std::string& path, std::vector<FgdEntity>& out, std::string* error) {
    if (!fs::IsFile(path)) {
        if (error) *error = "FGD file not found: " + path;
        return false;
    }
    return LoadFgdText(fs::ReadText(path), out, error);
}

} // namespace strata
