#!/usr/bin/env python3
"""Validate BananaDeck custom themes and build/check themes/registry.json."""

import argparse
import datetime
import hashlib
import json
import re
import sys
from pathlib import Path

BUILTIN_IDS = {"pink", "blue", "black"}
ID_RE = re.compile(r"^[a-z0-9][a-z0-9_-]{0,47}$")
SEMVER_RE = re.compile(r"^\d+\.\d+\.\d+$")
HEX_RE = re.compile(r"^#?[0-9a-fA-F]{6}([0-9a-fA-F]{2})?$")
VALID_WIDGET_TYPES = {"cpu", "mem", "gpu", "net", "sys"}
VALID_WIDGET_STYLES = {
    "cpu": {"", "gauge", "bar"},
    "mem": {"", "gauge", "bar"},
    "gpu": {"", "gauge", "bar"},
    "net": {"", "spark"},
    "sys": {"", "list"},
}
MAX_PACK_BYTES = 5 * 1024 * 1024  # 5 MB per theme folder
MAX_THEME_JSON_BYTES = 256 * 1024  # runtime parser limit
CANVAS_W, CANVAS_H = 1024, 768


def is_int(v) -> bool:
    return isinstance(v, int) and not isinstance(v, bool)


def is_number(v) -> bool:
    return isinstance(v, (int, float)) and not isinstance(v, bool)


def dir_size(path: Path) -> int:
    total = 0
    for p in path.rglob("*"):
        if p.is_file():
            total += p.stat().st_size
    return total


def rel_asset_ok(theme_dir: Path, rel) -> bool:
    """Only relative paths that stay inside the theme folder are allowed."""
    if not isinstance(rel, str) or not rel.strip():
        return False
    if rel.startswith("/") or rel.startswith("\\") or re.match(r"^[A-Za-z]:", rel):
        return False
    parts = re.split(r"[\\/]+", rel)
    if any(p in ("", ".", "..") for p in parts):
        return False
    target = (theme_dir / rel).resolve()
    try:
        target.relative_to(theme_dir.resolve())
    except ValueError:
        return False
    return target.is_file()


def validate_theme(theme_dir: Path) -> tuple[list[str], dict | None]:
    errors: list[str] = []
    tj = theme_dir / "theme.json"
    if not tj.is_file():
        return [f"{theme_dir}: missing theme.json"], None

    if dir_size(theme_dir) > MAX_PACK_BYTES:
        errors.append(f"{theme_dir}: total size exceeds 5 MB limit")
    if tj.stat().st_size > MAX_THEME_JSON_BYTES:
        errors.append(f"{tj}: theme.json exceeds 256 KB limit")

    try:
        data = json.loads(tj.read_text(encoding="utf-8"))
    except Exception as e:  # noqa: BLE001
        return [f"{tj}: invalid JSON: {e}"], None

    if not isinstance(data, dict):
        return [f"{tj}: root must be a JSON object"], None

    schema = data.get("schema", 1)
    if not is_int(schema) or schema != 1:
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

    min_app = data.get("min_app_version", "1.0.1")
    if not isinstance(min_app, str) or not SEMVER_RE.match(min_app):
        errors.append(f"{tj}: min_app_version {min_app!r} must follow X.Y.Z semver")

    name = data.get("name")
    if isinstance(name, dict):
        if not name.get("zh") and not name.get("en"):
            errors.append(f"{tj}: name object must contain 'zh' or 'en'")
        for k in ("zh", "en"):
            if k in name and (not isinstance(name[k], str) or not name[k].strip()):
                errors.append(f"{tj}: name.{k} must be a non-empty string")
    elif not isinstance(name, str) or not name.strip():
        errors.append(f"{tj}: missing 'name'")

    if "preview" in data and not rel_asset_ok(theme_dir, data["preview"]):
        errors.append(f"{tj}: 'preview' must be an existing relative image in the theme pack")

    colors = data.get("colors", {})
    if isinstance(colors, dict):
        for k, v in colors.items():
            if not isinstance(v, str) or not HEX_RE.match(v):
                errors.append(f"{tj}: colors.{k} invalid hex color {v!r}")
    elif colors is not None:
        errors.append(f"{tj}: 'colors' must be an object")

    style = data.get("style", {})
    if style is None:
        style = {}
    if not isinstance(style, dict):
        errors.append(f"{tj}: 'style' must be an object")
    else:
        ranges = {
            "radius": (0, 24),
            "border_width": (0, 6),
            "shadow_offset": (0, 12),
            "accent_bar_height": (0, 12),
        }
        for key, (lo, hi) in ranges.items():
            if key in style:
                v = style[key]
                if not is_int(v) or not (lo <= v <= hi):
                    errors.append(f"{tj}: style.{key} {v!r} must be an integer in {lo}..{hi}")
        if "shadow_enabled" in style and not isinstance(style["shadow_enabled"], bool):
            errors.append(f"{tj}: style.shadow_enabled must be true or false")

    bg = data.get("background", {})
    if bg is None:
        bg = {}
    if not isinstance(bg, dict):
        errors.append(f"{tj}: 'background' must be an object")
    else:
        btype = bg.get("type", "solid")
        if btype not in ("solid", "gradient", "image"):
            errors.append(f"{tj}: background.type invalid: {btype!r}")
        if "dim" in bg and (not is_number(bg["dim"]) or not (0.0 <= bg["dim"] <= 0.9)):
            errors.append(f"{tj}: background.dim {bg['dim']!r} must be a number in 0.0..0.9")
        has_image = False
        for key in ("top", "bottom"):
            rel = bg.get(key)
            if rel is None:
                continue
            if not rel_asset_ok(theme_dir, rel):
                errors.append(
                    f"{tj}: background.{key} must be a relative path inside the theme folder: {rel!r}"
                )
            else:
                has_image = True
        if btype == "image" and not has_image:
            errors.append(f"{tj}: background.type 'image' requires 'top' or 'bottom'")

    fonts = data.get("fonts", {})
    if fonts is None:
        fonts = {}
    if not isinstance(fonts, dict):
        errors.append(f"{tj}: 'fonts' must be an object")
    else:
        for key in ("latin", "cjk"):
            rel = fonts.get(key)
            if rel is None or rel == "":
                continue
            if not rel_asset_ok(theme_dir, rel):
                errors.append(
                    f"{tj}: fonts.{key} must be a relative path inside the theme folder: {rel!r}"
                )

    layout = data.get("layout", {})
    if layout is None:
        layout = {}
    if not isinstance(layout, dict):
        errors.append(f"{tj}: 'layout' must be an object")
    else:
        top = layout.get("top", {})
        if top is None:
            top = {}
        if not isinstance(top, dict):
            errors.append(f"{tj}: layout.top must be an object")
        else:
            tp = top.get("preset", "split")
            if tp not in ("split", "clock_center"):
                errors.append(f"{tj}: layout.top.preset invalid: {tp!r}")
            tw = top.get("widgets")
            if tw is not None:
                if not isinstance(tw, dict):
                    errors.append(f"{tj}: layout.top.widgets must be an object")
                else:
                    for key in ("clock", "status", "messages"):
                        if key in tw:
                            v = tw[key]
                            if not isinstance(v, dict):
                                errors.append(f"{tj}: layout.top.widgets.{key} must be an object")
                            elif "visible" in v and not isinstance(v["visible"], bool):
                                errors.append(
                                    f"{tj}: layout.top.widgets.{key}.visible must be true or false"
                                )
        bot = layout.get("bottom", {})
        if bot is None:
            bot = {}
        if not isinstance(bot, dict):
            errors.append(f"{tj}: layout.bottom must be an object")
        else:
            bp = bot.get("preset", "default")
            if bp not in ("default", "no_gpu"):
                errors.append(f"{tj}: layout.bottom.preset invalid: {bp!r}")
            widgets = bot.get("widgets", [])
            if widgets is None:
                widgets = []
            if not isinstance(widgets, list):
                errors.append(f"{tj}: layout.bottom.widgets must be an array")
            else:
                for idx, w in enumerate(widgets):
                    if not isinstance(w, dict):
                        errors.append(f"{tj}: layout.bottom.widgets[{idx}] must be an object")
                        continue
                    wt = w.get("type", "")
                    if wt not in VALID_WIDGET_TYPES:
                        errors.append(f"{tj}: widget[{idx}] invalid type {wt!r}")
                    ws = w.get("style", "")
                    if wt in VALID_WIDGET_STYLES and ws not in VALID_WIDGET_STYLES[wt]:
                        errors.append(
                            f"{tj}: widget[{idx}] invalid style {ws!r} for type {wt!r} "
                            f"(allowed: {sorted(VALID_WIDGET_STYLES[wt])})"
                        )
                    if "visible" in w and not isinstance(w["visible"], bool):
                        errors.append(f"{tj}: widget[{idx}].visible must be true or false")
                    coords = [w.get(k) for k in ("x", "y", "w", "h")]
                    if not all(is_int(v) for v in coords):
                        errors.append(f"{tj}: widget[{idx}] x/y/w/h must all be integers")
                    else:
                        x, y, ww, hh = coords
                        if ww <= 0 or hh <= 0 or x < 0 or y < 0 or x + ww > CANVAS_W or y + hh > CANVAS_H:
                            errors.append(
                                f"{tj}: widget[{idx}] rect ({x},{y},{ww},{hh}) "
                                f"must fit inside {CANVAS_W}x{CANVAS_H}"
                            )

    return errors, data


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    h.update(path.read_bytes())
    return h.hexdigest()


def main() -> int:
    ap = argparse.ArgumentParser(description="Validate BananaDeck themes")
    ap.add_argument("target", nargs="?", default="themes", help="Theme dir or themes root dir")
    ap.add_argument("--build-registry", action="store_true", help="Write themes/registry.json")
    ap.add_argument(
        "--check-registry",
        action="store_true",
        help="Verify themes/registry.json is up to date (ignores updated_at)",
    )
    args = ap.parse_args()

    target = Path(args.target)
    if not target.exists():
        print(f"ERROR: path not found: {target}", file=sys.stderr)
        return 1

    single = (target / "theme.json").is_file()
    if single:
        dirs = [target]
    else:
        dirs = sorted(
            p
            for p in target.iterdir()
            if p.is_dir() and not p.name.startswith("_") and not p.name.startswith(".")
        )

    all_errors: list[str] = []
    entries: list[dict] = []
    seen_ids: dict[str, str] = {}

    for d in dirs:
        errs, data = validate_theme(d)
        all_errors.extend(errs)
        if not errs and data:
            tid = data["id"]
            if tid in seen_ids:
                all_errors.append(f"{d}: duplicate theme id {tid!r} (already used by {seen_ids[tid]})")
                continue
            seen_ids[tid] = d.name
            name = data.get("name")
            if isinstance(name, str):
                name = {"zh": name, "en": name}
            entry = {
                "id": tid,
                "version": data["version"],
                "name": name,
                "author": data.get("author", ""),
                "description": data.get("description", ""),
                "min_app_version": data.get("min_app_version", "1.0.1"),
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

    # When validating the themes root (and not rebuilding), also enforce that
    # registry.json matches the validated packs. This makes a plain
    # `validate_theme.py themes` (as used by CI) fail on a stale index.
    check_registry = args.check_registry or (
        not single and not args.build_registry and (target / "registry.json").is_file()
    )
    if check_registry:
        if single:
            print("ERROR: --check-registry requires the themes root directory", file=sys.stderr)
            return 1
        reg_path = target / "registry.json"
        if not reg_path.is_file():
            print(f"ERROR: {reg_path} is missing; run --build-registry", file=sys.stderr)
            return 1
        try:
            reg = json.loads(reg_path.read_text(encoding="utf-8"))
        except Exception as e:  # noqa: BLE001
            print(f"ERROR: {reg_path}: invalid JSON: {e}", file=sys.stderr)
            return 1
        if reg.get("schema") != 1 or reg.get("themes") != entries:
            print(
                f"ERROR: {reg_path} is out of date; run "
                f"`python3 tools/validate_theme.py themes --build-registry` and commit the result",
                file=sys.stderr,
            )
            return 1
        print(f"registry OK: {reg_path} ({len(entries)} themes)")

    if args.build_registry and not single:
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
