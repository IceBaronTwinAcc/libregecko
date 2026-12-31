#!/usr/bin/env python3
"""Execute the CPU/GPU/DSP fixture in an isolated, stock-clock BigPEmu."""

import argparse
from contextlib import contextmanager
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import time


@contextmanager
def emulator_process(root, emulator, image, config, arguments, log_path):
    env = os.environ | {"GEX_BIGPEMU": str(emulator), "GEX_BIGPEMU_CONFIG": str(config)}
    with log_path.open("w") as log:
        process = subprocess.Popen(
            ["sh", root / "tools/run_jaguar_headless.sh", str(image), *arguments],
            env=env,
            stdout=log,
            stderr=subprocess.STDOUT,
            start_new_session=True,
        )
        try:
            yield process
        finally:
            try:
                os.killpg(process.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                try:
                    os.killpg(process.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                process.wait()


def compile_probe(root, build, compiler, config, header_text, source=None, stem="libregecko_probe"):
    scripts = compiler.parent / "Scripts"
    if not compiler.is_file() or not scripts.is_dir():
        raise RuntimeError(f"BigPEmu probe compiler installation not found: {compiler}")
    (scripts / f"{stem}_addresses.h").write_text(header_text)
    shutil.copyfile(source or Path(__file__).with_name("emulator_probe.c"), scripts / f"{stem}.c")
    module = scripts / f"{stem}.bigpcvm"
    module.unlink(missing_ok=True)
    log_path = build / "emulator-probe-compile.log"
    with emulator_process(root, compiler, "*null", config, ["-devmode", "-logging"], log_path) as process:
        deadline = time.monotonic() + 60
        previous_size = 0
        while process.poll() is None and time.monotonic() < deadline:
            size = module.stat().st_size if module.exists() else 0
            if size and size == previous_size:
                break
            previous_size = size
            time.sleep(0.1)
        else:
            raise RuntimeError(f"BigPEmu probe compilation failed; see {log_path}")
    return module


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    probe = parser.add_mutually_exclusive_group()
    probe.add_argument("--compiled-probe", type=Path)
    probe.add_argument(
        "--compiler-emulator",
        type=Path,
        help="BigPEmu installation used only to compile the read-only probe (Windows build via isolated Wine)",
    )
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    build = args.build.resolve()
    sdk = Path(os.environ.get("GEX_JAGUAR_SDK", root / "bin/Jaguar/SDK"))
    emulator = Path(os.environ.get("GEX_BIGPEMU", root / "bin/Jaguar/BigPEmu/bigpemu/bigpemu")).resolve()
    if emulator.suffix.lower() == ".exe":
        parser.error("Use native Linux BigPEmu for execution; --compiler-emulator accepts the Windows build")
    symbols = {}
    for line in subprocess.check_output(
        [sdk / "bin/m68k-jaguar-elf-nm", "-P", build / "sdk-smoke.elf"], text=True
    ).splitlines():
        fields = line.split()
        if len(fields) >= 3:
            symbols[fields[0]] = int(fields[2], 16)
    header_text = "".join(
        f"#define {macro} 0x{symbols[symbol]:x}\n"
        for macro, symbol in (
            ("LIBREGECKO_RESULT_ADDRESS", "libregecko_result"),
            ("LIBREGECKO_GPU_RESULT_ADDRESS", "gpu_result"),
            ("LIBREGECKO_DSP_RESULT_ADDRESS", "dsp_result"),
        )
    )
    image = build / "sdk-smoke.rom"
    shutil.copyfile(build / "sdk-smoke.bin", image)
    config = build / "emulator.bigpcfg"
    config.write_text(
        json.dumps(
            {
                "BigPEmuConfig": {
                    "System": {
                        "RISCClock": 2,
                        "M68KClock": 2,
                        "BlitterSpeed": 2,
                        "PipelineEnabled": 1,
                        "RunAhead": 0,
                    },
                    "Video": {"DisplayMode": 1},
                }
            }
        )
    )
    module = args.compiled_probe
    if module is None:
        compiler = args.compiler_emulator or root / "bin/Jaguar/BigPEmu/Windows/BigPEmu.exe"
        module = compile_probe(root, build, compiler.resolve(), config, header_text)
    shutil.copyfile(module, image.with_suffix(".bigpcvm"))
    log_path = build / "emulator-probe.log"
    guest_log = emulator.parent / "debug_log.txt"
    guest_log.unlink(missing_ok=True)
    arguments = [
        "-forceloadaddr",
        hex(symbols["_start"]),
        "-forcerunaddr",
        hex(symbols["_start"]),
        "-logging",
    ]
    report_pattern = re.compile(
        r"LibreGecko probe: result=(\d+) GPU=(\d+) DSP=(\d+) PC=([0-9a-f]+) "
        r"GPUCTRL=([0-9a-f]+) DSPCTRL=([0-9a-f]+)"
    )
    with emulator_process(root, emulator, image, config, arguments, log_path) as process:
        deadline = time.monotonic() + 60
        while process.poll() is None and time.monotonic() < deadline:
            contents = guest_log.read_text(errors="replace") if guest_log.exists() else ""
            for report in report_pattern.finditer(contents):
                result, gpu, dsp = (int(report[i]) for i in (1, 2, 3))
                pc, gpu_control, dsp_control = (int(report[i], 16) for i in (4, 5, 6))
                if (result, gpu, dsp) == (48, 22, 22) and not (gpu_control & 1 or dsp_control & 1):
                    print(f"CPU/GPU/DSP execution passed: result={result}, GPU={gpu}, DSP={dsp}, PC={pc:#x}")
                    return
            time.sleep(0.1)
        raise RuntimeError(f"Jaguar execution probe failed (no completed guest-state report); see {log_path}")


if __name__ == "__main__":
    main()
