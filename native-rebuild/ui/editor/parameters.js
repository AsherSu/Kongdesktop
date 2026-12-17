import {escapeHTML as h} from '../dom.js';
import {t} from '../localization.js';
import {colorValue,materialName,firstScreen,isActive,componentName} from './preview.js';
import {choiceField,rangeField,toggleField} from './workspace.js';
import {baseWidth,cards,hasStyle,styleChoices} from './component-options.js';

const kinds=new Set(['clock','calendar','today','weather','island','dock','taskbar','icons','organizer',
  'spectrum','music','performance','almanac','pomodoro','countdown','moments']);
const boolKeys=['enabled','locked','hoverExpand','autoHide','transparent','transparentTaskbar','autoHideTaskbar',
  'enableAutoHide','showIconsOnAnyInput','showNames'];
const limits={x:[-32768,32767],y:[-32768,32767],width:[1,4096],height:[1,4096],alpha:[0,255],
  color:[0,0xffffff],scale:[40,300],barWidth:[2,24],barGap:[0,12],iconScale:[50,120],
  iconSpacing:[0,24],bottomOffset:[0,160],focus:[1,120],hoverDelayMs:[100,1000],autoHideDelay:[3,60]};
const materials=['none','liquid-glass','frosted-glass','acrylic'];
const int=(value,lo,hi)=>Number.isInteger(value)&&value>=lo&&value<=hi;
const validField=([key,v])=>{
  if(boolKeys.includes(key))return typeof v==='boolean';
  if(Object.hasOwn(limits,key))return int(v,...limits[key])&&(key!=='scale'||v%10===0);
  if(key==='material')return int(v,0,3)||materials.includes(v)||v==='solid';
  if(key==='style')return hasStyle('clock',v);
  if(key==='theme')return hasStyle('calendar',v);
  if(key==='size')return ['small','standard','large'].includes(v);
  if(key==='shape')return ['standard','capsule'].includes(v);
  return ['textColor','panelColor','highlightColor'].includes(key)&&typeof v==='string'&&/^#[\da-f]{6}([\da-f]{2})?$/i.test(v);
};
export function validEdits(changes,papers){
  return Array.isArray(changes)&&changes.length<=512&&changes.every(row=>row&&Object.keys(row).length===3&&
    kinds.has(row.kind)&&int(row.index,0,255)&&row.values&&typeof row.values==='object'&&!Array.isArray(row.values)&&
    int(Object.keys(row.values).length,1,24)&&Object.entries(row.values).every(validField))&&
    Array.isArray(papers)&&papers.length<=64&&papers.every(p=>p&&Object.keys(p).length===3&&
      typeof p.display==='string'&&(p.id===null||(typeof p.id==='string'&&p.id.length>0&&p.id.length<=512))&&
      ['cover','contain'].includes(p.fit));
}
export function componentChanges(before,after){
  return after.flatMap((c,i)=>{
    const values=Object.fromEntries(Object.entries(c).filter(([key,v])=>before[i]?.[key]!==v&&validField([key,v])));
    if((values.style||values.theme||'width'in values||'height'in values)&&c.width&&c.height){
      values.width=c.width;values.height=c.height;
    }
    if((before[i]?.placed===false&&c.placed)||(before[i]?.hasPosition===false&&c.hasPosition)){
      values.x=c.x;values.y=c.y;
    }
    return Object.keys(values).length?[{kind:c.kind,index:c.index,values}]:[];
  });
}
export const clamp=(v,lo,hi)=>Math.max(lo,Math.min(v,hi));
// A rectangular clock stores a percentage, a card stores dimensions. Make
// these conversions explicit so both the stage and the saved file agree.
export function changeStyle(c,value){
  const oldWidth=baseWidth(c);
  if(c.kind==='clock'){
    c.style=value;
    if(cards.includes(value)){
      if(!c.width)c.width=c.height=Math.round(190*(c.scale??100)/100);
    }else{
      delete c.width;delete c.height;
      c.scale??=100;
    }
  }else if(c.kind==='calendar'){
    c.theme=value;
    const width=baseWidth(c);
    if(oldWidth!==width){
      c.width=width;c.height=value==='todo'?500:190;
    }
  }
}
export const movable=c=>Number.isFinite(c.x)&&Number.isFinite(c.y)&&c.kind!=='island';
export function ownerScreen(c,details){
  if(movable(c)&&c.placed!==false&&c.hasPosition!==false){
    const screen=details.screens.find(s=>c.x>=s.x&&c.x<s.x+s.w&&c.y>=s.y&&c.y<s.y+s.h);
    if(screen)return screen;
  }
  return firstScreen(details);
}
export function geometry(c,s,i=0){
  const dock=c.kind==='dock'||c.kind==='taskbar',island=c.kind==='island',dpi=s.dpi/96;
  const width=c.width|| (dock?620:island?260:400),height=c.height|| (dock?78:island?48:190);
  const ratio=island?({small:.85,large:1.25}[c.size]||1):c.kind==='clock'&&!c.width?(c.scale??100)/100:1;
  const w=c.kind==='taskbar'?s.w:clamp(Math.round(width*dpi*ratio),1,s.w);
  const hg=clamp(Math.round((c.kind==='taskbar'?48:height)*dpi*ratio),1,s.h);
  const maxX=s.x+s.w-w,maxY=s.y+s.h-hg;
  const auto=!movable(c)||c.hasPosition===false||c.placed===false;
  const x=auto?s.x+(dock||island?(s.w-w)/2:s.w*(.06+.25*(i%3))):c.x;
  const y=auto?s.y+(c.kind==='taskbar'?s.h-hg:dock?s.h-hg-(c.bottomOffset??16)*dpi:island?12:s.h*(.16+.25*(Math.floor(i/3)%3))):c.y;
  return {x:Math.round(clamp(x,s.x,maxX)),y:Math.round(clamp(y,s.y,maxY)),w,h:hg,maxX,maxY};
}
export function setPosition(c,s,x,y){
  const {maxX,maxY}=geometry(c,s);
  c.x=Math.round(clamp(x,Math.max(-32768,s.x),Math.min(32767,maxX)));
  c.y=Math.round(clamp(y,Math.max(-32768,s.y),Math.min(32767,maxY)));
  if('hasPosition'in c)c.hasPosition=true;
  if('placed'in c)c.placed=true;
}

const heading=title=>`<h3>${title}</h3>`;
export function inspector(c,s,i){
  if(!c)return `<h2>${t('桌面布局','Layout')}</h2><p>${t('此模板没有可编辑的组件。','No editable widgets in this template.')}</p>`;
  const select=(key,label,values,labels,current=c[key])=>choiceField(key,label,values.map((v,i)=>[v,labels[i]]),current);
  const toggle=(key,label)=>toggleField(key,label,c[key]);
  const range=(key,label,min,max,step=1,unit='',val=c[key])=>rangeField(key,label,val,min,max,step,unit);
  const color=(key,label)=>c[key]===undefined?'':`<label class="kd-field"><span>${label}</span><span class="kd-color"><output data-read="${key}">${colorValue(c[key]).slice(0,7).toUpperCase()}</output><input type="color" data-param="${key}" value="${colorValue(c[key]).slice(0,7)}"></span></label>`;
  const square=c.kind==='clock'&&cards.includes(c.style)||c.kind==='calendar'&&baseWidth(c)===190;
  let specific='';
  if(c.kind==='clock'&&hasStyle('clock',c.style))specific=choiceField('style',t('时钟样式','Style'),styleChoices('clock'),c.style);
  if(c.kind==='calendar'&&hasStyle('calendar',c.theme))specific=choiceField('theme',t('日历样式','Style'),styleChoices('calendar'),c.theme);
  if(c.kind==='dock')specific=range('iconScale',t('图标大小','Icon size'),50,120,1,'%')+
    range('iconSpacing',t('图标间距','Icon spacing'),4,24,1,' px')+range('bottomOffset',t('底部偏移','Offset'),0,160,1,' px');
  if(c.kind==='organizer')specific=range('iconScale',t('图标大小','Icon size'),50,120,1,'%')+
    range('iconSpacing',t('图标间距','Icon spacing'),0,24,1,' px')+toggle('showNames',t('显示名称','Show names'));
  if(c.kind==='spectrum')specific=range('barWidth',t('音柱宽度','Bar width'),2,24,1,' px')+range('barGap',t('音柱间距','Bar spacing'),0,12,1,' px');
  if(c.kind==='island')specific=(c.size?select('size',t('大小','Size'),['small','standard','large'],[t('小','Small'),t('标准','Standard'),t('大','Large')]):'')+
    (c.shape?select('shape',t('形状','Shape'),['standard','capsule'],[t('圆角矩形','Rounded'),t('胶囊','Capsule')]):'')+
    range('hoverDelayMs',t('悬停延迟','Hover delay'),100,1000,10,' ms')+
    toggle('hoverExpand',t('悬停展开','Expand on hover'))+toggle('autoHide',t('自动隐藏','Auto-hide'));
  if(c.kind==='icons')specific=toggle('enableAutoHide',t('自动隐藏','Auto-hide'))+
    range('autoHideDelay',t('隐藏延迟','Hide after'),3,60,1,t(' 秒',' s'))+toggle('showIconsOnAnyInput',t('输入时恢复','Restore on input'));
  if(c.kind==='taskbar')specific=['transparent','transparentTaskbar','autoHide','autoHideTaskbar'].map(key=>toggle(key,key.startsWith('transparent')?t('透明任务栏','Transparent'):t('自动隐藏','Auto-hide'))).join('');
  if(c.kind==='pomodoro')specific=range('focus',t('专注时长','Focus duration'),1,120,1,t(' 分钟',' min'));
  let appearance='';
  if(square)appearance+=range('size',t('卡片尺寸','Card size'),c.kind==='clock'?76:152,720,1,' DIP',c.width||190);
  else if(c.kind==='clock')appearance+=range('scale',t('大小','Size'),40,300,10,'%');
  else if(c.kind==='calendar'){
    appearance+=range('width',t('宽度','Width'),320,1440,1,' DIP')+
      range('height',t('高度','Height'),c.theme==='todo'?240:152,720,1,' DIP');
  }
  else if(['today','weather','performance','almanac','countdown','moments','pomodoro','music'].includes(c.kind)){
    appearance+=range('width',t('宽度','Width'),Math.min(c.width,{today:220,weather:320,almanac:320,music:320}[c.kind]||152),720,1,' DIP')+
      range('height',t('高度','Height'),152,720,1,' DIP');
  }
  const choices=['calendar','today'].includes(c.kind)?[...materials,'solid']:c.kind==='music'?materials.slice(1):materials;
  const names={'none':t('无背景','None'),'liquid-glass':t('液态玻璃','Liquid glass'),'frosted-glass':t('磨砂玻璃','Frosted glass'),acrylic:t('亚克力','Acrylic'),solid:t('纯色','Solid')};
  if(c.kind!=='spectrum'&&(c.kind!=='island'||c.shape)&&choices.includes(materialName(c.material)))
    appearance+=select('material',t('背景材质','Material'),choices,choices.map(key=>names[key]),materialName(c.material));
  if(['clock','spectrum'].includes(c.kind))appearance+=color('color',t('组件颜色','Color'))+range('opacity',t('不透明度','Opacity'),0,100,1,'%',Math.round(c.alpha*100/255));
  if(c.kind==='calendar')appearance+=color('textColor',t('文字颜色','Text'))+color('highlightColor',t('强调色','Highlight'))+color('panelColor',t('面板颜色','Panel'));
  let layout=toggle('locked',t('锁定位置','Lock position'));
  if(s&&movable(c)&&!c.locked){
    const g=geometry(c,s,i);
    layout+=range('x',t('水平位置','X position'),Math.max(s.x,-32768),Math.min(32767,g.maxX),1,' px',g.x)+
      range('y',t('垂直位置','Y position'),Math.max(s.y,-32768),Math.min(32767,g.maxY),1,' px',g.y);
  }
  return `<div class="kd-inspect-title"><h2>${h(componentName(c))}</h2><button type="button" data-reset>${t('重置','Reset')}</button></div>
    ${c.paused?`<p>${t('该实例已暂停','This instance is paused')}</p>`:''}
    ${toggle('enabled',t('启用组件','Enable widget'))}${specific}
    ${appearance?heading(t('外观','Appearance'))+appearance:''}
    ${layout?heading(t('布局','Layout'))+layout:''}
    ${!isActive(c)?`<p>${t('已从桌面预览隐藏','Hidden in preview')}</p>`:''}`;
}
