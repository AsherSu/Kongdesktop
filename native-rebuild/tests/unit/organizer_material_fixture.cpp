// Test-only material ABI fixture. Build into an isolated test directory; never
// stage this DLL beside the production shell or into the installer payload.
#include "platform/windows/material/material_api.h"
#include <map>

namespace {
struct Material {HWND owner;KongdesktopMaterialStatus status;};
std::map<KongdesktopMaterialHandle,Material> materials;
KongdesktopMaterialHandle nextHandle=1;
}
extern "C" __declspec(dllexport) KongdesktopMaterialHandle __cdecl KongdesktopMaterialAttach(const KongdesktopMaterialParameters* parameters){
    if(!parameters||parameters->size!=sizeof(*parameters)||!IsWindow(parameters->owner))return 0;
    const auto handle=nextHandle++;
    KongdesktopMaterialStatus status{};status.size=sizeof(status);
    materials.emplace(handle,Material{parameters->owner,status});
    return handle;
}
extern "C" __declspec(dllexport) int __cdecl KongdesktopMaterialUpdate(KongdesktopMaterialHandle handle,const KongdesktopMaterialParameters* parameters){
    const auto found=materials.find(handle);
    return found!=materials.end()&&parameters&&parameters->owner==found->second.owner;
}
extern "C" __declspec(dllexport) void __cdecl KongdesktopMaterialDetach(KongdesktopMaterialHandle handle){
    materials.erase(handle);
}
extern "C" __declspec(dllexport) int __cdecl KongdesktopMaterialInspect(KongdesktopMaterialHandle handle,KongdesktopMaterialStatus* status){
    const auto found=materials.find(handle);
    if(found==materials.end()||!status||status->size!=sizeof(*status))return 0;
    *status=found->second.status;return 1;
}
extern "C" __declspec(dllexport) int __cdecl KongdesktopMaterialStatistics(KongdesktopMaterialStatisticsData* result){
    if(!result||result->size!=sizeof(*result))return 0;
    result->users=static_cast<uint32_t>(materials.size());result->devices=0;result->captures=0;return 1;
}
extern "C" __declspec(dllexport) int __cdecl KongdesktopOrganizerMaterialFixtureSetStatus(HWND owner,const KongdesktopMaterialStatus* status){
    if(!status||status->size!=sizeof(*status))return 0;
    for(auto& entry:materials)if(entry.second.owner==owner){
        entry.second.status=*status;
        return PostMessageW(owner,KongdesktopMaterialStatusChangedMessage,0,0)!=FALSE;
    }
    return 0;
}
