#pragma once
#include "platform/windows/material/material_api.h"
#include "platform/windows/material/glass_scope.h"

namespace kongdesktop::platform::windows {
enum class WidgetMaterialState { Detached, Starting, Ready, TransparentFallback };
// Reusable per-window lease; GPU devices and WGC sessions are shared inside the DLL.
class WidgetMaterialRuntime final {
public:
    WidgetMaterialRuntime()=default;
    ~WidgetMaterialRuntime(){Detach();}
    WidgetMaterialRuntime(const WidgetMaterialRuntime&)=delete;
    WidgetMaterialRuntime& operator=(const WidgetMaterialRuntime&)=delete;
    bool Attach(const KongdesktopMaterialParameters&);
    bool Update(const KongdesktopMaterialParameters&);
    void Detach();
    WidgetMaterialState State() const;
    KongdesktopMaterialStatus Status() const;
    // The liquid glass settings of one scope (KongdesktopMaterialParameters::studioScope),
    // for the surfaces attached now and later. Null restores the defaults. Any thread.
    static void SetStudioSettings(uint32_t scope,const KongdesktopStudioSettings*);
private:
    HMODULE module_=nullptr;
    KongdesktopMaterialHandle handle_=0;
    KongdesktopMaterialUpdateFn update_=nullptr;
    KongdesktopMaterialDetachFn detach_=nullptr;
    KongdesktopMaterialInspectFn inspect_=nullptr;
    KongdesktopMaterialParameters parameters_{};
    DWORD loadError_=0;
    bool attempted_=false;
    mutable bool diagnosticSeen_=false;
    mutable KongdesktopMaterialStatus diagnosticPrevious_{};
    void RecordStatus(const KongdesktopMaterialStatus&) const;
};
}
