extends ApplicationCameraInput
# The game pans with the keyboard after it has placed the night light, so the glow trails the city by
# one frame. SimTilt pans at the start of the frame instead.

func move_now(delta: float) -> void:
	super.update_keyboard_camera(delta)

func update_keyboard_camera(_delta: float) -> void:
	pass
