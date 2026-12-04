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

    static constexpr auto fields() {
        return std::make_tuple(xewe::fld("schema", &PadStore::schema),
            xewe::fld("gradient", &PadStore::gradient),
            xewe::fld("gamma_x10", &PadStore::gamma_x10), xewe::fld("lights", &PadStore::lights));
    }
};

class PadWeb : public xewe::Module, public Mlx90614Listener, public TempLanListener {
public:
    PadWeb(
        xewe::Os& host, Fan& fan_ref, Mlx90614& mlx90614_ref, TempLan& temp_lan_ref, Led& led_ref);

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
    void set_lights(bool on);

    std::string get_ui_json() const;
    std::string get_lights_json() const;

private:
    void save() const;
    void update_lights(uint32_t now);
    bool may_change(uint32_t now) const;
    void send_json(const std::string& body, int code = 200);
    void handle_ui_config_post();

    void set_cold_cmd(xewe::span<const std::string> args);
    void set_hot_cmd(xewe::span<const std::string> args);
    void gradient_cmd(xewe::span<const std::string> args);
    void gamma_cmd(xewe::span<const std::string> args);
    bool set_end(bool hot, const std::string& hex, bool persist);
    void use_default_gradient();
    void lights_cmd(xewe::span<const std::string> args);

    Fan& fan;
    Mlx90614& mlx90614;
    TempLan& temp_lan;
    Led& led;

    PadStore data;
    std::vector<curve_math::GradientStop> stops; // parsed data.gradient
    WebServer* server{nullptr};
    float temperature{NAN}; // last reading, NaN offline
    static constexpr uint8_t SOLID_MODE = 0; // the led module's Solid mode id
    bool lit{true}; // strip state, with hysteresis
    uint32_t last_update_ms{0};
    uint32_t last_change_ms{0};
    bool changed_once{false}; // no rate limit before the first change
};
