// The sky's exposure, shared by the sky and the land's distance haze.
// Keeps the colour: scales by the brightest channel instead of each channel
// on its own, which would drive mixed light to white.

const float exposure = 6.5;

vec3 ToneMap(vec3 c)
{
    float peak = max(max(c.r, c.g), c.b) + 1e-6;
    return c / peak * (1.0 - exp(-peak * exposure * 0.75));
}
