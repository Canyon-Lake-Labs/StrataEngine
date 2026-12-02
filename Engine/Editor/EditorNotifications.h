// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Thread-safe notification center: short-lived toasts plus a capped history.
#pragma once
#include <mutex>
#include <string>
#include <vector>

namespace strata {

struct Notification {
    int level = 0;          // LogLevel as an int (2 Info, 3 Warn, 4+ Error)
    std::string text;
    double time = 0.0;      // seconds on the caller's clock when pushed
    double ttl = 4.0;       // seconds a toast stays visible
    bool read = false;
};

class NotificationCenter {
public:
    // Identical consecutive messages collapse into one with a repeat count in the text.
    void Push(int level, const std::string& text, double now);
    // Toasts still visible at `now`, newest last, at most `maxToasts`.
    std::vector<Notification> Active(double now, size_t maxToasts = 5) const;
    std::vector<Notification> History() const;
    size_t UnreadCount() const;
    void MarkAllRead();
    void Clear();

private:
    mutable std::mutex m_mutex;
    std::vector<Notification> m_items;
    int m_repeat = 1;
    static constexpr size_t kMaxHistory = 200;
};

} // namespace strata
