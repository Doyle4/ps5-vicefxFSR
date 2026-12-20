// wf_k.glsl - WindyFilm's k (wf_k.h has the why and the CPU mirror, wf_k_cpu, which the host tests hold it to).
// film_k: UBO byte 116 - > 0 fixed, 0 auto uncapped (f446716 exactly), < 0 auto capped at -film_k (the default -2.4).
// ie: the exposure state's texel 0 (f4_exp.comp); pre: the frame's pre-exposure (fix 1: state texel 7, wf_pre). The auto k is f446716's expression as
// it was, so the first look's day picture comes back bit for bit (the cap sits 3 stops over every day k logged).
const float WF_PRE_EXPOSURE = 1.0; // wf_k.h: the CPU's preExposure ({1, 1}); fix 1: the GPU passes wf_pre(texel 7)
// fix 1 (FABLE-PREEXP-1217): the frame's pre-exposure as f4_exp.comp left it in the exposure state's texel 7 (1 when
// not applied, not finite or not positive)
float wf_pre(float v)
{
    return v > 0.0 && !isinf(v) ? v : 1.0;
}
float wf_k(float film_k, float ie, float pre)
{
    if (film_k > 0.0)
        return film_k / pre; // fix 1: the picture is stored 1 / pre times lower this frame, so k is that much higher
    const float ka = ie > 0.0 && !isinf(ie) ? ie / pre * (0.18 / 0.075) : 0.0;
    return film_k < 0.0 ? min(ka, -film_k) : ka;
}
