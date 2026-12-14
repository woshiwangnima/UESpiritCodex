extends SceneTree

func _initialize() -> void:
	for id in ["sky", "lane_middle", "lane_near"]:
		var image := Image.new()
		assert(image.load_svg_from_string(FileAccess.get_file_as_string("Z:/WSW/spirit-codex/assets/art/world/backdrops/" + id + ".svg")) == OK)
		assert(image.save_png("Z:/SCDepthValidation/" + id + ".png") == OK)
	quit()
