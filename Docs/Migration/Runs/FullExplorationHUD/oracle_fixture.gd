extends SceneTree

var rows := []
var out := ""
func _init():
	call_deferred("run")

func dump(n: Node, base: Node):
	if n is Control and n.is_visible_in_tree():
		var r: Rect2 = n.get_global_transform_with_canvas() * Rect2(Vector2.ZERO,n.size)
		var d := {"node": str(base.get_path_to(n)), "class":n.get_class(), "rect":[r.position.x,r.position.y,r.size.x,r.size.y]}
		d.rect_px = [r.position.x*2/3,r.position.y*2/3,r.size.x*2/3,r.size.y*2/3]
		if n.get_script(): d.script = n.get_script().resource_path
		if n is Label or n is Button: d.text = n.text
		rows.append(d)
	for c in n.get_children(): dump(c,base)

func store(file, value):
	FileAccess.open(out+file, FileAccess.WRITE).store_string(JSON.stringify(value,"\t"))

func run():
	out = OS.get_cmdline_user_args()[0]+"/"
	print("isolated user path: ", OS.get_user_data_dir())
	if not OS.get_user_data_dir().replace("\\","/").begins_with(OS.get_environment("APPDATA").replace("\\","/")):
		quit(2)
		return
	var h := load("res://src/views/game/game_root.tscn").instantiate() as GameRoot
	h.disable_transitions = true
	root.add_child(h)
	await process_frame
	h.save_vm.service.repository.set_base_dir("user://fixture_saves")
	h._enter_explore()
	h.gm_vm.execute("hud.unlock.all")
	h.player_vm.set_exploration_level(30)
	var roster: Array = h.team_vm.snapshot().roster
	for i in mini(4,roster.size()): h.team_vm.assign(i,roster[i].character_id)
	h.team_vm.grant_spare_cell(3)
	h.team_vm.add_spare(3.0-h.team_vm.state.spare_points)
	h.player_vm.grant_health_cell(4)
	h.player_vm.restore_health(1)
	h.player_vm.add_health(-2.5)
	await create_timer(2.0).timeout
	for i in 60: await process_frame
	await RenderingServer.frame_post_draw
	var hud = h._explore_hud
	var img := root.get_texture().get_image()
	var err := img.save_png(out+"oracle.png")
	dump(hud,hud)
	store("measurements.json",rows)
	store("state.json",{"locale":TranslationServer.get_locale(),"top":h.router.top_id(),"exploration":h.exploration_vm.state.serialize(),"features":hud.hud_feature_snapshot(),"team":h.team_vm.snapshot(),"player":h.player_vm.snapshot(),"bottom":hud.bottom_bar_snapshot(),"skill":hud.reserve_skill_button_snapshot()})
	print("image: ",img.get_size()," result ",err," features ",hud.hud_feature_snapshot())
	quit(err)
