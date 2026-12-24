extends RefCounted

const LENS := preload("lens.gdshader")
const LensView := preload("lens_view.gd")
# Real camera settings, one set for each zoom. Tilt bends the lens and rotation turns the
# direction it bends in. Focus and distance are in metres and independent of each other.
const NAMES := ["Focus","Aperture","Tilt","Rotation","Focal length","Camera to model","Rays per pixel"]
const SUFFIX := [" m","","°","°"," mm"," m",""]
const STEP := [0.01,0.1,0.1,1.0,1.0,0.01,1.0]
const LOW := [0.3,1.4,-15.0,-90.0,20.0,0.5,4.0]
const HIGH := [40.0,45.0,15.0,90.0,200.0,24.0,64.0]
const VIEWS := ["Off","Built-in","Depth","Focus Map","Lens"]
const LENSES := [24.0,50.0,90.0,135.0]
const RAYS := [8,16,24,32,64]
const STOCK := ["tilt_shift_strength","tilt_shift_edge","tilt_shift_transition"]
const OLD_STOPS := [1.4,2.0,2.8,4.0,5.6,8.0,11.0,16.0,22.0,32.0] # Alpha 1 to 3 saved a place in this list
var relief := preload("relief.gd").new()
var panel: PanelContainer
var tab: PanelContainer
var lamp: Button
var view_buttons: Array[Button]=[]
var lens_buttons: Array[Button]=[]
var ray_buttons: Array[Button]=[]
var swap: Button
var stats: Label
var slider_rows: VBoxContainer
var ring_rows: VBoxContainer
var stock_rows: VBoxContainer
var lens_view: Control
var sliders: Array[HSlider]=[]
var numbers: Array[SpinBox]=[]
var distance_slider: HSlider
var distance_label: Label
var stock_sliders: Array[HSlider]=[]
var profile:=ConfigFile.new()
var mode:=2 # 0 off, 1 the game's own effect, 2 SimTilt
var aid:=0 # 0 lens, 1 depth, 2 focus map
var zoom:=-1
var values: Array=[] # in the order of NAMES
var own_lens:=67.0 # kept beside the four standard lenses
var rings:=false
var expanded:=true
var active_now:=false
var loaded:=false
var syncing:=false
var save_at:=0
var dragging:=false
var custom_position:=false
var last_stock:=false
var host: CityApplication

# The sliders of the test builds, Alpha 1 to 3: focus, stop number, tilt, swing, focal length, size, rays.
static func convert_old(z:int,old:Array)->Array:
	var t:=deg_to_rad(float(old[2]))
	var s:=deg_to_rad(float(old[3]))
	var x:=sin(s)*cos(t)
	var y:=sin(t)
	var tilt:=rad_to_deg(asin(minf(1.0,Vector2(x,y).length())))
	var turn:=rad_to_deg(atan2(-x,-y))
	if absf(turn)>90.0:
		turn-=signf(turn)*180.0
		tilt=-tilt
	return [float(old[0]),OLD_STOPS[clampi(int(old[1]),0,9)],clampf(tilt,-15.0,15.0),turn,float(old[4]),3.0/maxi(1,z)*float(old[4])*2.0*float(old[5])/100.0,int(old[6])]

func defaults(z:int)->Array:
	if z==100:
		return convert_old(z,[7.8198,8,-11.3,-5.9,99,130,64])
	if z==200:
		return convert_old(z,[1.307,7,-7.0,-2.6,67,75,16])
	return convert_old(z,[260.0/maxi(1,z),7,-7.0,0.0,50,100,16])

func fetch(z:int)->Array:
	for section in ["camera_at_zoom","lens"]:
		var saved:Variant=profile.get_value(section,str(z),[])
		if saved is Array and saved.size()==7:
			return saved.duplicate() if section=="camera_at_zoom" else convert_old(z,saved)
	return defaults(z)

func flush()->void:
	if save_at!=0:
		profile.set_value("camera","mode",mode)
		profile.set_value("camera","lens_rings",rings)
		profile.set_value("camera","own_lens",own_lens)
		var err:=profile.save(AppPaths.path("simtilt.cfg"))
		if err!=OK:
			push_warning("SimTilt save failed "+error_string(err))
		save_at=0

func changed()->void:
	profile.set_value("camera_at_zoom",str(zoom),values.duplicate())
	save_at=Time.get_ticks_msec()+400

func choose(index:int)->void:
	mode=index
	aid=0
	var opts:=host.preferences.visual_enhancements
	opts.tilt_shift_enabled=index==1
	last_stock=index==1
	host.settings._queue_visual_save()
	changed()
	refresh()

func shortcut(event: InputEvent)->bool:
	if host==null or not active_now or (host.photo_mode!=null and host.photo_mode.active) or not is_instance_valid(panel) or not host.city_workspace.is_visible_in_tree():
		return false
	if not (event is InputEventKey) or not event.pressed or event.echo or event.get_modifiers_mask()!=0:
		return false
	if host.get_viewport().gui_get_focus_owner() is LineEdit:
		return false
	match event.keycode:
		KEY_F7: expanded=not expanded
		KEY_F8: choose(0 if mode==2 else 2)
		KEY_F9: show_aid(0 if aid==2 else 2)
		KEY_F10: show_aid(0 if aid==1 else 1)
		_: return false
	panel.visible=expanded
	return true

func show_aid(index:int)->void:
	if mode!=2:
		choose(2)
	aid=index
	refresh()

func choose_view(index:int)->void:
	if index<=1:
		choose(index)
	else:
		if mode!=2:
			choose(2)
		show_aid([1,2,0][index-2])

func edit(v:float,index:int)->void:
	if syncing or values.is_empty():
		return
	v=clampf(v,LOW[index],HIGH[index])
	values[index]=roundi(v) if index==6 else v
	if index==4 and not LENSES.any(func(f): return is_equal_approx(f,v)):
		own_lens=v
	values[0]=maxf(float(values[0]),float(values[4])*0.0015)
	changed()
	refresh()

func edit_stock(v:float,index:int)->void:
	if syncing:
		return
	host.preferences.visual_enhancements[STOCK[index]]=v
	host.settings._queue_visual_save()

func refresh()->void:
	if not is_instance_valid(panel) or values.is_empty():
		return
	syncing=true
	var shown:int=mode if mode<2 else [4,2,3][aid]
	for i in view_buttons.size():
		view_buttons[i].set_pressed_no_signal(i==shown)
	slider_rows.visible=mode!=1 and not rings
	ring_rows.visible=mode!=1 and rings
	stock_rows.visible=mode==1
	swap.visible=mode!=1
	swap.text="Use Sliders" if rings else "Use Lens Rings"
	# The focus slider covers the useful range around the model. The box takes any distance.
	var distance:=float(values[5])
	sliders[0].min_value=minf(float(values[0]),distance*0.6)
	sliders[0].max_value=maxf(float(values[0]),distance*1.8)
	for i in 7:
		sliders[i].set_value_no_signal(float(values[i]))
		numbers[i].set_value_no_signal(float(values[i]))
	for i in 3:
		stock_sliders[i].set_value_no_signal(float(host.preferences.visual_enhancements[STOCK[i]]))
	var picked:=4
	for i in 4:
		if is_equal_approx(LENSES[i],float(values[4])):
			picked=i
	for i in 5:
		lens_buttons[i].set_pressed_no_signal(i==picked)
		ray_buttons[i].set_pressed_no_signal(RAYS[i]==int(values[6]))
	lens_buttons[4].text="%d mm (yours)"%roundi(own_lens)
	distance_slider.set_value_no_signal(distance)
	distance_label.text="%.2f m"%distance
	lens_view.show_values(values,mode==2)
	lamp.text="Lens on" if mode==2 else "Lens off"
	lamp.set_pressed_no_signal(mode==2)
	syncing=false
	panel.reset_size()

func toggle_button(row:Control,caption:String,action:Callable,tip:="")->Button:
	var b:=button(row,caption,action)
	b.toggle_mode=true
	b.tooltip_text=tip
	b.size_flags_horizontal=Control.SIZE_EXPAND_FILL
	return b

func caption_label(row:Control,text:String,width:=122.0)->Label:
	var label:=Label.new()
	label.text=text
	label.custom_minimum_size.x=width
	row.add_child(label)
	return label

func add_row(i:int)->void:
	var row:=HBoxContainer.new()
	slider_rows.add_child(row)
	caption_label(row,NAMES[i])
	var slider:=HSlider.new()
	slider.min_value=LOW[i]
	slider.max_value=HIGH[i]
	slider.step=STEP[i]
	slider.exp_edit=i in [0,1,5]
	slider.size_flags_horizontal=Control.SIZE_EXPAND_FILL
	slider.size_flags_vertical=Control.SIZE_SHRINK_CENTER
	row.add_child(slider)
	sliders.append(slider)
	var spin:=SpinBox.new()
	spin.min_value=LOW[i]
	spin.max_value=HIGH[i]
	spin.step=STEP[i]
	spin.suffix=SUFFIX[i].strip_edges()
	spin.prefix="f/" if i==1 else ""
	spin.custom_minimum_size.x=104
	row.add_child(spin)
	numbers.append(spin)
	spin.value_changed.connect(edit.bind(i))
	slider.value_changed.connect(edit.bind(i))

func button(row:Control,caption:String,action:Callable)->Button:
	var b:=Button.new()
	b.text=caption
	b.focus_mode=Control.FOCUS_NONE
	b.pressed.connect(action)
	row.add_child(b)
	return b

func reset()->void:
	values=defaults(zoom)
	own_lens=float(values[4])
	changed()
	refresh()

func open_panel(open:bool)->void:
	expanded=open

func drag(event:InputEvent)->void:
	if event is InputEventMouseButton and event.button_index==MOUSE_BUTTON_LEFT:
		dragging=event.pressed
	elif event is InputEventMouseMotion and dragging and (event.button_mask&MOUSE_BUTTON_MASK_LEFT)!=0:
		panel.position+=event.relative
		custom_position=true

func glass(name:String)->PanelContainer:
	var p:=PanelContainer.new()
	p.name=name
	p.theme_type_variation="CityToolbarPanel"
	p.mouse_filter=Control.MOUSE_FILTER_STOP
	host.city_workspace.add_child(p)
	FrostedTooltipPanel.bind(p)
	return p

func padded(parent:Control,pad:int)->VBoxContainer:
	var margin:=MarginContainer.new()
	parent.add_child(margin)
	for side in ["left","top","bottom","right"]:
		margin.add_theme_constant_override("margin_"+side,pad)
	var body:=VBoxContainer.new()
	margin.add_child(body)
	return body

func mount()->void:
	sliders.clear()
	numbers.clear()
	stock_sliders.clear()
	view_buttons.clear()
	lens_buttons.clear()
	ray_buttons.clear()
	# A small tab stays in the corner while the panel is hidden. It opens the panel and works the lens.
	tab=glass("SimTiltTab")
	var tab_row:=HBoxContainer.new()
	padded(tab,5).add_child(tab_row)
	button(tab_row,"SimTilt",open_panel.bind(true)).tooltip_text="Open the camera (F7)"
	lamp=toggle_button(tab_row,"Lens on",func(): choose(0 if mode==2 else 2),"Turn the lens on or off (F8)")

	panel=glass("SimTiltCamera")
	var body:=padded(panel,9)
	body.custom_minimum_size.x=480
	var title:=HBoxContainer.new()
	body.add_child(title)
	var grip:=Label.new()
	grip.text="SimTilt"
	grip.theme_type_variation="SectionHeading"
	grip.mouse_filter=Control.MOUSE_FILTER_STOP
	grip.mouse_default_cursor_shape=Control.CURSOR_MOVE
	grip.gui_input.connect(drag)
	grip.size_flags_horizontal=Control.SIZE_EXPAND_FILL
	title.add_child(grip)
	button(title,"Hide  F7",open_panel.bind(false))
	var views:=HBoxContainer.new()
	body.add_child(views)
	var tips:=["No tilt-shift","The game's own tilt-shift effect","Near is light, far is dark (F10)","Green is sharp, orange is in front of the focus, blue is behind it (F9)","The finished picture"]
	for i in VIEWS.size():
		view_buttons.append(toggle_button(views,VIEWS[i],choose_view.bind(i),tips[i]))

	slider_rows=VBoxContainer.new()
	body.add_child(slider_rows)
	for i in 7:
		add_row(i)

	ring_rows=VBoxContainer.new()
	body.add_child(ring_rows)
	lens_view=LensView.new()
	lens_view.turned.connect(func(i:int,v:float): edit(v,i))
	ring_rows.add_child(lens_view)
	var row:=HBoxContainer.new()
	ring_rows.add_child(row)
	caption_label(row,"Lens",32)
	for i in 5:
		lens_buttons.append(toggle_button(row,"%d mm"%LENSES[i] if i<4 else "",func(): edit(LENSES[i] if i<4 else own_lens,4)))
	row=HBoxContainer.new()
	lens_view.controls.add_child(row)
	caption_label(row,NAMES[6],0).size_flags_horizontal=Control.SIZE_EXPAND_FILL
	for i in 5:
		ray_buttons.append(toggle_button(row,str(RAYS[i]),func(): edit(RAYS[i],6)))
		ray_buttons[i].size_flags_horizontal=Control.SIZE_FILL
	row=HBoxContainer.new()
	lens_view.controls.add_child(row)
	caption_label(row,NAMES[5],0)
	distance_slider=HSlider.new()
	distance_slider.min_value=LOW[5]
	distance_slider.max_value=HIGH[5]
	distance_slider.step=STEP[5]
	distance_slider.exp_edit=true
	distance_slider.size_flags_horizontal=Control.SIZE_EXPAND_FILL
	distance_slider.size_flags_vertical=Control.SIZE_SHRINK_CENTER
	distance_slider.value_changed.connect(edit.bind(5))
	row.add_child(distance_slider)
	distance_label=caption_label(row,"",50)
	distance_label.horizontal_alignment=HORIZONTAL_ALIGNMENT_RIGHT

	stock_rows=VBoxContainer.new()
	body.add_child(stock_rows)
	for i in 3:
		for field in VisualEnhancementOptions.FIELDS:
			if field[0]!=STOCK[i]:
				continue
			row=HBoxContainer.new()
			stock_rows.add_child(row)
			caption_label(row,["Strength","Edge","Transition"][i])
			var s:=HSlider.new()
			s.min_value=field[4]
			s.max_value=field[5]
			s.step=field[6]
			s.size_flags_horizontal=Control.SIZE_EXPAND_FILL
			s.size_flags_vertical=Control.SIZE_SHRINK_CENTER
			s.value_changed.connect(edit_stock.bind(i))
			row.add_child(s)
			stock_sliders.append(s)
	var actions:=HBoxContainer.new()
	body.add_child(actions)
	swap=button(actions,"Use Lens Rings",func():
		rings=not rings
		changed()
		refresh())
	button(actions,"Reset This Zoom",reset).tooltip_text="Every zoom level keeps its own camera"
	stats=Label.new()
	stats.theme_type_variation="HelpLabel"
	stats.size_flags_horizontal=Control.SIZE_EXPAND_FILL
	stats.horizontal_alignment=HORIZONTAL_ALIGNMENT_RIGHT
	actions.add_child(stats)
	refresh()

func tick(app:CityApplication,active:bool)->void:
	host=app
	active_now=active
	if save_at!=0 and Time.get_ticks_msec()>=save_at:
		flush()
	if not active or app.city_workspace==null or not app.city_workspace.is_visible_in_tree():
		if is_instance_valid(panel):
			panel.hide()
			tab.hide()
		return
	var stock:bool=app.preferences.visual_enhancements.tilt_shift_enabled
	if not loaded:
		profile.load(AppPaths.path("simtilt.cfg"))
		mode=clampi(int(profile.get_value("camera","mode",2)),0,2)
		if mode==2 and stock:
			app.preferences.visual_enhancements.tilt_shift_enabled=false
			stock=false
		elif mode!=2:
			mode=1 if stock else 0
		last_stock=stock
		rings=bool(profile.get_value("camera","lens_rings",false))
		own_lens=float(profile.get_value("camera","own_lens",0.0))
		loaded=true
		app.tree_exiting.connect(flush)
	if stock!=last_stock:
		last_stock=stock
		mode=1 if stock else 0
		aid=0
		changed()
		refresh()
	var z:=app.map_view.zoom_percent()
	if zoom!=z:
		zoom=z
		values=fetch(z)
		if own_lens<20.0 or not LENSES.any(func(f): return is_equal_approx(f,float(values[4]))):
			own_lens=float(values[4])
		refresh()
	if not is_instance_valid(panel):
		mount()
	var photo:bool=app.photo_mode!=null and app.photo_mode.active
	panel.visible=expanded and not photo
	tab.visible=not expanded and not photo
	if tab.visible:
		tab.position=Vector2(app.city_workspace.size.x-tab.size.x-10,46.0)
	if panel.visible:
		if mode==1:
			for i in 3:
				if not is_equal_approx(stock_sliders[i].value,float(app.preferences.visual_enhancements[STOCK[i]])):
					refresh()
					break
		stats.text="%d%% zoom   %d FPS"%[zoom,Engine.get_frames_per_second()]
		var limit:Vector2=(app.city_workspace.size-panel.size-Vector2(10,38)).max(Vector2.ZERO)
		panel.position=panel.position.clamp(Vector2.ZERO,limit) if custom_position else Vector2(limit.x,minf(limit.y,46.0))

func bind_lens(mat:ShaderMaterial)->void:
	if values.is_empty():
		return
	relief.update(host,mat)
	mat.set_shader_parameter("focus_mm",float(values[0])*1000.0)
	mat.set_shader_parameter("f_number",float(values[1]))
	# The way the lens faces, given to the shader as a tilt and a swing.
	var bend:=deg_to_rad(float(values[2]))
	var turn:=deg_to_rad(float(values[3]))
	mat.set_shader_parameter("tilt_deg",rad_to_deg(asin(-sin(bend)*cos(turn))))
	mat.set_shader_parameter("swing_deg",rad_to_deg(atan2(-sin(bend)*sin(turn),cos(bend))))
	mat.set_shader_parameter("focal_mm",float(values[4]))
	mat.set_shader_parameter("scene_mm",float(values[5])*1000.0)
	mat.set_shader_parameter("samples",int(values[6]))
	mat.set_shader_parameter("aid",aid)

func align()->void:
	if mode==2 and active_now and is_instance_valid(host) and host.map_view!=null:
		var mat:ShaderMaterial=host.visual_environment.tilt_shift.material
		if mat!=null and mat.shader==LENS:
			relief.align(host,mat)
			if is_instance_valid(panel) and panel.visible and rings:
				for u in LENS.get_shader_uniform_list():
					if u.name!="city_screen" and u.name!="aid":
						lens_view.eye_material.set_shader_parameter(u.name,mat.get_shader_parameter(u.name))
				lens_view.eye_material.set_shader_parameter("aid",3)

func report()->Dictionary:
	return {"mode":mode,"aid":aid,"zoom":zoom,"values":values,"raised":relief.raised_count,"uploads":relief.updates,"covered":host!=null and host.city_workspace!=null and host.city_workspace.city_transition.visible,"relief":[relief.ground,relief.low,relief.reach,relief.clipped,relief.last_build_ms],"shown":is_instance_valid(panel) and panel.visible,"fps":Engine.get_frames_per_second()}
