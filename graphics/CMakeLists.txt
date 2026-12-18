enable_testing()

add_library(graphics
    IGuiElement.hpp IGuiElement.cpp
    cube.hpp cube.cpp
    framebuffer.hpp framebuffer.cpp
    glfw.hpp glfw.cpp
    glResources.hpp
    glm.hpp
    guiRenderer.hpp guiRenderer.cpp
    guiTypes.hpp guiTypes.cpp
    inputHandler.hpp inputHandler.cpp
    line.hpp line.cpp
    meshObject.hpp meshObject.cpp
    terrainDetail.hpp terrainDetail.cpp
    waterNoise.hpp waterNoise.cpp
    model3d.hpp model3d.cpp
    modelOverrides.hpp modelOverrides.cpp
    opengl.hpp opengl.cpp
    postProcess.hpp postProcess.cpp
    quad.hpp quad.cpp
    renderData.hpp renderData.cpp
    shaderProgram.hpp shaderProgram.cpp
    atmosphere.hpp atmosphere.cpp
    skyRenderer.hpp skyRenderer.cpp
    sphere.hpp sphere.cpp
    sprites.hpp sprites.cpp
    spriteQuad.hpp spriteQuad.cpp
    texture.hpp texture.cpp
    types.hpp
)

target_link_libraries(
    graphics
    com
    shaders
    ${LINK_3D_LIBRARIES})
