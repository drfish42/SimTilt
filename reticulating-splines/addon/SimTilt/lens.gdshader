shader_type canvas_item;
render_mode unshaded;
uniform sampler2D city_screen : hint_screen_texture, filter_linear, repeat_disable;
uniform sampler2D relief : filter_nearest, repeat_disable;
uniform float scene_mm = 1500.0;
uniform float focus_mm = 1500.0;
uniform float f_number = 16.0;
uniform float tilt_deg = -7.0;
uniform float swing_deg = 0.0;
uniform float focal_mm = 50.0;
uniform int aid = 0;
uniform float rise_px = 320.0;
uniform int samples = 32;
// Lowest ground below the reference table, in window pixels.
uniform float drop_px = 0.0;
// Coarse height steps per ray, finer when the city spans more altitude.
uniform int layers = 8;
uniform vec2 height_scale = vec2(1.0);
uniform vec2 height_bias = vec2(0.0);
uniform vec2 frame_px = vec2(2304.0,1152.0);

float surface(vec2 screen){
    vec2 p = screen*height_scale + height_bias;
    if(any(lessThan(p,vec2(0.0))) || any(greaterThanEqual(p,vec2(1.0)))) return drop_px/max(rise_px,1.0);
    return textureLod(relief,p,0.0).r;
}

vec3 focus_color(vec3 color, float coc){
    vec3 tint = coc>0.0 ? vec3(1.0,0.40,0.1) : vec3(0.20,0.56,1.0);
    // Color says which side of focus. Strength says how much blur, 2 to 16 px.
    float amount = clamp(log2(max(abs(coc),1.0))/4.0,0.0,1.0);
    float soft = smoothstep(0.8,1.2,abs(coc));
    return mix(color,mix(vec3(0.15,1.0,0.54),tint,soft),mix(0.40,mix(0.22,0.62,amount),soft));
}
// SHARED LENS
vec3 lens_color(vec2 uv, vec2 lo, vec2 hi){
    float f = focal_mm;
    vec2 gate = vec2(36.0,36.0*frame_px.y/frame_px.x);
    float theta = radians(tilt_deg);
    float sn = sin(theta), cs = cos(theta);
    float phi = radians(swing_deg);
    float sp = sin(phi), cp = cos(phi);
    vec3 normal = vec3(sp*cs,sn,cp*cs);
    vec3 horizontal = vec3(cp,0.0,-sp);
    vec3 vertical = vec3(-sp*sn,cs,-cp*sn);
    float v = 1.0/(normal.z/f-1.0/focus_mm);
    vec2 p = (uv-0.5)*gate/v;
    vec3 chief = vec3(p,1.0);
    float power = dot(chief,normal)/f;
    // 30 degree downward pitch. Relief is apparent vertical rise at frame center.
    // Heights count up from the lowest ground, so move the table down to it first.
    float unit = (36.0/frame_px.x)/(v*0.433012702);
    float table = scene_mm*(1.0+drop_px*unit);
    float lift = min(rise_px*unit*scene_mm/table,0.85);
    if(aid != 0){
        float h = surface(uv);
        float inv_z = (1.0+1.732050808*p.y)/(table*(1.0-h*lift));
        if(aid == 1){
            float near_value = clamp(0.5+(scene_mm*inv_z-1.0)*1.2,0.0,1.0);
            return mix(vec3(0.025,0.065,0.12),vec3(1.0,0.93,0.72),near_value);
        }
        // First-order signed blur diameter in pixels at the chief-ray hit.
        float coc = (inv_z+1.0/v-power)*v*f/f_number*(frame_px.x/36.0);
        if(aid == 3) return vec3(coc); // for the view inside the aperture
        return focus_color(textureLod(city_screen,uv,0.0).rgb,coc);
    }
    vec3 total = vec3(0.0);
    // Rays start at the rim of the aperture, where they spread the most. If the first eight all land
    // within a pixel's reach, this pixel is in focus and the rest would add nothing.
    float reach = 0.0;
    float traced = 0.0;
    for(int c=0;c<64;c++){
        if(c>=samples || (c==8 && reach<0.6)) break;
        int i = samples-1-c;
        float a = float(i)*2.39996323;
        vec2 disk = vec2(cos(a),sin(a))*sqrt((float(i)+0.5)/float(samples))*f/(2.0*f_number);
        vec3 pupil = disk.x*horizontal+disk.y*vertical;
        vec3 ray = chief + pupil*(1.0/v-power);
        vec2 m = ray.xy/ray.z;
        vec2 b = pupil.xy-m*pupil.z;
        // Point on refracted ray projects to m+b/Z. Solve for inverse
        // depth at each height above the oblique tabletop.
        float denom = table-1.732050808*b.y;
        vec2 base = 0.5+v*(m+b*(1.0+1.732050808*m.y)/denom)/gate;
        vec2 top = 0.5+v*(m+b*(1.0+1.732050808*m.y)/(denom-table*lift))/gate;
        vec2 travel = top-base;
        float hit = 0.0;
        for(int j=24;j>0;j--){
            if(j>layers) continue;
            float h = float(j)/float(layers);
            float t = h*(denom-table*lift)/(denom-h*table*lift);
            if(surface(clamp(base+travel*t,lo,hi))>=h){hit=h;break;}
        }
        float step_h=1.0/float(layers);
        for(int k=0;k<3;k++){
            step_h*=0.5;
            float h=hit+step_h;
            float t = h*(denom-table*lift)/(denom-h*table*lift);
            if(surface(clamp(base+travel*t,lo,hi))>=h) hit=h;
        }
        float t=hit*(denom-table*lift)/(denom-hit*table*lift);
        reach=max(reach,length((base+travel*t-uv)*frame_px));
        traced+=1.0;
        total+=pow(textureLod(city_screen,clamp(base+travel*t,lo,hi),0.0).rgb,vec3(2.2));
    }
    return pow(total/traced,vec3(1.0/2.2));
}
// END LENS
void fragment(){
    vec2 extent = SCREEN_PIXEL_SIZE/max(fwidth(UV),vec2(0.000001));
    vec2 lo = SCREEN_UV - UV*extent + 0.5*SCREEN_PIXEL_SIZE;
    COLOR=vec4(lens_color(SCREEN_UV,lo,lo+extent-SCREEN_PIXEL_SIZE),1.0);
}
