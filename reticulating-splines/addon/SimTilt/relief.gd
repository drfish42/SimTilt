extends RefCounted
# Height of every visible surface, in native map pixels above the city's usual
# ground level. Terrain altitude and estimated building shapes share one map.
# The game owns invalidation. A new region result means a new relief tile.
const LEVEL := IsometricConstants.ALTITUDE_STEP
const TREE_FIRST := 6
const TREE_LAST := 13
const BUDGET_USEC := 4000
const TALLEST := 192.0
var image: Image
var texture: ImageTexture
var origin := Vector2i.ZERO
var span := Vector2i.ZERO
var div := 1
var bank := []
var stamps := {}
var seen := {}
var updates := 0
var last_build_ms := 0.0
var raised_count := 0
var clipped := 0
var city_id := 0
var ground := 0
# Native pixels from the lowest to the highest value the map can hold.
var low := 0.0
var reach := TALLEST

func update(app: CityApplication, mat: ShaderMaterial) -> void:
	var cache: CityRegionCache = app.render_caches.region_cache
	if cache == null or cache._sprites == null or cache.native_size.x <= 0 or cache.display_city == null:
		mat.set_shader_parameter("rise_px",0.0)
		mat.set_shader_parameter("drop_px",0.0)
		return
	var city: CityState = cache.display_city
	var archive := cache._sprites
	div = cache.divisor
	var bounds := Rect2i(Vector2i.ZERO,cache.native_size)
	span = cache.native_size.min(Vector2i(4608,4096))
	var center := Vector2i(app.map_view.source_center/float(div))
	var base := Vector2i.ZERO
	for axis in 2:
		if span[axis]<cache.native_size[axis]:
			base[axis]=clampi(floori((center[axis]-span[axis]*0.5)/512.0)*512,0,cache.native_size[axis]-span[axis])
	var signature := [cache.get_instance_id(),archive.get_instance_id(),archive.visual_revision,div,span,base,app.document_state.city.compass_rotation(),app.document_state.city.document.get_instance_id()]
	var fresh := bank != signature
	var changed := fresh
	var start := Time.get_ticks_usec()
	if changed:
		bank=signature
		origin=base
		survey(city,signature[-1])
		image=Image.create(span.x,span.y,false,Image.FORMAT_R8)
		image.fill(Color(code(0.0),0,0))
		seen.clear()
		stamps.clear()
		raised_count=0
		clipped=0
	var area := Rect2i(origin,span)
	for key in cache.visible:
		var entry: CityRegionResult = cache.entries.get(key)
		if entry==null or seen.get(key,-1)==entry.get_instance_id():
			continue
		var part := entry.bounds.intersection(bounds).intersection(area)
		if not part.has_area():
			continue
		# Panning can bring in many new sprites. Spread them over a few frames.
		if not fresh and Time.get_ticks_usec()-start>BUDGET_USEC:
			break
		seen[key]=entry.get_instance_id()
		image.fill_rect(Rect2i(part.position-origin,part.size),Color(code(0.0),0,0))
		for cmd: CityStaticCommand in CityRegionCache._foreground(entry):
			var box := Rect2i(cmd.position,cmd.size).intersection(part)
			if not box.has_area():
				continue
			var floor_px := base_height(city,cmd)
			var id := [cmd.sprite_id,cmd.flip,cmd.size,floor_px]
			if not stamps.has(id):
				stamps[id]=stamp(app.moving_sprites,archive,cmd,floor_px)
			var pair: Array=stamps[id]
			if not pair.is_empty():
				image.blit_rect_mask(pair[0],pair[1],Rect2i(box.position-cmd.position,box.size),box.position-origin)
		changed=true
	if changed:
		if texture==null or texture.get_size()!=Vector2(span):
			texture=ImageTexture.create_from_image(image)
		else:
			texture.update(image)
		updates+=1
		last_build_ms=(Time.get_ticks_usec()-start)/1000.0
	mat.set_shader_parameter("relief",texture)
	mat.set_shader_parameter("layers",clampi(ceili(reach/24.0),8,24))
	align(app,mat)

# Call again after the last camera movement of the frame. Keyboard and gamepad
# panning happen after the environment pass and would leave the heights behind.
func align(app: CityApplication, mat: ShaderMaterial) -> void:
	if texture==null or span.x<=0:
		return
	var map := app.map_view
	var window := UiProbe.window_transform(map)
	var scale := map.camera._view_scale()
	var top_left := window * (map.camera._draw_offset(scale)+Vector2(origin)*float(div)*scale)
	var factor := scale*window.y.length()
	var extent := Vector2(span)*float(div)*factor
	mat.set_shader_parameter("height_scale",Vector2(map.get_window().size)/extent)
	mat.set_shader_parameter("height_bias",-top_left/extent)
	mat.set_shader_parameter("rise_px",reach*factor)
	mat.set_shader_parameter("drop_px",-low*factor)

func code(px: float) -> float:
	return clampf((px-low)/reach,0.0,1.0)

static func surface(city: CityState, x: int, y: int) -> int:
	return maxi(city.land_altitude(x,y),city.object_altitude(x,y))

# The lens presets assume the focus table sits at ordinary ground level. Use the
# median dry land altitude, fixed for the city so editing never moves it.
func survey(city: CityState, id: int) -> void:
	var n := city.map_size
	var step := maxi(1,n/128)
	var dry := PackedInt32Array()
	dry.resize(64)
	var lowest := 63
	var highest := 0
	for x in range(0,n,step):
		for y in range(0,n,step):
			var level := surface(city,x,y)
			lowest=mini(lowest,level)
			highest=maxi(highest,level)
			if not city.is_water(x,y):
				dry[mini(63,level)]+=1
	if id!=city_id:
		city_id=id
		ground=lowest
		var total := 0
		for count in dry:
			total+=count
		var passed := 0
		for level in 64:
			passed+=dry[level]
			if total>0 and passed*2>=total:
				ground=level
				break
	# One spare level each way leaves room for terrain tools.
	low=float(mini(0,(lowest-1-ground)*LEVEL)) if lowest<ground else 0.0
	reach=float(maxi(0,highest+1-ground)*LEVEL)+TALLEST-low

func base_height(city: CityState, cmd: CityStaticCommand) -> float:
	var tile := IsometricFloatingOcclusion.depth_tile(cmd.depth_order,city.map_size)
	if city.index_of(tile.x,tile.y)<0:
		return 0.0
	var level := CitySurfaceOcclusion.maximum_height(city,cmd)
	# Sloped ground rises by one level across the tile. Use its middle.
	if level>surface(city,tile.x,tile.y):
		level-=0.5
	return (level-ground)*LEVEL

func stamp(moving: ApplicationMovingSprites, archive: Sc2SpriteArchive, cmd: CityStaticCommand, floor_px: float) -> Array:
	var art := moving.dynamic_sprite_resource(archive,cmd.sprite_id,cmd.flip,1,1,true)
	if art==null or art.image==null:
		return []
	var mask: Image=art.image.duplicate()
	mask.convert(Image.FORMAT_RGBA8)
	if mask.get_size()!=cmd.size:
		mask.resize(cmd.size.x,cmd.size.y,Image.INTERPOLATE_NEAREST)
	var used := mask.get_used_rect()
	if not used.has_area():
		return []
	var local_id := posmod(cmd.sprite_id,500)
	var tree := local_id>=TREE_FIRST and local_id<=TREE_LAST
	if not tree and (local_id<BuildingTileIds.DEVELOPED_FIRST or local_id>255) or CitySurfaceOcclusion.is_surface(cmd.sprite_id):
		var flat := Image.create(cmd.size.x,cmd.size.y,false,Image.FORMAT_R8)
		flat.fill(Color(code(floor_px),0,0))
		return [flat,mask]
	var reg: Vector3i=archive.visual_registration.get(cmd.sprite_id,Vector3i(cmd.size.x,0,0))
	var roof := maxf(0.0,used.size.y-maxf(1.0,reg.x*0.5))
	if floor_px+roof*div>low+reach:
		clipped+=1
	# Fold a front wall up from the lot's near edge, then a flat roof.
	var field := PackedByteArray()
	field.resize(cmd.size.x*cmd.size.y)
	var unit := 255.0/reach
	var middle := 0.5*(used.position.x+used.end.x-1)
	for x in range(used.position.x,used.end.x):
		var foot := float(used.end.y-1)-0.5*absf(x-middle)
		for y in range(used.position.y,used.end.y):
			field[y*cmd.size.x+x]=clampi(roundi((floor_px-low+clampf(foot-y,0.0,roof)*div)*unit),0,255)
	raised_count+=1
	return [Image.create_from_data(cmd.size.x,cmd.size.y,false,Image.FORMAT_R8,field),mask]
