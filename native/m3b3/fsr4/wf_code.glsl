// wf_code.glsl - WindyFilm's display model, shared by the grain (wf_grain.glsl) and the halation's Lab passes
// (f4_hal.comp, wf_hal.glsl wf_lab; step 5e): a tanh shoulder over 0.55, then sRGB, 8-bit codes. wf_grain.h mirrors it.
#ifndef WF_CODE_GLSL
#define WF_CODE_GLSL
// WindyFilm's display model: a tanh shoulder over 0.55, then sRGB, 8-bit codes
float wf_shoulder(float L)
{
    return L <= 0.55 ? max(L, 0.0) : 0.55 + 0.45 * tanh((L - 0.55) / 0.45);
}
float wf_ishoulder(float s)
{
    if (s <= 0.55)
        return s;
    const float x = min((s - 0.55) / 0.45, 0.99999);
    return 0.55 + 0.45 * 0.5 * log((1.0 + x) / (1.0 - x));
}
float wf_oetf(float x)
{
    return x <= 0.0031308 ? 12.92 * x : 1.055 * pow(x, 1.0 / 2.4) - 0.055;
}
float wf_eotf(float v)
{
    return v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4);
}
float wf_to_code(float L)
{
    return 255.0 * wf_oetf(clamp(wf_shoulder(L), 0.0, 1.0));
}
float wf_from_code(float v)
{
    return wf_ishoulder(wf_eotf(clamp(v, 0.0, 254.75) / 255.0));
}
// the linear change of a code change, kept for light over the top code (v at most 254.75)
vec3 wf_gdelta(vec3 v, vec3 dv)
{
    return vec3(wf_from_code(v.r + dv.r) - wf_from_code(v.r), wf_from_code(v.g + dv.g) - wf_from_code(v.g),
                wf_from_code(v.b + dv.b) - wf_from_code(v.b));
}
// grain's light from its code change (PC d68b5d25, 12-20, the owner: grain in highlights made purple / green / blue
// confetti on lit walls, Lab worst): wf_gdelta at the pixel's own code ran away near the top code (from_code's slope at
// 254 is ~17x that at 236) and each channel went its own way; a channel at the top code (light over the cap) could only
// go down (wf_from_code clamps v + dv). Now exact under code 236 (WF_GRAIN_KNEE), linear at the slope there over it for
// the pixel's code and the excursion alike (C1, symmetric, no clamp), and grey (W601 luma) from code 225 to 254 of the
// brightest channel. Every grain kind (tone, Even, Lab); the halation keeps wf_gdelta (it only raises codes).
#define WF_GRAIN_KNEE 236.0
#define WF_GRAIN_SLOPE 0.01367 // d wf_from_code / d code at 236 (wf_grain_test checks it; the PC's 0.01369)
// grainpow (perf 12-20): L is the light v came from (v = wf_to_code(L), maybe capped at 254.75). Under the knee
// wf_from_code(v) is L itself (the shoulder and sRGB undone: max(L, 0)), at or over it wf_from_code(236), one constant:
// the three wf_from_code(a) - a pow and maybe a log each - are not run; wf_from_code(e) still is.
vec3 wf_grain_delta(vec3 L, vec3 v, vec3 dv)
{
    const float t = smoothstep(225.0, 254.0, max(v.r, max(v.g, v.b)));
    dv = mix(dv, vec3(dot(dv, vec3(0.299, 0.587, 0.114))), t);
    const vec3 a = min(v, vec3(WF_GRAIN_KNEE));
    const vec3 e = min(a + dv, vec3(WF_GRAIN_KNEE));
    const vec3 fa = mix(vec3(wf_from_code(WF_GRAIN_KNEE)), max(L, vec3(0.0)), lessThan(v, vec3(WF_GRAIN_KNEE)));
    const vec3 d = vec3(wf_from_code(e.r), wf_from_code(e.g), wf_from_code(e.b)) - fa;
    // no code change, no light change - exactly (L - wf_from_code(v) is a rounding, not 0: a 100 % fade keeps L)
    return mix(d, vec3(0.0), equal(e, a)) + (a + dv - e) * WF_GRAIN_SLOPE;
}
#endif
