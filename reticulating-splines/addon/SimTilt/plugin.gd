extends Node
# SimTilt for Reticulating Splines. The game starts this file through override.cfg. It waits for the
# game, then puts its lens in place of the built-in tilt-shift. No game file is changed.
const TESTED := "1.0.0"
var app: Node
var rig: RefCounted
var camera: RefCounted
var early := Node.new()
var stopped := false

func _ready() -> void:
	process_priority = 1000 # after the game's own frame, when the camera has stopped moving
	early.process_priority = -1000
	early.set_script(preload("early.gd"))
	early.plugin = self
	add_child(early)

func attach(main: Node) -> void:
	var version := str(ProjectSettings.get_setting("application/config/version", ""))
	if version != TESTED:
		print("SimTilt was made for version %s of the game. This is %s." % [TESTED, version])
	# These two extend classes of the game. If an update changes those, loading fails here and the
	# game goes on without SimTilt.
	var lens_script: GDScript = load("res://SimTilt/lens_pass.gd")
	var camera_script: GDScript = load("res://SimTilt/camera_first.gd")
	if lens_script == null or camera_script == null or not lens_script.can_instantiate() or not camera_script.can_instantiate():
		stopped = true
		push_warning("SimTilt does not fit this version of the game and stays off.")
		return
	app = main
	var before: RefCounted = app.visual_environment.tilt_shift
	if is_instance_valid(before.canvas):
		before.canvas.queue_free()
	var lens: RefCounted = lens_script.new()
	lens.app = app
	rig = lens.rig
	app.visual_environment.tilt_shift = lens
	camera = camera_script.new(app)
	app.camera_input = camera
	get_parent().move_child.call_deferred(self, -1) # SimTilt sees its keys first
	print("SimTilt 1.0.1 is on.")

func _process(_delta: float) -> void:
	if rig != null:
		if is_instance_valid(app):
			rig.align()
		else:
			rig = null
			camera = null
	elif not stopped:
		for node in get_parent().get_children():
			if node.name != name and "visual_environment" in node and "camera_input" in node:
				attach(node)
				return

func _input(event: InputEvent) -> void:
	if rig != null and is_instance_valid(app) and rig.shortcut(event):
		get_viewport().set_input_as_handled()
