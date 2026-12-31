#!/usr/bin/env python3
"""In-house Sapphire 2.1 qualification, ABI snapshot, and six-profile report generator."""

import argparse
import json
import os
import platform
import re
import struct
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PROFILES = [
    ("sysv_x64", "ELF", "x64"),
    ("aapcs64", "ELF", "a64"),
    ("darwin_x64", "Mach-O", "x64"),
    ("darwin_a64", "Mach-O", "a64"),
    ("win64_x64", "COFF/PE", "x64"),
    ("win64_a64", "COFF/PE", "a64"),
]


def run_cmd(cmd, cwd=ROOT, timeout=180):
    t0 = time.monotonic()
    p = subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=timeout)
    dt = time.monotonic() - t0
    return p.returncode, p.stdout, p.stderr, dt


def git_rev(path):
    if not Path(path).exists():
        return "missing"
    rc, out, _, _ = run_cmd(["git", "-C", str(path), "rev-parse", "--short", "HEAD"])
    return out.strip() if rc == 0 else "unknown"


def inspect_object_bytes(path: Path, fmt: str, arch: str, is_obj: bool):
    data = path.read_bytes()
    size = len(data)
    if fmt == "ELF":
        if len(data) < 64 or data[:4] != b"\x7fELF":
            return {"ok": False, "detail": "bad ELF magic", "size": size}
        e_type, e_machine = struct.unpack_from("<HH", data, 16)
        exp_mach = 0x3E if arch == "x64" else 0xB7
        exp_type = 1 if is_obj else 2
        if e_machine != exp_mach or e_type != exp_type:
            return {"ok": False, "detail": f"unexpected ELF type={e_type} machine=0x{e_machine:x}", "size": size}
        return {"ok": True, "detail": f"ELF64 machine=0x{e_machine:x}", "size": size}
    if fmt == "Mach-O":
        if len(data) < 32:
            return {"ok": False, "detail": "truncated Mach-O", "size": size}
        magic = struct.unpack_from("<I", data, 0)[0]
        if magic != 0xFEEDFACF:
            return {"ok": False, "detail": f"bad Mach-O magic 0x{magic:08x}", "size": size}
        cputype, _, filetype, ncmds = struct.unpack_from("<IIII", data, 4)
        exp_cpu = 0x01000007 if arch == "x64" else 0x0100000C
        exp_ft = 1 if is_obj else 2
        if cputype != exp_cpu or filetype != exp_ft:
            return {"ok": False, "detail": f"unexpected Mach-O cpu=0x{cputype:x} type={filetype}", "size": size}
        return {"ok": True, "detail": f"Mach-O64 cpu=0x{cputype:x} type={filetype} cmds={ncmds}", "size": size}
    if fmt == "COFF/PE":
        exp_mach = 0x8664 if arch == "x64" else 0xAA64
        if not is_obj:
            if len(data) < 64 or data[:2] != b"MZ":
                return {"ok": False, "detail": "bad or truncated PE header", "size": size}
            pe_off = struct.unpack_from("<I", data, 60)[0]
            if pe_off + 24 > len(data) or data[pe_off : pe_off + 4] != b"PE\x00\x00":
                return {"ok": False, "detail": "bad PE signature", "size": size}
            mach, nsec = struct.unpack_from("<HH", data, pe_off + 4)
            if mach != exp_mach:
                return {"ok": False, "detail": f"unexpected PE machine 0x{mach:x}", "size": size}
            return {"ok": True, "detail": f"PE32+ machine=0x{mach:x} sections={nsec}", "size": size}
        if len(data) < 20:
            return {"ok": False, "detail": "truncated COFF", "size": size}
        mach, nsec = struct.unpack_from("<HH", data, 0)
        if mach != exp_mach:
            return {"ok": False, "detail": f"unexpected COFF machine 0x{mach:x}", "size": size}
        if 20 + nsec * 40 > len(data):
            return {"ok": False, "detail": "truncated COFF section table", "size": size}
        nrelocs = 0
        for i in range(nsec):
            off = 20 + i * 40
            nrelocs += struct.unpack_from("<H", data, off + 32)[0]
        return {"ok": True, "detail": f"COFF machine=0x{mach:x} sections={nsec} relocs={nrelocs}", "size": size}
    return {"ok": False, "detail": "unknown format", "size": size}


def parse_check_summary(text):
    m = re.findall(r"(\d+) proven, (\d+) violated, (\d+) unproven, (\d+) findings", text)
    if not m:
        return None
    p, v, u, f = (sum(int(x[i]) for x in m) for i in range(4))
    return {"proven": p, "violated": v, "unproven": u, "findings": f}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sapphire", default=str(ROOT.parent / "sapphire" / "sapphire"))
    ap.add_argument("--build-dir", default=str(ROOT / "build-qualify"))
    ap.add_argument("--json-out", default=str(ROOT / "build-qualify" / "report.json"))
    ap.add_argument("--md-out", default="")
    ap.add_argument("--skip-checks", action="store_true")
    args = ap.parse_args()

    sapphire = Path(args.sapphire).resolve()
    sapphire_root = sapphire.parent
    bdir = Path(args.build_dir).resolve()
    bdir.mkdir(parents=True, exist_ok=True)

    kahlua_dir = ROOT.parent / "kahlua"
    chai_dir = ROOT.parent / "chai"
    espresso_dir = ROOT.parent / "espresso"
    vapor_dir = ROOT.parent / "vapor"

    rc, ver_out, _, _ = run_cmd([str(sapphire), "version", "--json"])
    sapphire_ver = json.loads(ver_out) if rc == 0 else {"raw": ver_out.strip()}
    _, cc_ver, _, _ = run_cmd(["cc", "--version"])

    meta = {
        "milotic_rev": git_rev(ROOT),
        "sapphire_rev": git_rev(sapphire_root),
        "sapphire_version": sapphire_ver,
        "kahlua_rev": git_rev(kahlua_dir),
        "chai_rev": git_rev(chai_dir),
        "espresso_rev": git_rev(espresso_dir),
        "vapor_rev": git_rev(vapor_dir),
        "host": f"{platform.system()} {platform.machine()}",
        "cc": cc_ver.splitlines()[0] if cc_ver else "unknown",
    }

    # Precompile KBC1 for desktop_app
    kahlua_host = kahlua_dir / "build" / "kahlua_host"
    if not kahlua_host.exists():
        print(f"[FAIL] kahlua_host not found at {kahlua_host}", file=sys.stderr)
        sys.exit(1)
    for lua_in, kbc_out in (
        (ROOT / "kahlua" / "sdk_ui.lua", bdir / "sdk_ui.kbc"),
        (ROOT / "examples" / "desktop_app" / "app.lua", bdir / "desktop_app.kbc"),
    ):
        krc, _, kerr, _ = run_cmd([str(kahlua_host), "--compile", "--strip", "-o", str(kbc_out), str(lua_in)])
        if krc != 0:
            print(f"[FAIL] kahlua_host failed on {lua_in}: {kerr}", file=sys.stderr)
            sys.exit(1)

    # Artifact definitions
    def artifact_spec(name, abi, arch):
        inc_core = ["-I", str(bdir), "-I", str(sapphire_root)]
        if name == "core":
            return "c_abi.hydro", inc_core, True
        if name == "media":
            return "media/c_media_abi.hydro", inc_core, True
        if name == "bifrost":
            src = "bifrost/c_bifrost_abi_x64.hydro" if arch == "x64" else "bifrost/c_bifrost_abi_a64.hydro"
            return src, inc_core, True
        if name == "kahlua":
            return "kahlua/c_kahlua_abi.hydro", ["-I", str(kahlua_dir)] + inc_core, True
        if name == "chai":
            return "chai/c_chai_abi.hydro", ["-I", str(chai_dir), "-I", str(chai_dir / "src")] + inc_core, True
        if name == "espresso":
            src = "espresso/c_espresso_abi_x64.hydro" if arch == "x64" else "espresso/c_espresso_abi.hydro"
            return src, ["-I", str(espresso_dir), "-I", str(espresso_dir / "src")] + inc_core, True
        if name == "desktop":
            return "examples/desktop_app/main.asm", ["-I", str(kahlua_dir)] + inc_core, False
        raise ValueError(name)

    artifacts = ["core", "media", "bifrost", "kahlua", "chai", "espresso", "desktop"]
    rows = []
    for abi, fmt, arch in PROFILES:
        for name in artifacts:
            src, inc, is_obj = artifact_spec(name, abi, arch)
            ext = ".o" if is_obj else (".exe" if fmt == "COFF/PE" else "")
            out_path = bdir / f"{name}_{abi}{ext}"
            if out_path.exists():
                out_path.unlink()
            build_cmd = [str(sapphire), "build", "--no-cache", "--opt", "safe"]
            if is_obj:
                build_cmd += ["--emit", "obj", "--prune"]
            elif fmt == "Mach-O":
                build_cmd += ["--sign-macho"]
            build_cmd += ["--target", abi] + inc + ["-o", str(out_path), src]
            rc, out, err, dt = run_cmd(build_cmd)
            row = {
                "profile": abi,
                "format": fmt,
                "artifact": name,
                "source": src,
                "build_ok": False,
                "build_s": round(dt, 2),
                "size": 0,
                "inspect": "",
                "contracts": None,
                "undef_count": None,
                "error": "",
            }
            if rc == 0 and out_path.exists():
                ins = inspect_object_bytes(out_path, fmt, arch, is_obj)
                row["size"] = ins["size"]
                row["inspect"] = ins["detail"]
                row["build_ok"] = ins["ok"]
                if not ins["ok"]:
                    row["error"] = ins["detail"]
                if ins["ok"] and fmt == "ELF" and is_obj:
                    nrc, nout, nerr, _ = run_cmd(["nm", "-u", str(out_path)])
                    if nrc == 0:
                        undefs = [l.strip() for l in nout.splitlines() if l.strip()]
                        row["undef_count"] = len(undefs)
                    else:
                        row["build_ok"] = False
                        row["error"] = f"nm failed: {nerr.strip()}"
            else:
                first_err = next((l.strip() for l in (err + "\n" + out).splitlines() if "error:" in l), (err or out).strip()[:160])
                row["error"] = first_err or "missing output artifact"

            if is_obj and row["build_ok"] and not args.skip_checks:
                chk_cmd = [str(sapphire), "check", "--opt", "safe", "--emit", "obj", "--prune", "--failures-only", "--target", abi] + inc + [src]
                crc, cout, cerr, _ = run_cmd(chk_cmd)
                row["contracts"] = parse_check_summary(cout + "\n" + cerr)
                row["check_ok"] = crc == 0
                if crc != 0:
                    row["build_ok"] = False
                    row["error"] = "contract check failed"
            rows.append(row)
            status = "PASS" if row["build_ok"] else "FAIL"
            print(f"[{status}] {abi:10s} {name:8s} {row['size']:8d}B  {row['inspect'] or row['error']}", flush=True)

    # Host ELF symbol snapshot & DT_TEXTREL check
    host_abi = "aapcs64" if platform.machine() in ("aarch64", "arm64") else "sysv_x64"
    exports = {}
    textrel = {}
    for name in ("core", "media", "bifrost", "kahlua", "chai", "espresso"):
        obj = bdir / f"{name}_{host_abi}.o"
        if obj.exists():
            rc, out, _, _ = run_cmd(["nm", "-g", "--defined-only", str(obj)])
            syms = sorted(l.split()[-1] for l in out.splitlines() if len(l.split()) >= 3)
            exports[name] = {"count": len(syms), "symbols": syms}
            if name != "espresso":
                so = bdir / f"libmilotic_{name}.so"
                lrc, _, _, _ = run_cmd(["cc", "-shared", "-Wl,-z,text", "-o", str(so), str(obj)])
                rrc, rout, _, _ = run_cmd(["readelf", "-d", str(so)])
                textrel[name] = {"link_ok": lrc == 0, "has_textrel": "TEXTREL" in rout if rrc == 0 else None}
            else:
                so = bdir / "libmilotic_espresso.so"
                core_obj = bdir / f"core_{host_abi}.o"
                lrc, _, _, _ = run_cmd(["cc", "-shared", "-Wl,-z,text", "-o", str(so), str(core_obj), str(obj)])
                rrc, rout, _, _ = run_cmd(["readelf", "-d", str(so)])
                textrel[name] = {"link_ok": lrc == 0, "has_textrel": "TEXTREL" in rout if rrc == 0 else None}

    report = {"meta": meta, "exports": exports, "textrel": textrel, "matrix": rows}
    Path(args.json_out).write_text(json.dumps(report, indent=2) + "\n")

    if args.md_out:
        lines = [
            "# Milotic on Sapphire 2.1 — Six-Profile Qualification Report",
            "",
            "## Baseline & Toolchain",
            "",
            f"- **Milotic revision:** `{meta['milotic_rev']}`",
            f"- **Sapphire revision:** `{meta['sapphire_rev']}` (`{meta['sapphire_version'].get('version', 'unknown')}`, `blake3={meta['sapphire_version'].get('binary_blake3', 'unknown')}`)",
            f"- **Stdlib:** `{meta['sapphire_version'].get('stdlib_version', 'unknown')}` (`merkle={meta['sapphire_version'].get('stdlib_merkle', 'unknown')}`)",
            f"- **Runtimes:** Kahlua `{meta['kahlua_rev']}`, Chai `{meta['chai_rev']}`, Espresso `{meta['espresso_rev']}`, Vapor `{meta['vapor_rev']}`",
            f"- **Host:** `{meta['host']}`, `{meta['cc']}`",
            "",
            "## Public Export Counts & ELF `DT_TEXTREL` Audit (`" + host_abi + "`)",
            "",
            "| Package | Defined Global Exports | `cc -shared -Wl,-z,text` | `DT_TEXTREL` |",
            "| --- | ---: | --- | --- |",
        ]
        for name in ("core", "media", "bifrost", "kahlua", "chai", "espresso"):
            ex = exports.get(name, {})
            tr = textrel.get(name, {})
            lines.append(f"| `{name}` | {ex.get('count', 0)} | {'PASS' if tr.get('link_ok') else 'FAIL'} | {'NONE' if tr.get('has_textrel') is False else 'CHECK'} |")

        lines += [
            "",
            "## Six-Profile Artifact Matrix",
            "",
            "| Profile | Format | Artifact | Build | Size (B) | Contracts (P/V/U) | Object / Image Inspection | Notes / Gap |",
            "| --- | --- | --- | --- | ---: | --- | --- | --- |",
        ]
        for r in rows:
            c = r["contracts"]
            cstr = f"{c['proven']}/{c['violated']}/{c['unproven']}" if c else "-"
            status = "PASS" if r["build_ok"] else "FAIL"
            note = r["error"] if not r["build_ok"] else (f"undef={r['undef_count']}" if r["undef_count"] is not None else "cross-built")
            lines.append(f"| `{r['profile']}` | {r['format']} | `{r['artifact']}` | {status} | {r['size']} | {cstr} | {r['inspect']} | {note} |")
        Path(args.md_out).write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
