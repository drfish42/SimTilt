# Building and testing

Each game has its own folder with everything it needs. `package.sh` in each one builds the zip that players get. The version number is the first line of that zip's `SimTilt ReadMe.txt`. In Reticulating Splines, change it in `plugin.gd` too.

GitHub builds both on every push and keeps the zips with the run. The workflow is `.github/workflows/build.yml`.

## SimCity 4

```
simcity-4/package.sh dist        # needs Docker
```

This cross-compiles a 32-bit DLL with MinGW and Dear ImGui 1.92.5.

| | |
|---|---|
| `src/plugin.cpp` | Settings, Direct3D, the hook and the plugin entry |
| `src/lens.hlsl` | The lens |
| `src/native.h` | The SimCity 4 window |
| `src/lens_view.h` | The lens rings |
| `ui/make_dat.py` | Writes `package/SimTilt.dat`. Needs Pillow |
| `ui/art.py` | Draws our artwork. The results are committed, so you rarely need it |

`test/run.sh` plays a stand-in for the game under Wine: a small 3D city and a copy of the window system built from gzcom-dll's headers. Set `GZCOM_INCLUDE` to gzcom-dll's include folder and `IMGUI_DIR` to Dear ImGui. It needs clang, Wine and Xvfb. GitHub does not run it. It cannot prove that something works in the real game, so play a change before releasing it.

The game uses Microsoft's class layout, where overloaded functions sit in reverse order. `native.h` calls every function by its slot number for that reason.

## Reticulating Splines

```
reticulating-splines/package.sh dist
reticulating-splines/test/run.py GAME_FOLDER "dist/SimTilt 1.0.1 for Reticulating Splines.zip" pictures
```

There is nothing to compile. The test copies an official Linux release, adds the zip, and plays it on a hidden display. It presses the keys, turns a ring, compares the aperture view with the focus map, and checks that no game file changed. It needs Xvfb, xdotool, Mesa and Pillow.

| | |
|---|---|
| `addon/SimTilt/plugin.gd` | Starts SimTilt and connects it to the game |
| `addon/SimTilt/lens_pass.gd`, `lens.gdshader` | The lens |
| `addon/SimTilt/relief.gd` | The height map |
| `addon/SimTilt/rig.gd` | The panel and settings |
| `addon/SimTilt/lens_view.gd` | The lens rings |
| `addon/SimTilt/camera_first.gd`, `early.gd` | Keyboard panning at the start of the frame |

For a new game version, run the test against it, then change `TESTED` in `plugin.gd`.

## Before a release

1. Play it in the real game.
2. Update the version and the readme in the zip.
3. Take the zip from the GitHub run and attach it to a release for that game, for example `simcity-4-1.0`.
