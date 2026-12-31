#!/usr/bin/env chai
"""Verify and vendor a pinned Jirachi release without external tools."""

import hashlib
import os
import re
import sys


ARTIFACTS = (
    ("system.css", "system.css"),
    ("manifest.json", "JIRACHI_MANIFEST.json"),
    ("NOTICE", "JIRACHI_NOTICE"),
)
REQUIRED = tuple(name for name, _ in ARTIFACTS)
CHECKSUM = "checksums.sha256"
CHECKSUM_LINE = re.compile(r"([0-9a-f]{64})  ([^\r\n]+)\Z")


class Invalid(ValueError):
    pass


def fail(message):
    raise Invalid(message)


def checksums(source):
    path = os.path.join(source, CHECKSUM)
    with open(path, "rb") as stream:
        text = stream.read().decode("ascii").replace("\r\n", "\n")
    lines = text.split("\n")
    if lines and lines[-1] == "":
        lines.pop()
    entries = {}
    for number, line in enumerate(lines, 1):
        match = CHECKSUM_LINE.fullmatch(line)
        if not match:
            fail(f"{CHECKSUM}:{number}: malformed entry (expected <64 lowercase hex>  <filename>)")
        digest, name = match.groups()
        if name not in REQUIRED:
            fail(f"{CHECKSUM}:{number}: unexpected filename: {name!r}")
        if name in entries:
            fail(f"{CHECKSUM}:{number}: duplicate entry: {name}")
        entries[name] = digest
    for name in REQUIRED:
        if name not in entries:
            fail(f"{CHECKSUM} missing required entry: {name}")
    return entries


def main(args):
    if len(args) != 1:
        print("Usage: chai tools/vendor_style.py <path-to-jirachi-dist-dir>", file=sys.stderr)
        return 2

    source = args[0]
    script = globals().get("__file__", sys.argv[0])
    root = os.path.dirname(os.path.dirname(os.path.realpath(script)))
    destination = os.path.join(root, "styles")
    staged = []
    try:
        for name in (*REQUIRED, CHECKSUM):
            path = os.path.join(source, name)
            if not os.path.isfile(path):
                fail(f"missing required artifact file: {path}")
        entries = checksums(source)
        verified = {}
        for name in REQUIRED:
            path = os.path.join(source, name)
            with open(path, "rb") as stream:
                data = stream.read()
            digest = hashlib.sha256(data).hexdigest()
            if digest != entries[name]:
                fail(f"checksum mismatch: {name}: expected {entries[name]}, got {digest}")
            verified[name] = data
        for name, target in ARTIFACTS:
            dst = os.path.join(destination, target)
            tmp = dst + ".tmp"
            with open(tmp, "wb") as stream:
                stream.write(verified[name])
            staged.append((tmp, dst))
        for tmp, dst in staged:
            os.rename(tmp, dst)
        staged.clear()
    except (Invalid, OSError, UnicodeError) as error:
        for tmp, _ in staged:
            try:
                if os.path.exists(tmp):
                    os.remove(tmp)
            except OSError:
                pass
        print(f"[FAIL] {error}", file=sys.stderr)
        return 1

    print(f"[OK] Vendored Jirachi release from {source} into {destination}/")
    print("     Next: run 'make lib test verify-baseline' to verify unchanged frames.")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
