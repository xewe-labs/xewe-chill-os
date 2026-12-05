// SPDX-FileCopyrightText: 2025-2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-chill-os/src/PadWeb/PadWeb.h
#pragma once

#include <string>
#include <vector>

#include <WebServer.h>
#include <XeWeCore.h>
#include <XeWeModules.h>

#include "../Fan/Fan.h"
#include "../Mlx90614/Mlx90614.h"
#include "../TempLan/TempLan.h"
#include "Config.h"

// Append only; bump `schema` on a change. Schema 2 replaced the two edge colours with a gradient.
struct PadStore : xewe::FlexData<PadStore> {
    static constexpr uint8_t SCHEMA = 2;
    uint8_t schema = SCHEMA;
    std::string gradient = curve_math::DEFAULT_GRADIENT; // "P:RRGGBB,...", P from 0 to 1
    uint8_t gamma_x10 = 22; // gamma times 10, 10 = none
    bool lights = true; // strip follows the curve
    uint8_t mode = 0; // led mode while lit: 0 Solid, 3 Brightness Fade
    bool keep_cold = true; // below the first point: true = coldest colour, false = strip off
    bool night = true; // dim between night_start and night_end
    uint16_t night_start = 1380; // minutes from midnight, 23:00
    uint16_t night_end = 420; // 07:00
    uint8_t night_bri = 5;
    uint8_t day_bri = 255;

    static constexpr auto fields() {
        return std::make_tuple(xewe::fld("schema", &PadStore::schema),
            xewe::fld("gradient", &PadStore::gradient),
            xewe::fld("gamma_x10", &PadStore::gamma_x10), xewe::fld("lights", &PadStore::lights),
            xewe::fld("mode", &PadStore::mode), xewe::fld("keep_cold", &PadStore::keep_cold),
            xewe::fld("night", &PadStore::night), xewe::fld("night_start", &PadStore::night_start),
            xewe::fld("night_end", &PadStore::night_end),
            xewe::fld("night_bri", &PadStore::night_bri), xewe::fld("day_bri", &PadStore::day_bri));
    }
};

class PadWeb : public xewe::Module, public Mlx90614Listener, public TempLanListener {
public:
    PadWeb(xewe::Os& host, Fan& fan_ref, Mlx90614& mlx90614_ref, TempLan& temp_lan_ref,
        Led& led_ref, Time& time_ref);

    void begin_routines_required() override;
    void loop() override;
    void reset(const bool verbose = false, const bool do_restart = true,
        const bool keep_enabled = true) override;
    std::string status(const bool verbose = false) const override;

    // Either source drives the curve; leave the one you do not use unconfigured.
    void on_temperature(float object_c, float ambient_c, bool online) override;
    void on_lan_temperature(float celsius, bool online) override;

    // call once from setup(), before os.begin()
    void attach(WebInterface& web);

    // the gradient's ends (0 and 1); an unchanged value is not written again; persist = false
    // keeps it in RAM
    bool set_cold_color(const std::string& hex, bool persist = true);
    bool set_hot_color(const std::string& hex, bool persist = true);
    // "P:RRGGBB,..." or "default"
    bool set_gradient(const std::string& spec, bool persist = true);
    // 1.0 (none) to 3.0
    bool set_gamma(float gamma, bool persist = true);
    // 0 Solid or 3 Brightness Fade
    bool set_mode(uint8_t mode, bool persist = true);
    void set_keep_cold(bool keep, bool persist = true);
    // minutes from midnight 0-1439; brightness 1-255
    bool set_night(bool on, uint16_t start, uint16_t end, uint8_t night_bri, uint8_t day_bri,
        bool persist = true);
    void set_lights(bool on);

    std::string get_ui_json() const;
    std::string get_lights_json() const;

private:
    void save() const;
    void update_lights(uint32_t now);
    void update_night();
    bool may_change(uint32_t now) const;
    void send_json(const std::string& body, int code = 200);
    void handle_ui_config_post();

    void set_cold_cmd(xewe::span<const std::string> args);
    void set_hot_cmd(xewe::span<const std::string> args);
    void gradient_cmd(xewe::span<const std::string> args);
    void gamma_cmd(xewe::span<const std::string> args);
    void mode_cmd(xewe::span<const std::string> args);
    void below_cmd(xewe::span<const std::string> args);
    void night_cmd(xewe::span<const std::string> args);
    bool set_end(bool hot, const std::string& hex, bool persist);
    void use_default_gradient();
    void lights_cmd(xewe::span<const std::string> args);

    Fan& fan;
    Mlx90614& mlx90614;
    TempLan& temp_lan;
    Led& led;
    Time& time_module;

    PadStore data;
    std::vector<curve_math::GradientStop> stops; // parsed data.gradient
    WebServer* server{nullptr};
    float temperature{NAN}; // last reading, NaN offline
    static constexpr uint8_t SOLID_MODE = 0; // the led module's mode ids
    static constexpr uint8_t FADE_MODE = 3; // Brightness Fade
    bool lit{true}; // strip state, with hysteresis
    uint32_t last_update_ms{0};
    uint32_t last_change_ms{0};
    bool changed_once{false}; // no rate limit before the first change
    int8_t night_phase{-1}; // -1 unknown (apply on the next check), 0 day, 1 night
};
