extends Node
# Test commands for smoke.py. Never delivered.
var late := 0.0
var at := Vector2.INF

class Last extends Node:
	var test: Node
	func _process(_delta: float) -> void:
		test.finish()

func _ready() -> void:
	process_priority = -999 # right after SimTilt has moved the camera
	var end := Last.new()
	end.test = self
	end.process_priority = 2000
	add_child(end)

func plugin() -> Node:
	var p := get_node_or_null("/root/SimTilt")
	return p if p != null and p.rig != null else null

func _process(_delta: float) -> void:
	var p := plugin()
	at = p.app.map_view.source_center if p != null and p.app.map_view != null else Vector2.INF

# Camera movement after the start of the frame would leave the night light behind.
func finish() -> void:
	var p := plugin()
	if p == null:
		return
	if at != Vector2.INF and Input.is_key_pressed(KEY_RIGHT):
		late = maxf(late, (p.app.map_view.source_center - at).length())
	if not FileAccess.file_exists("/tmp/simtilt-ask"):
		return
	var words := FileAccess.get_file_as_string("/tmp/simtilt-ask").split(" ")
	DirAccess.remove_absolute("/tmp/simtilt-ask")
	var rig: RefCounted = p.rig
	match words[0]:
		"mode": rig.choose(int(words[1]))
		"aid": rig.show_aid(int(words[1]))
		"set": rig.edit(float(words[2]), int(words[1]))
		"rings":
			rig.rings = words[1] == "1"
			rig.changed()
			rig.refresh()
		"noon":
			var look: Dictionary = p.app.preferences.visual_enhancements
			look.day_enabled = true
			look.day_mode = 1
			look.day_hour = 12.0
			for name in look:
				if str(name).begins_with("weather") and look[name] is bool:
					look[name] = false
		"theme":
			AppUiTheme.select(words[1], p.app.preferences.translucent_menus)
	var report: Dictionary = rig.report()
	report.late = late
	if is_instance_valid(rig.lens_view):
		var where: Rect2 = get_viewport().get_final_transform() * rig.lens_view.get_global_transform_with_canvas() * Rect2(Vector2.ZERO, Vector2.ONE)
		report.eye = [rig.lens_view.EYE.x, rig.lens_view.EYE.y, rig.lens_view.opening()]
		report.lens = [where.position.x, where.position.y, where.size.x]
	var file := FileAccess.open("/tmp/simtilt-answer.part", FileAccess.WRITE)
	file.store_string(JSON.stringify(report))
	file.close()
	DirAccess.rename_absolute("/tmp/simtilt-answer.part", "/tmp/simtilt-answer")
