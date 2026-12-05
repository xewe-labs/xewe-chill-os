// SPDX-FileCopyrightText: 2025-2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-chill-os/src/Fan/Curve.h
// No Arduino or XeWeCore here: tests/unit/test_curve.cpp builds this file with the host g++.
#pragma once

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace curve_math {

// Bump on any layout change of the stored `fan/curve` blob.
constexpr uint8_t SCHEMA = 1;
constexpr size_t MAX_POINTS = 16;
constexpr float MIN_TEMP = -40.0f; // accepted point temperatures, °C
constexpr float MAX_TEMP = 200.0f;
constexpr float SAME_TEMP = 0.01f; // two points closer than this are the same point
constexpr float LED_HYSTERESIS = 0.5f; // strips go off only below first point - this

struct Rgb {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
};

enum class CurveError : uint8_t { ok, too_many, bad_temp, bad_speed, unsorted, duplicate };

inline const char* error_text(CurveError e) {
    switch (e) {
    case CurveError::ok:
        return "ok";
    case CurveError::too_many:
        return "more than 16 points";
    case CurveError::bad_temp:
        return "temperature outside -40..200 C";
    case CurveError::bad_speed:
        return "speed above 100 %";
    case CurveError::unsorted:
        return "points not sorted by temperature";
    case CurveError::duplicate:
        return "two points at the same temperature";
    }
    return "unknown";
}

inline bool temp_ok(float temp) {
    return std::isfinite(temp) && temp >= MIN_TEMP && temp <= MAX_TEMP;
}

inline uint8_t clamp_speed(int pct) {
    return static_cast<uint8_t>(pct < 0 ? 0 : (pct > 100 ? 100 : pct));
}

inline uint8_t speed_to_pwm(uint8_t pct) {
    return static_cast<uint8_t>((static_cast<unsigned>(clamp_speed(pct)) * 255u) / 100u);
}

// An empty curve is valid; the loop then does nothing.
template <class P> CurveError validate_points(const std::vector<P>& points) {
    if (points.size() > MAX_POINTS)
        return CurveError::too_many;
    for (size_t i = 0; i < points.size(); ++i) {
        if (!temp_ok(points[i].temp))
            return CurveError::bad_temp;
        if (points[i].speed > 100)
            return CurveError::bad_speed;
        if (i == 0)
            continue;
        const float d = points[i].temp - points[i - 1].temp;
        if (std::fabs(d) < SAME_TEMP)
            return CurveError::duplicate;
        if (d < 0.0f)
            return CurveError::unsorted;
    }
    return CurveError::ok;
}

// Stored blob check: anything but SCHEMA is rejected (the caller keeps its defaults).
inline bool schema_ok(uint8_t schema) {
    return schema == SCHEMA;
}

inline std::string schema_message(uint8_t schema) {
    return "stored settings have schema " + std::to_string(schema) +
        ", this firmware reads schema " + std::to_string(SCHEMA) +
        "; using the default curve (the stored blob is left untouched "
        "until the next change)";
}

// Expects points that passed validate_points.
template <class P> uint8_t target_speed(const std::vector<P>& points, float temp) {
    if (points.empty())
        return 0;
    if (!(temp > points.front().temp)) {
        // NaN counts as hot: an unreadable temperature must never stop the fans
        if (std::isnan(temp))
            return clamp_speed(points.back().speed);
        return clamp_speed(points.front().speed);
    }
    if (temp >= points.back().temp)
        return clamp_speed(points.back().speed);
    for (size_t i = 0; i + 1 < points.size(); ++i) {
        const auto& a = points[i];
        const auto& b = points[i + 1];
        if (temp >= a.temp && temp <= b.temp) {
            if (b.temp == a.temp)
                return clamp_speed(b.speed);
            const float v = a.speed +
                (static_cast<float>(b.speed) - a.speed) * ((temp - a.temp) / (b.temp - a.temp));
            return clamp_speed(static_cast<int>(v));
        }
    }
    return 0;
}

// When true, the fans run at the fail-safe speed target_speed(points, NaN) until the first reading.
inline bool never_received(bool seen, bool has_points, uint32_t since_begin_ms, uint32_t stale_ms) {
    return !seen && has_points && since_begin_ms > stale_ms;
}

template <class P> uint8_t target_pwm(const std::vector<P>& points, float temp) {
    return speed_to_pwm(target_speed(points, temp));
}

// NaN keeps the strips on, because it counts as hot.
template <class P> bool leds_on(const std::vector<P>& points, float temp, bool was_on) {
    if (points.empty() || std::isnan(temp))
        return true;
    const float first = points.front().temp;
    if (temp >= first)
        return true;
    if (temp < first - LED_HYSTERESIS)
        return false;
    return was_on;
}

// "T:P,T:P,..." in any order, or "none"; the caller sorts and validates.
template <class P> bool parse_curve_spec(const std::string& spec, std::vector<P>& out) {
    out.clear();
    if (spec == "none")
        return true;
    if (spec.empty())
        return false;
    size_t pos = 0;
    while (pos <= spec.size()) {
        const size_t comma = spec.find(',', pos);
        const std::string item =
            spec.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos);
        const size_t colon = item.find(':');
        if (colon == std::string::npos || colon == 0 || colon + 1 >= item.size())
            return false;
        const std::string t = item.substr(0, colon), v = item.substr(colon + 1);
        char* end = nullptr;
        const float temp = std::strtof(t.c_str(), &end);
        if (end == t.c_str() || *end != '\0')
            return false;
        for (const char c : v)
            if (!std::isdigit(static_cast<unsigned char>(c)))
                return false;
        if (v.size() > 3)
            return false;
        const int speed = std::atoi(v.c_str());
        if (speed > 100 || out.size() >= MAX_POINTS)
            return false;
        P p{};
        p.temp = temp;
        p.speed = static_cast<uint8_t>(speed);
        out.push_back(p);
        if (comma == std::string::npos)
            break;
        pos = comma + 1;
    }
    return true;
}

// ---- strip colour: a gradient of stops over 0..1, stretched over the curve's first..last point

constexpr size_t MAX_STOPS = 8;
constexpr float MIN_GAMMA = 1.0f; // 1 = none
constexpr float MAX_GAMMA = 3.0f;
// Cyan, periwinkle, orange, red: no green between cold and hot. Gamma 2.2 makes the steps even.
constexpr const char* DEFAULT_GRADIENT = "0:00FFFF,0.35:968CFF,0.6:FF8000,1:FF0000";
constexpr float DEFAULT_GAMMA = 2.2f;

struct GradientStop {
    float pos = 0.0f; // 0..1
    Rgb c;
};

inline int hex_digit(char ch) {
    if (ch >= '0' && ch <= '9')
        return ch - '0';
    ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    return (ch >= 'A' && ch <= 'F') ? ch - 'A' + 10 : -1;
}

inline bool parse_rgb(const std::string& s, Rgb& out) {
    const size_t off = (!s.empty() && s[0] == '#') ? 1 : 0;
    if (s.size() != off + 6)
        return false;
    uint8_t v[3];
    for (size_t i = 0; i < 3; ++i) {
        const int hi = hex_digit(s[off + 2 * i]), lo = hex_digit(s[off + 2 * i + 1]);
        if (hi < 0 || lo < 0)
            return false;
        v[i] = static_cast<uint8_t>(hi * 16 + lo);
    }
    out = Rgb{v[0], v[1], v[2]};
    return true;
}

// "P:RRGGBB,..." with P from 0 to 1, rising, the first 0 and the last 1, 2 to MAX_STOPS stops.
inline bool parse_gradient(const std::string& spec, std::vector<GradientStop>& out) {
    out.clear();
    size_t pos = 0;
    while (pos <= spec.size()) {
        const size_t comma = spec.find(',', pos);
        const std::string item =
            spec.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos);
        const size_t colon = item.find(':');
        if (colon == std::string::npos || colon == 0 || out.size() >= MAX_STOPS)
            return false;
        const std::string p = item.substr(0, colon);
        char* end = nullptr;
        GradientStop st;
        st.pos = std::strtof(p.c_str(), &end);
        if (end == p.c_str() || *end != '\0' || !std::isfinite(st.pos) || st.pos < 0.0f ||
            st.pos > 1.0f || !parse_rgb(item.substr(colon + 1), st.c))
            return false;
        if (!out.empty() && !(st.pos > out.back().pos))
            return false;
        out.push_back(st);
        if (comma == std::string::npos)
            break;
        pos = comma + 1;
    }
    return out.size() >= 2 && out.front().pos == 0.0f && out.back().pos == 1.0f;
}

inline std::string to_hex(Rgb c) {
    static const char* d = "0123456789ABCDEF";
    std::string s = "#";
    for (const uint8_t v : {c.r, c.g, c.b}) {
        s += d[v >> 4];
        s += d[v & 15];
    }
    return s;
}

inline std::string gradient_spec(const std::vector<GradientStop>& stops) {
    std::string s;
    for (const auto& st : stops) {
        if (!s.empty())
            s += ',';
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%g", static_cast<double>(st.pos));
        s += buf;
        s += ':';
        s += to_hex(st.c).substr(1);
    }
    return s;
}

// Straight RGB blend between the two stops around t; t outside 0..1 clamps.
inline Rgb gradient_at(const std::vector<GradientStop>& stops, float t) {
    if (stops.empty())
        return Rgb{};
    if (!(t > stops.front().pos))
        return stops.front().c;
    for (size_t i = 0; i + 1 < stops.size(); ++i) {
        const GradientStop& a = stops[i];
        const GradientStop& b = stops[i + 1];
        if (t <= b.pos) {
            const float u = (t - a.pos) / (b.pos - a.pos);
            auto mix = [u](uint8_t x, uint8_t y) {
                return static_cast<uint8_t>(std::lround(x + (static_cast<float>(y) - x) * u));
            };
            return Rgb{mix(a.c.r, b.c.r), mix(a.c.g, b.c.g), mix(a.c.b, b.c.b)};
        }
    }
    return stops.back().c;
}

inline Rgb apply_gamma(Rgb c, float gamma) {
    if (!(gamma > 1.0f))
        return c;
    auto g = [gamma](uint8_t v) {
        return static_cast<uint8_t>(std::lround(255.0f * std::pow(v / 255.0f, gamma)));
    };
    return Rgb{g(c.r), g(c.g), g(c.b)};
}

// NaN shows the hot end. The gradient spans the curve's first..last point; gamma is applied last.
template <class P>
Rgb led_colour(
    const std::vector<P>& points, float temp, const std::vector<GradientStop>& stops, float gamma) {
    float t = 1.0f;
    if (!points.empty() && !std::isnan(temp)) {
        const float min_t = points.front().temp;
        const float max_t = points.back().temp;
        if (max_t > min_t)
            t = (temp - min_t) / (max_t - min_t);
        else
            t = temp < min_t ? 0.0f : 1.0f;
    }
    return apply_gamma(gradient_at(stops, t), gamma);
}

// True when `minute` (0-1439) falls in [start, end); a window may wrap midnight (1380 -> 420).
// start == end is an empty window.
inline bool in_window(uint16_t minute, uint16_t start, uint16_t end) {
    if (start == end)
        return false;
    if (start < end)
        return minute >= start && minute < end;
    return minute >= start || minute < end;
}

} // namespace curve_math
