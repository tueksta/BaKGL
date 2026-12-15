#pragma once

// Physically based atmosphere tables (see shaders/atmosphere.glsl): the
// transmittance and multiple scattering tables, redone when the air
// changes (another world), and the sky view table, redone every frame.

#include "graphics/glResources.hpp"
#include "graphics/shaderProgram.hpp"

#include <glm/glm.hpp>

#include <optional>

namespace Graphics {

// A world's air, in physical units (per km, km)
struct AtmosphereParams
{
    glm::vec3 mRayleighScattering{5.802e-3f, 13.558e-3f, 33.1e-3f};
    float mRayleighHeight{8.0f};
    glm::vec3 mMieScattering{3.996e-3f};
    glm::vec3 mMieExtinction{4.44e-3f};
    float mMieHeight{1.2f};
    float mMieG{0.8f};
    glm::vec3 mOzoneAbsorption{0.650e-3f, 1.881e-3f, 0.085e-3f};
    glm::vec3 mGroundAlbedo{0.3f};

    bool operator==(const AtmosphereParams&) const = default;
};

// The air uniforms of a program that includes atmosphere.glsl
struct AirUniforms
{
    GLuint mRayleighScattering, mRayleighHeight, mMieScattering, mMieExtinction;
    GLuint mMieHeight, mMieG, mOzoneAbsorption;

    static AirUniforms For(const ShaderProgramHandle& program);
    // The program is in use
    void Set(const AtmosphereParams& params) const;
};

class Atmosphere
{
public:
    // Table sizes and the texture units the sky reads them from
    static constexpr int sTransmittanceWidth = 256;
    static constexpr int sTransmittanceHeight = 64;
    static constexpr int sMultiScatterSize = 32;
    static constexpr int sSkyViewWidth = 192;
    static constexpr int sSkyViewHeight = 108;
    static constexpr GLuint sTransmittanceUnit = 6;
    static constexpr GLuint sSkyViewUnit = 7;

    // The camera's height above the ground for the sky view, km (BaK's
    // land is close to sea level)
    static constexpr float sCameraHeight = 0.2f;

    Atmosphere();

    // Redoes the tables that depend on the air if it changed, and the sky
    // view for this sun (towards the sun, y up). Leaves the framebuffer and
    // viewport as they were.
    void Update(const AtmosphereParams& params, glm::vec3 sunDirection);

    GLuint GetTransmittance() const { return mTransmittance.Get(); }
    GLuint GetSkyView() const { return mSkyView.Get(); }

private:
    ShaderProgramHandle mTransmittanceShader;
    ShaderProgramHandle mMultiScatterShader;
    ShaderProgramHandle mSkyViewShader;
    GLVertexArray mVao;
    GLTexture mTransmittance;
    GLTexture mMultiScatter;
    GLTexture mSkyView;
    GLFramebuffer mTransmittanceFbo;
    GLFramebuffer mMultiScatterFbo;
    GLFramebuffer mSkyViewFbo;
    std::optional<AtmosphereParams> mParams;
};

}
