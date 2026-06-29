#!/usr/bin/env python3
"""Serve the tile picker and apply exported mappings/profiles to this repo."""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
import threading
import webbrowser
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any
from urllib.parse import parse_qs, urlparse


APPLIED_CUSTOM_PROFILE = Path("tile_picker/data/applied_custom_tilemap_profile.json")
PICKER_PROFILE_DIR = Path("tile_picker/profiles")
RLTILES_MAPPING = Path("tools/rltiles_brogue_map.json")
MSYS2_ROOT = Path("C:/msys64")
MINGW_BIN = MSYS2_ROOT / "mingw64/bin"
MSYS2_ENV = MSYS2_ROOT / "usr/bin/env.exe"
BROGUE_EXE_CANDIDATES = (
    Path("bin/CursedBrogue.exe"),
    Path("bin/brogue.exe"),
)


class BadRequest(ValueError):
    """Raised when an API payload is malformed."""


def repo_root() -> Path:
    if getattr(sys, "frozen", False):
        return Path(sys.executable).resolve().parent
    return Path(__file__).resolve().parents[1]


def brogue_exe(root: Path) -> Path:
    for candidate in BROGUE_EXE_CANDIDATES:
        path = root / candidate
        if path.exists():
            return path
    return root / BROGUE_EXE_CANDIDATES[-1]


def relative_path(root: Path, path: Path) -> str:
    return path.resolve().relative_to(root.resolve()).as_posix()


def validate_json_object(payload: Any, name: str) -> dict[str, Any]:
    if not isinstance(payload, dict):
        raise BadRequest(f"{name} must be a JSON object")
    return payload


def validate_tiles_payload(payload: dict[str, Any]) -> dict[str, Any]:
    tiles = payload.get("tiles")
    if not isinstance(tiles, dict):
        raise BadRequest("Payload must include a top-level tiles object")
    return tiles


def write_json(path: Path, payload: dict[str, Any]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")


def read_json(path: Path) -> dict[str, Any]:
    data = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(data, dict):
        raise BadRequest(f"{path} must be a JSON object")
    return data


def safe_profile_name(name: Any) -> str:
    raw = str(name or "").strip()
    if not raw:
        raise BadRequest("Profile name is required")
    safe = "".join(char if char.isalnum() or char in ("-", "_", " ") else "_" for char in raw)
    safe = "_".join(safe.split())
    if not safe:
        raise BadRequest("Profile name must contain letters or numbers")
    return safe[:80]


def picker_profile_path(root: Path, name: Any) -> Path:
    return root / PICKER_PROFILE_DIR / f"{safe_profile_name(name)}.json"


def list_picker_profiles(root: Path) -> dict[str, Any]:
    profile_dir = root / PICKER_PROFILE_DIR
    profiles = []
    if profile_dir.exists():
        for path in sorted(profile_dir.glob("*.json")):
            profiles.append({
                "name": path.stem,
                "path": relative_path(root, path),
            })
    return {"ok": True, "profiles": profiles}


def save_picker_profile(root: Path, payload: dict[str, Any]) -> dict[str, Any]:
    payload = validate_json_object(payload, "Picker profile save request")
    profile = validate_json_object(payload.get("profile"), "profile")
    path = picker_profile_path(root, payload.get("name"))
    write_json(path, profile)
    return {
        "ok": True,
        "name": path.stem,
        "path": relative_path(root, path),
    }


def load_picker_profile(root: Path, name: Any) -> dict[str, Any]:
    path = picker_profile_path(root, name)
    if not path.exists():
        raise BadRequest(f"Picker profile was not found: {safe_profile_name(name)}")
    return {
        "ok": True,
        "name": path.stem,
        "profile": read_json(path),
    }


def delete_picker_profile(root: Path, payload: dict[str, Any]) -> dict[str, Any]:
    payload = validate_json_object(payload, "Picker profile delete request")
    path = picker_profile_path(root, payload.get("name"))
    if path.exists():
        path.unlink()
    return {
        "ok": True,
        "name": path.stem,
    }


def msys_path(path: Path) -> str:
    resolved = path.resolve()
    drive = resolved.drive.rstrip(":").lower()
    tail = resolved.relative_to(resolved.anchor).as_posix()
    return f"/{drive}/{tail}"


def msys2_build_temp(root: Path) -> Path:
    temp = root / ".tmp-build"
    temp.mkdir(parents=True, exist_ok=True)
    return temp


def build_game_command(root: Path) -> list[str]:
    if not MSYS2_ENV.exists():
        raise BadRequest(f"MSYS2 was not found at {MSYS2_ROOT}")
    if not (MINGW_BIN / "gcc.exe").exists():
        raise BadRequest("MinGW64 GCC is not installed in MSYS2")

    temp = msys2_build_temp(root)
    temp_windows = temp.as_posix()
    script = (
        "export PATH=/mingw64/bin:/usr/bin:$PATH; "
        f"cd {msys_path(root)}; "
        "make SYSTEM=WINDOWS CC=gcc CFLAGS=-pipe SDL_CONFIG=/mingw64/bin/sdl2-config bin/brogue.exe"
    )
    return [
        str(MSYS2_ENV),
        "MSYSTEM=MINGW64",
        "CHERE_INVOKING=1",
        f"HOME={temp_windows}",
        f"TMPDIR={temp_windows}",
        f"TEMP={temp_windows}",
        f"TMP={temp_windows}",
        "/usr/bin/bash",
        "-lc",
        script,
    ]


def run_command(args: list[str], root: Path, env: dict[str, str] | None = None) -> dict[str, Any]:
    completed = subprocess.run(
        args,
        cwd=root,
        env=env,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
    )
    return {
        "command": " ".join(args),
        "returncode": completed.returncode,
        "output": completed.stdout,
    }


def run_python(root: Path, args: list[str]) -> dict[str, Any]:
    env = os.environ.copy()
    env["CURSEDBROGUE_ROOT"] = str(root.resolve())
    if getattr(sys, "frozen", False):
        return run_command([sys.executable, "--root", str(root), "--script", *args], root, env=env)
    return run_command([sys.executable, *args], root, env=env)


def run_packaged_script(root: Path, script_args: list[str]) -> int:
    if not script_args:
        raise BadRequest("Packaged script name is required")

    script = script_args[0].replace("\\", "/")
    sys.path.insert(0, str(root / "tools"))
    old_argv = sys.argv[:]
    old_cwd = Path.cwd()
    os.environ["CURSEDBROGUE_ROOT"] = str(root.resolve())
    os.chdir(root)
    try:
        sys.argv = [str(root / script), *script_args[1:]]
        if script == "tools/build_rltiles_atlas.py":
            import build_rltiles_atlas

            build_rltiles_atlas.build_atlas(build_rltiles_atlas.parse_args())
            return 0
        if script == "tools/build_custom_tilemap_atlas.py":
            import build_custom_tilemap_atlas

            build_custom_tilemap_atlas.main()
            return 0
        raise BadRequest(f"Packaged tile manager cannot run {script}")
    finally:
        sys.argv = old_argv
        os.chdir(old_cwd)


def build_game(root: Path) -> dict[str, Any]:
    build = run_command(build_game_command(root), root)
    exe = brogue_exe(root)
    return {
        "ok": build["returncode"] == 0,
        "build": build,
        "exePath": relative_path(root, exe),
    }


def run_game(root: Path) -> dict[str, Any]:
    exe = brogue_exe(root)
    bin_dir = exe.parent
    if not exe.exists():
        raise BadRequest("No game executable was found in bin/. Build the game first or re-extract the release bundle.")

    env = os.environ.copy()
    path_parts = [str(bin_dir)]
    if MINGW_BIN.exists():
        path_parts.append(str(MINGW_BIN))
    path_parts.append(env.get("PATH", ""))
    env["PATH"] = ";".join(path_parts)
    process = subprocess.Popen(
        [str(exe), "--graphics"],
        cwd=bin_dir,
        env=env,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    return {
        "ok": True,
        "pid": process.pid,
        "command": f"{exe} --graphics",
        "exePath": relative_path(root, exe),
    }


def apply_rltiles_mapping(root: Path, payload: dict[str, Any], build_atlas: bool) -> dict[str, Any]:
    payload = validate_json_object(payload, "RLTiles mapping")
    validate_tiles_payload(payload)

    mapping_path = root / RLTILES_MAPPING
    write_json(mapping_path, payload)
    result: dict[str, Any] = {
        "ok": True,
        "mappingPath": relative_path(root, mapping_path),
    }

    if build_atlas:
        build = run_python(root, ["tools/build_rltiles_atlas.py"])
        result["build"] = build
        if build["returncode"] != 0:
            result["ok"] = False
    return result


def apply_custom_profile(root: Path, payload: dict[str, Any], build_atlas: bool) -> dict[str, Any]:
    payload = validate_json_object(payload, "Custom tilemap profile")
    validate_tiles_payload(payload)
    source = payload.get("source")
    if not isinstance(source, dict):
        raise BadRequest("Custom tilemap profile must include a top-level source object")

    profile_path = root / APPLIED_CUSTOM_PROFILE
    write_json(profile_path, payload)
    result: dict[str, Any] = {
        "ok": True,
        "profilePath": relative_path(root, profile_path),
    }

    if build_atlas:
        build = run_python(root, [
            "tools/build_custom_tilemap_atlas.py",
            "--profile",
            str(APPLIED_CUSTOM_PROFILE),
        ])
        result["build"] = build
        if build["returncode"] != 0:
            result["ok"] = False
    return result


class PickerRequestHandler(SimpleHTTPRequestHandler):
    server_version = "BrogueTilePicker/1.0"

    @property
    def root(self) -> Path:
        return self.server.repo_root  # type: ignore[attr-defined]

    def end_headers(self) -> None:
        self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def log_message(self, format: str, *args: Any) -> None:
        if getattr(self.server, "quiet", False):  # type: ignore[attr-defined]
            return
        super().log_message(format, *args)

    def translate_path(self, path: str) -> str:
        parsed = urlparse(path)
        clean_path = parsed.path
        if clean_path == "/":
            clean_path = "/tile_picker/index.html"
        return str((self.root / clean_path.lstrip("/")).resolve())

    def read_json_body(self) -> dict[str, Any]:
        length = int(self.headers.get("Content-Length", "0"))
        if length <= 0:
            raise BadRequest("Request body is required")
        raw = self.rfile.read(length)
        try:
            return json.loads(raw.decode("utf-8"))
        except json.JSONDecodeError as exc:
            raise BadRequest(f"Invalid JSON: {exc}") from exc

    def write_api_response(self, status: int, payload: dict[str, Any]) -> None:
        raw = json.dumps(payload, indent=2).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def do_GET(self) -> None:
        parsed = urlparse(self.path)
        if parsed.path == "/api/status":
            self.write_api_response(200, {
                "ok": True,
                "repoRoot": self.root.as_posix(),
                "rltilesMapping": (self.root / RLTILES_MAPPING).exists(),
                "customBuilder": (self.root / "tools/build_custom_tilemap_atlas.py").exists(),
                "pickerProfiles": (self.root / PICKER_PROFILE_DIR).exists(),
                "msys2": MSYS2_ENV.exists(),
                "mingwGcc": (MINGW_BIN / "gcc.exe").exists(),
                "brogueExe": brogue_exe(self.root).exists(),
            })
            return
        if parsed.path == "/api/list-picker-configs":
            self.write_api_response(200, list_picker_profiles(self.root))
            return
        if parsed.path == "/api/load-picker-config":
            query = parse_qs(parsed.query)
            try:
                self.write_api_response(200, load_picker_profile(self.root, query.get("name", [""])[0]))
            except BadRequest as exc:
                self.write_api_response(400, {"ok": False, "error": str(exc)})
            return
        super().do_GET()

    def do_POST(self) -> None:
        parsed = urlparse(self.path)
        try:
            payload = self.read_json_body()
            build_atlas = bool(payload.pop("buildAtlas", True))
            if parsed.path == "/api/apply-rltiles-mapping":
                result = apply_rltiles_mapping(self.root, payload, build_atlas)
            elif parsed.path == "/api/apply-custom-profile":
                result = apply_custom_profile(self.root, payload, build_atlas)
            elif parsed.path == "/api/save-picker-config":
                result = save_picker_profile(self.root, payload)
            elif parsed.path == "/api/delete-picker-config":
                result = delete_picker_profile(self.root, payload)
            elif parsed.path == "/api/build-game":
                result = build_game(self.root)
            elif parsed.path == "/api/run-game":
                result = run_game(self.root)
            else:
                self.write_api_response(404, {"ok": False, "error": "Unknown endpoint"})
                return
        except BadRequest as exc:
            self.write_api_response(400, {"ok": False, "error": str(exc)})
            return
        except Exception as exc:
            self.write_api_response(500, {"ok": False, "error": str(exc)})
            return

        self.write_api_response(200 if result.get("ok") else 500, result)


def run_server(host: str, port: int, root: Path, open_browser: bool = False) -> None:
    handler = PickerRequestHandler
    server = ThreadingHTTPServer((host, port), handler)
    server.repo_root = root.resolve()  # type: ignore[attr-defined]
    server.quiet = False  # type: ignore[attr-defined]
    url = f"http://{host}:{port}/tile_picker/index.html"
    print(f"Tile picker server running at {url}")
    print("Press Ctrl+C to stop.")
    if open_browser:
        threading.Timer(0.5, lambda: webbrowser.open(url)).start()
    server.serve_forever()


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8787)
    parser.add_argument("--root", type=Path, default=repo_root())
    parser.add_argument("--open", action="store_true", help="open the tile manager in the default browser")
    parser.add_argument("--script", nargs=argparse.REMAINDER, help=argparse.SUPPRESS)
    return parser.parse_args()


def main() -> None:
    args = parse_args()
    root = args.root.resolve()
    if args.script is not None:
        raise SystemExit(run_packaged_script(root, args.script))
    run_server(args.host, args.port, root, open_browser=args.open)


if __name__ == "__main__":
    main()
