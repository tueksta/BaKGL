#pragma once

#include "graphics/opengl.hpp"

#include <limits>
#include <unordered_map>

namespace Graphics {
class MeshObjectStorage;
class Texture;

class RenderData
{
public:
    RenderData();

    void LoadData(
        const MeshObjectStorage& objectStore,
        const std::vector<Texture>& textures,
        unsigned maxDimension);

    void Bind(GLuint textureTarget) const;

    // Radius of the object starting at this element offset, measured from
    // its local origin (for culling). Unknown objects get "infinite", so
    // they are never culled.
    float GetObjectRadius(unsigned offset) const
    {
        const auto it = mObjectRadius.find(offset);
        return it != mObjectRadius.end()
            ? it->second
            : std::numeric_limits<float>::infinity();
    }
private:
    std::unordered_map<unsigned, float> mObjectRadius;
    VertexArrayObject mVertexArrayObject;
    GLBuffers mGLBuffers;
    TextureBuffer mTextureBuffer;
};

}
