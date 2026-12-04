// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-chill-os/src/TempLan/TempLan.cpp

#include "TempLan.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <cstdio>

TempLan::TempLan(xewe::Os& host)
    : xewe::Module(host,
          /* id                  */ "temp_lan",
          /* name                */ "Temp LAN",
          /* description         */ "Temperature from an HTTP URL that answers with one number",
          /* requires_init_setup */ false,
          /* can_be_disabled     */ true,
          /* has_cli_cmds        */ true) {
    register_command({"url", "Set the URL to poll, or \"none\": <url|none>",
        "$temp_lan url http://10.0.0.5:8088/temp", 1,
        [this](xewe::span<const std::string> args) { url_cmd(args); }});

    register_command({"read", "Poll the URL now", "$temp_lan read", 0,
        [this](xewe::span<const std::string> args) { read_cmd(args); }});

    register_command({"print_json", "Print the reading as JSON", "$temp_lan print_json", 0,
        [this](xewe::span<const std::string>) { os.serial.print(get_json()); }});
}

xewe::Settings TempLan::settings() const {
    static constexpr xewe::SettingDef table[] = {
        xewe::setting<&TempLan::url>(
            "url", 127, XEWE_TEMP_LAN_URL, "URL answering with one number in C, \"\" = off"),
        xewe::setting<&TempLan::period_ms>(
            "period_ms", 1000, 600000, XEWE_TEMP_LAN_PERIOD_MS, "Poll period, ms"),
        xewe::setting<&TempLan::stale_ms>("stale_ms", 2000, 3600000, XEWE_TEMP_LAN_STALE_MS,
            "No good reading this long counts as offline, ms"),
        xewe::setting<&TempLan::avg_ms>("avg_ms", 0, 60000, XEWE_TEMP_LAN_AVG_MS,
            "Report the mean of the readings from this long, ms; 0 = no averaging"),
    };
    return {table, this};
}

void TempLan::begin_routines_required() {
    publish_url();
    if (!task) {
        TaskHandle_t h = nullptr;
        xTaskCreate(&TempLan::task_entry, "temp_lan", XEWE_TEMP_LAN_TASK_STACK, this, 1, &h);
        task = h;
    }
    os.serial.print(url.empty() ? "Temp LAN: no URL; set one with $temp_lan url <url>"
                                : "Temp LAN: polling " + url);
}

void TempLan::loop() {
    const uint32_t now = millis();

    const uint32_t seq = fetch_seq.load();
    if (seq != seen_seq) {
        seen_seq = seq;
        const float v = fetched.load();
        if (!std::isnan(v)) {
            last_raw = v;
            window.add(now, v);
            const float avg = window.mean(now, avg_ms);
            temperature = std::isnan(avg) ? v : avg; // avg_ms 0 keeps only this reading
            online = true;
            last_good_ms = now;
            notify();
        }
    }
    if (online && now - last_good_ms > stale_ms) {
        online = false;
        temperature = NAN;
        window.clear();
        notify();
    }

    if (is_disabled() || url.empty())
        return;
    if (!requested_once || now - last_request_ms >= period_ms) {
        requested_once = true;
        last_request_ms = now;
        fetch_now.store(true);
    }
}

void TempLan::reset(const bool verbose, const bool do_restart, const bool keep_enabled) {
    online = false;
    temperature = NAN;
    window.clear();
    // wipes the "temp_lan" namespace and reloads the table defaults
    Module::reset(verbose, do_restart, keep_enabled);
    publish_url();
}

std::string TempLan::status(const bool verbose) const {
    std::string s = Module::status(false);
    s += "\nURL: " + (url.empty() ? std::string("none") : url);
    s += "\nPeriod: " + std::to_string(period_ms) + " ms, stale after " + std::to_string(stale_ms) +
        " ms";
    char buf[96];
    if (online)
        snprintf(buf, sizeof(buf), "\nTemperature: %.2f C (mean of %u over %lu ms, last %.2f C)",
            temperature, static_cast<unsigned>(window.size()), static_cast<unsigned long>(avg_ms),
            last_raw);
    else
        snprintf(buf, sizeof(buf), "\nTemperature: offline");
    s += buf;
    s += "\nLast HTTP status: " + std::to_string(last_http.load());
    s += "\nErrors: " + std::to_string(errors.load());
    if (verbose)
        os.serial.print(s);
    return s;
}

float TempLan::get_temp() const {
    return (!is_disabled() && online) ? temperature : NAN;
}

bool TempLan::is_online() const {
    return !is_disabled() && online;
}

std::string TempLan::get_json() const {
    JsonDocument doc;
    doc["module"] = "Temp LAN";
    doc["url"] = url;
    doc["online"] = is_online();
    if (is_online())
        doc["temp"] = temperature;
    else
        doc["temp"] = nullptr;
    doc["last_http"] = last_http.load();
    doc["errors"] = errors.load();
    std::string out;
    serializeJson(doc, out);
    return out;
}

void TempLan::on_setting_changed(const xewe::SettingDef& def) {
    if (std::string_view(def.key) == "url") {
        publish_url();
        fetch_now.store(true);
    }
}

// ---- internals ----------------------------------------------------------------------------------

void TempLan::notify() {
    const float t = online ? temperature : NAN;
    const bool on = online;
    listeners.notify([&](TempLanListener& l) { l.on_lan_temperature(t, on); });
}

void TempLan::publish_url() {
    std::lock_guard<std::mutex> g(url_lock);
    active_url = url;
}

std::string TempLan::url_copy() const {
    std::lock_guard<std::mutex> g(url_lock);
    return active_url;
}

void TempLan::task_entry(void* self) {
    static_cast<TempLan*>(self)->task_loop();
}

// loop() owns the timing: the task only runs the request it is asked for.
void TempLan::task_loop() {
    for (;;) {
        if (fetch_now.exchange(false))
            fetch_once();
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void TempLan::fetch_once() {
    const std::string target = url_copy();
    if (target.empty() || WiFi.status() != WL_CONNECTED)
        return;
    HTTPClient http;
    http.setConnectTimeout(XEWE_TEMP_LAN_TIMEOUT_MS);
    http.setTimeout(XEWE_TEMP_LAN_TIMEOUT_MS);
    float v = NAN;
    if (http.begin(target.c_str())) {
        const int code = http.GET();
        last_http.store(code);
        if (code == HTTP_CODE_OK)
            v = temp_lan_parse::parse_body(http.getString().c_str());
        http.end();
    } else {
        last_http.store(-1);
    }
    if (std::isnan(v))
        errors.fetch_add(1);
    fetched.store(v);
    fetch_seq.fetch_add(1);
}

// ---- commands -----------------------------------------------------------------------------------

void TempLan::url_cmd(xewe::span<const std::string> args) {
    const std::string value = args[0] == "none" ? "" : args[0];
    if (!value.empty() && value.rfind("http://", 0) != 0) {
        os.serial.print("Use an http:// URL, or none.");
        return;
    }
    if (!apply_setting("url", value)) {
        os.serial.print("Failed to set the URL (at most 127 characters).");
        return;
    }
    os.serial.print(value.empty() ? "Temp LAN off." : "Polling " + value);
}

void TempLan::read_cmd(xewe::span<const std::string>) {
    if (url.empty()) {
        os.serial.print("No URL; set one with $temp_lan url <url>");
        return;
    }
    fetch_now.store(true);
    os.serial.print("Poll requested; $temp_lan status shows the result.");
}
