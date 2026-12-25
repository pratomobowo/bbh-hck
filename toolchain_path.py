"""Ensure the Espressif toolchain bin dir is on the build PATH.

pioarduino (platform-espressif32 55.03.x) installs the unified xtensa/riscv
toolchains under <core>/tools via idf-tools, while PlatformIO Core's PATH
injection (pioplatform.LoadPioPlatform) only resolves packages from
<core>/packages. Result: `xtensa-esp32-elf-g++: command not found` even
though the compiler is installed. This pre: script prepends the toolchain
bin dirs directly, independent of Core's package resolution.
"""

from typing import TYPE_CHECKING, Any

if TYPE_CHECKING:
    Import: Any = None
    env: Any = {}

Import("env")

import os
from os.path import dirname, isdir, join

try:
    _fw = env.PioPlatform().get_package_dir("framework-arduinoespressif32-libs")
    _core = dirname(dirname(_fw))  # <root>/packages/<pkg> -> <root>
    for _cand in ("toolchain-xtensa-esp-elf", "toolchain-riscv32-esp"):
        _bin = join(_core, "tools", _cand, "bin")
        if isdir(_bin):
            env.PrependENVPath("PATH", _bin)
            print(f"[toolchain_path] PATH += {_bin}")
except Exception as _exc:  # never fail the build over this
    print(f"[toolchain_path] skipped: {_exc}")