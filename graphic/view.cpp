#include "view.h"

#include <PilsCore/Utils/Assert.h>

#include <PilsCore/Gpu/Context.h>
#include <PilsCore/Gpu/Pass.h>
#include <PilsCore/Gpu/Surface.h>

#include "window.h"


namespace unisim
{

ViewEventListener::ViewEventListener()
{
}

ViewEventListener::~ViewEventListener()
{
}

void ViewEventListener::onViewportChanged(const View& view, const Viewport& viewport)
{

}


View::View(Window& window) :
    _window(window),
    _viewport{window.width(), window.height()}
{
    _window.registerEventListener(this);
    resizeViewport();
}

View::~View()
{
    _window.unregisterEventListener(this);
    PILS_ASSERT(_eventListeners.empty(), "View is being destroyed with active listeners");

    _frameBuffers.clear();
    _renderPass.reset();
}

void View::onWindowResizeBefore(const Window& window, int width, int height)
{
    _frameBuffers.clear();
    _renderPass.reset();
}

void View::onWindowResizeAfter(const Window& window, int width, int height)
{
    _viewport.width = width;
    _viewport.height = height;

    resizeViewport();

    for(auto listener : _eventListeners)
        listener->onViewportChanged(*this, _viewport);
}

void View::registerEventListener(ViewEventListener* listener)
{
    if (listener != nullptr)
        _eventListeners.insert(listener);
}

void View::unregisterEventListener(ViewEventListener* listener)
{
    if (listener != nullptr)
        _eventListeners.erase(listener);
}

void View::resizeViewport()
{
    const pils::gpu::Device& device = _window.gpuDevice().context().device();
    const pils::gpu::Swapchain& swapchain = _window.swapchain();

    if (swapchain.imageCount() == 0)
    {
        PILS_FATAL("Swapchain contains no image. Cannot create the main render pass and frame buffers.");
        return;
    }

    std::vector<pils::gpu::Attachment> renderPassAttachements;
    renderPassAttachements.emplace_back(swapchain.image(0), swapchain.imageView(0));
    _renderPass.reset(new pils::gpu::RenderPass(device, renderPassAttachements));

    for (pils::pilsU32 i = 0; i < swapchain.imageCount(); ++i)
    {
        std::vector<pils::gpu::Attachment> frameBufferAttachements;
        frameBufferAttachements.emplace_back(swapchain.image(i), swapchain.imageView(i));
        _frameBuffers.emplace_back(new pils::gpu::FrameBuffer(device, *_renderPass, frameBufferAttachements));
    }
}

const pils::gpu::FrameBuffer& View::currentFrameBuffer() const
{
    PILS_ASSERT(_window.imageIndex() >= 0, "Swapchain image index is undefined");
    PILS_ASSERT(_window.imageIndex() < _frameBuffers.size(), "No framebuffer defined for this image index");
    return *_frameBuffers[_window.imageIndex()];
}

const pils::gpu::FrameBuffer& View::frameBufferPrototype() const
{
    PILS_ASSERT(!_frameBuffers.empty(), "Frame buffers have not been define yet");
    return *_frameBuffers[0];
}

}
