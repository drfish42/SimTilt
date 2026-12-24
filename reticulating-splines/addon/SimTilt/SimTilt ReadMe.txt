SimTilt 1.0.1 for Reticulating Splines
A tilt-shift lens for the city view. Made for game version 1.0.0.

Install
Unzip into the Reticulating Splines folder, next to ReticulatingSplines.exe.
You should then see override.cfg and a SimTilt folder beside the exe. No game file is changed.
If another add-on already uses override.cfg, copy the SimTilt line into its [autoload] section.
To remove SimTilt, delete override.cfg and the SimTilt folder.

Use
The camera panel is in the top right corner of a city.
F7 hides or shows it. Drag its title to move it.
F8 turns the lens on or off. F9 shows the focus map. F10 shows depth.
Focus map: green is sharp, orange is in front of the focus, blue is behind it. Stronger color
means less sharp.
"Use Lens Rings" swaps the sliders for a lens you turn by hand. Drag a ring, or point at it and
use the mouse wheel. Drag the front glass or the round knob to tilt.
Every zoom level keeps its own camera. More rays per pixel look smoother and run slower.

Settings are saved in simtilt.cfg in the game's data folder, away from the add-on, so an update
keeps them. To bring settings from an Alpha build, copy data\simtilt.cfg into that folder.
If a game update doesn't fit, SimTilt stays off and the game runs as usual.
