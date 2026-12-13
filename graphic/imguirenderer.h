#ifndef IMGUIRENDERER_H
#define IMGUIRENDERER_H

#include <memory>

#include <PilsCore/types.h>

#include <vulkan/vulkan.h>

namespace pils
{
namespace gpu
{
class Device;
}
}


namespace unisim
{

class Window;
class View;
class GpuDevice;


class ImGuiNativeData
{
public:
    explicit ImGuiNativeData(const pils::gpu::Device& device);
    ~ImGuiNativeData();

    VkDescriptorPool descriptorPool() const { return _descriptorPool; }

private:
    const pils::gpu::Device& _device;
    VkDescriptorPool _descriptorPool;
};


class ImGuiRenderer
{
public:
    ImGuiRenderer(GpuDevice& gpuDevice, const View& view);
    ~ImGuiRenderer();

    void ImGuiNewFrame() const;

    void render(GpuDevice& gpuDevice) const;

private:
    const View& _view;

    std::unique_ptr<class ImGuiNativeData> _imguiNativeData;
};

}

#endif // IMGUIRENDERER_H
