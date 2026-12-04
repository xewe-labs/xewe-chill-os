// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-chill-os/src/TempLan/Parse.h
// No Arduino or XeWeCore here: tests/unit/test_temp_lan.cpp builds this file with the host g++.
#pragma once

#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>

namespace temp_lan_parse {

constexpr float MIN_TEMP = -40.0f;
constexpr float MAX_TEMP = 200.0f;

// A body of one number, surrounding whitespace allowed ("47.5\n"). NaN on anything else.
inline float parse_body(const std::string& body) {
    size_t a = 0, b = body.size();
    while (a < b && std::isspace(static_cast<unsigned char>(body[a])))
        ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(body[b - 1])))
        --b;
    if (a == b || b - a > 32)
        return NAN;
    const std::string s = body.substr(a, b - a);
    char* end = nullptr;
    const float v = std::strtof(s.c_str(), &end);
    if (end == s.c_str() || *end != '\0' || !std::isfinite(v) || v < MIN_TEMP || v > MAX_TEMP)
        return NAN;
    return v;
}

// Mean of the readings from the last `window_ms`, in a fixed ring (no heap).
class WindowAverage {
public:
    static constexpr size_t CAPACITY = 64;

    void add(uint32_t now_ms, float value) {
        if (count == CAPACITY)
            drop_oldest();
        const size_t i = (head + count) % CAPACITY;
        at_ms[i] = now_ms;
        values[i] = value;
        ++count;
    }

    // NaN when no reading falls inside the window
    float mean(uint32_t now_ms, uint32_t window_ms) {
        while (count > 0 && now_ms - at_ms[head] > window_ms)
            drop_oldest();
        if (count == 0)
            return NAN;
        float sum = 0.0f;
        for (size_t k = 0; k < count; ++k)
            sum += values[(head + k) % CAPACITY];
        return sum / static_cast<float>(count);
    }

    void clear() {
        head = count = 0;
    }

    size_t size() const {
        return count;
    }

private:
    void drop_oldest() {
        head = (head + 1) % CAPACITY;
        --count;
    }

    uint32_t at_ms[CAPACITY] = {};
    float values[CAPACITY] = {};
    size_t head = 0;
    size_t count = 0;
};

} // namespace temp_lan_parse
