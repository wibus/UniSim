#ifdef UNISIM_GRAPHIC_BACKEND_GL

#include "gpuresource.h"

#include "programinterface.h"

#include "../resource/texture.h"


namespace unisim
{

// HANDLES //

GpuBindlessTextureResourceHandle::GpuBindlessTextureResourceHandle() :
    handle(0)
{

}

GpuTextureResourceHandle::GpuTextureResourceHandle() :
    texId(0),
    dimension(-1)
{

}

GpuImageResourceHandle::GpuImageResourceHandle() :
    texId(0),
    internalFormat(-1),
    dimension(-1)
{

}

GpuStorageResourceHandle::GpuStorageResourceHandle() :
    bufferId(0)
{

}

GpuConstantResourceHandle::GpuConstantResourceHandle() :
    bufferId(0)
{

}

GpuGeometryResourceHandle::GpuGeometryResourceHandle() :
    vao(0),
    vbo(0)
{

}


// TEXTURE //

GpuTextureResource::GpuTextureResource(GpuResourceManager& manager, ResourceId id, Definition def) :
    GpuResource(manager, id, ResourceState::ReadOnly)
{
    _handle.reset(new GpuTextureResourceHandle());
    _handle->dimension = GL_TEXTURE_2D;
    PILS_ASSERT(def.texture.depth == 1, "3D textures not implemented");

    glGenTextures(1, &_handle->texId);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(  _handle->dimension, _handle->texId);
    glTexParameteri(_handle->dimension, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(_handle->dimension, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(_handle->dimension, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(_handle->dimension, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    GLint internalFormat = 0;
    GLenum type = 0;
    switch(def.texture.format)
    {
    case TextureFormat::R8G8B8A8_UNORM :
        internalFormat = def.texture.numComponents == 3 ? GL_RGB8 : GL_RGBA8;
        type = GL_UNSIGNED_BYTE;
        break;
    case TextureFormat::R32G32B32A32_FLOAT:
        internalFormat = GL_RGBA32F;
        type = GL_FLOAT;
        break;
    }

    GLenum format = def.texture.numComponents == 3 ? GL_RGB : GL_RGBA;

    glTexImage2D(
        _handle->dimension,
        0, // mip level
        internalFormat,
        def.texture.width,
        def.texture.height,
        0, // border
        format,
        type,
        &def.texture.data.front());

    // For ImGui
    Texture& texNoConst = const_cast<Texture&>(def.texture);
    texNoConst.handle = _handle->texId;

    glBindTexture(_handle->dimension, 0);
}

GpuTextureResource::GpuTextureResource(GpuResourceManager& manager, GpuTextureResourceHandle&& handle) :
    GpuResource(manager, Invalid_ResourceId, ResourceState::ReadOnly),
    _handle(new GpuTextureResourceHandle(std::move(handle)))
{
}

GpuTextureResource::~GpuTextureResource()
{
    glDeleteTextures(1, &_handle->texId);
}


// IMAGE //
GpuImageResource::GpuImageResource(GpuResourceManager& manager, ResourceId id, Definition def) :
    GpuResource(manager, id, ResourceState::ReadWrite)
{
    _imageHandle.reset(new GpuImageResourceHandle());

    switch(def.format)
    {
    case TextureFormat::R8G8B8A8_UNORM:
        _imageHandle->internalFormat = GL_RGBA8;
        break;
    case TextureFormat::R32G32B32A32_FLOAT:
        _imageHandle->internalFormat = GL_RGBA32F;
        break;
    default:
        PILS_FATAL("Texture format not supported");
        _imageHandle->internalFormat = GL_RGBA8;
    }

    _imageHandle->dimension = def.depth > 1 ? GL_TEXTURE_3D : GL_TEXTURE_2D;

    glGenTextures(1, &_imageHandle->texId);
    glBindTexture(_imageHandle->dimension, _imageHandle->texId);

    glTexParameteri(_imageHandle->dimension, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(_imageHandle->dimension, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(_imageHandle->dimension, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(_imageHandle->dimension, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if (_imageHandle->dimension == GL_TEXTURE_3D)
        glTexParameteri(_imageHandle->dimension, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);

    if (_imageHandle->dimension == GL_TEXTURE_2D)
        glTexStorage2D(_imageHandle->dimension, 1, _imageHandle->internalFormat, def.width, def.height);
    else if (_imageHandle->dimension == GL_TEXTURE_3D)
        glTexStorage3D(_imageHandle->dimension, 1, _imageHandle->internalFormat, def.width, def.height, def.depth);
    else
        PILS_FATAL("Unexpected texture dimension");

    glBindTexture(_imageHandle->dimension, 0);

    _textureHandle.reset(new GpuTextureResourceHandle());
    _textureHandle->texId = _imageHandle->texId;
    _textureHandle->dimension = _imageHandle->dimension;
}

GpuImageResource::~GpuImageResource()
{
    glDeleteTextures(1, &_imageHandle->texId);
}

void GpuImageResource::update(const Definition& def)
{
    switch(def.format)
    {
    case TextureFormat::R8G8B8A8_UNORM:
        _imageHandle->internalFormat = GL_RGBA8;
        break;
    case TextureFormat::R32G32B32A32_FLOAT:
        _imageHandle->internalFormat = GL_RGBA32F;
        break;
    default:
        PILS_FATAL("Texture format not supported");
        _imageHandle->internalFormat = GL_RGBA8;
    }

    glBindTexture(_imageHandle->dimension, _imageHandle->texId);

    if (_imageHandle->dimension == GL_TEXTURE_2D)
        glTexStorage2D(_imageHandle->dimension, 1, _imageHandle->internalFormat, def.width, def.height);
    else if (_imageHandle->dimension == GL_TEXTURE_3D)
        glTexStorage3D(_imageHandle->dimension, 1, _imageHandle->internalFormat, def.width, def.height, def.depth);
    else
        PILS_FATAL("Unexpected texture dimension");

    glBindTexture(_imageHandle->dimension, 0);

    _textureHandle.reset(new GpuTextureResourceHandle());
    _textureHandle->texId = _imageHandle->texId;
    _textureHandle->dimension = _imageHandle->dimension;
}


// STORAGE //
GpuStorageResource::GpuStorageResource(GpuResourceManager& manager, ResourceId id, Definition def) :
    GpuResource(manager, id, ResourceState::ReadWrite)
{
    _handle.reset(new GpuStorageResourceHandle());

    glGenBuffers(1, &_handle->bufferId);
    update(def);
}

GpuStorageResource::~GpuStorageResource()
{
    glDeleteBuffers(1, &_handle->bufferId);
}

void GpuStorageResource::update(const Definition& def)
{
    GLsizei dataSize = def.elemSize * def.elemCount;
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, _handle->bufferId);
    glBufferData(GL_SHADER_STORAGE_BUFFER, dataSize, def.data, GL_STATIC_DRAW);
}


// CONSTANT //
GpuConstantResource::GpuConstantResource(GpuResourceManager& manager, ResourceId id, Definition def) :
    GpuResource(manager, id, ResourceState::ReadOnly)
{
    _handle.reset(new GpuConstantResourceHandle());

    glGenBuffers(1, &_handle->bufferId);
    update(def);
}

GpuConstantResource::~GpuConstantResource()
{
    glDeleteBuffers(1, &_handle->bufferId);
}

void GpuConstantResource::update(const Definition& def)
{
    glBindBuffer(GL_UNIFORM_BUFFER, _handle->bufferId);
    glBufferData(GL_UNIFORM_BUFFER, def.size, def.data, GL_STREAM_DRAW);
}


// VERTEX ARRAY //
GpuGeometryResource::GpuGeometryResource(GpuResourceManager& manager, ResourceId id, Definition def) :
    GpuResource(manager, id, ResourceState::ReadOnly)
{
    _handle.reset(new GpuGeometryResourceHandle());

    glGenBuffers(1, &_handle->vbo);
    glBindBuffer(GL_ARRAY_BUFFER, _handle->vbo);
    glBufferData(GL_ARRAY_BUFFER, def.vertices.size() * sizeof(decltype(def.vertices[0])), &def.vertices[0], GL_STATIC_DRAW);

    glGenVertexArrays(1, &_handle->vao);
    glBindVertexArray(_handle->vao);
    glEnableVertexAttribArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, _handle->vbo);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, NULL);
}

GpuGeometryResource::~GpuGeometryResource()
{
    glDeleteBuffers(1, &_handle->vao);
    glDeleteBuffers(1, &_handle->vbo);
}


// BINDLESS //
GpuBindlessTexture::GpuBindlessTexture()
{
    _handle.reset(new GpuBindlessTextureResourceHandle());
}

GpuBindlessTexture::GpuBindlessTexture(
        const GpuTextureResource& textureResource,
        const Texture& texture)
{
    GLenum format = GL_RGBA8;
    switch(texture.format)
    {
    case TextureFormat::R8G8B8A8_UNORM:
        format = texture.numComponents == 3 ? GL_RGB8 : GL_RGBA8;
        break;
    case TextureFormat::R32G32B32A32_FLOAT:
        format = texture.numComponents == 3 ? GL_RGB32F : GL_RGBA32F;
        break;
    default:
        PILS_FATAL("Texture format not supported");
    }

    _handle.reset(new GpuBindlessTextureResourceHandle());
    _handle->handle = glGetImageHandleARB(textureResource.roHandle().texId, 0, GL_FALSE, 0, format);
    glMakeImageHandleResidentARB(_handle->handle, GL_READ_ONLY);
}

GpuBindlessTexture::~GpuBindlessTexture()
{
    glMakeImageHandleNonResidentARB(_handle->handle);
}


// MANAGER //

void GpuResourceManager::initializeNative()
{
}

void GpuResourceManager::garbageCollect()
{
}

void GpuResourceManager::commitAllocations()
{
}

void GpuResourceManager::ui() const
{

}

bool GpuResourceManager::compileAndSetPassPi(const Program& program)
{
    bool ok = true;
    ok = ok && _persistentPi->compileAndSet(_gpuDevice, program);
    ok = ok && _framePi->compileAndSet(_gpuDevice, program);
    return ok;
}

}

#endif // UNISIM_GRAPHIC_BACKEND_GL