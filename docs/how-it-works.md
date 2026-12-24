# How it works

SimTilt draws after the city and before the menus. For each pixel it sends rays from different points of a lens opening into the city, finds what each one meets, and averages the colours. Where the rays meet the same spot, the picture is sharp.

## The lens

The lens has a focal length, an opening and a direction. Tilting it tilts the plane that is in focus, which is what a real tilt-shift lens does. Distances are those of a camera and a model on a table, so the settings read like a real camera's: metres, millimetres and f-numbers.

Rays start at the rim of the opening, where they spread the most. If the first eight land within about half a pixel of each other, the spot is in focus and the rest are skipped.

The **Focus Map** is the size of that spread, calculated for one ray, with a sign for in front or behind. The view inside the aperture runs the same calculation on the same depth for the middle of the screen, averaged over a small patch. That is why it matches the map except right at the edges of the band.

There is no shift control. Both games draw the city without perspective, so there are no leaning buildings to correct, and shift would only repeat what focus and scrolling do.

## Where depth comes from

* **SimCity 4** is a 3D scene. SCD3D11 keeps its depth buffer, and SimTilt reads it. Scale and slope come from the game's own camera.
* **Reticulating Splines** is made of flat pictures. SimTilt builds a height map from the terrain, trees and the shapes of the buildings: a front wall, then a flat roof. It is an estimate, and vehicles are not in it.

## Why no ray tracing hardware

Those units find where a ray meets triangles. Neither game gives us triangles. SimTilt walks through a depth image instead, which ordinary graphics hardware does quickly.

## How it gets into each game

* **SimCity 4** loads `SimTilt.dll` as a normal plugin. SimTilt gets its Direct3D device from SCD3D11 and follows SCD3D11's own hook on the city drawing. It refuses if it finds anything unfamiliar there. A private Direct3D state keeps SCD3D11's untouched. The window is a real SimCity 4 window in `SimTilt.dat`. It uses the game's frame, buttons and fonts by reference and contains none of its artwork.
* **Reticulating Splines** runs on Godot, which reads `override.cfg` beside the program. That starts `SimTilt/plugin.gd`. It waits for the game, then puts its own version of the tilt-shift step and of the keyboard panning in place of the originals, in memory.
