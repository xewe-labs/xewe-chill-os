// SPDX-FileCopyrightText: 2025-2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-chill-os/src/PadWeb/index_html.h: the pad page asset
#pragma once
#include <pgmspace.h>
static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1.0" />
  <title>XeWe Laptop Chiller</title>
  <link rel="stylesheet" href="/static/styles.css" />
</head>
<body>
  <div class="page">
    <header class="header">
      <div>
        <h1>XeWe Laptop Chiller</h1>
      </div>
    </header>

    <div class="control-block">
      <div class="curve-head">
        <h2>Curve</h2>
      </div>

      <div class="curve-canvas-wrap">
        <canvas id="curveCanvas" width="960" height="440"></canvas>
        <div id="curveGradientBar" class="gradient-bar"></div>
      </div>

      <table class="curve-table">
        <thead>
          <tr>
            <th>Temp (°C)</th>
            <th>Fan (%)</th>
            <th></th>
          </tr>
        </thead>
        <tbody id="curveTableBody"></tbody>
      </table>

      <hr>
      <button id="addPointBtn" class="btn btn-secondary">Add Point</button>
      <button id="saveCurveBtn" class="btn btn-primary">Save Curve</button>

      <hr>

      <div class="curve-color-pickers">
        <label class="field inline-field">
          <span>Coldest Color</span>
          <input id="curveStartColor" type="color" />
        </label>

        <label class="field inline-field">
          <span>Hottest Color</span>
          <input id="curveEndColor" type="color" />
        </label>
      </div>

      <hr>

      <h2>Strip</h2>
      <div class="strip-settings">
        <label class="field inline-field">
          <span>Mode</span>
          <select id="stripMode">
            <option value="solid">Solid</option>
            <option value="fade">Brightness Fade</option>
          </select>
        </label>

        <label class="field inline-field">
          <span>Below the lowest point</span>
          <select id="stripBelow">
            <option value="cold">Coldest colour</option>
            <option value="off">Off</option>
          </select>
        </label>
      </div>

      <hr>

      <h2>Night dim</h2>
      <div class="strip-settings">
        <label class="field inline-field">
          <input id="nightOn" type="checkbox" />
          <span>On</span>
        </label>
        <label class="field inline-field">
          <span>From</span>
          <input id="nightStart" type="time" />
        </label>
        <label class="field inline-field">
          <span>Until</span>
          <input id="nightEnd" type="time" />
        </label>
        <label class="field inline-field">
          <span>Night brightness</span>
          <input id="nightBri" type="number" min="1" max="255" />
        </label>
        <label class="field inline-field">
          <span>Day brightness</span>
          <input id="dayBri" type="number" min="1" max="255" />
        </label>
      </div>

    </div>
  </div>

  <script src="/static/script.js"></script>
</body>
</html>
)rawliteral";
