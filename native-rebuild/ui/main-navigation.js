// Restore the carousel and its initial route together when Home returns.
export const showHomeTab = false;
export const mainViews = [...(showHomeTab ? ['home'] : []), 'wallpaperLocal', 'desktopDesign', 'store', 'publish'];
export const defaultView = mainViews[0];
