#include "graphics/atmosphere.hpp"

namespace Graphics {

namespace {

ShaderProgramHandle CompileFullscreen(const char* fragment)
{
    auto shader = ShaderProgram{"fullscreen.vert.glsl", fragment};
    return shader.Compile();
}

GLTexture MakeTable(int width, int height)
{
    return MakeTexture2D(width, height, GL_RGBA16F, GL_RGBA, GL_FLOAT, GL_LINEAR);
}

void BindTexture(GLuint unit, GLuint texture)
{
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, texture);
    glActiveTexture(GL_TEXTURE0);
}

}

Atmosphere::Atmosphere()
:
    mTransmittanceShader{CompileFullscreen("atmosphereTransmittance.frag.glsl")},
    mMultiScatterShader{CompileFullscreen("atmosphereMultiScatter.frag.glsl")},
    mSkyViewShader{CompileFullscreen("atmosphereSkyView.frag.glsl")},
    mVao{GLVertexArray::Create()},
    mTransmittance{MakeTable(sTransmittanceWidth, sTransmittanceHeight)},
    mMultiScatter{MakeTable(sMultiScatterSize, sMultiScatterSize)},
    mSkyView{MakeTable(sSkyViewWidth, sSkyViewHeight)},
    mTransmittanceFbo{MakeColorFramebuffer("Transmittance", mTransmittance.Get())},
    mMultiScatterFbo{MakeColorFramebuffer("Multiple scattering", mMultiScatter.Get())},
    mSkyViewFbo{MakeColorFramebuffer("Sky view", mSkyView.Get())},
    mParams{}
{
}

void Atmosphere::SetAirUniforms(const ShaderProgramHandle& program, const AtmosphereParams& params)
{
    using P = ShaderProgramHandle;
    const auto U = [&](const char* name){ return program.GetUniformLocation(name); };
    P::SetUniform(U("rayleighScattering"), params.mRayleighScattering);
    P::SetUniform(U("rayleighHeight"), Float{params.mRayleighHeight});
    P::SetUniform(U("mieScattering"), params.mMieScattering);
    P::SetUniform(U("mieExtinction"), params.mMieExtinction);
    P::SetUniform(U("mieHeight"), Float{params.mMieHeight});
    P::SetUniform(U("mieG"), Float{params.mMieG});
    P::SetUniform(U("ozoneAbsorption"), params.mOzoneAbsorption);
}

void Atmosphere::Update(const AtmosphereParams& params, glm::vec3 sunDirection)
{
    using P = ShaderProgramHandle;
    const auto restore = ScopedFramebuffer{};
    const auto noDepth = ScopedCapability{GL_DEPTH_TEST, false};
    const auto noBlend = ScopedCapability{GL_BLEND, false};
    glBindVertexArray(mVao.Get());

    // The air changed (or the first frame): the tables that depend on it.
    // Texture units 0 and 1 are free in between (no scene drawn yet).
    if (mParams != params)
    {
        mParams = params;

        mTransmittanceShader.UseProgramGL();
        SetAirUniforms(mTransmittanceShader, params);
        glBindFramebuffer(GL_FRAMEBUFFER, mTransmittanceFbo.Get());
        glViewport(0, 0, sTransmittanceWidth, sTransmittanceHeight);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        mMultiScatterShader.UseProgramGL();
        SetAirUniforms(mMultiScatterShader, params);
        P::SetUniform(mMultiScatterShader.GetUniformLocation("groundAlbedo"), params.mGroundAlbedo);
        P::SetUniform(mMultiScatterShader.GetUniformLocation("transmittance"), 0);
        BindTexture(0, mTransmittance.Get());
        glBindFramebuffer(GL_FRAMEBUFFER, mMultiScatterFbo.Get());
        glViewport(0, 0, sMultiScatterSize, sMultiScatterSize);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        mSkyViewShader.UseProgramGL();
        SetAirUniforms(mSkyViewShader, params);
        P::SetUniform(mSkyViewShader.GetUniformLocation("transmittance"), 0);
        P::SetUniform(mSkyViewShader.GetUniformLocation("multiScatter"), 1);
        P::SetUniform(mSkyViewShader.GetUniformLocation("cameraHeight"), Float{sCameraHeight});
    }

    mSkyViewShader.UseProgramGL();
    P::SetUniform(mSkyViewShader.GetUniformLocation("sunDirection"), glm::normalize(sunDirection));
    BindTexture(0, mTransmittance.Get());
    BindTexture(1, mMultiScatter.Get());
    glBindFramebuffer(GL_FRAMEBUFFER, mSkyViewFbo.Get());
    glViewport(0, 0, sSkyViewWidth, sSkyViewHeight);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    BindTexture(0, 0);
    BindTexture(1, 0);
    glBindVertexArray(0);
}

}
