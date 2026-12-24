extends Node
var plugin: Node

func _process(delta: float) -> void:
	if plugin.camera != null and is_instance_valid(plugin.app) and plugin.app.startup_progress == null:
		plugin.camera.move_now(delta)
