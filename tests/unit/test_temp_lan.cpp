// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-chill-os/tests/unit/test_temp_lan.cpp
// Built and run by tests/unit/test_temp_lan.py::test_parse_unit_gpp; exits non-zero on a failure.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

#include "../../src/TempLan/Parse.h"

using temp_lan_parse::parse_body;

static int failures = 0;
static int checks = 0;
#define CHECK(cond) \
    do { \
        ++checks; \
        if (cond) { \
            std::printf("ok   %s\n", #cond); \
        } else { \
            std::printf("FAIL %s (line %d)\n", #cond, __LINE__); \
            ++failures; \
        } \
    } while (0)

static bool near(float a, float b) {
    return std::fabs(a - b) < 0.001f;
}

int main() {
    CHECK(near(parse_body("47.5"), 47.5f));
    CHECK(near(parse_body("47.5\n"), 47.5f));
    CHECK(near(parse_body("  52 \r\n"), 52.0f));
    CHECK(near(parse_body("-5"), -5.0f));
    CHECK(near(parse_body("200"), 200.0f));
    CHECK(near(parse_body("-40"), -40.0f));
    CHECK(std::isnan(parse_body("")));
    CHECK(std::isnan(parse_body("   ")));
    CHECK(std::isnan(parse_body("abc")));
    CHECK(std::isnan(parse_body("47.5C")));
    CHECK(std::isnan(parse_body("47 48")));
    CHECK(std::isnan(parse_body("{\"temp\":47}")));
    CHECK(std::isnan(parse_body("nan")));
    CHECK(std::isnan(parse_body("inf")));
    CHECK(std::isnan(parse_body("200.5")));
    CHECK(std::isnan(parse_body("-41")));
    CHECK(std::isnan(parse_body(std::string(40, '1'))));
    {
        temp_lan_parse::WindowAverage w;
        CHECK(std::isnan(w.mean(0, 10000)));
        for (uint32_t t = 0; t < 10; ++t)
            w.add(t * 1000, 50.0f + t); // 50..59, one per second
        CHECK(near(w.mean(9000, 10000), 54.5f)); // all ten inside
        w.add(10000, 60.0f);
        CHECK(near(w.mean(10000, 10000), 55.0f)); // 50..60, 0 ms is exactly at the edge
        CHECK(near(w.mean(10500, 10000), 55.5f)); // 0 ms dropped: 51..60
        CHECK(std::isnan(w.mean(10500, 0))); // window 0: nothing at this exact ms
        CHECK(std::isnan(w.mean(30000, 10000))); // all too old
        for (uint32_t t = 0; t < 100; ++t)
            w.add(t, 1.0f); // more than CAPACITY: oldest dropped, no overflow
        CHECK(
            w.size() == temp_lan_parse::WindowAverage::CAPACITY && near(w.mean(100, 10000), 1.0f));
        w.clear();
        CHECK(w.size() == 0);
    }
    std::printf("PASSED: %d check(s), %d failure(s)\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
