#ifndef PROFILER_H
#define PROFILER_H

#include <string>
#include <vector>
#include <cstdint>
#include <memory>


#define UNISIM_PROFILE_ENABLED 1

#if UNISIM_PROFILE_ENABLED

struct ImVec2;
class ImDrawList;

#ifdef UNISIM_GRAPHIC_BACKEND_VK
namespace pils
{
namespace gpu
{
class QueryPool;
}
}
#endif // UNISIM_GRAPHIC_BACKEND_VK

namespace unisim
{

class GpuDevice;

typedef unsigned int ProfileIdCpu;
typedef unsigned int ProfileIdGpu;


struct CpuProfilePoint;
struct GpuProfilePoint;

class Profiler
{
    struct ProfileNode
    {
        unsigned int profileId;
        int parent;
        std::vector<unsigned int> children;
    };

    struct ResolvedPoint
    {
        unsigned int profileId;
        const char* name;
        uint64_t recStartNs;
        uint64_t recStopNs;
        uint64_t recElapsedNs;
        std::vector<unsigned int> children;
    };

    Profiler();
public:
    ~Profiler();

    static Profiler& GetInstance();

    ProfileIdCpu registerCpuPoint(const std::string& name);
    ProfileIdGpu registerGpuPoint(const std::string& name);

    void initialize(const GpuDevice& mainDevice);
    void shutdown();

    void openFrame();
    void closeFrame();
    void resolveFrame();

    void startCpuPoint(ProfileIdCpu id);
    void stopCpuPoint(ProfileIdCpu id);

    void startGpuPoint(const GpuDevice& device, ProfileIdGpu id);
    void stopGpuPoint(const GpuDevice& device, ProfileIdGpu id);

    float getCpuPointNs(ProfileIdCpu id) const;
    float getGpuPointNs(ProfileIdGpu id) const;

    float getCpuSyncNs() const;
    float getGpuSyncNs() const;

    void ui();

private:
    double sumChildrenTime(const std::vector<ResolvedPoint>& tree, int nodeId);
    void renderChildrenText(const std::vector<ResolvedPoint>& tree, int nodeId);
    float renderChildrenRect(const std::vector<ResolvedPoint>& tree, int nodeId, double scale, double bias, const ImVec2& p, ImDrawList* draw_list);
    void renderPointRect(const ResolvedPoint& pt, double scale, double bias, const ImVec2& p, ImDrawList* draw_list);

    const GpuDevice* _mainDevice{nullptr};
    bool _initialized{false};
    unsigned int _frame;

    std::vector<CpuProfilePoint> _cpuPoints;
    std::vector<GpuProfilePoint> _gpuPoints;

    ResolvedPoint _renderedSyncPt;

    unsigned int _currCpuNode;
    std::vector<ProfileNode> _activeCpuTree;
    std::vector<ProfileNode> _completedCpuTree;
    std::vector<ResolvedPoint> _renderedCpuTree;
    unsigned int _currGpuNode;
    std::vector<ProfileNode> _activeGpuTree;
    std::vector<ProfileNode> _completedGpuTree;
    std::vector<ResolvedPoint> _renderedGpuTree;

#ifdef UNISIM_GRAPHIC_BACKEND_VK
    uint32_t _maxQueryCount{0};
    std::vector<std::shared_ptr<pils::gpu::QueryPool>> _queryPools;
#endif // UNISIM_GRAPHIC_BACKEND_VK
};


struct ScoppedCpuPoint
{
    ScoppedCpuPoint(ProfileIdCpu id) : _id(id)
    {
        Profiler::GetInstance().startCpuPoint(_id);
    }

    ~ScoppedCpuPoint()
    {
        Profiler::GetInstance().stopCpuPoint(_id);
    }

private:
    ProfileIdCpu _id;
};


struct ScoppedGpuPoint
{
    ScoppedGpuPoint(const GpuDevice& device, ProfileIdGpu id) : _device(device), _id(id)
    {
        Profiler::GetInstance().startGpuPoint(_device, _id);
    }

    ~ScoppedGpuPoint()
    {
        Profiler::GetInstance().stopGpuPoint(_device, _id);
    }

private:
    const GpuDevice& _device;
    ProfileIdGpu _id;
};

#define Profiler_Initialize(device) Profiler::GetInstance().initialize(device)
#define Profile_Shutdown() Profiler::GetInstance().shutdown()

#define Profiler_OpenFrame() Profiler::GetInstance().openFrame()
#define Profiler_CloseFrame() Profiler::GetInstance().closeFrame()
#define Profiler_ResolveFrame() Profiler::GetInstance().resolveFrame()

#define PID_CPU(name) ProfileIdCpu_##name
#define DefineProfilePoint(name) ProfileIdCpu PID_CPU(name) = Profiler::GetInstance().registerCpuPoint(#name)
#define DeclareProfilePoint(name) extern ProfileIdCpu PID_CPU(name);
#define Profile(name) ScoppedCpuPoint profilePoint_##name(PID_CPU(name))

#define PID_GPU(name) ProfileIdGpu_##name
#define DefineProfilePointGpu(name) ProfileIdGpu PID_GPU(name) = Profiler::GetInstance().registerGpuPoint(#name)
#define DeclareProfilePointGpu(name) extern ProfileIdGpu PID_GPU(name);
#define ProfileGpu(device, name) ScoppedGpuPoint profilePointGpu_##name(device, PID_GPU(name))

} // namespace unisim

#else

namespace unisim
{

#define Profiler_Initialize(device)
#define Profile_Shutdown()

#define Profiler_OpenFrame()
#define Profiler_CloseFrame()
#define Profiler_ResolveFrame()

#define PID_CPU(name)
#define DefineProfilePoint(name)
#define DeclareProfilePoint(name)
#define Profile(name)

#define PID_GPU(name)
#define DefineProfilePointGpu(name)
#define DeclareProfilePointGpu(name)
#define ProfileGpu(device, name)

} // namespace unisim

#endif // UNISIM_PROFILE_ENABLED

#endif // PROFILER_H
