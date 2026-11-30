// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <string>
#include <vector>
#include <cstdint>

namespace strata {

class UUID {
public:
    UUID() : m_value(0) {}
    explicit UUID(uint64_t v) : m_value(v) {}
    static UUID Generate();
    static UUID FromString(const std::string& s);
    static UUID Invalid() { return UUID(0); }

    std::string ToString() const;
    uint64_t Value() const { return m_value; }
    explicit operator bool() const { return m_value != 0; }
    bool operator==(const UUID& o) const { return m_value == o.m_value; }
    bool operator!=(const UUID& o) const { return m_value != o.m_value; }
    bool operator<(const UUID& o) const { return m_value < o.m_value; }

    struct Hash {
        size_t operator()(const UUID& u) const { return std::hash<uint64_t>{}(u.m_value); }
    };

private:
    uint64_t m_value;
};

std::string GenerateShortID(size_t length = 8);

} // namespace strata
