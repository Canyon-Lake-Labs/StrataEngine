// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <string>
#include <vector>

namespace strata {

struct FgdEntity {
    std::string classname;
    std::string description;
    bool point = true;
    bool solid = false;
    std::vector<std::string> bases;
};

// Parses the class declarations from a Valve FGD. Keyvalue type metadata is
// intentionally reported as the class list only; the editor can use this to
// populate an entity palette without pretending to be a full FGD runtime.
bool LoadFgdFile(const std::string& path, std::vector<FgdEntity>& out, std::string* error = nullptr);
bool LoadFgdText(const std::string& text, std::vector<FgdEntity>& out, std::string* error = nullptr);

} // namespace strata
