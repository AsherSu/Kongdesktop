import {mainViews} from '../main-navigation.js';
import {t} from '../localization.js';
import {KONGDESKTOP_LOGO} from '../icons.js';

const themeKey='kongdesktop.shell.appearance';
const themes=['light','dark','system'];
const labels={
  home:['首页','Home'],wallpaperLocal:['我的桌面','My desktop'],desktopDesign:['桌面设计','Desktop design'],
  store:['商城','Store'],publish:['发布桌面','Publish']
};
const parent={desktopBeauty:'desktopDesign',wallpaperLibrary:'desktopDesign',wallpaperOfficial:'store'};
export function sectionName(view){
  return t(...labels[parent[view]||view]);
}
export function navigation(view){
  const active=parent[view]||view;
  return mainViews.map(key=>`<button type="button" data-view="${key}" class="module-tab${active===key?' active':''}" ${active===key?'aria-current="page"':''}>${sectionName(key)}</button>`).join('');
}

// The legacy theme IDs are shared with existing controls and the WebView.
// Keep the user's follow-system preference separate from the resolved palette.
export function mountShell(header,navigate){
  const doc=header.ownerDocument,win=doc.defaultView;
  const media=win.matchMedia('(prefers-color-scheme: dark)');
  let theme='system';
  try{
    const saved=win.localStorage.getItem(themeKey);
    if(themes.includes(saved))theme=saved;
  }catch{/* Local storage can be disabled. */}
  function apply(){
    doc.documentElement.dataset.uiTheme=(theme==='system'?media.matches:theme==='dark')?'dark-violet':'light-blue';
    for(const el of doc.querySelectorAll('[data-shell-theme]'))
      el.setAttribute('aria-pressed',String(theme===el.dataset.shellTheme));
  }
  media.addEventListener('change',apply);
  apply();
  const surface=header.querySelector('[data-kongdesktop-shared-titlebar]');
  const brand=doc.createElement('div');
  brand.className='kd-brand';
  brand.innerHTML=`${KONGDESKTOP_LOGO}<span>Kongdesktop</span>`;
  const nav=doc.createElement('nav');
  nav.className='kd-navigation';
  surface.append(brand,nav);
  nav.onclick=e=>{
    const view=e.target.closest('button')?.dataset.view;
    if(view)navigate(view);
  };
  return view=>{
    const active=parent[view]||view;
    const main=mainViews.includes(active);
    doc.documentElement.dataset.shellPage=view;
    brand.hidden=!main;
    nav.hidden=!main&&view!=='applicationSettings';
    nav.setAttribute('aria-label',t('模块导航','Module navigation'));
    if(!nav.hidden){
      const markup=navigation(view);
      if(nav.dataset.signature!==markup){nav.innerHTML=markup;nav.dataset.signature=markup;}
    }else nav.replaceChildren();
    if(nav.hidden)delete nav.dataset.signature;
    const general=doc.querySelector('[data-settings-panel="general"]');
    if(view!=='applicationSettings'||!general)return;
    let picker=general.querySelector('.kd-appearance');
    if(!picker){
      picker=doc.createElement('section');
      picker.className='kd-appearance';
      general.prepend(picker);
      picker.onclick=event=>{
        const choice=event.target.closest('button')?.dataset.shellTheme;
        if(!themes.includes(choice))return;
        theme=choice;
        try{win.localStorage.setItem(themeKey,choice)}catch{/* Apply for this session. */}
        apply();
      };
    }
    picker.innerHTML=`<h3>${t('外观','Appearance')}</h3><div>${themes.map((key,i)=>`<button type="button" data-shell-theme="${key}" aria-pressed="${theme===key}">
      <span class="kd-sample" aria-hidden="true"><i></i><i></i></span>${[t('浅色','Light'),t('深色','Dark'),t('跟随系统','System')][i]}</button>`).join('')}</div>`;
  };
}
