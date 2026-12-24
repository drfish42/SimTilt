extends CityTiltShift
# The game's own tilt-shift pass, drawing with SimTilt's lens when that is chosen.
const LENS := preload("lens.gdshader")
var rig := preload("rig.gd").new()
var app: CityApplication

func update(map: CityMapControl, active: bool, options: Dictionary) -> void:
	rig.tick(app, active)
	if rig.mode != 2 or rig.values.is_empty() or not active:
		if material != null and material.shader != SHADER:
			material.shader = SHADER
		super.update(map, active, options)
		return
	var on := options.duplicate()
	on.tilt_shift_enabled = true
	on.tilt_shift_strength = 1.0
	super.update(map, true, on)
	if material.shader != LENS:
		material.shader = LENS
	material.set_shader_parameter("frame_px", Vector2(map.get_window().size))
	rig.bind_lens(material)
