SimTilt 1.0 for SimCity 4
A tilt-shift lens for your city. It traces real lens rays through the game's depth, live.

Needs
* SimCity 4 Deluxe 1.1.641 (Steam and other digital versions)
* SCD3D11 0.5.0 or later: https://github.com/caspervg/scd3d11/releases
It works well with SC4-ModernCamera, but doesn't need it.

Install
Unzip SimTilt.dll and SimTilt.dat into Documents\SimCity 4\Plugins, not a subfolder.
SimTilt creates SimTilt.ini there for your settings, so an update never overwrites them.
To remove SimTilt, delete its files. It never changes a city or any game file.

Use
The SimTilt flag at the top right opens the window. Its light turns the lens on or off.
Off          the game as it always was
Depth        near is light, far is dark
Focus Map    green is sharp, orange is in front of the focus, blue is behind it
Lens         the finished picture

Focus              the distance that is sharp
Aperture           a lower number lets less of the city be sharp
Tilt, Rotation     bend the lens, and turn the direction it bends in
Focal length       the lens on the camera
Camera to model    how far the camera stands from the miniature
Rays per pixel     more is smoother and slower
Model scale        Follow Zoom keeps the picture alike at every zoom. Locked keeps the
                   miniature one size, so zooming out moves the camera away.
Use Lens Rings switches to a lens you turn with the mouse or the wheel.

Focus and camera distance are separate, as on a real camera. After moving the
camera, turn the focus ring to bring the city back into focus.

Keys
Ctrl+F6              show or hide the window
Ctrl+F7 / Ctrl+F8    focus farther / nearer
Ctrl+F9              next view
Ctrl+F10             lens off / on
Ctrl+F11             open the aperture one stop

Good to know
* The lens drawing covers any game window that overlaps it.
* Only one plugin can use SCD3D11's frame callback. If another one does, SimTilt
  stays off and says so in SimTilt.log.
* For a problem report, add Log=1 to SimTilt.ini, play, and send SimTilt.log. It is
  in Plugins, or in the Logs folder beside it if you have one.

Thanks
SCD3D11 by caspervg. SC4-ModernCamera by UncleUncleRj. gzcom-dll by Nelson Gomez and
Nicholas Hayes. Dear ImGui by Omar Cornut (license below). The lettering on the
lens uses the Cabin font (SIL Open Font License).
