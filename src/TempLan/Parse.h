// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-chill-os/src/TempLan/Parse.h
// No Arduino or XeWeCore here: tests/unit/test_temp_lan.cpp builds this file with the host g++.
#pragma once

#include <cctype>
#include <cmath>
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

} // namespace temp_lan_parse
