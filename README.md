# SimTilt

A tilt-shift camera for city builders. It makes your city look like a scale model, live, while you play.

![SimCity 4 through SimTilt's lens](docs/images/simcity-4-lens.jpg)

Most tilt-shift effects blur the top and bottom of the screen. SimTilt works like a camera. It follows light rays through a lens you can focus, stop down and tilt, using the depth of the city. Blur follows distance instead of height on the screen, so the top of a tower isn't smeared just because it reaches the edge. The game's menus stay sharp.

| Game | Download | Needs |
|---|---|---|
| [SimCity 4 Deluxe](simcity-4/) | [SimTilt 1.0](https://github.com/drfish42/SimTilt/releases/tag/simcity-4-1.0) | Version 1.1.641 and [SCD3D11](https://github.com/caspervg/scd3d11/releases) 0.5.0 or later |
| [Reticulating Splines](reticulating-splines/) | [SimTilt 1.0.1](https://github.com/drfish42/SimTilt/releases/tag/reticulating-splines-1.0.1) | [Version 1.0.0](https://github.com/Realm667/Reticulating-Splines/releases) |

Both are plain zips. You unzip them, and no game file is changed.

## Finding your focus

![The focus map in SimCity 4](docs/images/simcity-4-focus-map.jpg)

The **Focus Map** shows what the lens is doing. Green is sharp, orange is in front of the focus and blue is behind it. Stronger colour means less sharp. This is the same street as the picture above.

1. Open SimTilt and choose **Focus Map**.
2. Turn **Focus** until the green band sits where you want it.
3. Lower the **Aperture** number for a narrower band and more of a miniature look.
4. Use **Tilt** and **Rotation** to angle the band, along a road for example.
5. Choose **Lens** to see the picture.

You can set all of this with sliders, or turn a drawn lens with the mouse. The round view beside the lens is a small copy of the focus map.

| Setting | What it does |
|---|---|
| Focus | The distance that is sharp |
| Aperture | A lower number lets less of the city be sharp |
| Tilt, Rotation | How far the lens bends, and in which direction |
| Focal length | The lens on the camera |
| Camera to model | How far the camera stands from the miniature |
| Rays per pixel | More is smoother and slower |

## Good to know

* SimTilt has been played on one PC, with an RTX 4090. Reports from other graphics cards are welcome.
* It does not use ray tracing hardware. [How it works](docs/how-it-works.md) explains why.
* Vehicles in Reticulating Splines take the height of whatever is under them, because that game is made of flat pictures.

## For developers

* [How it works](docs/how-it-works.md)
* [Building and testing](docs/development.md)

## Thanks

* [SCD3D11](https://github.com/caspervg/scd3d11) by caspervg, which makes the SimCity 4 version possible
* [Reticulating Splines](https://github.com/Realm667/Reticulating-Splines) by Realm667 and contributors, built on OpenSC2K
* [SC4-ModernCamera](https://github.com/UncleUncleRj/SC4-ModernCamera) by UncleUncleRj, a good companion and the model for our flag button
* [gzcom-dll](https://github.com/nsgomez/gzcom-dll) by Nelson Gomez and Nicholas Hayes, for documenting SimCity 4's interfaces
* [Dear ImGui](https://github.com/ocornut/imgui) by Omar Cornut (MIT), used for a backup settings panel
* The [Cabin](https://fonts.google.com/specimen/Cabin) font (SIL Open Font License), used for the lettering on the SimCity 4 lens

SimTilt is a fan project by drfish42, made with Claude and ChatGPT. It is not connected with Electronic Arts, Maxis or the makers of these games.

## License

SimTilt is under the [MIT license](LICENSE). The projects and font named above keep their own licenses.
