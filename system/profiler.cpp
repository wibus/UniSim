#include "profiler.h"

#include <chrono>

#ifdef UNISIM_GRAPHIC_BACKEND_GL
#include <GL/glew.h>
#endif // UNISIM_GRAPHIC_BACKEND_GL

#include <imgui/imgui.h>

#include <PilsCore/Utils/Assert.h>

#ifdef UNISIM_GRAPHIC_BACKEND_VK
#include <PilsCore/Gpu/Context.h>
#include <PilsCore/Gpu/Device.h>
#include <PilsCore/Gpu/Command.h>
#include <PilsCore/Gpu/Query.h>
#endif //UNISIM_GRAPHIC_BACKEND_VK

#include "../graphic/gpudevice.h"


namespace unisim
{

#if UNISIM_PROFILE_ENABLED

DefineProfilePoint(Root);
DefineProfilePoint(Frame);
DefineProfilePointGpu(Root);
DefineProfilePointGpu(Frame);

typedef std::chrono::high_resolution_clock CpuClock;
typedef std::chrono::time_point<CpuClock> CpuTime;
typedef std::chrono::nanoseconds CpuDuration;
#define CpuTimeNow() CpuClock::now();


struct CpuProfilePoint
{
    ProfileIdCpu id;
    std::string name;
    CpuTime start[2];
    CpuTime stop[2];
};

CpuTime g_cpuEpoch = CpuTimeNow();
CpuProfilePoint g_SyncPts;

ProfileIdCpu PID_CPU(SyncFrame) = (ProfileIdCpu)-1;

CpuProfilePoint createCpuPoint(ProfileIdCpu id, const std::string& name)
{
    CpuProfilePoint pt;
    pt.id = id;
    pt.name = name;
    return pt;
}

void initializeCpuPoint(CpuProfilePoint& pt)
{
    auto now = CpuTimeNow();
    pt.start[0] = now;
    pt.stop[0]  = now;
    pt.start[1] = now;
    pt.stop[1]  = now;
}

#ifdef UNISIM_GRAPHIC_BACKEND_GL
struct GpuProfilePoint
{
    ProfileIdGpu id;
    std::string name;

    uint32_t start[2];
    uint32_t stop[2];
};

GpuProfilePoint createGpuPoint(ProfileIdGpu id, const std::string& name)
{
    GpuProfilePoint pt;
    pt.id = id;
    pt.name = name;
    pt.start[0] = 0;
    pt.stop[0]  = 0;
    pt.start[1] = 0;
    pt.stop[1]  = 0;
    return pt;
}

void initializeGpuPoint(const GpuDevice& mainDevice, GpuProfilePoint& pt)
{
    glGenQueries(2, pt.start);
    glGenQueries(2, pt.stop);
    glQueryCounter(pt.start[0], GL_TIMESTAMP);
    glQueryCounter(pt.stop[0], GL_TIMESTAMP);
    glQueryCounter(pt.start[1], GL_TIMESTAMP);
    glQueryCounter(pt.stop[1], GL_TIMESTAMP);
}
#else
struct GpuProfilePoint
{
    ProfileIdGpu id;
    std::string name;

    uint32_t start;
    uint32_t stop;
};

GpuProfilePoint createGpuPoint(ProfileIdGpu id, const std::string& name)
{
    GpuProfilePoint pt;
    pt.id = id;
    pt.name = name;
    pt.start = 0;
    pt.stop  = 0;
    return pt;
}

uint32_t getNextQueryId()
{
    static uint32_t nextId = 0;
    return nextId++;
}

void queryToP(const GpuDevice& device, const pils::gpu::QueryPool& pool, uint32_t queryIndex)
{
    device.commandList().writeTimestampToP(pool, queryIndex);
}

void queryEoP(const GpuDevice& device, const pils::gpu::QueryPool& pool, uint32_t queryIndex)
{
    device.commandList().writeTimestampEoP(pool, queryIndex);
}

void initializeGpuPoint(const GpuDevice& mainDevice, GpuProfilePoint& pt)
{
    pt.start = getNextQueryId();
    pt.stop = getNextQueryId();
}
#endif // UNISIM_GRAPHIC_BACKEND_GL

Profiler::Profiler()
{

}

Profiler::~Profiler()
{

}

Profiler& Profiler::GetInstance()
{
    static Profiler profiler;
    return profiler;
}

ProfileIdCpu Profiler::registerCpuPoint(const std::string& name)
{
    assert(!_initialized);

    ProfileIdCpu id = ProfileIdCpu(_cpuPoints.size());
    _cpuPoints.push_back(createCpuPoint(id, name));

    return id;
}

ProfileIdGpu Profiler::registerGpuPoint(const std::string& name)
{
    assert(!_initialized);

    ProfileIdGpu id = ProfileIdGpu(_gpuPoints.size());
    _gpuPoints.push_back(createGpuPoint(id, name));

    return id;
}

void Profiler::initialize(const GpuDevice& mainDevice)
{
    _mainDevice = &mainDevice;
    _initialized = true;

    _frame = _mainDevice->frameInFlightCount()-1;

    for(CpuProfilePoint& pt: _cpuPoints)
    {
        initializeCpuPoint(pt);
    }

    for(GpuProfilePoint& pt : _gpuPoints)
    {
        initializeGpuPoint(mainDevice, pt);
    }

#ifdef UNISIM_GRAPHIC_BACKEND_VK
    _maxQueryCount = getNextQueryId();
    _queryPools.resize(_mainDevice->frameInFlightCount());
#endif // UNISIM_GRAPHIC_BACKEND_VK

    _currCpuNode = 0;
    _activeCpuTree.clear();
    _activeCpuTree.push_back({PID_CPU(Root), -1, {}});
    _completedCpuTree = _activeCpuTree;

    _currGpuNode = 0;
    _activeGpuTree.clear();
    _activeGpuTree.push_back({PID_GPU(Root), -1, {}});
    _completedGpuTree = _activeGpuTree;
}

void Profiler::shutdown()
{
#ifdef UNISIM_GRAPHIC_BACKEND_VK
    _queryPools.clear();
#endif // UNISIM_GRAPHIC_BACKEND_VK
}

typedef std::vector<unsigned char> BitField;

bool IsSet(const BitField& bitField, int id)
{
    return bitField[id >> 3] & (1 << (id & 0xff));
}

void Set(BitField& bitField, int id)
{
    bitField[id >> 3] |= 1 << (id & 0xff);
}

void Profiler::openFrame()
{
    assert(_initialized);

#ifdef UNISIM_GRAPHIC_BACKEND_VK
    _mainDevice->commandList().resetQueryPool(*_queryPools[_frame]);
#endif // UNISIM_GRAPHIC_BACKEND_VK

    _cpuPoints[PID_CPU(Root)].start[_frame] = CpuTimeNow();

#ifdef UNISIM_GRAPHIC_BACKEND_GL
    glQueryCounter(_gpuPoints[PID_GPU(Root)].start[_frame], GL_TIMESTAMP);
#else
    queryToP(*_mainDevice, *_queryPools[_frame], _gpuPoints[PID_GPU(Root)].start);
    queryEoP(*_mainDevice, *_queryPools[_frame], _gpuPoints[PID_GPU(Root)].stop);
#endif

    startCpuPoint(PID_CPU(Frame));
    startGpuPoint(*_mainDevice, PID_GPU(Frame));
}

void Profiler::closeFrame()
{
    assert(_initialized);

    stopCpuPoint(PID_CPU(Frame));
    stopGpuPoint(*_mainDevice, PID_GPU(Frame));
}

void Profiler::resolveFrame()
{
    assert(_initialized);

    // Switch frame
    _frame = (++_frame) % _mainDevice->frameInFlightCount();

#ifdef UNISIM_GRAPHIC_BACKEND_VK
    std::vector<uint64_t> timestamps(_maxQueryCount, 0);
    uint64_t timestampPeriod = _mainDevice->context().physicalDevice().timestampPeriod();
#endif // UNISIM_GRAPHIC_BACKEND_VK

    auto resolveCpuPt = [&](CpuProfilePoint& pt, unsigned int frame, const ProfileNode& node) -> ResolvedPoint
    {
        ResolvedPoint resolve;
        resolve.profileId = node.profileId;
        resolve.name = node.profileId != PID_CPU(SyncFrame) ? _cpuPoints[node.profileId].name.c_str() : "SyncFrame";
        resolve.recStartNs = (pt.start[frame] - g_cpuEpoch).count();
        resolve.recStopNs = (pt.stop[frame] - g_cpuEpoch).count();
        resolve.recElapsedNs = (pt.stop[frame] - pt.start[frame]).count();
        resolve.children = node.children;
        return resolve;
    };

    auto resolveGpuPt = [&] (GpuProfilePoint& pt, unsigned int frame, const ProfileNode& node) -> ResolvedPoint
    {
        ResolvedPoint resolve;
        resolve.profileId = node.profileId;
        resolve.name = node.profileId != PID_GPU(Frame) ? _gpuPoints[node.profileId].name.c_str() : "Frame";

#ifdef UNISIM_GRAPHIC_BACKEND_GL
        glGetQueryObjectui64v(pt.start[frame], GL_QUERY_RESULT, &resolve.recStartNs);
        glGetQueryObjectui64v(pt.stop[frame], GL_QUERY_RESULT, &resolve.recStopNs);
#else
        resolve.recStartNs = timestamps[pt.start] * timestampPeriod;
        resolve.recStopNs = timestamps[pt.stop] * timestampPeriod;
#endif

        resolve.recElapsedNs = resolve.recStopNs - resolve.recStartNs;
        resolve.children = node.children;
        return resolve;
    };

    // Resolve second to last sync point
    ProfileNode dummySyncNode = {PID_CPU(SyncFrame), -1, {}};
    _renderedSyncPt = resolveCpuPt(g_SyncPts, _frame, dummySyncNode);
    _renderedSyncPt.name = "Sync Points";

    // Start this sync pt
    g_SyncPts.start[_frame] = CpuTimeNow();

#ifdef UNISIM_GRAPHIC_BACKEND_VK
    if (_queryPools[_frame])
    {
        _queryPools[_frame]->getQueryPoolResults(timestamps, true, 0, _maxQueryCount);
    }
    else
    {
        _queryPools[_frame].reset(new pils::gpu::QueryPool(_mainDevice->context().device(), _maxQueryCount));
    }
#endif //  UNISIM_GRAPHIC_BACKEND_VK

    _renderedCpuTree.clear();
    _renderedGpuTree.clear();

    BitField cpuBitField((_cpuPoints.size() +7) / 8, 0);
    for(const ProfileNode& node : _completedCpuTree)
    {
        // Cannot use same point multiple times in a frame
        assert(!IsSet(cpuBitField, node.profileId));
        Set(cpuBitField, node.profileId);

        ResolvedPoint resolve = resolveCpuPt(_cpuPoints[node.profileId], _frame, node);
        _renderedCpuTree.push_back( resolve );
    }

    BitField gpuBitField((_gpuPoints.size() +7) / 8, 0);
    for(const ProfileNode& node : _completedGpuTree)
    {
        PILS_ASSERT(!IsSet(gpuBitField, node.profileId), "Cannot use same point multiple times in a frame");
        Set(gpuBitField, node.profileId);

        ResolvedPoint resolvedPt = resolveGpuPt(_gpuPoints[node.profileId], _frame, node);
        _renderedGpuTree.push_back(resolvedPt);
    }

    _renderedCpuTree[0].recElapsedNs = sumChildrenTime(_renderedCpuTree, 0);
    _renderedCpuTree[0].recStopNs = _renderedCpuTree[0].recStartNs + _renderedCpuTree[0].recElapsedNs;
    _renderedGpuTree[0].recElapsedNs = sumChildrenTime(_renderedGpuTree, 0);
    _renderedGpuTree[0].recStopNs = _renderedGpuTree[0].recStartNs + _renderedGpuTree[0].recElapsedNs;

    // Move active tree to buffer completed tree
    // Completed tree will be resolve the next frame
    _completedCpuTree = _activeCpuTree;
    _completedGpuTree = _activeGpuTree;

    _currCpuNode = 0;
    _activeCpuTree.clear();
    _activeCpuTree.push_back({PID_CPU(Root), -1, {}});

    _currGpuNode = 0;
    _activeGpuTree.clear();
    _activeGpuTree.push_back({PID_GPU(Root), -1, {}});

    g_SyncPts.stop[_frame] = CpuTimeNow();
}

void Profiler::startCpuPoint(ProfileIdCpu id)
{
    assert(_initialized);
    assert(id < _cpuPoints.size());
    _cpuPoints[id].start[_frame] = CpuTimeNow();

    int newNode = _activeCpuTree.size();
    _activeCpuTree[_currCpuNode].children.push_back(newNode);
    _activeCpuTree.push_back({id, int(_currCpuNode), {}});
    _currCpuNode = newNode;
}

void Profiler::stopCpuPoint(ProfileIdCpu id)
{
    assert(_initialized);
    assert(id < _cpuPoints.size());
    _cpuPoints[id].stop[_frame] = CpuTimeNow();

    assert(_activeCpuTree[_currCpuNode].profileId == id);
    _currCpuNode = _activeCpuTree[_currCpuNode].parent;
}

void Profiler::startGpuPoint(const GpuDevice& device, ProfileIdGpu id)
{
    assert(_initialized);
    assert(id < _gpuPoints.size());

#ifdef UNISIM_GRAPHIC_BACKEND_GL
    glQueryCounter(_gpuPoints[id].start[_frame], GL_TIMESTAMP);
#else
    queryToP(device, *_queryPools[_frame], _gpuPoints[id].start);
#endif

    int newNode = _activeGpuTree.size();
    _activeGpuTree[_currGpuNode].children.push_back(newNode);
    _activeGpuTree.push_back({id, int(_currGpuNode), {}});
    _currGpuNode = newNode;
}

void Profiler::stopGpuPoint(const GpuDevice& device, ProfileIdGpu id)
{
    assert(_initialized);
    assert(id < _gpuPoints.size());

#ifdef UNISIM_GRAPHIC_BACKEND_GL
    glQueryCounter(_gpuPoints[id].stop[_frame], GL_TIMESTAMP);
#else
    queryEoP(device, *_queryPools[_frame], _gpuPoints[id].stop);
#endif

    assert(_activeGpuTree[_currGpuNode].profileId == id);
    _currGpuNode = _activeGpuTree[_currGpuNode].parent;
}

float Profiler::getCpuPointNs(ProfileIdCpu id) const
{
    for(const auto& pt : _renderedCpuTree)
    {
        if(pt.profileId == id)
            return pt.recElapsedNs;
    }

    return 0;
}

float Profiler::getGpuPointNs(ProfileIdGpu id) const
{
    for(const auto& pt : _renderedGpuTree)
    {
        if(pt.profileId == id)
            return pt.recElapsedNs;
    }

    return 0;
}

float Profiler::getCpuSyncNs() const
{
    return _renderedCpuTree[0].recElapsedNs - getCpuPointNs(PID_CPU(Frame));
}

float Profiler::getGpuSyncNs() const
{
    return std::max(_renderedGpuTree[0].recElapsedNs, _renderedCpuTree[0].recElapsedNs) - getGpuPointNs(PID_GPU(Frame));
}

const float BOX_HEIGHT = 20;
const float BOX_SPACING = 4;

void Profiler::ui()
{
    const ResolvedPoint& cpuRootNode = _renderedCpuTree[0];
    const ResolvedPoint& gpuRootNode = _renderedGpuTree[0];

    double windowWidth = std::max(ImGui::GetWindowSize().x - 60.0, 10.0);
    double totalCpuTime = sumChildrenTime(_renderedCpuTree, 0);
    double totalGpuTime = sumChildrenTime(_renderedGpuTree, 0);

    double frameScale = windowWidth / std::max(totalCpuTime + _renderedSyncPt.recElapsedNs, totalGpuTime);
    double cpuFrameBias = - frameScale * (cpuRootNode.recStartNs - _renderedSyncPt.recElapsedNs);
    double gpuFrameBias = - frameScale * (gpuRootNode.recStartNs - _renderedSyncPt.recElapsedNs);

    if(ImGui::TreeNode("Graph"))
    {
        ImDrawList* draw_list = ImGui::GetWindowDrawList();

        ImVec2 originalPosition = ImGui::GetCursorScreenPos();
        ImVec2 p = originalPosition;

        renderPointRect(_renderedSyncPt, frameScale, cpuFrameBias, p, draw_list);
        p.y += renderChildrenRect(_renderedCpuTree, 0, frameScale, cpuFrameBias, p, draw_list);
        p.y += BOX_HEIGHT + BOX_SPACING;
        p.y += renderChildrenRect(_renderedGpuTree, 0, frameScale, gpuFrameBias, p, draw_list);
        p.y += BOX_SPACING;

        ImGui::Dummy(ImVec2(windowWidth, (p.y - originalPosition.y)));

        ImGui::TreePop();
    }

    if(ImGui::TreeNode("CPU"))
    {
        renderChildrenText(_renderedCpuTree, 0);

        ImGui::Text("   Sync Timelines %.3gms", _renderedSyncPt.recElapsedNs / 1e6f);

        ImGui::TreePop();
    }

    if(ImGui::TreeNode("GPU"))
    {
        renderChildrenText(_renderedGpuTree, 0);

        ImGui::TreePop();
    }
}

double Profiler::sumChildrenTime(const std::vector<ResolvedPoint>& tree, int nodeId)
{
    const auto& children = tree[nodeId].children;

    double total = 0.0;

    for(int c : children)
    {
        const ResolvedPoint& pt = tree[c];
        total += pt.recElapsedNs;
    }

    return total;
}

void Profiler::renderChildrenText(const std::vector<ResolvedPoint>& tree, int nodeId)
{
    const auto& children = tree[nodeId].children;

    for(int c : children)
    {
        const ResolvedPoint& pt = tree[c];

        if(pt.children.empty())
        {
            ImGui::Text("   %s %.3gms", pt.name, pt.recElapsedNs / 1e6f);
            continue;
        }

        if(ImGui::TreeNode(pt.name, "%s %.3gms", pt.name, pt.recElapsedNs / 1e6f))
        {
            renderChildrenText(tree, c);
            ImGui::TreePop();
        }
    }
}

float Profiler::renderChildrenRect(const std::vector<ResolvedPoint>& tree, int nodeId, double scale, double bias, const ImVec2& p, ImDrawList* draw_list)
{
    float maxDepth = 0.0f;

    const auto& children = tree[nodeId].children;
    ImVec2 childrenP = p;
    childrenP.y += BOX_HEIGHT + BOX_SPACING;

    for(int c : children)
    {
        const ResolvedPoint& pt = tree[c];
        renderPointRect(pt, scale, bias, p, draw_list);
        float childDepth = renderChildrenRect(tree, c, scale, bias, childrenP, draw_list);
        maxDepth = std::max(maxDepth, childDepth + BOX_HEIGHT + BOX_SPACING);
    }

    return maxDepth;
}

unsigned char charToChannel(unsigned char c)
{
    return (c % 32) * (256 / 32);
}

void Profiler::renderPointRect(const ResolvedPoint& pt, double scale, double bias, const ImVec2 &p, ImDrawList* draw_list)
{
    ImVec2 min = p;
    min.x += pt.recStartNs * scale + bias;

    ImVec2 max = p;
    max.x += pt.recStopNs * scale + bias;
    max.y += BOX_HEIGHT;

    ImColor color(charToChannel(pt.name[0]), charToChannel(pt.name[1]), charToChannel(pt.name[2]));

    draw_list->AddRectFilled(min, max, color);
}

#endif // UNISIM_PROFILE_ENABLED

}
