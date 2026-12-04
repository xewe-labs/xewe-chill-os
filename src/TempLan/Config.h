// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-chill-os/src/TempLan/Config.h
/*
The values of TempLan (id temp_lan, prefix XEWE_TEMP_LAN_), in the module form of XeWeCore's
doc/config.md. A --define or a line in the project's Config.h wins.
*/
#pragma once

/* ---- start default runtime values ---- */

/* URL that answers GET with one number in C (temp_lan/url), up to 127 characters, "" = off */
#ifndef XEWE_TEMP_LAN_URL
#define XEWE_TEMP_LAN_URL ""
#endif

/* Poll period (temp_lan/period_ms), ms, 1000 to 600000 */
#ifndef XEWE_TEMP_LAN_PERIOD_MS
#define XEWE_TEMP_LAN_PERIOD_MS 1000
#endif

/* The reported temperature is the mean of the readings from this long (temp_lan/avg_ms), ms,
 * 0 (no averaging) to 60000 */
#ifndef XEWE_TEMP_LAN_AVG_MS
#define XEWE_TEMP_LAN_AVG_MS 10000
#endif

/* No good reading for this long counts as offline (temp_lan/stale_ms), ms, 2000 to 3600000 */
#ifndef XEWE_TEMP_LAN_STALE_MS
#define XEWE_TEMP_LAN_STALE_MS 30000
#endif

/* ---- end default runtime values ---- */

/* ---- start compile time defined constants ---- */

/* HTTP connect and read timeout, ms */
#ifndef XEWE_TEMP_LAN_TIMEOUT_MS
#define XEWE_TEMP_LAN_TIMEOUT_MS 2000
#endif

/* Listener slots of the temperature fan-out (xewe::ListenerSet, no heap) */
#ifndef XEWE_TEMP_LAN_LISTENERS_MAX
#define XEWE_TEMP_LAN_LISTENERS_MAX 4
#endif

/* Stack of the fetch task, bytes */
#ifndef XEWE_TEMP_LAN_TASK_STACK
#define XEWE_TEMP_LAN_TASK_STACK 6144
#endif

/* ---- end compile time defined constants ---- */
