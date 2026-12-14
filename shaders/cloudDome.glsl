// The dome the clouds sit on: an ellipsoid centred on the zone (radii
// domeRadii: across, up), so the clouds shift as you walk. Used by the sky
// and the cloud shadows, and by the land and sprites to find where the
// sunlight passes the clouds.

uniform vec3 domeCentre;    // world units, at ground level
uniform vec2 domeRadii;     // across, up; 0 = no clouds

// Where a ray from inside the dome meets it; false if there is no dome
bool CloudDomeHit(vec3 origin, vec3 dir, out vec3 hit)
{
    if (domeRadii.x <= 0.0) return false;
    vec3 scale = vec3(domeRadii.x, domeRadii.y, domeRadii.x);
    vec3 o = (origin - domeCentre) / scale;
    vec3 d = dir / scale;
    float a = dot(d, d);
    float b = dot(o, d);
    float c = dot(o, o) - 1.0;
    float disc = b * b - a * c;
    if (disc < 0.0) return false;
    float t = (-b + sqrt(disc)) / a;
    if (t <= 0.0) return false;
    hit = origin + dir * t;
    return true;
}
