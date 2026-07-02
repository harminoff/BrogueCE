#!/usr/bin/env python3
"""Tests for the local tile picker apply server."""

from __future__ import annotations

import json
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import serve_picker


class ServePickerTests(unittest.TestCase):
    def test_apply_rltiles_mapping_writes_repo_mapping_file(self) -> None:
        payload = {
            "_meta": {"source": "test"},
            "tiles": {
                "G_PLAYER": "human",
                "G_WALL": "dngn_rock_wall_00",
            },
        }

        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / "tools").mkdir()

            result = serve_picker.apply_rltiles_mapping(root, payload, build_atlas=False)

            written = json.loads((root / "tools" / "rltiles_brogue_map.json").read_text(encoding="utf-8"))
            self.assertTrue(result["ok"])
            self.assertEqual(result["mappingPath"], "tools/rltiles_brogue_map.json")
            self.assertEqual(written["tiles"]["G_PLAYER"], "human")
            self.assertEqual(written["tiles"]["G_WALL"], "dngn_rock_wall_00")

    def test_apply_custom_profile_writes_profile_file(self) -> None:
        payload = {
            "_meta": {"source": "test"},
            "source": {
                "type": "embedded_png",
                "tileWidth": 32,
                "tileHeight": 32,
                "columns": 1,
                "dataUrl": "data:image/png;base64,abc=",
            },
            "tiles": {
                "G_PLAYER": {"index": 0, "name": "tile_0000"},
            },
        }

        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / "tile_picker" / "data").mkdir(parents=True)

            result = serve_picker.apply_custom_profile(root, payload, build_atlas=False)

            written = json.loads((root / "tile_picker" / "data" / "applied_custom_tilemap_profile.json").read_text(encoding="utf-8"))
            self.assertTrue(result["ok"])
            self.assertEqual(result["profilePath"], "tile_picker/data/applied_custom_tilemap_profile.json")
            self.assertEqual(written["source"]["type"], "embedded_png")
            self.assertEqual(written["tiles"]["G_PLAYER"]["index"], 0)

    def test_invalid_payload_without_tiles_is_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            with self.assertRaises(serve_picker.BadRequest):
                serve_picker.apply_rltiles_mapping(root, {"_meta": {}}, build_atlas=False)

    def test_picker_profiles_can_be_saved_listed_loaded_and_deleted(self) -> None:
        profile = {
            "_meta": {"source": "tile_picker", "type": "picker_config"},
            "source": {"type": "rltiles"},
            "rltilesSelections": {"G_PLAYER": "human"},
        }

        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)

            saved = serve_picker.save_picker_profile(root, {"name": "RLTiles baseline", "profile": profile})
            listed = serve_picker.list_picker_profiles(root)
            loaded = serve_picker.load_picker_profile(root, "RLTiles baseline")
            deleted = serve_picker.delete_picker_profile(root, {"name": "RLTiles baseline"})
            listed_after_delete = serve_picker.list_picker_profiles(root)

            self.assertTrue(saved["ok"])
            self.assertEqual(saved["name"], "RLTiles_baseline")
            self.assertEqual(listed["profiles"][0]["name"], "RLTiles_baseline")
            self.assertEqual(loaded["profile"]["rltilesSelections"]["G_PLAYER"], "human")
            self.assertTrue(deleted["ok"])
            self.assertEqual(listed_after_delete["profiles"], [])

    def test_build_status_reports_sdl_gpu_tooling(self) -> None:
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            msys2_root = root / "msys64"
            env_path = msys2_root / "usr" / "bin" / "env.exe"
            gcc_path = msys2_root / "mingw64" / "bin" / "gcc.exe"
            cmake_path = msys2_root / "mingw64" / "bin" / "cmake.exe"
            ninja_path = msys2_root / "mingw64" / "bin" / "ninja.exe"
            sdl_gpu_lib = root / "third_party" / "sdl-gpu" / "build" / "SDL_gpu-MINGW" / "lib" / "libSDL2_gpu_s.a"
            sdl_gpu_header = root / "third_party" / "sdl-gpu" / "build" / "SDL_gpu-MINGW" / "include" / "SDL_gpu.h"
            build_script = root / "tools" / "build-windows.ps1"
            env_path.parent.mkdir(parents=True)
            gcc_path.parent.mkdir(parents=True)
            sdl_gpu_lib.parent.mkdir(parents=True)
            sdl_gpu_header.parent.mkdir(parents=True)
            build_script.parent.mkdir(parents=True)
            env_path.write_text("", encoding="utf-8")
            gcc_path.write_text("", encoding="utf-8")
            cmake_path.write_text("", encoding="utf-8")
            ninja_path.write_text("", encoding="utf-8")
            sdl_gpu_lib.write_text("", encoding="utf-8")
            sdl_gpu_header.write_text("", encoding="utf-8")
            build_script.write_text("", encoding="utf-8")

            with mock.patch.object(serve_picker, "MSYS2_ROOT", msys2_root), \
                    mock.patch.object(serve_picker, "MSYS2_ENV", env_path), \
                    mock.patch.object(serve_picker, "MINGW_BIN", gcc_path.parent), \
                    mock.patch.object(serve_picker, "MINGW_CMAKE", cmake_path), \
                    mock.patch.object(serve_picker, "MINGW_NINJA", ninja_path):
                status = serve_picker.build_status(root)

            self.assertTrue(status["windowsBuildScript"])
            self.assertTrue(status["msys2"])
            self.assertTrue(status["mingwGcc"])
            self.assertTrue(status["mingwCmake"])
            self.assertTrue(status["mingwNinja"])
            self.assertTrue(status["sdlGpuStaticLib"])
            self.assertTrue(status["sdlGpuHeader"])

    def test_build_game_command_uses_sdl_gpu_windows_build_script(self) -> None:
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            build_script = root / "tools" / "build-windows.ps1"
            build_script.parent.mkdir(parents=True)
            build_script.write_text("", encoding="utf-8")

            command = serve_picker.build_game_command(root)

            self.assertEqual(command[:4], ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass"])
            self.assertEqual(command[4], "-File")
            self.assertEqual(command[5], str(build_script))

    def test_build_game_command_rejects_missing_build_script(self) -> None:
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)

            with self.assertRaises(serve_picker.BadRequest):
                serve_picker.build_game_command(root)

    def test_run_game_launches_with_packaged_bin_and_mingw_runtime_on_path(self) -> None:
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            exe = root / "bin" / "brogue.exe"
            mingw_bin = root / "msys64" / "mingw64" / "bin"
            exe.parent.mkdir()
            mingw_bin.mkdir(parents=True)
            exe.write_text("", encoding="utf-8")

            process = mock.Mock()
            process.pid = 1234
            with mock.patch.object(serve_picker, "MINGW_BIN", mingw_bin), \
                    mock.patch.object(serve_picker.subprocess, "Popen", return_value=process) as popen:
                result = serve_picker.run_game(root)

            self.assertTrue(result["ok"])
            self.assertEqual(result["pid"], 1234)
            self.assertEqual(popen.call_args.args[0], [str(exe), "--graphics"])
            self.assertEqual(popen.call_args.kwargs["cwd"], exe.parent)
            launched_env = popen.call_args.kwargs["env"]
            self.assertTrue(launched_env["PATH"].startswith(f"{exe.parent};{mingw_bin};"))


if __name__ == "__main__":
    unittest.main()
