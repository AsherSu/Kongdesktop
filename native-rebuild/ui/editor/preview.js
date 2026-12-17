import {escapeHTML as h} from '../dom.js';
import {t,getLanguage} from '../localization.js';
import {wallpaperAssetPreferredUrl,wallpaperThumbnailUrl} from '../wallpapers.js';

const titles={
  clock:['时钟','Clock'],calendar:['日历','Calendar'],weather:['天气','Weather'],today:['今日待办','Tasks'],
  island:['灵动岛','Dynamic Island'],performance:['性能监控','Performance'],spectrum:['音频频谱','Spectrum'],
  dock:['Dock 栏','Dock'],taskbar:['任务栏','Taskbar'],icons:['桌面图标','Desktop icons'],music:['桌面音乐','Music'],
  organizer:['图标收纳','Organizer'],almanac:['黄历','Almanac'],countdown:['倒数日','Countdown'],
  pomodoro:['番茄钟','Focus timer'],moments:['时光','Moments'],widgets:['桌面组件','Widgets']
};
export const kindFor=id=>({dynamicIsland:'island',todayTodo:'today',musicDesktop:'music'})[id]||id;
export const componentName=c=>t(...(titles[c.kind]||[c.kind,c.kind]))+(c.index?` · ${c.index+1}`:'');
export const isActive=c=>c.enabled!==false&&!c.paused;
export const firstScreen=d=>d.screens.find(s=>s.primary)||d.screens[0];
export const wallpaperFor=(d,s)=>d.wallpapers.find(p=>p.display===s?.id)||(!s&&d.wallpapers[0]);
export function previewImage(p,wallpaper){
  if(!p)return '';
  if(p.thumbnail&&/^[\w+/]+=*$/.test(p.thumbnail))return `data:image/jpeg;base64,${p.thumbnail}`;
  if(p.art&&/^[a-z]+$/.test(p.art))return `assets/store/${p.art}.jpg`;
  const entry=wallpaper.library.find(w=>w.id===p.id)||wallpaper.catalog.find(w=>w.id===p.id||w.libraryId===p.id);
  return wallpaperAssetPreferredUrl(wallpaperThumbnailUrl(entry));
}
export function colorValue(value,fallback='#f7f5e9'){
  if(Number.isInteger(value))return '#'+(value&0xffffff).toString(16).padStart(6,'0');
  return typeof value==='string'&&/^#[0-9a-f]{6}([0-9a-f]{2})?$/i.test(value)?value:fallback;
}
export function materialName(value){
  return typeof value==='number'?['none','liquid-glass','frosted-glass','acrylic'][value]||'none':value;
}
const clamp=(n,lo,hi)=>Math.max(lo,Math.min(hi,n));
const number=(v,def)=>Number.isFinite(v)?v:def;
const svg=(w,height,inner)=>`<svg viewBox="0 0 ${w} ${height}" aria-hidden="true" fill="currentColor" font-family="Segoe UI,Microsoft YaHei UI,sans-serif" text-anchor="middle">${inner}</svg>`;
const text=(x,y,size,value,attr='')=>`<text x="${x}" y="${y}" font-size="${size}" ${attr}>${h(value)}</text>`;
const stroke=(path,w=4)=>`<path d="${path}" stroke="currentColor" stroke-width="${w}" fill="none" stroke-linecap="round" stroke-linejoin="round"/>`;
const repeat=(count,render)=>Array.from({length:count},(_,i)=>render(i)).join('');
const dateParts=now=>{
  const month=now.getMonth(),year=now.getFullYear(),day=now.getDate();
  return {month,year,day,date:now.toLocaleDateString(getLanguage(),{month:'short',day:'numeric',weekday:'short'}),
    time:[now.getHours(),now.getMinutes()].map(n=>String(n).padStart(2,'0')).join(':')};
};
const dockArt=[
  'M8 8h9v9H8zM23 8h9v9h-9zM8 23h9v9H8zM23 23h9v9h-9z',
  'M6 11h10l4 4h14v15H6z','M17 28V12l13-3v15M17 28a5 4 0 1 1-10 0a5 4 0 1 1 10 0M30 24a5 4 0 1 1-10 0a5 4 0 1 1 10 0',
  'M7 8h26v24H7zM7 27l8-9 7 7 5-5 6 7M24 14h1','M8 10h24v22H8zM8 17h24M14 7v6M26 7v6M14 23h1M20 23h1M26 23h1',
  'M32 20a12 12 0 1 1-24 0a12 12 0 1 1 24 0M20 12v8l6 3'
];
function dockIcons(c){
  const gap=clamp(number(c.iconSpacing,10),0,40),scale=clamp(number(c.iconScale,100),50,180)/100;
  const span=40*scale+gap;
  return repeat(6,i=>`<g transform="translate(${200-3*span+i*span+gap/2} ${45-20*scale}) scale(${scale})">
    <rect width="40" height="40" rx="9" opacity=".9" fill="${['#efe9d7','#92b5a1','#cd8466','#89a9c1','#eee4d5','#71998b'][i]}"/>
    <g color="${i%4?'#fffdf6':'#354039'}">${stroke(dockArt[i],2.3)}</g></g>`);
}
function wave(c,w,height){
  const bar=clamp(number(c.barWidth,6),2,24),gap=clamp(number(c.barGap,4),0,20);
  const count=Math.max(1,Math.floor((w-36)/(bar+gap)));
  return repeat(count,i=>{
    const a=height*(.12+.55*Math.abs(Math.sin(i*.35)+.37*Math.sin(i*1.1))*Math.sin(Math.PI*i/count));
    const x=18+i*(bar+gap);
    if(c.style==='blocks')return repeat(Math.ceil(a/10),j=>`<rect x="${x}" y="${height-12-j*10}" width="${bar}" height="8" rx="1"/>`);
    return `<rect x="${x}" y="${c.style==='waves'?(height-a)/2+10*Math.sin(i*.15):height-a-8}" width="${bar}" height="${a}" rx="${c.style==='waves'?bar/2:2}"/>`;
  });
}
function clockFace(c,now,time,date){
  if(String(c.style).startsWith('analog')){
    const dial=c.style==='analogClassic'?repeat(12,i=>{
      const angle=i*Math.PI/6;
      return text(100+64*Math.sin(angle),105-64*Math.cos(angle),15,i||12);
    }):'';
    const border=c.style==='analogSquare'?'<rect x="9" y="9" width="182" height="182" rx="28" fill="none" stroke="currentColor" stroke-width="3"/>':'';
    return svg(200,200,border+dial+
      repeat(12,i=>`<g transform="rotate(${i*30} 100 100)">${stroke(`M100 14v${i%3?6:10}`,i%3?2:4)}</g>`)+
      `<g transform="rotate(${(now.getHours()%12)*30+now.getMinutes()/2} 100 100)">${stroke('M100 100V55',7)}</g>
      <g transform="rotate(${now.getMinutes()*6} 100 100)">${stroke('M100 100V32',5)}</g><circle cx="100" cy="100" r="5"/>`);
  }
  const seconds=time+':'+String(now.getSeconds()).padStart(2,'0');
  if(c.style==='simple')return svg(400,190,text(200,53,23,date)+text(200,133,70,seconds));
  if(c.style==='largeDate')return svg(400,190,text(200,105,81,seconds,'letter-spacing="-3"')+text(200,147,25,date));
  if(['welfare','mond','insideDream'].includes(c.style)){
    const day=now.toLocaleDateString('en-US',{weekday:'long'});
    const timeLabel=c.style==='mond'?`− ${time} −`:c.style==='insideDream'?`${now.getHours()%12||12}${time.slice(2)} | ${now.getHours()<12?'AM':'PM'}`:time;
    return svg(400,190,text(200,52,c.style==='mond'?24:34,c.style==='mond'?day.toUpperCase():day,
      c.style==='mond'?'letter-spacing="7"':'font-family="Georgia,serif" font-style="italic"')+
      text(200,117,c.style==='insideDream'?50:63,timeLabel)+text(200,155,19,date));
  }
  return svg(200,175,(c.style==='cityCard'?text(100,35,18,t('本地时间','Local time')):'')+
    text(100,98,63,time,'font-weight="500" letter-spacing="-3"')+text(100,131,16,date,'opacity=".89"'));
}

function monthGrid(now,accent){
  const {year,month,day}=dateParts(now),start=new Date(year,month,1).getDay();
  return text(100,27,17,now.toLocaleDateString(getLanguage(),{month:'long',year:'numeric'}),'font-weight="600"')+
    repeat(7,i=>text(22+i*26,53,12,t('日一二三四五六','SMTWTFS')[i],'opacity=".68"'))+
    repeat(new Date(year,month+1,0).getDate(),i=>{
      const x=22+((i+start)%7)*26,y=75+Math.floor((i+start)/7)*21;
      return (i+1===day?`<circle cx="${x}" cy="${y-5}" r="10" fill="${accent}"/>`:'')+text(x,y,12,i+1);
    });
}

function conditions(c){
  const icon=`<circle cx="103" cy="68" r="31" fill="#f1c490"/>${stroke('M66 139a24 24 0 1 1 9-46a39 39 0 0 1 77 4a21 21 0 1 1 0 42z',7)}`;
  const caption=c.city&&c.city!=='auto'&&!String(c.city).startsWith('geo:')?String(c.city).slice(0,12):t('多云  ·  12° / 21°','Cloudy  ·  12° / 21°');
  switch(String(c.style)){
    case '2':return svg(400,190,`<g transform="translate(200 0)">${icon}</g>`+text(108,105,74,'18°')+text(106,146,18,caption));
    case '3':return svg(400,190,text(100,86,70,'18°')+text(105,128,17,caption)+repeat(3,i=>text(228+i*60,71,16,`${12+i*3}:00`)+text(228+i*60,119,24,`${[18,20,15][i]}°`)));
    case '4':return svg(400,190,`<g transform="translate(25 -16) scale(.7)">${icon}</g>`+text(100,145,42,'18°')+text(262,65,18,caption)+stroke('M180 115l46-19 44 14 40-5 42 29',4));
    default:return svg(400,190,icon+text(272,105,76,'18°')+text(265,148,20,caption));
  }
}

// The editor only receives appearance metadata. Task text, paths and media
// from private packages never become part of these illustrations.
export function face(c,now=new Date()){
  const {day,month,year,date,time}=dateParts(now);
  switch(c.kind){
    case 'clock':return clockFace(c,now,time,date);
    case 'calendar':{
      const accent=colorValue(c.highlightColor,'#d89572');
      if(c.theme==='tile')return svg(200,200,text(100,46,24,now.toLocaleDateString(getLanguage(),{weekday:'short'}),`fill="${accent}"`)+text(100,140,100,day)+text(100,174,18,now.toLocaleDateString(getLanguage(),{month:'long'})));
      if(['countdown','remaining'].includes(c.theme))return svg(200,200,text(100,45,17,c.theme==='remaining'?t('今日剩余','Remaining today'):t('春节倒计时','Spring Festival'))+
        text(100,128,64,c.theme==='remaining'?`${Math.ceil(100*(1440-now.getHours()*60-now.getMinutes())/1440)}%`:'24',`fill="${accent}"`)+
        text(100,164,16,c.theme==='remaining'?date:t('天 · 示例','days · sample')));
      if(c.theme==='island')return svg(400,190,text(200,58,23,date)+repeat(7,i=>text(47+i*51,125,21,new Date(year,month,day+i-now.getDay()).getDate(),i===now.getDay()?`fill="${accent}"`:'')));
      const grid=monthGrid(now,accent);
      if(['spacious','split','todo'].includes(c.theme)){
        const label=text(100,124,82,day,`fill="${accent}"`)+text(100,158,19,now.toLocaleDateString(getLanguage(),{weekday:'long'}));
        const extra=c.theme==='todo'?`<g transform="translate(415 0)">${tasks()}</g>`:'';
        return svg(extra?820:410,200,`<g transform="translate(${c.theme==='split'?210:0} 0)">${label}</g><g transform="translate(${c.theme==='split'?0:210} 0)">${grid}</g>`+extra);
      }
      return svg(200,200,grid);
    }
    case 'island':return svg(260,48,`<g transform="translate(15 3)">${stroke(dockArt[2],3)}</g><g transform="translate(151 4)" color="#b1ceaa">${wave({barWidth:4,barGap:4},110,40)}</g>`);
    case 'dock':return svg(400,90,dockIcons(c));
    case 'taskbar':return svg(540,80,`<g transform="translate(52 0) scale(.88)">${dockIcons(c)}</g>`+text(485,46,17,time));
    case 'icons':return svg(280,125,repeat(6,i=>`<g transform="translate(${29+i%3*92} ${12+Math.floor(i/3)*60})">${stroke(dockArt[i],2)}</g>`));
    case 'organizer':case 'widgets':return svg(400,138,`<g transform="translate(0 12)">${dockIcons(c)}</g>`+(c.showNames?repeat(6,i=>text(200+(i-2.5)*(40*c.iconScale/100+c.iconSpacing),103,10,['Start','Files','Music','Gallery','Date','Time'][i])):''));
    case 'spectrum':return svg(440,126,wave(c,440,126));
    case 'weather':return conditions(c);
    case 'today':return svg(400,190,tasks());
    case 'performance':
      if(String(c.style)==='2')return svg(190,190,repeat(3,i=>text(52,48+i*53,16,['CPU','GPU','RAM'][i])+text(130,48+i*53,22,['32%','18%','62%'][i])));
      if(String(c.style)==='3')return svg(190,190,`<circle cx="95" cy="95" r="66" fill="none" stroke="currentColor" stroke-width="9" stroke-dasharray="292 128"/>`+text(95,86,16,'CPU')+text(95,121,33,'32%'));
      return svg(400,190,repeat(3,i=>text(80+i*124,65,18,['CPU','GPU','RAM'][i],'opacity=".75"')+text(80+i*124,119,35,['32%','18%','62%'][i])));
    case 'pomodoro':
      if(String(c.style)==='2')return svg(190,190,`<circle cx="95" cy="95" r="76" fill="none" stroke="currentColor" stroke-width="6" stroke-dasharray="424 58"/>`+text(95,105,34,`${String(c.focus??25).padStart(2,'0')}:00`));
      return svg(400,190,`<circle cx="97" cy="95" r="53" fill="none" stroke="currentColor" stroke-width="8" stroke-dasharray="278 56"/>`+
      text(261,103,57,`${String(c.focus??25).padStart(2,'0')}:00`)+text(259,139,19,t('专注时间','Focus')));
    case 'music':return svg(400,190,`<circle cx="93" cy="94" r="62" opacity=".16"/><g transform="translate(53 54) scale(2)">${stroke(dockArt[2],2.5)}</g>`+text(263,87,29,'Morning')+text(264,124,18,'02:18  /  04:16','opacity=".7"'));
    case 'countdown':{
      const up=c.countUp||c.mode==='up',width=String(c.style||1)==='1'?400:190,reverse=String(c.style)==='3';
      return svg(width,190,text(width/2,reverse?138:61,20,up?t('已经过去','Elapsed'):t('倒数日','Countdown'))+
        text(width/2,reverse?90:128,41,t('24 天','24 days'),`fill="${colorValue(c.accent)}"`));
    }
    case 'moments':return svg(400,190,'<circle cx="250" cy="60" r="30" opacity=".85"/><path d="M0 166L100 53L200 134L314 85L400 134V190H0Z" opacity=".6"/>');
    case 'almanac':return svg(400,190,text(200,85,36,date)+text(200,133,21,t('宜　读书　会友','Read  ·  Meet friends'),'opacity=".8"'));
    default:return svg(400,190,text(200,106,25,componentName(c)));
  }
}

function tasks(){
  return text(34,43,21,t('今日待办','Today'),'text-anchor="start"')+
    repeat(3,i=>`<circle cx="44" cy="${76+i*36}" r="9" stroke="currentColor" stroke-width="2" fill="${i?'none':'currentColor'}"/><rect x="72" y="${72+i*36}" width="${[245,180,210][i]}" height="9" rx="4" opacity="${i?'.7':'.4'}"/>`);
}

export function artwork(c){
  const tone=colorValue(c.textColor??c.color);
  const panel=colorValue(c.panelColor,'#1e312a');
  let material=materialName(c.material??(c.kind==='spectrum'?'none':'frosted-glass'));
  if(c.kind==='island'&&(c.material===undefined||material==='none'))material='solid';
  if(c.kind==='taskbar')material=c.transparentTaskbar||c.transparent?'none':'solid';
  if(c.kind==='icons')material='none';
  const wide=c.kind==='clock'&&['welfare','mond','insideDream','simple','largeDate'].includes(c.style)||
    c.kind==='calendar'&&['spacious','split','todo','island'].includes(c.theme);
  const alpha=clamp(number(c.alpha,255),0,255)/255;
  const hover=c.kind==='island'&&(c.hover||c.hoverExpand);
  const delay=clamp(number(c.hoverDelayMs,300),100,1000);
  return `<span class="kd-piece" data-material="${h(material)}" data-wide="${wide}" data-shape="${c.kind==='island'&&c.shape!=='standard'?'capsule':'rounded'}"
    ${hover?'data-expand':''} style="--kd-delay:${delay}ms;--kd-panel:${panel};color:${tone};opacity:${alpha}">${face(c)}</span>`;
}
export function illustration(id,prefs={}){
  const kind=kindFor(id);
  const color=({clock:'#a7b99e',calendar:'#cab39e',today:'#a9bdb5',weather:'#a4b8c1',island:'#9aad9e',
    dock:'#cfbda5',music:'#bba89a',moments:'#a4b6a0',performance:'#b1b9a1',organizer:'#b7afa1',taskbar:'#9eafb2'})[kind]||'#b9baa6';
  return `<span class="kd-illustration" data-art="${h(kind)}" style="--kd-tile:${color}" aria-hidden="true">${artwork({...prefs,kind,material:kind==='spectrum'?'none':'frosted-glass'})}</span>`;
}

export function currentDesktop(state){
  const paper=state.wallpaper.displays.find(d=>d.primary&&d.wallpaperId)||state.wallpaper.displays.find(d=>d.wallpaperId);
  const entry=state.wallpaper.library.find(w=>w.id===paper?.wallpaperId);
  const source=wallpaperAssetPreferredUrl(wallpaperThumbnailUrl(entry));
  const active=Object.keys(titles).map(kind=>{
    const key=({island:'dynamicIsland',today:'todayTodo',music:'musicDesktop'})[kind]||kind;
    return state[key]?.enabled?{...state[key],kind}:null;
  }).filter(Boolean);
  const names=active.map(componentName);
  const summary=names.length?names.slice(0,5).join(t('、',', '))+(names.length>5?' …':''):t('尚未启用桌面组件','No widgets enabled');
  return `<section class="kd-current"><div class="kd-current-art">
    <img src="${h(source||'assets/store/mist.jpg')}" alt="">
    ${active.slice(0,4).map(c=>artwork(c)).join('')}
    <small>${source?t('布局示意','Layout preview'):t('示例背景','Sample backdrop')}</small></div>
    <div class="kd-current-copy"><span class="kd-live">${t('当前桌面','Current desktop')}</span>
    <h2>${h(entry?.title||t('系统桌面','System desktop'))}</h2><p>${h(summary)}</p>
    <button class="kd-primary" data-view="desktopDesign">${t('调节桌面','Customize desktop')} <span aria-hidden="true">→</span></button></div></section>`;
}
