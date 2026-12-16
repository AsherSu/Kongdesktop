import {escapeHTML as h} from "./dom.js";
import {t} from "./localization.js";
import {wallpaperAssetPreferredUrl,wallpaperThumbnailUrl} from "./wallpapers.js";

const names={
  clock:["时钟","Clock"],calendar:["日历","Calendar"],today:["今日待办","Today's tasks"],island:["灵动岛","Dynamic Island"],
  weather:["天气","Weather"],performance:["性能监控","Performance"],spectrum:["音频频谱","Spectrum"],taskbar:["任务栏","Taskbar"],
  organizer:["图标收纳","Organizer"],icons:["桌面图标","Desktop icons"],music:["音乐","Music"],moments:["时光","Moments"],
  countdown:["倒数日","Countdown"],pomodoro:["番茄钟","Pomodoro"],almanac:["黄历","Almanac"],dock:["Dock","Dock"],
  "calendar-weather":["日历与天气","Calendar & weather"],todos:["待办","Tasks"],focus:["专注","Focus"],system:["系统","System"]
};
const fields={
  style:["样式","Style"],theme:["主题","Theme"],material:["材质","Material"],locked:["锁定位置","Lock position"],
  scale:["缩放","Scale"],alpha:["不透明度","Opacity"],color:["颜色","Color"],customColor:["自定义颜色","Custom color"],
  textColor:["文字颜色","Text color"],panelColor:["面板颜色","Panel color"],highlightColor:["高亮颜色","Highlight color"],
  boardView:["看板视图","Board view"],city:["城市","City"],barGap:["柱间距","Bar gap"],barWidth:["柱宽","Bar width"],
  size:["规格","Size"],shape:["形状","Shape"],hoverDelayMs:["悬停延迟","Hover delay"],hoverExpand:["悬停展开","Expand on hover"],
  autoHide:["自动隐藏","Auto-hide"],animationSpeed:["动画速度","Animation speed"],bounce:["回弹","Bounce"],
  expandedLayout:["展开布局","Expanded layout"],iconScale:["图标缩放","Icon scale"],iconSpacing:["图标间距","Icon gap"],
  bottomOffset:["底部偏移","Bottom offset"],frosted:["磨砂","Frosted"],transparent:["透明","Transparent"],acrylic:["亚克力","Acrylic"],
  transparentTaskbar:["透明任务栏","Transparent taskbar"],autoHideTaskbar:["自动隐藏","Auto-hide"],hideBehavior:["隐藏方式","Hide behavior"],
  mode:["模式","Mode"],layout:["布局","Layout"],enableAutoHide:["自动隐藏","Auto-hide"],autoHideDelay:["隐藏延迟","Hide delay"],
  showIconsOnAnyInput:["输入时恢复","Restore on input"],manuallyHidden:["手动隐藏","Manually hidden"],mediaCount:["媒体数量","Media count"],
  focus:["专注时长（分钟）","Focus (min)"],shortBreak:["短休息（分钟）","Short break (min)"],longBreak:["长休息（分钟）","Long break (min)"],
  rounds:["轮数","Rounds"],autoStart:["自动开始","Auto-start"],sound:["提示音","Sound"],preset:["预设","Preset"],
  yearly:["每年重复","Repeat yearly"],countUp:["正计时","Count up"],accent:["强调色","Accent"],accentAlpha:["强调色不透明度","Accent opacity"]
};
const choices={
  none:["无","None"],"liquid-glass":["液态玻璃","Liquid glass"],"frosted-glass":["磨砂玻璃","Frosted glass"],acrylic:["亚克力","Acrylic"],
  capsule:["胶囊","Capsule"],standard:["标准","Standard"],digitalCard:["数字卡片","Digital card"],analogClassic:["经典表盘","Classic"],
  analogMinimal:["极简表盘","Minimal"],analogSquare:["方形表盘","Square"],grid:["月历","Grid"],tile:["日期卡片","Tile"],
  expanded:["展开","Expanded"],collapsed:["折叠","Collapsed"],list:["列表","List"],icons:["图标","Icons"]
};
const label=(map,key)=>Object.hasOwn(map,key)?t(...map[key]):String(key);
const positive=n=>Number.isSafeInteger(n)&&n>0;
export function validDetails(d) {
  return !!d && Array.isArray(d.screens) && d.screens.every(s=>s && typeof s.id==="string" &&
    typeof s.primary==="boolean" && [s.x,s.y].every(Number.isSafeInteger) && [s.w,s.h,s.dpi].every(positive)) &&
    Array.isArray(d.wallpapers) && d.wallpapers.every(p=>p && [p.display,p.id,p.title].every(v=>typeof v==="string") &&
      ["image","video"].includes(p.kind) && ["cover","contain"].includes(p.fit) &&
      ["local","official"].includes(p.source) && Number.isSafeInteger(p.volume) && typeof p.paused==="boolean" &&
      (p.thumbnail===undefined || (typeof p.thumbnail==="string" && /^[a-zA-Z0-9+/]+=*$/.test(p.thumbnail)))) &&
    Array.isArray(d.components) && d.components.every(c=>c && Object.hasOwn(names,c.kind) &&
      Number.isSafeInteger(c.index) && c.index>=0 && Object.values(c).every(v=>typeof v==="string" || typeof v==="boolean" || Number.isFinite(v)));
}

function cover(p,wallpaper) {
  if(!p)return "";
  if(p.thumbnail)return `data:image/jpeg;base64,${p.thumbnail}`;
  const entry=wallpaper.library.find(w=>w.id===p.id) || wallpaper.catalog.find(w=>w.id===p.id || w.libraryId===p.id);
  return wallpaperAssetPreferredUrl(wallpaperThumbnailUrl(entry));
}
const active=c=>c.enabled!==false && !c.paused;
const positioned=c=>Number.isFinite(c.x) && Number.isFinite(c.y) && c.placed!==false && c.hasPosition!==false;
const size=c=>positive(c.width) && positive(c.height);
const primary=d=>d.screens.find(s=>s.primary) || d.screens[0];
const paperFor=(d,s)=>d.wallpapers.find(p=>p.display===s?.id) || (!s && d.wallpapers[0]);

function miniature(kind) {
  if(kind==="island")return "";
  const icons={
    clock:'<circle cx="12" cy="12" r="9"/><path d="M12 6v6l4 2"/>',
    calendar:'<rect x="3" y="5" width="18" height="16" rx="3"/><path d="M3 10h18M8 3v4m8-4v4M8 15h2m4 0h2"/>',
    today:'<path d="m3 6 2 2 3-4m3 2h10M3 12l2 2 3-4m3 2h10M3 18l2 2 3-4m3 2h10"/>',
    music:'<path d="M9 17V6l11-3v11"/><ellipse cx="6" cy="17" rx="3" ry="2"/><ellipse cx="17" cy="14" rx="3" ry="2"/>',
    weather:'<path d="M6 18a4 4 0 0 1 0-8 6 6 0 0 1 12 0 4 4 0 0 1 0 8Z"/>',
    spectrum:'<path d="M4 10v5m4-9v12m4-15v18m4-13v8m4-6v4"/>'
  };
  return `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">${icons[kind]||'<rect x="4" y="4" width="16" height="16" rx="4"/>'}</svg>`;
}

// Coordinates are desktop pixels. Widget dimensions are DIPs on the owning display.
function layout(d,s,wallpaper,compact=false) {
  const paper=paperFor(d,s), src=cover(paper,wallpaper);
  const image=src?`<img src="${h(src)}" alt="" loading="lazy" draggable="false" style="object-fit:${paper.fit}">`:"";
  const marks=s?d.components.map((c,i)=>{
    if(!active(c))return "";
    const island=c.kind==="island" && !positioned(c) && s===primary(d);
    if(!positioned(c) && !island)return "";
    const x=island?s.w/2:c.x-s.x, y=island?12:c.y-s.y;
    if(x<0 || y<0 || x>=s.w || y>=s.h)return "";
    const w=size(c)?c.width*s.dpi/96:0, height=size(c)?c.height*s.dpi/96:0;
    const extent=w?`width:${100*w/s.w}%;height:${100*height/s.h}%;`:"";
    const attrs=`class="layout-mark${island?" auto-island":""}${w?"":" pin"}" style="left:${100*x/s.w}%;top:${100*y/s.h}%;${extent}"`;
    if(compact)return `<i ${attrs}>${miniature(c.kind)}</i>`;
    return `<button type="button" ${attrs} data-component-index="${i}" title="${h(label(names,c.kind))}">${i+1}</button>`;
  }).join(""):"";
  return `<div class="template-layout"${compact?' aria-hidden="true"':""} style="aspect-ratio:${s?s.w+"/"+s.h:"16/9"}">${image}${marks}</div>`;
}
const taskInfo=item=>item.todos?t(`含 ${item.count} 条待办`,`Includes ${item.count} tasks`):t("不含待办内容","No task data");
export function templateCards(state,{source,page,query,kind}) {
  if(source!=="local" || page!==1)return "";
  const term=query.trim().toLocaleLowerCase();
  return (state.desktopTemplates?.items||[]).map(item=>{
    const d=item.details;
    if(kind!=="all" && !d?.wallpapers.some(p=>p.kind===kind))return "";
    if(term && ![item.name,...(d?.wallpapers||[]).map(p=>p.title)].some(v=>v.toLocaleLowerCase().includes(term)))return "";
    const count=d?.components.filter(active).length;
    return `<button class="wallpaper-card template-card" type="button" data-template-action="details" data-template-id="${h(item.id)}"
      aria-haspopup="dialog" title="${h(item.name)} · ${taskInfo(item)}">
      ${d?layout(d,primary(d),state.wallpaper,true):""}
      <span><strong>${h(item.name)}</strong><small>${t("桌面模板","Desktop template")}${d?` · ${t(`${count} 个组件`,`${count} widgets`)}`:""}</small></span>
    </button>`;
  }).join("");
}

function parameter(key,value) {
  if(typeof value==="boolean")return value?t("开启","On"):t("关闭","Off");
  if(key==="material" && typeof value==="number")value=["none","liquid-glass","frosted-glass","acrylic"][value]??value;
  if(key==="alpha" || key==="accentAlpha")return Math.round(value*100/255)+"%";
  if(key==="scale")return value+"%";
  if(key==="hoverDelayMs")return value+" ms";
  if((key==="color" || key==="accent") && Number.isInteger(value))return "#"+value.toString(16).padStart(6,"0").toUpperCase();
  if(key==="expandedLayout")return value?String(value).split(",").map(k=>label(names,k)).join(" · "):t("无","None");
  return label(choices,value);
}
function component(c,i) {
  const rows=[];
  if(positioned(c))rows.push([t("位置","Position"),`X ${c.x} · Y ${c.y} px`]);
  else if(size(c))rows.push([t("位置","Position"),t("自动定位","Automatic")]);
  if(size(c))rows.push([t("尺寸","Dimensions"),`${c.width} × ${c.height} DIP`]);
  for(const [key,title] of Object.entries(fields)){
    if(Object.hasOwn(c,key))rows.push([t(...title),parameter(key,c[key])]);
  }
  const status=c.paused?t("已暂停","Paused"):c.enabled===false?t("已关闭","Off"):c.enabled?t("已开启","On"):"";
  return `<details${!i?" open":""}><summary><b>${i+1}</b>${h(label(names,c.kind))}${c.index?` · ${c.index+1}`:""}<small>${status}</small></summary>
    <dl>${rows.map(([name,value])=>`<div><dt>${name}</dt><dd>${h(value)}</dd></div>`).join("")}</dl></details>`;
}
function paperInfo(p) {
  const parts=[p.kind==="image"?t("静态","Image"):t("动态","Video"),p.source==="official"?t("官方","Official"):t("本地","Local"),
    size(p)?`${p.width} × ${p.height}`:"",p.fit==="cover"?t("填充","Cover"):t("适应","Fit")];
  if(p.kind==="video")parts.push(p.paused?t("已暂停","Paused"):t("播放","Play"),t(`音量 ${p.volume}%`,`Volume ${p.volume}%`),
    p.pauseFullscreen?t("全屏时暂停","Pause in fullscreen"):"");
  return `<div class="template-paper"><strong>${h(p.title)}</strong><small>${parts.filter(Boolean).join(" · ")}</small></div>`;
}
export function detailContent(item,wallpaper) {
  const d=item.details;
  if(!d)return `<p>${t("此模板暂无详细配置。","Details are unavailable for this template.")}</p>`;
  const screens=d.screens.map((s,i)=>{
    const paper=paperFor(d,s);
    return `<section><strong>${t(`显示器 ${i+1}`,`Display ${i+1}`)}${s.primary?t(" · 主屏"," · Primary"):""}</strong>
      <small>${s.w} × ${s.h} px · ${Math.round(s.dpi/96*100)}% · X ${s.x} / Y ${s.y}</small>
      ${layout(d,s,wallpaper)}
      ${paper?paperInfo(paper):`<small>${t("未配置壁纸","No wallpaper configured")}</small>`}</section>`;
  }).join("");
  const unmatched=d.wallpapers.filter(p=>!d.screens.some(s=>s.id===p.display));
  return `<div class="template-overview"><h3>${t("桌面布局与壁纸","Layout and wallpaper")}</h3>
    ${screens||`<p>${t("未记录显示器布局","No display layout recorded")}</p>`}
    ${unmatched.map(p=>`<section>${t("显示器","Display")} ${h(p.display)}${paperInfo(p)}</section>`).join("")}
    </div><div class="template-parameters"><h3>${t("组件与参数","Widgets and settings")} · ${d.components.length}</h3>
    ${d.components.map(component).join("")||`<p>${t("未配置组件","No widgets configured")}</p>`}</div>`;
}

export function showTemplateDetails(item,wallpaper,send) {
  if(!item)return;
  const dialog=document.createElement("dialog");
  dialog.className="template-dialog template-detail";
  dialog.setAttribute("aria-labelledby","desktop-detail-title");
  dialog.innerHTML=`<header><div><small>${t("桌面详情","Desktop details")}</small><h2 id="desktop-detail-title">${h(item.name)}</h2></div>
    <button type="button" aria-label="${t("关闭","Close")}" autofocus>×</button></header>
    <div class="template-detail-body">${detailContent(item,wallpaper)}</div>
    <div class="template-bar"><small>${taskInfo(item)}${item.todos?t("，应用会替换本地待办",", replaces local tasks on apply"):""}</small>
      <button type="button" data-template-action="export">${t("导出 ZIP","Export ZIP")}</button>
      <button type="button" data-template-action="apply">${t("应用到桌面","Apply to desktop")}</button></div>`;
  dialog.querySelector("header button").onclick=()=>dialog.close();
  const components=dialog.querySelectorAll(".template-parameters details");
  for(const mark of dialog.querySelectorAll("[data-component-index]")){
    mark.onclick=()=>{
      const target=components[mark.dataset.componentIndex];
      for(const entry of components)entry.open=entry===target;
      target.querySelector("summary").focus({preventScroll:true});
      target.scrollIntoView({block:"nearest"});
    };
  }
  for(const button of dialog.querySelectorAll("[data-template-action]")){
    button.onclick=()=>{if(send(button.dataset.templateAction,{id:item.id}))dialog.close();};
  }
  dialog.onclose=()=>dialog.remove();
  document.body.append(dialog);
  dialog.showModal();
}
