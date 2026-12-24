# SimTilt for SimCity 4

![The depth view and the SimTilt window](../docs/images/simcity-4-depth.jpg)

## Install

1. Install [SCD3D11](https://github.com/caspervg/scd3d11/releases) 0.5.0 or later. SimTilt needs it.
2. [Download SimTilt](https://github.com/drfish42/SimTilt/releases/tag/simcity-4-1.0) and unzip `SimTilt.dll` and `SimTilt.dat` into `Documents\SimCity 4\Plugins`. Put them in the folder itself, not in a subfolder.

SimCity 4 Deluxe must be version 1.1.641, which Steam and other digital copies are. [SC4-ModernCamera](https://github.com/UncleUncleRj/SC4-ModernCamera) works well with SimTilt but isn't required.

**Update:** unzip the new files over the old ones. Your settings are in `SimTilt.ini`, which is not in the zip.
**Remove:** delete the SimTilt files. Your cities are not affected.

## Use

The SimTilt flag at the top right opens the window. Its light turns the lens on or off. **Use Lens Rings** and **Use Sliders** switch between the two ways to set the camera. The settings are explained on the [front page](../README.md#finding-your-focus).

**Model scale** belongs to this game only, because its zoom is continuous. *Follow Zoom* keeps the picture alike at every zoom. *Lock Scale* keeps the miniature one size, so zooming out moves the camera away from it.

Focus and camera distance are separate, as on a real camera. After you move the camera to or from the model, turn the focus ring again.

| Key | |
|---|---|
| Ctrl+F6 | Show or hide the window |
| Ctrl+F7, Ctrl+F8 | Focus farther, nearer |
| Ctrl+F9 | Next view |
| Ctrl+F10 | Lens off or on |
| Ctrl+F11 | Open the aperture one stop |

## If something is wrong

* **No flag and no window.** Check that SCD3D11 is installed. `SimTilt.log` says what SimTilt is waiting for. It is in Plugins, or in the Logs folder beside it if you have one.
* **The log says the frame callback is taken.** SCD3D11 serves one plugin at a time. Another plugin is using it, so SimTilt stays off.
* **The lens is drawn over another window.** This is a known limit. Move the SimTilt window or use the sliders.
* **For a report,** add `Log=1` to `SimTilt.ini`, play, and attach `SimTilt.log`.

At 3440x1440 on an RTX 4090, the lens took about 0.75 ms per frame with 16 rays and the camera moving.
