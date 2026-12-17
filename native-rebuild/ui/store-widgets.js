import {escapeHTML as h} from './dom.js';
import {t} from './localization.js';
import {previewPaint,smoothPreviewPaint} from './page-motion.js';

const ranges={size:[160,320,' px'],opacity:[10,100,'%'],scale:[50,150,'%'],barWidth:[2,24,' px'],barGap:[0,12,' px']};
const materials=()=>({'liquid-glass':t('液态玻璃','Liquid glass'),'frosted-glass':t('磨砂玻璃','Frosted glass'),acrylic:t('亚克力','Acrylic'),none:t('无底板','None')});
const labels=()=>({size:t('卡片尺寸','Card size'),material:t('背景材质','Material'),color:t('组件颜色','Color'),highlight:t('强调色','Accent'),opacity:t('不透明度','Opacity'),locked:t('锁定位置','Lock position'),scale:t('组件大小','Scale'),barWidth:t('音柱宽度','Bar width'),barGap:t('音柱间距','Bar gap')});
export const widgetKind=p=>({clock:t('时钟','Clock'),calendar:t('日历','Calendar'),spectrum:t('音频频谱','Spectrum')})[p.kind];
export function validOptions(options) {
  return !!options && typeof options==='object' && !Array.isArray(options) && typeof options.locked==='boolean' &&
    Object.entries(options).every(([key,v])=>{
      if(Object.hasOwn(ranges,key))return Number.isInteger(v)&&v>=ranges[key][0]&&v<=ranges[key][1];
      if(key==='color'||key==='highlight')return typeof v==='string'&&/^#[0-9a-f]{6}$/i.test(v);
      if(key==='material')return typeof v==='string'&&Object.hasOwn(materials(),v);
      return key==='locked';
    });
}
export function validWidget(p) {
  const styles={clock:['digitalCard','analogMinimal'],calendar:['grid','tile'],spectrum:['blocks','waves']};
  if(!Object.hasOwn(styles,p.kind)||!styles[p.kind].includes(p.style)||!validOptions(p.options))return false;
  const keys=p.kind==='spectrum'?['scale','barWidth','barGap','locked',...(p.style==='blocks'?['color','opacity']:[])]:
    ['size','material','color','locked',p.kind==='clock'?'opacity':'highlight'];
  return keys.length===Object.keys(p.options).length&&keys.every(k=>Object.hasOwn(p.options,k));
}
function face(style,o) {
  if(style==='digitalCard')return `<text y="36" font-size="58" font-weight="600" letter-spacing="-2">10:24</text><text y="-35" font-size="15" opacity=".8">${t('3月16日 星期一','Mar 16 · Monday')}</text>`;
  if(style==='analogMinimal')return Array.from({length:12},(_,i)=>`<path d="M0 -83V${i%3?-73:-68}" stroke="currentColor" stroke-width="${i%3?2:4}" transform="rotate(${i*30})"/>`).join('')+
    '<path d="M-37 -22L0 0L43 -44" fill="none" stroke="currentColor" stroke-width="6" stroke-linecap="round"/><path d="M0 0L33 57" stroke="#ff7657" stroke-width="2"/><circle r="5"/>';
  if(style==='tile')return `<text y="-47" font-size="22" font-weight="600" fill="${o.highlight}">${t('星期一','MONDAY')}</text><text y="45" font-size="106" font-weight="600">16</text><text y="74" font-size="17">${t('三月','March')}</text>`;
  return `<text y="-65" font-size="19" font-weight="700" fill="${o.highlight}">${t('三月','March')}</text>`+
    [...t('日一二三四五六','SMTWTFS')].map((s,i)=>`<text x="${(i-3)*24}" y="-39" font-size="12" opacity=".7">${s}</text>`).join('')+
    Array.from({length:31},(_,i)=>`<g transform="translate(${(i%7-3)*24} ${Math.floor(i/7)*24-15})">${i===15?`<circle cy="-5" r="11" fill="${o.highlight}"/>`:''}<text font-size="13">${i+1}</text></g>`).join('');
}
function spectrum(o) {
  const width=o.scale*3.7,step=(o.barWidth+o.barGap)*.54,count=Math.floor(width/step);
  return Array.from({length:count},(_,i)=>{
    const x=(i-count/2)*step, ratio=i/count;
    const amp=(.5+.23*Math.sin(23*ratio)+.13*Math.sin(59*ratio)+.11*Math.cos(127*ratio))*Math.sin(Math.PI*ratio);
    const height=3+amp*o.scale*.78;
    const bar=`<rect x="${x}" y="${-height}" width="${o.barWidth*.54}" height="${height}" rx="2"/>`;
    return `<g fill="${o.color||`hsl(${ratio*270+155} 96% 73%)`}">${bar}<g transform="scale(1 ${o.color?-.42:-1})" opacity="${o.color ? 0.35 : 1}">${bar}</g></g>`;
  }).join('');
}
export function widgetPreview(p,o=p.options) {
  const audio=p.kind==='spectrum';
  const content=audio?spectrum(o):face(p.style,o);
  return `<span class="store-preview widget-preview" aria-hidden="true"><img src="assets/store/${h(p.art)}.jpg" alt="" draggable="false">
    ${audio?'':`<span class="widget-panel" data-material="${o.material}" style="width:${o.size/7.2}%"></span>`}
    <svg viewBox="-300 -168.75 600 337.5" text-anchor="middle" style="color:${o.color||'white'}" fill="currentColor">
      <g opacity="${(o.opacity??100)/100}" transform="scale(${audio?1:o.size/240})">${content}</g>
      ${o.locked?'<g transform="translate(265 -137)" fill="none" stroke="white" stroke-width="3"><rect x="-9" width="18" height="15" rx="3"/><path d="M-6 0v-5a6 6 0 0 1 12 0v5"/></g>':''}
    </svg></span>`;
}
export function widgetControls(p,values) {
  return Object.keys(p.options).map(key=>{
    const value=values[key],attr=`data-option="${key}"`,name=labels()[key];
    let input;
    if(key==='locked')input=`<input ${attr} type="checkbox" role="switch" ${value?'checked':''}>`;
    else if(key==='material')input=`<select ${attr}>${Object.entries(materials()).map(([id,label])=>`<option value="${id}" ${id===value?'selected':''}>${label}</option>`).join('')}</select>`;
    else if(key==='color'||key==='highlight')input=`<span class="widget-color"><output>${value.toUpperCase()}</output><input ${attr} type="color" value="${value}"></span>`;
    else {
      const [min,max,unit]=ranges[key];
      input=`<input ${attr} type="range" min="${min}" max="${max}" value="${value}"><output>${value}${unit}</output>`;
    }
    return `<label><span>${name}</span>${input}</label>`;
  }).join('');
}
export function widgetDetails(p,values) {
  return `<div class="store-overview">${widgetPreview(p,values)}<h2 id="store-title">${h(t(p.name,p.en))}</h2>
    <small>${widgetKind(p)} · ${t('作者','By')} ${h(p.author)}</small><p>${h(t(p.intro,p.introEn))}</p></div>
    <div class="store-specs"><h3>${t('可调选项','Customize')}</h3><small>${t('调节时实时预览，示例壁纸仅供参考。','Preview changes here. The wallpaper is for illustration only.')}</small>
    <fieldset class="widget-editor">${widgetControls(p,values)}</fieldset><button class="widget-reset" data-buy="reset">${t('恢复作者默认值','Reset to creator defaults')}</button></div>`;
}
export function editWidget(dialog,p,values,input) {
  const paint=input.type==='color'||input.dataset.option==='material'?
    previewPaint(dialog.querySelector('.widget-panel')):null;
  const key=input.dataset.option;
  values[key]=input.type==='checkbox'?input.checked:input.type==='range'?input.valueAsNumber:input.value;
  const output=input.closest('label').querySelector('output');
  if(output)output.textContent=input.type==='color'?input.value.toUpperCase():input.value+ranges[key][2];
  dialog.querySelector('.widget-preview').outerHTML=widgetPreview(p,values);
  smoothPreviewPaint(dialog.querySelector('.widget-panel'),paint);
}
