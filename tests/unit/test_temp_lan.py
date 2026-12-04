# SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
# SPDX-License-Identifier: GPL-3.0-only
# xewe-chill-os/tests/unit/test_temp_lan.py
"""Source checks of src/TempLan/, and the body parser of Parse.h built with g++."""

import re
import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]  # the project: tests/unit/ -> tests/ -> root
SRC = ROOT / "src" / "TempLan"
UNIT = Path(__file__).resolve().parent
ID_ARG = re.compile(r'/\*\s*id\s*\*/\s*"([^"]*)"')
SETTING_KEY = re.compile(r'xewe::setting<[^>]*>\s*\(\s*"([^"]*)"')
DEFINE = re.compile(r"^#define\s+(\w+)\s", re.MULTILINE)


@pytest.mark.unit
def test_id_and_prefix():
    cpp = (SRC / "TempLan.cpp").read_text()
    ids = ID_ARG.findall(cpp)
    assert ids == ["temp_lan"]
    assert len(ids[0]) <= 15
    for name in DEFINE.findall((SRC / "Config.h").read_text()):
        assert name.startswith("XEWE_TEMP_LAN_"), name


@pytest.mark.unit
def test_runtime_defaults_match_setting_keys():
    cpp = (SRC / "TempLan.cpp").read_text()
    config = (SRC / "Config.h").read_text()
    runtime = config.split("/* ---- end default runtime values ---- */")[0]
    keys = SETTING_KEY.findall(cpp)
    assert keys == ["url", "period_ms", "stale_ms", "avg_ms"]
    for key in keys:
        assert f"#define XEWE_TEMP_LAN_{key.upper()} " in runtime, key


@pytest.mark.unit
def test_registered_in_sketch():
    ino = (ROOT / "xewe-chill-os.ino").read_text()
    assert "TempLan temp_lan(os);" in ino
    assert ino.index("TempLan temp_lan(os);") < ino.index("PadWeb pad_web(")


@pytest.mark.unit
def test_loop_never_does_http():
    """The request runs in the fetch task; loop() only raises fetch_now."""
    cpp = (SRC / "TempLan.cpp").read_text()
    body = cpp.split("void TempLan::loop() {")[1].split("\n}\n")[0]
    assert "http" not in body.lower()
    assert "cli(" not in cpp


@pytest.mark.unit
def test_parse_unit_gpp(tmp_path):
    """tests/unit/test_temp_lan.cpp: one number with whitespace, range, garbage rejected."""
    gpp = shutil.which("g++")
    if gpp is None:
        pytest.skip("g++ not installed")
    exe = tmp_path / "test_temp_lan"
    subprocess.run(
        [
            gpp,
            "-std=c++17",
            "-Wall",
            "-Wextra",
            "-Werror",
            "-o",
            str(exe),
            str(UNIT / "test_temp_lan.cpp"),
        ],
        check=True,
    )
    run = subprocess.run(
        [str(exe)], capture_output=True, text=True, timeout=30, check=False
    )
    assert run.returncode == 0, run.stdout + run.stderr
    summary = re.search(r"PASSED: (\d+) check\(s\), 0 failure\(s\)", run.stdout)
    assert summary, run.stdout
    assert int(summary[1]) >= 24
