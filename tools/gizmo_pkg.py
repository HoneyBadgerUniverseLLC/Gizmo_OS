#!/usr/bin/env python3
"""Local native application package and staging manager. No device access."""
import argparse
import hashlib
import json
import re
import struct
from pathlib import Path

MAGIC = b"GPK1"
MAX_IMAGE = 0xdf00
MAX_MANIFEST = 1024
NAME = re.compile(r"[a-z][a-z0-9-]{0,31}")
VERSION = re.compile(r"[0-9]{1,6}\.[0-9]{1,6}\.[0-9]{1,6}")

def validate(meta, image):
    if not isinstance(meta, dict) or set(meta) != {"name", "version", "abi", "load", "sha256"}:
        raise ValueError("invalid manifest fields")
    if not isinstance(meta["name"], str) or not NAME.fullmatch(meta["name"]):
        raise ValueError("invalid package name")
    if not isinstance(meta["version"], str) or not VERSION.fullmatch(meta["version"]):
        raise ValueError("invalid package version")
    if type(meta["abi"]) is not int or meta["abi"] != 1 or meta["load"] != 0x2000:
        raise ValueError("unsupported ABI or load address")
    if not 0 < len(image) <= MAX_IMAGE:
        raise ValueError("invalid image length")
    if meta["sha256"] != hashlib.sha256(image).hexdigest():
        raise ValueError("image checksum mismatch")
    return meta

def pack(name, version, image):
    meta = dict(name=name, version=version, abi=1, load=0x2000,
                sha256=hashlib.sha256(image).hexdigest())
    validate(meta, image)
    manifest = json.dumps(meta, sort_keys=True, separators=(",", ":")).encode("ascii")
    return MAGIC + struct.pack("<H", len(manifest)) + manifest + image

def unpack(data):
    if len(data) < 6 or data[:4] != MAGIC:
        raise ValueError("invalid package magic")
    n = struct.unpack_from("<H", data, 4)[0]
    if not 0 < n <= MAX_MANIFEST or len(data) <= 6+n:
        raise ValueError("invalid manifest size")
    meta = json.loads(data[6:6+n].decode("ascii"))
    image = data[6+n:]
    return validate(meta, image), image

def read_package(path):
    with Path(path).open("rb") as f:
        data = f.read(6 + MAX_MANIFEST + MAX_IMAGE + 1)
    return unpack(data)

def stage(path, directory):
    meta, image = read_package(path)
    directory = Path(directory)
    directory.mkdir(parents=True, exist_ok=True)
    target = directory / (meta["name"] + ".gpk")
    # Exclusive create prevents accidental replacement of a staged package.
    with target.open("xb") as f:
        f.write(pack(meta["name"], meta["version"], image))
    return target

def export_raw(path, directory, filename):
    """Export a verified payload to an existing local staging directory."""
    if not re.fullmatch(r"[A-Z0-9_]{1,8}\.BIN", filename):
        raise ValueError("use an uppercase FAT 8.3 name ending in .BIN")
    _, image = read_package(path)
    directory = Path(directory)
    if not directory.is_dir():
        raise ValueError("staging directory must already exist")
    target = directory / filename
    with target.open("xb") as f:
        f.write(image)
    return target


def catalog(directory):
    for path in sorted(Path(directory).glob("*.gpk")):
        meta, _ = read_package(path)
        if path.name != meta["name"] + ".gpk":
            raise ValueError("staged package filename mismatch")
        yield meta

def main():
    p = argparse.ArgumentParser(description=__doc__)
    sub = p.add_subparsers(dest="cmd", required=True)
    a = sub.add_parser("pack")
    for arg in ("name", "version", "image", "output"):
        a.add_argument(arg)
    a = sub.add_parser("inspect"); a.add_argument("package")
    a = sub.add_parser("stage"); a.add_argument("package"); a.add_argument("directory")
    a = sub.add_parser("list"); a.add_argument("directory")
    a = sub.add_parser("export-raw")
    for arg in ("package", "directory", "filename"):
        a.add_argument(arg)
    args = p.parse_args()
    try:
        if args.cmd == "pack":
            with Path(args.image).open("rb") as f:
                image = f.read(MAX_IMAGE + 1)
            Path(args.output).write_bytes(pack(args.name, args.version, image))
        elif args.cmd == "inspect":
            print(json.dumps(read_package(args.package)[0], indent=2))
        elif args.cmd == "stage":
            print(stage(args.package, args.directory))
        elif args.cmd == "export-raw":
            print(export_raw(args.package, args.directory, args.filename))
        else:
            for meta in catalog(args.directory):
                print(meta["name"], meta["version"])
    except (OSError, ValueError) as exc:
        p.exit(1, f"gizmo-pkg: {exc}\n")

if __name__ == "__main__":
    main()
