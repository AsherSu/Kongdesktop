// Registration only: renderer-owned canvases, geometry, particles and shaders remain intact.
export const publishLiquidGlassWebGLSceneFrame=()=>{};
export const unregisterLiquidGlassWebGLSceneCanvas=()=>{};
export const getKongdesktopEmbeddedTopInset=()=>0;
export const getKongdesktopFullBleedLayerStyle=()=>({top:0,height:'100%'});
export const registerKongdesktopTopVisualLayer=()=>({requestFrame(){},dispose(){}});
export const captureKongdesktopTopVisualFrame=()=>false;
const translations={'ui.waitingForMusic':'\u7b49\u5f85\u97f3\u4e50'};
const t=key=>translations[key]??key;
export const useTranslation=()=>({t});
