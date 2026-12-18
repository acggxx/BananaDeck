#!/usr/bin/env python3
"""Validate BananaDeck custom themes and optionally rebuild themes/registry.json."""

import argparse
import datetime
import hashlib
import json
import os
import re
import sys
from pathlib import Path

BUILTIN_IDS = {"pink", "blue", "black"}
ID_RE = re.compile(r"^[a-z0-9][a-z0-9_-]{0,47}$")
SEMVER_RE = re.compile(r"^\d+\.\d+\.\d+$")
HEX_RE = re.compile(r"^#?[0-9a-fA-F]{6}([0-9a-fA-F]{2})?$")
VALID_WIDGET_TYPES = {"cpu", "mem", "gpu", "net", "sys"}
VALID_WIDGET_STYLES = {"", "gauge", "bar", "spark", "list"}
MAX_PACK_BYTES = 5 * 1024 * 1024  # 5 MB per theme folder


def dir_size(path: Path) -> int:
    total = 0
    for p in path.rglob("*"):
        if p.is_file():
            total += p.stat().st_size
    return total


def validate_theme(theme_dir: Path) -> tuple[list[str], dict | None]:
    errors: list[str] = []
    tj = theme_dir / "theme.json"
    if not tj.is_file():
        return [f"{theme_dir}: missing theme.json"], None

    if dir_size(theme_dir) > MAX_PACK_BYTES:
        errors.append(f"{theme_dir}: total size exceeds 5 MB limit")

    try:
        data = json.loads(tj.read_text(encoding="utf-8"))
    except Exception as e:
        return [f"{tj}: invalid JSON: {e}"], None

    if not isinstance(data, dict):
        return [f"{tj}: root must be a JSON object"], None

    schema = data.get("schema", 1)
    if schema != 1:
        errors.append(f"{tj}: unsupported schema {schema!r} (expected 1)")

    tid = data.get("id", "")
    if not isinstance(tid, str) or not ID_RE.match(tid):
        errors.append(f"{tj}: invalid id {tid!r} (lowercase letters, digits, '-' or '_')")
    elif tid in BUILTIN_IDS:
        errors.append(f"{tj}: id {tid!r} conflicts with built-in theme")
    elif tid != theme_dir.name:
        errors.append(f"{tj}: id {tid!r} must match folder name {theme_dir.name!r}")

    ver = data.get("version", "")
    if not isinstance(ver, str) or not SEMVER_RE.match(ver):
        errors.append(f"{tj}: version {ver!r} must follow X.Y.Z semver")

    name = data.get("name")
    if isinstance(name, dict):
        if not name.get("zh") and not name.get("en"):
            errors.append(f"{tj}: name object must contain 'zh' or 'en'")
    elif not isinstance(name, str) or not name.strip():
        errors.append(f"{tj}: missing 'name'")

    colors = data.get("colors", {})
    if isinstance(colors, dict):
        for k, v in colors.items():
            if not isinstance(v, str) or not HEX_RE.match(v):
                errors.append(f"{tj}: colors.{k} invalid hex color {v!r}")
    elif colors is not None:
        errors.append(f"{tj}: 'colors' must be an object")

    bg = data.get("background", {})
    if isinstance(bg, dict):
        btype = bg.get("type", "solid")
        if btype not in ("solid", "gradient", "image"):
            errors.append(f"{tj}: background.type invalid: {btype!r}")
        for key in ("top", "bottom"):
            rel = bg.get(key)
            if rel and not (theme_dir / rel).is_file():
                errors.append(f"{tj}: background.{key} file not found: {rel}")

    fonts = data.get("fonts", {})
    if isinstance(fonts, dict):
        for key in ("latin", "cjk"):
            rel = fonts.get(key)
            if rel and not (theme_dir / rel).is_file():
                errors.append(f"{tj}: fonts.{key} file not found: {rel}")

    layout = data.get("layout", {})
    if isinstance(layout, dict):
        top = layout.get("top", {})
        if isinstance(top, dict):
            tp = top.get("preset", "split")
            if tp not in ("split", "clock_center"):
                errors.append(f"{tj}: layout.top.preset invalid: {tp!r}")
        bot = layout.get("bottom", {})
        if isinstance(bot, dict):
            bp = bot.get("preset", "default")
            if bp not in ("default", "no_gpu"):
                errors.append(f"{tj}: layout.bottom.preset invalid: {bp!r}")
            widgets = bot.get("widgets", [])
            if isinstance(widgets, list):
                for idx, w in enumerate(widgets):
                    if not isinstance(w, dict):
                        errors.append(f"{tj}: layout.bottom.widgets[{idx}] must be an object")
                        continue
                    wt = w.get("type", "")
                    if wt not in VALID_WIDGET_TYPES:
                        errors.append(f"{tj}: widget[{idx}] invalid type {wt!r}")
                    ws = w.get("style", "")
                    if ws not in VALID_WIDGET_STYLES:
                        errors.append(f"{tj}: widget[{idx}] invalid style {ws!r}")

    return errors, data


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    h.update(path.read_bytes())
    return h.hexdigest()


def main() -> int:
    ap = argparse.ArgumentParser(description="Validate BananaDeck themes")
    ap.add_argument("target", nargs="?", default="themes", help="Theme dir or themes root dir")
    ap.add_argument("--build-registry", action="store_true", help="Write themes/registry.json")
    args = ap.parse_args()

    target = Path(args.target)
    if not target.exists():
        print(f"ERROR: path not found: {target}", file=sys.stderr)
        return 1

    if (target / "theme.json").is_file():
        dirs = [target]
    else:
        dirs = sorted(
            p for p in target.iterdir()
            if p.is_dir() and not p.name.startswith("_") and not p.name.startswith(".")
        )

    all_errors: list[str] = []
    entries: list[dict] = []

    for d in dirs:
        errs, data = validate_theme(d)
        all_errors.extend(errs)
        if not errs and data:
            name = data.get("name")
            if isinstance(name, str):
                name = {"zh": name, "en": name}
            entry = {
                "id": data["id"],
                "version": data["version"],
                "name": name,
                "author": data.get("author", ""),
                "description": data.get("description", ""),
                "min_app_version": data.get("min_app_version", "1.1.0"),
                "path": f"themes/{d.name}",
                "theme_json_sha256": sha256_file(d / "theme.json"),
            }
            if (d / "preview.png").is_file():
                entry["preview"] = f"themes/{d.name}/preview.png"
            entries.append(entry)
            print(f"OK: {d.name} (v{data['version']})")

    if all_errors:
        for e in all_errors:
            print(f"ERROR: {e}", file=sys.stderr)
        return 1

    if args.build_registry and not (target / "theme.json").is_file():
        reg = {
            "schema": 1,
            "updated_at": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
            "themes": entries,
        }
        reg_path = target / "registry.json"
        reg_path.write_text(json.dumps(reg, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        print(f"Wrote {reg_path} ({len(entries)} themes)")

    return 0


if __name__ == "__main__":
    sys.exit(main())
