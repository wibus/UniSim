#include "window.h"

#include <vulkan/vulkan.h>

#include <GLFW/glfw3.h>

#include <PilsCore/Gpu/Surface.h>
#include <PilsCore/Gpu/Command.h>
#include <PilsCore/Gpu/Context.h>

#include <PilsCore/Utils/Assert.h>
#include <PilsCore/Utils/Logger.h>

#include "../system/input.h"


namespace unisim
{


// REGISTRY //

WindowRegistry& WindowRegistry::getInstance()
{
    static WindowRegistry g_Instance;

    return g_Instance;
}

void WindowRegistry::registerWindow(Window* window, uint64_t handle)
{
    _windows.insert(std::make_pair(handle, window));
}

void WindowRegistry::unregisterWindow(uint64_t handle)
{
    _windows.erase(handle);
}

Window* WindowRegistry::getWindow(uint64_t handle)
{
    auto it = _windows.find(handle);
    if (it != _windows.end())
        return it->second;

    return nullptr;
}


// EVENT LISTENER //

WindowEventListener::WindowEventListener()
{
}

WindowEventListener::~WindowEventListener()
{
}

void WindowEventListener::onWindowResizeBefore(const Window& window, int width, int height)
{

}

void WindowEventListener::onWindowResizeAfter(const Window& window, int width, int height)
{

}

void WindowEventListener::onWindowKeyboard(const Window& window, const KeyboardEvent& event)
{

}

void WindowEventListener::onWindowMouseMove(const Window& window, const MouseMoveEvent& event)
{

}

void WindowEventListener::onWindowMouseButton(const Window& window, const MouseButtonEvent& event)
{

}

void WindowEventListener::onWindowMouseScroll(const Window& window, const MouseScrollEvent& event)
{

}


void glfWHandleResize(GLFWwindow* window, int width, int height)
{
    uint64_t handle = reinterpret_cast<uint64_t>(window);
    if (Window* window = WindowRegistry::getInstance().getWindow(handle))
    {
        window->onResize(width, height);
    }
}

void glfWHandleKeyboard(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    uint64_t handle = reinterpret_cast<uint64_t>(window);
    if (Window* window = WindowRegistry::getInstance().getWindow(handle))
    {
        KeyboardEvent event = {key, scancode, action, mods};
        window->onKeyboard(event);
    }
}

void glfWHandleMouseMove(GLFWwindow* window, double xpos, double ypos)
{
    uint64_t handle = reinterpret_cast<uint64_t>(window);
    if (Window* window = WindowRegistry::getInstance().getWindow(handle))
    {
        MouseMoveEvent event = {xpos, ypos};
        window->onMouseMove(event);
    }
}

void glfWHandleMouseButton(GLFWwindow* window, int button, int action, int mods)
{
    uint64_t handle = reinterpret_cast<uint64_t>(window);
    if (Window* window = WindowRegistry::getInstance().getWindow(handle))
    {
        MouseButtonEvent event = {button, action, mods};
        window->onMouseButton(event);
    }
}

void glfWHandleScroll(GLFWwindow* window, double xoffset, double yoffset)
{
    uint64_t handle = reinterpret_cast<uint64_t>(window);
    if (Window* window = WindowRegistry::getInstance().getWindow(handle))
    {
        MouseScrollEvent event = {xoffset, yoffset};
        window->onMouseScroll(event);
    }
}


// WINDOW //

Window::Window(GpuDevice& gpuDevice) :
    Window(gpuDevice, 1280, 720)
{
}

Window::Window(GpuDevice& gpuDevice, int requestedWidth, int requestedHeight) :
    _gpuDevice(gpuDevice),
    _glfwWindow(nullptr),
    _width(-1),
    _height(-1)
{
    if (!InitGlfw())
    {
        glfwTerminate();
        return;
    }

    int monitorCount;
    GLFWmonitor** monitors = glfwGetMonitors(&monitorCount);

    int monitorScore = -1;
    const int SMALL_MONITOR_SCORE = 1;
    const int LARGE_MONITOR_SCORE = 0;

    int viewportW = requestedWidth;
    int viewportH = requestedHeight;
    int viewportX = 0, viewportY = 0;
    GLFWmonitor* chosenMonitor = nullptr;

    for(int i = 0; i < monitorCount; ++i)
    {
        int xpos, ypos, width, height;
        glfwGetMonitorWorkarea(monitors[i], &xpos, &ypos, &width, &height);

        if(width < requestedWidth || height < requestedHeight)
        {
            if(monitorScore < SMALL_MONITOR_SCORE)
            {
                chosenMonitor = monitors[i];
                monitorScore = SMALL_MONITOR_SCORE;

                viewportW = width;
                viewportH = height;
                viewportX = xpos;
                viewportY = ypos;
            }
        }
        else
        {
            if(monitorScore < LARGE_MONITOR_SCORE)
            {
                chosenMonitor = monitors[i];
                monitorScore = LARGE_MONITOR_SCORE;

                viewportW = requestedWidth;
                viewportH = requestedHeight;
                viewportX = xpos + (width - viewportW) / 2;
                viewportY = ypos + (height - viewportH) / 2;
            }
        }
    }

    if(!chosenMonitor)
    {
        glfwTerminate();
        return;
    }

    glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_TRUE);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_ANY_PROFILE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 4);

    _width = viewportW;
    _height = viewportH;
    _glfwWindow = glfwCreateWindow(_width, _height, "Universe", NULL, NULL);

    if (!_glfwWindow)
    {
        glfwTerminate();
        return;
    }

    if(!CreateGlfwSurface())
    {
        glfwDestroyWindow(_glfwWindow);
        _glfwWindow = nullptr;
        glfwTerminate();
        return;
    }

    WindowRegistry::getInstance().registerWindow(this, handle());

    glfwSetWindowPos(_glfwWindow, viewportX, viewportY);

    glewExperimental = GL_TRUE;
    glewInit();

    glfwSetFramebufferSizeCallback(_glfwWindow, glfWHandleResize);
    glfwSetKeyCallback(_glfwWindow, glfWHandleKeyboard);
    glfwSetCursorPosCallback(_glfwWindow, glfWHandleMouseMove);
    glfwSetMouseButtonCallback(_glfwWindow, glfWHandleMouseButton);
    glfwSetScrollCallback(_glfwWindow, glfWHandleScroll);
}

Window::~Window()
{
    if (_surface)
    {
        // Destroy swapchain before surface
        _swapchain.reset();
        // Destroy surface before window
        _surface.reset();
    }

    if (_glfwWindow != nullptr)
    {
        WindowRegistry::getInstance().unregisterWindow(reinterpret_cast<uint64_t>(_glfwWindow));
        glfwDestroyWindow(_glfwWindow);
        glfwTerminate();
    }

    PILS_ASSERT(_eventListeners.empty(), "Window is being destroyed with active listeners");
}

uint32_t Window::frameInFlightCount() const
{
    return _swapchain->frameInFlightCount();
}

bool Window::isValid() const
{
    return _glfwWindow != nullptr;
}

uint64_t Window::handle() const
{
    return reinterpret_cast<uint64_t>(_glfwWindow);
}

uint32_t Window::imageIndex() const
{
    return _swapchain->imageIndex();
}

void Window::registerEventListener(WindowEventListener* listener)
{
    if (listener != nullptr)
        _eventListeners.insert(listener);
}

void Window::unregisterEventListener(WindowEventListener* listener)
{
    if (listener != nullptr)
        _eventListeners.erase(listener);
}

void Window::onResize(int width, int height)
{
    if (width == 0 || height == 0)
    {
        glfwGetFramebufferSize(_glfwWindow, &width, &height);
        glfwWaitEvents();
    }

    vkDeviceWaitIdle(_gpuDevice.context().device().vkDevice());

    for(auto listener : _eventListeners)
        listener->onWindowResizeBefore(*this, width, height);

    _width = width;
    _height = height;

    _swapchain->createSwapchain(_width, _height);

    for(auto listener : _eventListeners)
        listener->onWindowResizeAfter(*this, width, height);
}

void Window::onKeyboard(const KeyboardEvent& event)
{
    for(auto listener : _eventListeners)
        listener->onWindowKeyboard(*this, event);
}

void Window::onMouseMove(const MouseMoveEvent& event)
{
    for(auto listener : _eventListeners)
        listener->onWindowMouseMove(*this, event);
}

void Window::onMouseButton(const MouseButtonEvent& event)
{
    for(auto listener : _eventListeners)
        listener->onWindowMouseButton(*this, event);
}

void Window::onMouseScroll(const MouseScrollEvent& event)
{
    for(auto listener : _eventListeners)
        listener->onWindowMouseScroll(*this, event);
}

bool Window::shouldClose()
{
    PILS_ASSERT(_glfwWindow != nullptr, "GLFW window pointer is null");
    return glfwWindowShouldClose(_glfwWindow);
}

void Window::pollEvents()
{
    glfwPollEvents();
}

bool Window::syncFrame()
{
    const pils::gpu::Device& device = _gpuDevice.context().device();

    device.waitForFence(*_frameFences[_swapchain->frameIndex()]);

    return true;
}

bool Window::newFrame()
{
    const pils::gpu::Device& device = _gpuDevice.context().device();

    // Warning: changes _swapchain->frameIndex()
    bool acquired = _swapchain->acquireImage();

    if (_swapchain->needsResize())
    {
        int width = 0;
        int height = 0;

        glfwGetFramebufferSize(_glfwWindow, &width, &height);
        onResize(width, height);

        acquired = _swapchain->acquireImage();
        PILS_ASSERT(acquired, "Swapchain resized by still cannot acquire image");
        PILS_ASSERT(!_swapchain->needsResize(), "Swapchain still needs to be reized after a resize");
    }

    if(acquired && !_swapchain->needsResize())
    {
        device.resetFence(*_frameFences[_swapchain->frameIndex()]);
        _gpuDevice.setFrameFence(_frameFences[_swapchain->frameIndex()]);
        _gpuDevice.setCommandList(_frameCommandLists[_swapchain->frameIndex()]);

        _gpuDevice.begin();
    }
    else
    {
        return false;
    }

    return true;
}

bool Window::present()
{
    _gpuDevice.end();

    _gpuDevice.setCommandList({});
    _gpuDevice.setFrameFence({});

    if(_frameCommandLists[_swapchain->frameIndex()])
    {
        _gpuDevice.context().device().submit(
            *_frameCommandLists[_swapchain->frameIndex()],
            {&_swapchain->imageAvailableSemaphore(_swapchain->frameIndex())},
            {&_swapchain->renderFinishedSemaphore(_swapchain->imageIndex())},
            &*_frameFences[_swapchain->frameIndex()]
        );

        bool presented = _swapchain->presentImage();

        if (!presented)
            return false;
    }

    return true;
}

void Window::close()
{
    vkDeviceWaitIdle(_gpuDevice.context().device().vkDevice());
}

bool Window::InitGlfw()
{
    if(GLFW_FALSE == glfwVulkanSupported())
        return false;

    // This tells GLFW to not create an OpenGL context with the window
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

    return true;
}

bool Window::CreateGlfwSurface()
{
    int width, height;
    glfwGetFramebufferSize(_glfwWindow, &width, &height);

    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkResult ret = glfwCreateWindowSurface(_gpuDevice.context().instance().vkInstance() , _glfwWindow, nullptr, &surface);

    if( VK_SUCCESS != ret )
        return false;

    _surface.reset(new pils::gpu::Surface(_gpuDevice.context().instance(), surface));
    _swapchain.reset(new pils::gpu::Swapchain(_gpuDevice.context().device(), *_surface, width, height, _gpuDevice.frameInFlightCount()));

    for(uint32_t i = 0; i < _swapchain->frameInFlightCount(); ++i)
    {
        _frameFences.emplace_back(new pils::gpu::Fence(_gpuDevice.context().device(), true));
        _frameCommandLists.emplace_back(new pils::gpu::CommandList(_gpuDevice.context().device()));
    }

    return true;
}

}
