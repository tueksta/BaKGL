// Physically based atmosphere, after S. Hillaire, "A Scalable and
// Production Ready Sky and Atmosphere Rendering Technique" (EGSR 2020).
//
// The air is a shell around a planet (lengths in km, Earth sized). It
// scatters light (Rayleigh: the blue; Mie: haze and dust, the glow around
// the sun) and absorbs some (ozone: keeps the sky blue at dusk, Mie dust).
// Expensive parts go into small tables, drawn with fragment shaders:
//  - transmittance (atmosphereTransmittance.frag.glsl): how much sunlight
//    gets through the air, by height and sun angle
//  - multiple scattering (atmosphereMultiScatter.frag.glsl): light scattered
//    more than once, by height and sun angle
//  - sky view (atmosphereSkyView.frag.glsl): the sky's colour around the
//    camera, every frame
// Each world has its own air (app/celestial.hpp).

uniform vec3 rayleighScattering;    // per km at the ground
uniform float rayleighHeight;       // km over which the density falls to 1/e
uniform vec3 mieScattering;
uniform vec3 mieExtinction;         // scattering + absorption
uniform float mieHeight;
uniform float mieG;                 // forward scattering of the haze, 0 to 1
uniform vec3 ozoneAbsorption;       // per km at the ozone layer's peak

const float sPlanetRadius = 6360.0;
const float sAtmosphereRadius = 6460.0;
const float sPi = 3.14159265;

struct Medium
{
    vec3 rayleigh;      // scattering
    vec3 mie;           // scattering
    vec3 extinction;    // all losses
};

Medium MediumAt(float height)
{
    float r = exp(-max(height, 0.0) / rayleighHeight);
    float m = exp(-max(height, 0.0) / mieHeight);
    // Ozone: a layer around 25 km, 30 km thick
    float o = max(0.0, 1.0 - abs(height - 25.0) / 15.0);
    Medium medium;
    medium.rayleigh = rayleighScattering * r;
    medium.mie = mieScattering * m;
    medium.extinction = rayleighScattering * r + mieExtinction * m + ozoneAbsorption * o;
    return medium;
}

float RayleighPhase(float cosTheta)
{
    return 3.0 / (16.0 * sPi) * (1.0 + cosTheta * cosTheta);
}

// Cornette-Shanks: like Henyey-Greenstein, but closer to real haze
float MiePhase(float cosTheta)
{
    float g = mieG;
    float k = 3.0 / (8.0 * sPi) * (1.0 - g * g) / (2.0 + g * g);
    return k * (1.0 + cosTheta * cosTheta) / pow(1.0 + g * g - 2.0 * g * cosTheta, 1.5);
}

// Distance along the ray to a sphere of radius r around the planet's
// centre (the ray starts inside it or above it); -1 if it misses
float RaySphere(vec3 origin, vec3 dir, float r)
{
    float b = dot(origin, dir);
    float c = dot(origin, origin) - r * r;
    float disc = b * b - c;
    if (disc < 0.0) return -1.0;
    float s = sqrt(disc);
    float t0 = -b - s;
    float t1 = -b + s;
    if (t0 >= 0.0) return t0;
    if (t1 >= 0.0) return t1;
    return -1.0;
}

// Transmittance table: x = cosine of the sun's zenith angle, y = height,
// both mapped as in Bruneton's paper (more detail near the horizon and
// the ground)
vec2 TransmittanceUv(float r, float mu)
{
    float H = sqrt(sAtmosphereRadius * sAtmosphereRadius - sPlanetRadius * sPlanetRadius);
    float rho = sqrt(max(r * r - sPlanetRadius * sPlanetRadius, 0.0));
    float discriminant = r * r * (mu * mu - 1.0) + sAtmosphereRadius * sAtmosphereRadius;
    float d = max(0.0, -r * mu + sqrt(max(discriminant, 0.0)));
    float dMin = sAtmosphereRadius - r;
    float dMax = rho + H;
    return vec2((d - dMin) / (dMax - dMin), rho / H);
}

void TransmittanceRMu(vec2 uv, out float r, out float mu)
{
    float H = sqrt(sAtmosphereRadius * sAtmosphereRadius - sPlanetRadius * sPlanetRadius);
    float rho = H * uv.y;
    r = sqrt(rho * rho + sPlanetRadius * sPlanetRadius);
    float dMin = sAtmosphereRadius - r;
    float dMax = rho + H;
    float d = dMin + uv.x * (dMax - dMin);
    mu = d == 0.0 ? 1.0 : (H * H - rho * rho - d * d) / (2.0 * r * d);
    mu = clamp(mu, -1.0, 1.0);
}

vec3 TransmittanceToSun(sampler2D table, float r, float mu)
{
    return texture(table, TransmittanceUv(r, mu)).rgb;
}

// Multiple scattering table: x = cosine of the sun's zenith angle (-1 to
// 1), y = height (0 to the top)
vec3 MultiScatter(sampler2D table, float r, float muSun)
{
    vec2 uv = vec2(muSun * 0.5 + 0.5,
        (r - sPlanetRadius) / (sAtmosphereRadius - sPlanetRadius));
    return texture(table, clamp(uv, vec2(0.0), vec2(1.0))).rgb;
}

// Sky view table, around a camera near the ground: x = azimuth from the
// sun's side (0 towards the sun, 1 away from it), y = elevation, with more
// rows near the horizon (square root mapping on each side of it)
vec2 SkyViewUv(float viewZenithCos, float lightViewCos, float r)
{
    float horizonCos = -sqrt(max(r * r - sPlanetRadius * sPlanetRadius, 0.0)) / r;
    float horizonAngle = acos(horizonCos);
    float zenith = acos(clamp(viewZenithCos, -1.0, 1.0));
    float v;
    if (zenith < horizonAngle)
    {
        float coord = 1.0 - sqrt(max(1.0 - zenith / horizonAngle, 0.0));
        v = coord * 0.5;
    }
    else
    {
        float coord = sqrt(max((zenith - horizonAngle) / (sPi - horizonAngle), 0.0));
        v = coord * 0.5 + 0.5;
    }
    float u = sqrt(clamp(-lightViewCos * 0.5 + 0.5, 0.0, 1.0));
    return vec2(u, v);
}

// The sky's light in a direction (world, y up) from the sky view table, for
// sunlight of strength 1. Below the horizon the land covers the sky; where
// it does not (beyond the drawn land), and for the distance haze, the colour
// just above the horizon continues (right at the horizon is a thin band of
// the brightest glow).
vec3 SkyRadiance(sampler2D skyView, vec3 ray, vec3 sun, float cameraHeight)
{
    float r = sPlanetRadius + cameraHeight;
    vec2 rayFlat = ray.xz;
    vec2 sunFlat = sun.xz;
    float flatLengths = length(rayFlat) * length(sunFlat);
    float lightViewCos = flatLengths > 1e-6 ? dot(rayFlat, sunFlat) / flatLengths : 1.0;
    return texture(skyView, SkyViewUv(max(ray.y, 0.04), lightViewCos, r)).rgb;
}
