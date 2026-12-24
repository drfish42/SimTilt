# SimTilt for Reticulating Splines

![The Reticulating Splines version](../docs/images/reticulating-splines-lens.jpg)

## Install

[Download SimTilt](https://github.com/drfish42/SimTilt/releases/tag/reticulating-splines-1.0.1) and unzip it into the Reticulating Splines folder, next to `ReticulatingSplines.exe`. You should then see `override.cfg` and a `SimTilt` folder beside it.

It is made for version 1.0.0 of the game. If a later version changes too much, SimTilt stays off and the game runs as usual.

**Update:** unzip the new files over the old ones. Your settings are in `simtilt.cfg` in the game's data folder.
**Remove:** delete `override.cfg` and the `SimTilt` folder.
**Other add-ons:** if you already have an `override.cfg`, copy the `SimTilt=` line into its `[autoload]` section instead of replacing it.

## Use

The camera panel is at the top right of a city. Drag its title to move it. **Use Lens Rings** and **Use Sliders** switch between the two ways to set the camera. The settings are explained on the [front page](../README.md#finding-your-focus).

* **Built-in** is the game's own tilt-shift. The two never run together.
* Every zoom level keeps its own camera. **Reset This Zoom** brings back the one we chose for it.
* The panel follows the game's light, dark and classic looks.

| Key | |
|---|---|
| F7 | Show or hide the panel |
| F8 | Lens off or on |
| F9 | Focus map |
| F10 | Depth |

![The focus map with the lens rings](../docs/images/reticulating-splines-focus-map.jpg)

SimTilt also pans the city at the start of each frame. The game pans after placing its night light, which leaves the glow one frame behind while you hold an arrow key.

The Linux version of the game is used in our automatic test, so SimTilt should work there. Nobody has reported playing it on Linux or a Mac.
