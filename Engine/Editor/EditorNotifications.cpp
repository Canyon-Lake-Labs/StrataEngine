// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Editor/EditorNotifications.h"

namespace strata {

void NotificationCenter::Push(int level, const std::string& text, double now) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_items.empty()) {
        Notification& last = m_items.back();
        std::string base = last.text;
        if (m_repeat > 1) base = base.substr(0, base.rfind("  (x"));
        if (last.level == level && base == text) {
            ++m_repeat;
            last.text = text + "  (x" + std::to_string(m_repeat) + ")";
            last.time = now;
            last.read = false;
            return;
        }
    }
    m_repeat = 1;
    Notification n;
    n.level = level;
    n.text = text;
    n.time = now;
    n.ttl = level >= 4 ? 8.0 : 4.0;
    m_items.push_back(std::move(n));
    if (m_items.size() > kMaxHistory) m_items.erase(m_items.begin(), m_items.begin() + (m_items.size() - kMaxHistory));
}

std::vector<Notification> NotificationCenter::Active(double now, size_t maxToasts) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<Notification> out;
    for (const auto& n : m_items)
        if (now - n.time < n.ttl) out.push_back(n);
    if (out.size() > maxToasts) out.erase(out.begin(), out.begin() + (out.size() - maxToasts));
    return out;
}

std::vector<Notification> NotificationCenter::History() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_items;
}

size_t NotificationCenter::UnreadCount() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    size_t c = 0;
    for (const auto& n : m_items) if (!n.read) ++c;
    return c;
}

void NotificationCenter::MarkAllRead() {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& n : m_items) n.read = true;
}

void NotificationCenter::Clear() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_items.clear();
    m_repeat = 1;
}

} // namespace strata
