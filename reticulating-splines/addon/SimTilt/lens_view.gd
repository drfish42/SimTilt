extends Control
# A tilt-shift lens to turn by hand. Everything is drawn from the game's own theme,
# so it follows the dark, light and classic looks. Units are this control's pixels.

signal turned(index: int, value: float)
signal released

const CX := 208.0
const JOINT := 202.0 # the barrel bends at (CX, JOINT)
const ARC := Vector2(208,108)
const ARC_R := 168.0
const ARC_STEP := 2.0 # degrees on screen for each degree of tilt
const EYE := Vector2(413,295)
const EYE_R := 56.0
const WINDOW := Rect2(0,232,340,124)
const MARKS_M := [0.5,0.7,1.0,1.5,2.0,3.0,4.0,6.0,8.0,12.0,16.0,24.0]
const MARKS_F := [1.4,2,2.8,4,5.6,8,11,16,22,32,45]
# top, bottom, radius of the three rings
const FOCUS := [50.0,102.0,106.0]
const STOP := [106.0,140.0,97.0]
const TURN := [178.0,214.0,100.0]

var values: Array=[] # focus m, f-number, tilt, rotation, focal mm, distance m, rays
var lit := true
var held := 0 # 1 focus, 2 aperture, 3 rotation, 4 tilt knob, 5 front glass
var from := 0.0
var start := 0.0
var eye: Polygon2D
var window: MarginContainer # the base the barrel stands on, which holds settings
var controls: VBoxContainer
var eye_material := ShaderMaterial.new()

func _init() -> void:
	custom_minimum_size=Vector2(480,360)
	mouse_filter=Control.MOUSE_FILTER_STOP
	focus_mode=Control.FOCUS_NONE
	eye_material.shader=eye_shader()
	eye=Polygon2D.new()
	# Godot passes a polygon's UVs to the shader only when it has a texture. One white pixel will do.
	var pixel:=Image.create(1,1,false,Image.FORMAT_RGB8)
	pixel.fill(Color.WHITE)
	eye.texture=ImageTexture.create_from_image(pixel)
	eye.material=eye_material
	add_child(eye)
	window=MarginContainer.new()
	window.position=WINDOW.position
	window.custom_minimum_size=WINDOW.size
	window.mouse_filter=Control.MOUSE_FILTER_STOP
	for side in ["left","top","right","bottom"]:
		window.add_theme_constant_override("margin_"+side,8)
	add_child(window)
	controls=VBoxContainer.new()
	controls.alignment=BoxContainer.ALIGNMENT_CENTER
	controls.add_theme_constant_override("separation",18)
	window.add_child(controls)
	window.resized.connect(queue_redraw)

# The view inside the aperture is the focus map of the middle of the screen without the city. It runs
# the same lens on the same heights, averaged over a small patch so that single houses don't clutter it.
static func eye_shader() -> Shader:
	var code:String=preload("lens.gdshader").code.replace("hint_screen_texture, ","")
	var shader:=Shader.new()
	shader.code=code.left(code.find("void fragment(){"))+"""void fragment(){
	vec2 middle = 0.5+(UV-0.5)*vec2(frame_px.y/frame_px.x,1.0);
	float sum = 0.0;
	for(int i=0;i<25;i++){
		vec2 p = middle+(vec2(float(i%5),float(i/5))-2.0)*0.011*vec2(frame_px.y/frame_px.x,1.0);
		sum += lens_color(p,vec2(0.0),vec2(1.0)).r;
	}
	COLOR=vec4(focus_color(focus_color(vec3(0.42),sum/25.0),sum/25.0),1.0);
}
"""
	return shader

func show_values(v:Array,on:bool) -> void:
	values=v
	lit=on
	queue_redraw()

func opening() -> float:
	return EYE_R*minf(0.95,pow(1.4/float(values[1]),0.36))

func tone(name:String,fallback:Color) -> Color:
	return get_theme_color(name,"AppPalette") if has_theme_color(name,"AppPalette") else fallback

# --- ring positions in degrees. Focus turns 60 and the aperture 44 for each doubling.
static func angle_of(part:int,v:Array) -> float:
	match part:
		1: return 60.0*log(float(v[0]))/log(2.0)
		2: return 44.0*log(float(v[1])/sqrt(2.0))/log(2.0)
		3: return float(v[3])
	return float(v[2])

static func value_at(part:int,angle:float) -> Array:
	match part:
		1: return [0,clampf(pow(2.0,angle/60.0),0.3,40.0)]
		2: return [1,clampf(sqrt(2.0)*pow(2.0,angle/44.0),1.4,45.0)]
		3: return [3,clampf(angle,-90.0,90.0)]
	return [2,clampf(angle,-15.0,15.0)]

func knob() -> Vector2:
	return ARC+Vector2.UP.rotated(deg_to_rad(90.0-float(values[2])*ARC_STEP))*ARC_R

func find(at:Vector2) -> int:
	if at.distance_to(knob())<15.0:
		return 4
	if at.y>=TURN[0] and at.y<=TURN[1] and absf(at.x-CX)<TURN[2]:
		return 3
	var pivot:=Vector2(CX,JOINT)
	var p:=pivot+(at-pivot).rotated(-deg_to_rad(float(values[2]))) # straighten the front
	if p.y>=FOCUS[0] and p.y<=FOCUS[1]+2.0 and absf(p.x-CX)<FOCUS[2]:
		return 1
	if p.y>FOCUS[1]+2.0 and p.y<=STOP[1] and absf(p.x-CX)<STOP[2]:
		return 2
	if p.y>=10.0 and p.y<FOCUS[0] and absf(p.x-CX)<112.0:
		return 5
	return 0

func measure(part:int,at:Vector2) -> float:
	match part:
		1,2,3: return rad_to_deg(asin(clampf((at.x-CX)/[FOCUS,STOP,TURN][part-1][2],-0.985,0.985)))
		4: return (90.0-rad_to_deg(atan2(at.x-ARC.x,ARC.y-at.y)))/ARC_STEP
	return rad_to_deg(atan2(at.x-CX,JOINT-at.y))

func _gui_input(event:InputEvent) -> void:
	if values.is_empty():
		return
	if event is InputEventMouseButton:
		var part:=find(event.position)
		if event.button_index==MOUSE_BUTTON_LEFT:
			if event.pressed and part!=0:
				held=part
				from=measure(part,event.position)
				start=angle_of(part,values)
			elif not event.pressed and held!=0:
				held=0
				released.emit()
		elif event.pressed and part!=0 and event.button_index in [MOUSE_BUTTON_WHEEL_UP,MOUSE_BUTTON_WHEEL_DOWN]:
			var step:float=[0.0,1.0,44.0/6.0,1.0,0.1,0.1][part]
			set_part(part,angle_of(part,values)+(step if event.button_index==MOUSE_BUTTON_WHEEL_UP else -step))
			released.emit()
		accept_event()
	elif event is InputEventMouseMotion:
		if held!=0:
			var moved:=measure(held,event.position)-from
			# Marks follow the hand, so a ring turns the opposite way to its value.
			set_part(held,start+(-moved if held<=3 else moved))
			accept_event()
		else:
			mouse_default_cursor_shape=Control.CURSOR_POINTING_HAND if find(event.position)!=0 else Control.CURSOR_ARROW

func set_part(part:int,angle:float) -> void:
	var next:=value_at(part,angle)
	turned.emit(next[0],next[1])

# --- drawing ---------------------------------------------------------------------------
func front_transform() -> Transform2D:
	var pivot:=Vector2(CX,JOINT)
	return Transform2D(0.0,pivot)*Transform2D(deg_to_rad(float(values[2])),Vector2.ZERO)*Transform2D(0.0,-pivot)

# A band of the barrel, shaded across its curve. Edges sag a little, as seen from above.
func band(top:float,bottom:float,radius:float,dark:Color,light:Color,outline:Color) -> void:
	var upper:=PackedVector2Array()
	var lower:=PackedVector2Array()
	var shades:=PackedColorArray()
	for i in 25:
		var a:=lerpf(-PI/2,PI/2,i/24.0)
		var x:=CX+radius*sin(a)
		var sag:=3.5*cos(a)*cos(a)
		upper.append(Vector2(x,top+sag))
		lower.append(Vector2(x,bottom+sag))
		shades.append(dark.lerp(light,pow(maxf(0.0,cos(a+0.35)),1.4)))
	for i in 24:
		draw_polygon(PackedVector2Array([upper[i],upper[i+1],lower[i+1],lower[i]]),PackedColorArray([shades[i],shades[i+1],shades[i+1],shades[i]]))
	lower.reverse()
	upper.append_array(lower)
	upper.append(upper[0])
	draw_polyline(upper,outline,1.2,true)

func write(font:Font,size:int,text:String,at:Vector2,color:Color) -> void: # centered
	var w:=font.get_string_size(text,HORIZONTAL_ALIGNMENT_LEFT,-1,size).x
	draw_string(font,at+Vector2(-w/2.0,(font.get_ascent(size)-font.get_descent(size))/2.0),text,HORIZONTAL_ALIGNMENT_LEFT,-1,size,color)

func marks(ring:Array,angle:float,list:Array,base:Transform2D,font:Font,color:Color) -> void:
	for m in list:
		var a:=deg_to_rad(float(m[0])-angle)
		if absf(a)>1.33:
			continue
		var k:=cos(a)
		var x:float=CX+ring[2]*sin(a)
		var y:float=ring[1]-34.0+3.5*k*k
		var ink:=Color(color,minf(1.0,k*2.2))
		draw_set_transform_matrix(base)
		draw_line(Vector2(x,y+3.0),Vector2(x,y+9.0),ink,0.5+1.3*k,true)
		draw_set_transform_matrix(base*Transform2D(Vector2(k,0),Vector2(0,1),Vector2(x,y+20.0)))
		write(font,14,m[1],Vector2.ZERO,ink)
	draw_set_transform_matrix(base)

func pointer(y:float,accent:Color,edge:Color) -> void:
	var tri:=PackedVector2Array([Vector2(CX,y),Vector2(CX-6,y-9),Vector2(CX+6,y-9)])
	draw_colored_polygon(tri,accent)
	tri.append(tri[0])
	draw_polyline(tri,edge,1.4,true)

func _draw() -> void:
	if values.is_empty():
		return
	var ink:=tone("ink",get_theme_color("font_color","Label"))
	var canvas:=tone("canvas",Color("292d33"))
	var paper:=tone("paper",Color("1a1a1a"))
	var accent:=tone("chart_accent",Color("dcf85e"))
	var border:=tone("border",Color("555c66"))
	var night:=canvas.get_luminance()<0.5
	var edge:=paper.darkened(0.45) if night else ink.lerp(canvas,0.25)
	var teal:=Color("367074")
	var body_dark:=canvas.darkened(0.25) if night else canvas.darkened(0.38)
	var body_light:=canvas.lerp(ink,0.30) if night else canvas.darkened(0.08)
	var ring_dark:=canvas.lerp(ink,0.18) if night else canvas.darkened(0.30)
	var ring_light:=canvas.lerp(ink,0.72) if night else Color.WHITE
	var ring_ink:=paper if night else ink
	var font:=get_theme_font("font","SectionHeading")
	var plain:=get_theme_font("font","Label")
	var size_:=get_theme_font_size("font_size","Label")
	var front:=front_transform()

	draw_set_transform_matrix(front)
	var dome:=PackedVector2Array()
	var glass:=PackedColorArray()
	for i in 25:
		var t:=i/24.0
		dome.append(Vector2(CX-104.0+208.0*t,37.0-27.0*sin(PI*t)))
		glass.append(teal.lerp(Color("bfe3ea"),pow(sin(PI*clampf(t*0.9+0.18,0,1)),3.0)))
	draw_polygon(dome,glass)
	dome.append(dome[0])
	draw_polyline(dome,edge,1.2,true)
	band(35,47,112,body_dark,body_light,edge)
	band(FOCUS[0],FOCUS[0]+18.0,FOCUS[2],teal.darkened(0.55),teal.lightened(0.12),edge)
	var turn:=angle_of(1,values)
	var a0:=-84.0-fposmod(turn,7.0)
	while a0<=84.0: # the grip turns with the focus
		if a0>=-84.0:
			var a:=deg_to_rad(a0)
			var x:=CX+106.0*sin(a)
			draw_line(Vector2(x,54.0+3.5*cos(a)),Vector2(x,65.0+3.5*cos(a)),Color(paper if night else ink,0.42),0.6+3.2*cos(a))
		a0+=7.0
	band(FOCUS[0]+18.0,FOCUS[1],FOCUS[2],ring_dark,ring_light,edge)
	band(STOP[0],STOP[1],STOP[2],ring_dark,ring_light,edge)
	band(STOP[1]+3.0,STOP[1]+12.0,90,body_dark,body_light,edge)
	marks(FOCUS,turn,MARKS_M.map(func(m): return [60.0*log(m)/log(2.0),str(m).trim_suffix(".0")+" m"]),front,font,ring_ink)
	marks(STOP,angle_of(2,values),range(MARKS_F.size()).map(func(i): return [22.0*i,str(MARKS_F[i]).trim_suffix(".0")]),front,font,ring_ink)
	pointer(71.0,accent,edge if night else Color.WHITE)
	pointer(108.0,accent,edge if night else Color.WHITE)

	draw_set_transform_matrix(Transform2D.IDENTITY)
	band(154,176,76,body_dark,body_light,edge)
	band(TURN[0],TURN[1],TURN[2],teal.darkened(0.55),teal.lightened(0.12),edge)
	band(TURN[1]+3.0,TURN[1]+14.0,106,body_dark,body_light,edge)
	marks(TURN,float(values[3]),[-90,-60,-30,0,30,60,90].map(func(d): return [d,"%d°"%d]),Transform2D.IDENTITY,font,Color.WHITE)
	pointer(TURN[0]+2.0,accent,edge if night else Color.WHITE)
	# The window under the barrel.
	var box:=StyleBoxFlat.new()
	box.bg_color=canvas.lerp(paper,0.5) if night else canvas.lerp(Color.WHITE,0.35)
	box.border_color=edge
	box.set_border_width_all(1)
	box.set_corner_radius_all(6)
	draw_style_box(box,Rect2(window.position,window.size))

	# Tilt scale and knob
	var curve:=PackedVector2Array()
	for i in 31:
		curve.append(ARC+Vector2.UP.rotated(deg_to_rad(90.0-(i-15)*ARC_STEP))*ARC_R)
	draw_polyline(curve,Color(ink,0.45),2.0,true)
	for d in range(-15,16):
		var way:=Vector2.UP.rotated(deg_to_rad(90.0-d*ARC_STEP))
		var major:=d%5==0
		draw_line(ARC+way*(ARC_R+3.0),ARC+way*(ARC_R+(11.0 if major else 6.0)),ink if major else Color(ink,0.45),1.2,true)
		if major:
			write(plain,12,"%d°"%d,ARC+way*(ARC_R+27.0),ink)
	draw_circle(knob(),9.0,paper,true,-1.0,true)
	draw_circle(knob(),9.0,accent,false,2.0,true)
	draw_circle(knob(),3.5,accent,true,-1.0,true)

	# Through the lens: nine blades around the focus colours.
	draw_circle(EYE,EYE_R+7.0,body_light,true,-1.0,true)
	draw_circle(EYE,EYE_R+7.0,edge,false,1.2,true)
	draw_circle(EYE,EYE_R,paper.lerp(teal,0.22) if night else ink.lerp(teal,0.35),true,-1.0,true)
	var open:=opening()
	var ring:=PackedVector2Array()
	var uv:=PackedVector2Array()
	for i in 9:
		var way:=Vector2.UP.rotated(deg_to_rad(i*40.0+12.0))
		ring.append(EYE+way*open)
		uv.append(Vector2(0.5,0.5)+way*0.5)
		draw_line(EYE+way*open,EYE+Vector2.UP.rotated(deg_to_rad(i*40.0+74.0))*(EYE_R-1.0),Color(ink if night else canvas,0.45),1.2,true)
	eye.polygon=ring
	eye.uv=uv
	eye.visible=lit
	if not lit:
		draw_colored_polygon(ring,border)
	ring.append(ring[0])
	draw_polyline(ring,Color(ink if night else canvas,0.9),1.6,true)
	write(plain,size_,"Through the lens",EYE+Vector2(0,-EYE_R-15.0),ink)

	for row in [["Focus","%.2f m"%values[0],Vector2(0,78)],["Aperture","f/%.1f"%values[1],Vector2(0,116)],["Rotation","%d°"%roundi(values[3]),Vector2(0,190)],["Tilt","%.1f°"%values[2],Vector2(434,96)]]:
		draw_string(font,row[2],row[0],HORIZONTAL_ALIGNMENT_LEFT,-1,size_,ink)
		draw_string(plain,row[2]+Vector2(0,17),row[1],HORIZONTAL_ALIGNMENT_LEFT,-1,size_,ink)
