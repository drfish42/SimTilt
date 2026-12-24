// SimTilt lens for a renderer that supplies real depth. Same thin-lens equations
// as alpha/lens.gdshader. Depth arrives as inverse distance, where an aperture
// ray is a straight line, so any camera pitch works.
Texture2D<float4> city : register(t0);
Texture2D<float> depth : register(t1);
SamplerState smooth_clamp : register(s0);
cbuffer Lens : register(b0) {
    float2 frame;        // pixels
    float near_clip, clip_range; // world units; view depth = near + d * range
    float ground;        // view depth of the ground at the screen center
    float px_per_world;  // window pixels per world unit
    float scene_mm, focus_mm;
    float f_number, tilt, swing, focal_mm; // tilt and swing in radians
    float inv_near, inv_far;     // march bounds, multiples of 1/scene
    int view, samples;           // a negative count traces every ray, to measure what stopping early saves
};
float4 vs(uint id : SV_VertexID) : SV_POSITION {
    float2 uv = float2((id << 1) & 2, id & 2);
    return float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
}
float sensor(float3 n) { return 1.0 / (n.z / focal_mm - 1.0 / focus_mm); }
// Inverse distance in the miniature, times scene_mm. The ground at the center is 1.
float inverse_at(int2 p, float v) {
    p = clamp(p, int2(0, 0), int2(frame) - 1);
    float z = near_clip + depth.Load(int3(p, 0)) * clip_range;
    return clamp(1.0 - (z - ground) * px_per_world * 36.0 / (v * frame.x), 0.1, 6.0);
}
float3 focus_color(float3 c, float coc) {
    float3 tint = coc > 0 ? float3(1.0, 0.40, 0.1) : float3(0.20, 0.56, 1.0);
    float amount = saturate(log2(max(abs(coc), 1.0)) / 4.0), soft = smoothstep(0.8, 1.2, abs(coc));
    return lerp(c, lerp(float3(0.15, 1.0, 0.54), tint, soft), lerp(0.40, lerp(0.22, 0.62, amount), soft));
}
float4 ps(float4 at : SV_POSITION) : SV_TARGET {
    int2 pixel = int2(at.xy);
    float3 here = city.Load(int3(pixel, 0)).rgb;
    float st = sin(tilt), ct = cos(tilt), ss = sin(swing), cs = cos(swing);
    float3 n = float3(ss * ct, st, cs * ct), across = float3(cs, 0, -ss), down = float3(-ss * st, ct, -cs * st);
    float v = sensor(n), to_px = v * frame.x / 36.0;
    float2 q = (at.xy - 0.5 * frame) / to_px;
    float s0 = (dot(float3(q, 1), n) / focal_mm - 1.0 / v) * scene_mm; // in focus
    float s = inverse_at(pixel, v);
    if (view == 2) return float4(lerp(float3(0.025, 0.065, 0.12), float3(1, 0.93, 0.72), saturate(0.5 + (s - 1) * 1.2)), 1);
    float radius = focal_mm / (2.0 * f_number) * to_px / scene_mm;
    if (view == 3) return float4(focus_color(here, 2.0 * radius * (s - s0)), 1);
    if (view == 5) { // The view inside the aperture: the focus map of the middle of the screen, without the city.
        // Same depth, same equation, averaged over a small patch so single houses don't clutter it.
        float2 middle = 0.5 * frame + (at.xy / 80.0 - 1.0) * 0.5 * frame.y; float sum = 0;
        [loop] for (int m = 0; m < 25; m++) {
            float2 p = middle + (float2(m % 5, m / 5) - 2.0) * frame.y * 0.011;
            sum += inverse_at(int2(p), v) - (dot(float3((p - 0.5 * frame) / to_px, 1), n) / focal_mm - 1.0 / v) * scene_mm;
        }
        float coc = 2.0 * radius * sum / 25.0; return float4(focus_color(focus_color(float3(0.42, 0.42, 0.42), coc), coc), 1);
    }
    float3 total = 0;
    // Rays start at the rim of the aperture, where they spread the most. If the first eight all land
    // within a pixel's reach, this pixel is in focus and the rest would add nothing.
    float reach = 0; int traced = 0, count = abs(samples);
    [loop] for (int c = 0; c < count; c++) {
        if (c == 8 && reach < 0.6 && samples > 0) break;
        int i = count - 1 - c;
        float a = i * 2.39996323, r = sqrt((i + 0.5) / count);
        float3 pupil = cos(a) * r * across + sin(a) * r * down;
        // Refraction also moves the ray along the lens axis. First order in tilt.
        float2 step_px = radius * (pupil.xy - q * pupil.z);
        float hit = inv_far, last = inv_near;
        [loop] for (int j = 1; j <= 14; j++) {
            float t = lerp(inv_near, inv_far, j / 14.0);
            if (inverse_at(int2(at.xy + step_px * (t - s0)), v) >= t) { hit = t; break; }
            last = t;
        }
        [loop] for (int k = 0; k < 4; k++) {
            float t = 0.5 * (hit + last);
            if (inverse_at(int2(at.xy + step_px * (t - s0)), v) >= t) hit = t; else last = t;
        }
        reach = max(reach, length(step_px * (hit - s0))); traced++;
        float2 uv = clamp(at.xy + step_px * (hit - s0), 0.5, frame - 0.5) / frame;
        total += pow(abs(city.SampleLevel(smooth_clamp, uv, 0).rgb), 2.2);
    }
    return float4(pow(total / traced, 1.0 / 2.2), 1);
}
