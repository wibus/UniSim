#ifndef PROGRAMINTERFACE_H
#define PROGRAMINTERFACE_H

#include <map>
#include <set>
#include <memory>
#include <vector>
#include <string>

#include "shader.h"


namespace pils
{
namespace gpu
{
class DescriptorBinding;
class DescriptorSetLayout;
class PipelineLayout;
class DescriptorSet;
class Fence;
class Image;
class Buffer;
class Mapping;
}
}


namespace unisim
{

class GpuDevice;

class GpuConstantResource;
class GpuStorageResource;
class GpuTextureResource;
class GpuImageResource;

class GpuBindlessTextureResourceHandle;
class GpuConstantResourceHandle;
class GpuStorageResourceHandle;
class GpuTextureResourceHandle;
class GpuImageResourceHandle;
class GpuBindlessTexture;

struct ProgramBinding
{
    std::string name;
    std::shared_ptr<pils::gpu::DescriptorBinding> binding;
};

class ProgramInterfaceTemplate
{
    ProgramInterfaceTemplate(const ProgramInterfaceTemplate& ) = delete;

public:
    ProgramInterfaceTemplate(ProgramType programType);
    ProgramInterfaceTemplate(ProgramType programType, const ProgramInterfaceTemplate& parent);

    ProgramType programType() const { return _programType; }

    void declareBindless(uint32_t bindingIndex, const std::string& name, uint32_t descriptorCount = 1);
    void declareConstant(uint32_t bindingIndex, const std::string& name, uint32_t descriptorCount = 1);
    void declareStorage(uint32_t bindingIndex, const std::string& name, uint32_t descriptorCount = 1);
    void declareTexture(uint32_t bindingIndex, const std::string& name, uint32_t descriptorCount = 1);
    void declareImage(uint32_t bindingIndex, const std::string& name, uint32_t descriptorCount = 1);

    const std::vector<ProgramBinding>& bindless() const { return  _bindless;}
    const std::vector<ProgramBinding>& constants() const { return  _constants;}
    const std::vector<ProgramBinding>& storages() const { return  _storages;}
    const std::vector<ProgramBinding>& textures() const { return  _textures;}
    const std::vector<ProgramBinding>& images() const { return  _images;}

    uint32_t setIndex() const { return _setIndex; }
    std::shared_ptr<pils::gpu::DescriptorSetLayout> computeSetLayout(const GpuDevice& gpuDevice) const;
    std::shared_ptr<pils::gpu::PipelineLayout> computePipelineLayout(const GpuDevice& gpuDevice) const;

private:
    ProgramType _programType;
    std::vector<ProgramBinding> _bindless;
    std::vector<ProgramBinding> _constants;
    std::vector<ProgramBinding> _storages;
    std::vector<ProgramBinding> _textures;
    std::vector<ProgramBinding> _images;

    uint32_t _setIndex;
    pils::gpu::ShaderStage _shaderStages;

    const ProgramInterfaceTemplate* _parent;

    mutable bool _isSetLayoutDirty;
    mutable std::shared_ptr<pils::gpu::DescriptorSetLayout> _cachedSetLayout;
};


class ProgramInterface
{
public:
    ProgramInterface(const GpuDevice& gpuDevice, const ProgramInterfaceTemplate& piTemplate);
    ~ProgramInterface();

    void setBindless(const std::string& name, const GpuBindlessTexture& resource, uint32_t arrayIndex = 0);
    void setConstant(const std::string& name, const GpuConstantResource& resource, uint32_t arrayIndex = 0);
    void setStorage(const std::string& name, const GpuStorageResource& resource, uint32_t arrayIndex = 0);
    void setTexture(const std::string& name, const GpuTextureResource& resource, uint32_t arrayIndex = 0);
    void setTexture(const std::string& name, const GpuImageResource& resource, uint32_t arrayIndex = 0);
    void setImage(const std::string& name, const GpuImageResource& resource, uint32_t arrayIndex = 0);
    bool compileAndSet(GpuDevice& gpuDevice, const Program& program);

private:
    ProgramType _programType;

    template<typename T>
    struct BindingData
    {
        ProgramBinding binding;
        std::vector<T> descriptors;
    };

    std::map<std::string, BindingData<GpuBindlessTextureResourceHandle>> _bindlessData;
    std::map<std::string, BindingData<GpuConstantResourceHandle>> _constantData;
    std::map<std::string, BindingData<GpuStorageResourceHandle>> _storageData;
    std::map<std::string, BindingData<GpuTextureResourceHandle>> _textureData;
    std::map<std::string, BindingData<GpuImageResourceHandle>> _imageData;

    bool _isCompute;
    uint32_t _setIndex;
    uint32_t _nextBinding;
    std::shared_ptr<pils::gpu::DescriptorSetLayout> _layout;

    void recycleDescriptorSet(GpuDevice& gpuDevice);

    std::map<std::string, std::set<uint32_t>> _dirtyBindlessDescriptors;

    bool _isDescriptorSetDirty;
    std::shared_ptr<pils::gpu::DescriptorSet> _cachedDescriptorSet;
    std::vector<std::shared_ptr<pils::gpu::DescriptorSet>> _recycledDesciptorSets;
    std::shared_ptr<bool> _isAlive;
};

typedef std::shared_ptr<ProgramInterface> GpuProgramInterfacePtr;

}

#endif // PROGRAMINTERFACE_H
