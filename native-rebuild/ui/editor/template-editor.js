import {arrow,escapeHTML as h} from '../dom.js';
import {t} from '../localization.js';
import {artwork,firstScreen,componentName,isActive,previewImage,wallpaperFor} from './preview.js';
import {changeStyle,componentChanges,geometry,inspector,movable,ownerScreen,setPosition} from './parameters.js';
import {inputValue,showWorkspace} from './workspace.js';
import {closeDialog,previewPaint,smoothPreviewPaint} from '../page-motion.js';

const defaultScreen={id:'',primary:true,w:1920,h:1080,dpi:96,x:0,y:0};
const materialCodes=['none','liquid-glass','frosted-glass','acrylic'];
const button=(text,attrs,cls='kd-button')=>`<button type="button" class="${cls}" ${attrs}>${text}</button>`;
const stageStyle=(c,s,i)=>{
  const box=geometry(c,s,i);
  return `left:${100*(box.x-s.x)/s.w}%;top:${100*(box.y-s.y)/s.h}%;width:${100*box.w/s.w}%;height:${100*box.h/s.h}%`;
};
const fallbackName=item=>`${item.name.slice(0,52)} · ${t('副本','Copy')}`;

// The library, publish form and local store all show the same primary display.
export function templatePreview(details,wallpaper={library:[],catalog:[]}){
  const screen=firstScreen(details)||defaultScreen;
  const paper=wallpaperFor(details,firstScreen(details));
  const url=previewImage(paper,wallpaper);
  const marks=details.components.map((c,i)=>{
    if(!isActive(c)||details.screens.length&&ownerScreen(c,details)!==screen)return '';
    return `<span class="kd-thumb-piece" style="${stageStyle(c,screen,i)}">${artwork(c)}</span>`;
  }).join('');
  return `<span class="template-layout kd-thumbnail store-preview" aria-hidden="true">
    ${url?`<img loading="lazy" draggable="false" alt="" src="${h(url)}" style="object-fit:${paper.fit}">`:''}${marks}</span>`;
}

// The same editor is mounted in a catalog dialog and for an owned package.
// Drafts only contain the public, display-only snapshot from the native host.
export function openTemplateEditor(item,wallpaper,send,{store=false,owned=true}={}){
  const dialog=document.createElement('dialog');
  dialog.className='kd-studio template-detail'+(store?' store-dialog':'');
  dialog.setAttribute('aria-labelledby','kd-editor-title');
  const original=item.details;
  const draft=structuredClone(original);
  const pieces=draft.components;
  const screens=draft.screens;
  if(!screens.length)screens.push(defaultScreen);
  let screen=firstScreen(draft),selected=pieces.findIndex(c=>isActive(c)&&ownerScreen(c,draft)===screen);
  if(selected<0&&pieces.length)selected=0;
  let drag=null,busy=false,clean=false;
  const $=selector=>dialog.querySelector(selector);
  const selectedPiece=()=>pieces[selected];
  const papers=new Map();
  const library=wallpaper.library.filter(w=>!w.missing);
  const changes=()=>componentChanges(original.components,pieces);
  const dirty=()=>!clean&&Boolean(papers.size||changes().length);
  dialog.innerHTML=`<header class="kd-studio-head">
    ${button(arrow,`data-close aria-label="${t('返回','Back')}"`)}
    <div class="kd-editor-name"><h2 id="kd-editor-title">${h(item.name)}</h2><small>${store?h(item.author)+' · ':''}${t('模板调节','Template editor')}</small></div>
    <div class="kd-edit-actions" ${owned?'':'hidden'}>
      ${button(t('导出原件','Export original'),'data-template-action="export"')}
      ${button(t('另存副本','Save a copy'),'data-save-copy')}
      ${button(t('应用模板','Apply template'),'data-template-action="apply"','kd-primary')}
    </div></header>
    <section class="kd-workspace"><div class="kd-compose">
      <div class="kd-stage-head"><strong>${t('桌面效果','Desktop preview')}</strong>
      ${screens.length>1?`<select data-screen aria-label="${t('显示器','Display')}">${screens.map((s,i)=>`<option value="${i}">${t('显示器','Display')} ${i+1}${s.primary?t(' · 主屏',' · Main'):''}</option>`).join('')}</select>`:''}
      <span class="kd-live">${t('实时预览','Live preview')}</span></div>
      <div class="kd-stage-wrap"><div class="kd-stage" data-stage><img alt="" draggable="false"><div class="kd-surface"></div></div></div>
      <div class="kd-geometry"><span data-resolution></span><span data-status aria-live="polite"></span></div>
      <section class="kd-chip-section"><h3>${t('模板使用的组件','Included widgets')} <small>${pieces.length}</small></h3><div class="kd-chips"></div></section>
      <div class="kd-paper-options"></div>
      ${item.todos?`<p class="kd-task-warning">${t(`此模板含 ${item.count} 条待办，应用后会替换本地待办。`,`Applying replaces local tasks with ${item.count} tasks.`)}</p>`:''}
      ${item.intro?`<p class="kd-meta">${h(item.intro)}</p>`:''}
    </div><aside class="kd-inspector"></aside></section>
    <form class="kd-save-form" hidden><label>${t('模板名称','Template name')}<input name="name" maxlength="60" required></label>
      ${button(t('取消','Cancel'),'data-cancel-save')}<button type="submit" class="kd-primary"></button></form>
    ${store?'<footer></footer>':''}`;

  function status(text){
    $('[data-status]').textContent=text;
    $('[data-template-action=apply]').textContent=dirty()?t('保存并应用','Save & apply'):t('应用模板','Apply template');
  }
  function resetStatus(){
    const c=selectedPiece();
    status(dirty()?t('有未保存的调整','Unsaved changes'):c&&movable(c)&&!c.locked?t('拖动组件可调整位置','Drag to reposition'):t('布局示意','Layout preview'));
  }
  function drawBackground(){
    const current=wallpaperFor(draft,screen);
    const img=$('[data-stage] img');
    const url=previewImage(current,wallpaper);
    if(url)img.src=url;else img.removeAttribute('src');
    img.hidden=!url;
    img.style.objectFit=current?.fit||'cover';
    img.alt=current?.title||'';
    $('[data-stage]').style.aspectRatio=`${screen.w}/${screen.h}`;
    $('[data-stage]').style.setProperty('--kd-ratio',screen.w/screen.h);
    $('[data-resolution]').textContent=`${screen.w} × ${screen.h}  ·  ${Math.round(screen.dpi/96*100)}%${!url?t('  ·  示例背景','  ·  Sample background'):''}`;
    if($('[data-screen]'))$('[data-screen]').value=screens.indexOf(screen);
    const paper=wallpaperFor(original,screen);
    const change=papers.get(screen.id);
    $('.kd-paper-options').innerHTML=!original.screens.length||(!paper&&!library.length)?'':
      `<label>${t('模板壁纸','Wallpaper')}<select data-paper>
        <option value="">${h(paper?.title||t('保留原设置','Keep original'))}</option>
        ${library.map(w=>`<option value="${h(w.id)}" ${change?.id===w.id?'selected':''}>${h(w.title)}</option>`).join('')}
      </select></label>${current?`<label>${t('显示方式','Fit')}<select data-fit>
        <option value="cover">${t('填充','Cover')}</option><option value="contain" ${current.fit==='contain'?'selected':''}>${t('适应','Contain')}</option></select></label>`:''}`;
  }
  function drawPieces(){
    $('.kd-surface').innerHTML=pieces.map((c,i)=>{
      if(!isActive(c)||ownerScreen(c,draft)!==screen)return '';
      return `<button type="button" class="kd-node" data-component-index="${i}" style="${stageStyle(c,screen,i)}"
        aria-pressed="${i===selected}" aria-label="${h(componentName(c))}" data-draggable="${movable(c)&&!c.locked}">${artwork(c)}</button>`;
    }).join('');
  }
  function drawChips(){
    $('.kd-chips').innerHTML=pieces.map((c,i)=>button(`<span>${i+1}</span>${h(componentName(c))}${!isActive(c)?` · ${t('关','Off')}`:''}`,
      `data-piece="${i}" aria-pressed="${i===selected}"`)).join('');
  }
  function drawInspector(){
    $('.kd-inspector').innerHTML=inspector(selectedPiece(),screen,selected);
  }
  function refresh(){
    drawBackground();drawPieces();drawChips();drawInspector();resetStatus();
  }
  function select(i){
    selected=i;
    const owner=ownerScreen(pieces[i],draft);
    if(owner!==screen){screen=owner;drawBackground();drawPieces();}
    for(const el of dialog.querySelectorAll('[data-component-index],[data-piece]'))
      el.setAttribute('aria-pressed',String(+(el.dataset.componentIndex??el.dataset.piece)===i));
    drawInspector();
    $('.kd-inspector').scrollTop=0;
    resetStatus();
  }
  function setBusy(value){
    busy=value;
    dialog.setAttribute('aria-busy',String(value));
    $('[data-close]').disabled=value;
    for(const node of dialog.querySelectorAll('.kd-workspace,.kd-edit-actions,.kd-save-form'))node.inert=value;
    if(value)status(t('正在处理…','Working…'));
  }
  function changePaper(id,fit){
    const old=wallpaperFor(original,screen);
    const next=id?library.find(w=>w.id===id):old;
    draft.wallpapers=draft.wallpapers.filter(p=>p.display!==screen.id);
    if(next)draft.wallpapers.push(id?{id,display:screen.id,fit,title:next.title,kind:next.kind}:{...old,fit});
    if(!id&&(!old||old.fit===fit))papers.delete(screen.id);
    else papers.set(screen.id,{display:screen.id,id:id||null,fit});
    clean=false;
    drawBackground();resetStatus();
  }
  function syncCoordinates(c){
    const g=geometry(c,screen,selected);
    for(const key of ['x','y']){
      const input=$(`[data-param=${key}]`);
      if(!input)continue;
      input.max=Math.min(32767,key==='x'?g.maxX:g.maxY);
      input.value=g[key];
      $(`[data-read=${key}]`).textContent=`${input.value} px`;
    }
  }
  function update(input){
    const c=selectedPiece(),key=input.dataset.param;
    const paint=input.type==='color'||key==='material'?
      previewPaint($(`[data-component-index="${selected}"] .kd-piece`)):null;
    const value=inputValue(dialog,input);
    if(key==='style'||key==='theme')changeStyle(c,value);
    else if(key==='size'&&c.kind!=='island')c.width=c.height=value;
    else if(key==='opacity')c.alpha=Math.round(value*255/100);
    else if(key==='material'&&typeof c.material==='number')c.material=materialCodes.indexOf(value);
    else if(key==='color')c.color=parseInt(value.slice(1),16);
    else if(input.type==='color')c[key]=value+String(c[key]).slice(7);
    else if(key==='x'||key==='y'){
      const g=geometry(c,screen,selected);
      setPosition(c,screen,key==='x'?value:g.x,key==='y'?value:g.y);
    }else c[key]=value;
    if(['width','height','scale','size','theme','style'].includes(key)&&movable(c)&&!c.locked&&c.placed!==false&&c.hasPosition!==false)
      setPosition(c,screen,c.x,c.y);
    clean=false;
    if(['enabled','locked','theme','style'].includes(key)){
      drawChips();drawInspector();$(`[data-param=${key}]`)?.focus({preventScroll:true});
    }
    syncCoordinates(c);
    const node=$(`[data-component-index="${selected}"]`);
    if(!node||!isActive(c)||key==='locked')drawPieces();
    else {
      node.style.cssText=stageStyle(c,screen,selected);
      if(!['x','y'].includes(key))node.innerHTML=artwork(c);
    }
    smoothPreviewPaint($(`[data-component-index="${selected}"] .kd-piece`),paint);
    resetStatus();
  }
  function saveForm(apply){
    const form=$('form');
    form.hidden=false;
    form.dataset.apply=String(apply);
    form.elements.namedItem('name').value=fallbackName(item);
    form.querySelector('[type=submit]').textContent=apply?t('保存并应用','Save & apply'):t('保存副本','Save copy');
    form.elements.namedItem('name').select();
  }
  $('form').onsubmit=e=>{
    e.preventDefault();
    const name=e.target.elements.namedItem('name').value.trim();
    if(!name||busy||!owned)return;
    if(send('customize',{id:item.id,name,changes:changes(),papers:[...papers.values()],apply:e.target.dataset.apply==='true'})){
      setBusy(true);
    }else status(t('无法提交，请检查设置后重试','Check settings and retry'));
  };
  dialog.addEventListener('input',e=>{
    if(e.target.dataset.param&&!busy)update(e.target);
  });
  dialog.addEventListener('change',e=>{
    const input=e.target;
    if(input.matches('[data-screen]')){
      screen=screens[input.selectedIndex];
      selected=pieces.findIndex(c=>ownerScreen(c,draft)===screen);
      refresh();
    }else if(input.matches('[data-paper],[data-fit]')){
      changePaper($('[data-paper]').value,$('[data-fit]')?.value||'cover');
    }
  });
  dialog.addEventListener('click',event=>{
    const b=event.target.closest('button');
    if(!b)return;
    const a=b.dataset;
    if('close'in a){closeDialog(dialog);return;}
    if(busy)return;
    if('piece'in a)select(+a.piece);
    if('componentIndex'in a&&event.detail===0)select(+a.componentIndex);
    if('reset'in a){
      pieces[selected]=structuredClone(original.components[selected]);
      clean=false;
      screen=ownerScreen(pieces[selected],draft);
      refresh();
    }
    if('cancelSave'in a)$('form').hidden=true;
    if(!owned)return;
    if('saveCopy'in a)saveForm(false);
    if(a.templateAction==='apply'&&dirty())saveForm(true);
    else if(a.templateAction&&send(a.templateAction,{id:item.id}))dialog.close();
  });
  dialog.addEventListener('pointerdown',e=>{
    const node=e.target.closest('[data-component-index]');
    if(!node||e.button!==0||busy)return;
    select(+node.dataset.componentIndex);
    const c=selectedPiece();
    if(!movable(c)||c.locked)return;
    drag={node,id:e.pointerId,box:geometry(c,screen,selected),rect:$('.kd-surface').getBoundingClientRect(),x:e.clientX,y:e.clientY};
    node.setPointerCapture(e.pointerId);
  });
  dialog.addEventListener('pointermove',e=>{
    if(!drag||e.pointerId!==drag.id)return;
    const dx=e.clientX-drag.x,dy=e.clientY-drag.y;
    if(!drag.started&&Math.hypot(dx,dy)<2)return;
    drag.started=true;
    const c=selectedPiece();
    setPosition(c,screen,drag.box.x+dx*screen.w/drag.rect.width,drag.box.y+dy*screen.h/drag.rect.height);
    drag.node.style.cssText=stageStyle(c,screen,selected);
    clean=false;
    syncCoordinates(c);
    status(`X ${c.x}  ·  Y ${c.y} px`);
  });
  dialog.addEventListener('lostpointercapture',()=>{drag=null});
  dialog.addEventListener('keydown',e=>{
    const node=e.target.closest('[data-component-index]');
    if(!node||!['ArrowUp','ArrowDown','ArrowLeft','ArrowRight'].includes(e.key))return;
    e.preventDefault();
    select(+node.dataset.componentIndex);
    const c=selectedPiece(),g=geometry(c,screen,selected),step=e.shiftKey?10:1;
    if(!movable(c)||c.locked)return;
    setPosition(c,screen,g.x+({ArrowLeft:-step,ArrowRight:step}[e.key]||0),g.y+({ArrowUp:-step,ArrowDown:step}[e.key]||0));
    node.style.cssText=stageStyle(c,screen,selected);
    clean=false;
    syncCoordinates(c);resetStatus();
  });
  dialog.addEventListener('cancel',e=>{
    if(busy){e.preventDefault();return;}
    if(!$('form').hidden){$('form').hidden=true;e.preventDefault();}
  });
  dialog.acceptTemplateState=message=>{
    if(!dialog.open)return;
    if(message.items.some(entry=>entry.id===item.id)){
      owned=true;$('.kd-edit-actions').hidden=false;
    }
    if(!busy)return;
    setBusy(false);
    if(message.createdId||message.reopen){clean=true;dialog.close();}
    else status(message.notice||t('保存失败，请重试','Could not save. Retry.'));
  };
  refresh();
  showWorkspace(dialog);
  return dialog;
}
