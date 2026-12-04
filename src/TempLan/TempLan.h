// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-chill-os/src/TempLan/TempLan.h
#pragma once

#include <atomic>
#include <cmath>
#include <mutex>
#include <string>

#include <XeWeCore.h>

#include "Config.h"
#include "Parse.h"

// Called from the main loop after every poll, so keep it short. Offline means NaN.
struct TempLanListener {
    virtual ~TempLanListener() = default;
    virtual void on_lan_temperature(float celsius, bool online) = 0;
};

// Polls an HTTP URL that answers with one number (°C). The request runs in its own task, so a
// slow or dead host never blocks loop().
class TempLan : public xewe::Module {
public:
    explicit TempLan(xewe::Os& host);

    void begin_routines_required() override;
    void loop() override;
    void reset(const bool verbose = false, const bool do_restart = true,
        const bool keep_enabled = true) override;
    std::string status(const bool verbose = false) const override;
    xewe::Settings settings() const override;

    // NaN while disabled, unset, or stale
    float get_temp() const;
    bool is_online() const;
    std::string get_json() const;

    xewe::ListenerSet<TempLanListener, XEWE_TEMP_LAN_LISTENERS_MAX> listeners;

protected:
    void on_setting_changed(const xewe::SettingDef& def) override;

private:
    static void task_entry(void* self);
    void task_loop();
    void fetch_once();
    void notify();
    std::string url_copy() const;
    void publish_url();

    void url_cmd(xewe::span<const std::string> args);
    void read_cmd(xewe::span<const std::string> args);

    std::string url{XEWE_TEMP_LAN_URL}; // table rows; the task reads active_url, never these
    uint32_t period_ms{XEWE_TEMP_LAN_PERIOD_MS};
    uint32_t stale_ms{XEWE_TEMP_LAN_STALE_MS};
    uint32_t avg_ms{XEWE_TEMP_LAN_AVG_MS};

    // written by the task, read by loop()
    std::atomic<float> fetched{NAN};
    std::atomic<uint32_t> fetch_seq{0};
    std::atomic<uint32_t> errors{0};
    std::atomic<int> last_http{0};
    std::atomic<bool> fetch_now{false};

    uint32_t seen_seq{0};
    float last_raw{NAN}; // the latest reading, before averaging
    temp_lan_parse::WindowAverage window;
    uint32_t last_good_ms{0};
    uint32_t last_request_ms{0};
    bool requested_once{false};
    bool online{false};
    float temperature{NAN};
    std::string active_url; // the task's copy of `url`, under url_lock
    mutable std::mutex url_lock;
    void* task{nullptr};
};
