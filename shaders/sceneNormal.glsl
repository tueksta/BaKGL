// The scene's second image: each pixel's smooth surface direction in camera
// space, for the ambient occlusion (see ambientOcclusion.frag.glsl), which
// otherwise works it out from the depth image (each triangle's own
// direction, so every fold of the land showed as a line). Every shader that
// draws into the scene writes it, once at the start of main: blending then
// replaces what is behind (alpha 1).
layout(location = 1) out vec4 sceneNormal;

void WriteSceneNormal(vec3 normalCameraspace)
{
    sceneNormal = vec4(normalize(normalCameraspace) * 0.5 + 0.5, 1.0);
}

// None known (the ambient occlusion works it out from the depth)
void WriteNoSceneNormal()
{
    sceneNormal = vec4(0.5, 0.5, 0.5, 1.0);
}
