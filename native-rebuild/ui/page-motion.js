const easing='cubic-bezier(.2,.8,.2,1)';
const design=['wallpaperLibrary','desktopBeauty'];
const store=['catalog','wallpapers','widgets'];
const family=view=>design.includes(view)||view==='desktopDesign'?'design':
  ['store','wallpaperOfficial'].includes(view)?'store':view;

// Only confirmed navigation changes the signature. Background snapshots and
// parameter input must not restart a page entrance.
export function mountPageMotion(content){
  const doc=content.ownerDocument,win=doc.defaultView;
  const app=content.closest('#app');
  const reduced=win.matchMedia('(prefers-reduced-motion: reduce)');
  const running=new Map();
  let previous=null,queued=false,disposed=false,searchPending=false;
  const allowed=()=>!reduced.matches&&!doc.hidden&&!app?.classList.contains('suspended')&&typeof content.animate==='function';
  function stop(){
    for(const [element,animation] of running){animation.cancel();element.removeAttribute('data-page-motion');}
    running.clear();
  }
  function play(element,kind,{x=0,y=0,duration=180}={}){
    if(!element||!allowed())return;
    element.dataset.pageMotion=kind;
    const animation=element.animate([{opacity:0,translate:`${x}px ${y}px`},{opacity:1,translate:'0 0'}],
      {duration,easing,fill:'both'});
    running.set(element,animation);
    animation.finished.then(()=>{
      if(running.get(element)!==animation)return;
      running.delete(element);element.removeAttribute('data-page-motion');animation.cancel();
    }).catch(()=>{});
  }
  function snapshot(){
    const view=doc.documentElement.dataset.shellPage;
    const section=content.querySelector('.store-tabs [aria-selected=true]')?.dataset.section||
      (view==='wallpaperOfficial'?'wallpapers':'');
    const panel=content.querySelector('.application-settings:not([hidden])')?.dataset.settingsSection||
      content.querySelector('.settings-side-nav__links [aria-selected=true]')?.dataset.tab||'';
    return {view,family:family(view),section,panel,detail:!!content.querySelector('[data-settings-scope]')};
  }
  const grid=()=>content.querySelector('.store-grid,.CardGrid,[data-wallpaper-library],.wallpaper-grid');
  function page(kind,options){
    [...content.children].filter(el=>!el.matches('.ModuleToolbar,.desktop-design-tabs,.store-tabs,[hidden]'))
      .forEach(el=>play(el,kind,options));
  }
  function sync(){
    queued=false;if(disposed)return;
    for(const [el,animation] of running)if(!el.isConnected){
      animation.cancel();el.removeAttribute('data-page-motion');running.delete(el);
    }
    const next=snapshot(),old=previous;previous=next;
    if(!allowed()){stop();searchPending=false;return;}
    if(!old?.view||!next.view){searchPending=false;return;}
    const changed=old.view!==next.view||old.section!==next.section||old.panel!==next.panel;
    if(changed){
      stop();
      if(old.family===next.family&&['design','store'].includes(next.family)&&
        (old.view!==next.view||old.section!==next.section)){
        const order=next.family==='design'?design:store;
        const from=order.indexOf(next.family==='design'?old.view:old.section);
        const to=order.indexOf(next.family==='design'?next.view:next.section);
        play(grid(),'category',{x:to>=from?10:-10,duration:160});
      }else if(old.view===next.view&&old.panel!==next.panel){
        play(content.querySelector('.application-settings__content,.settings-body'),'settings',{duration:140});
      }else if(next.view==='search')page('search',{duration:120});
      else if(next.detail&&!old.detail)page('detail',{x:18,duration:220});
      else if(old.detail&&!next.detail)page('return',{x:-18,duration:180});
      else page('page',{y:6,duration:180});
    }else if(searchPending){stop();play(grid(),'search',{duration:120});}
    searchPending=false;
  }
  const schedule=()=>{if(disposed||queued)return;queued=true;queueMicrotask(sync);};
  const observer=new win.MutationObserver(schedule);
  observer.observe(content,{childList:true,subtree:true,attributes:true,
    attributeFilter:['aria-selected','data-settings-section']});
  const routeObserver=new win.MutationObserver(schedule);
  routeObserver.observe(doc.documentElement,{attributes:true,attributeFilter:['data-shell-page']});
  if(app)routeObserver.observe(app,{attributes:true,attributeFilter:['class']});
  const search=event=>{
    if(event.target.matches('.SearchInput,.ModuleSearch')){searchPending=true;schedule();}
  };
  const preference=()=>{if(reduced.matches)stop();};
  const visibility=()=>{if(doc.hidden)stop();};
  content.addEventListener('input',search);content.addEventListener('submit',search);
  reduced.addEventListener('change',preference);doc.addEventListener('visibilitychange',visibility);
  sync();
  return {dispose(){
    disposed=true;stop();observer.disconnect();routeObserver.disconnect();
    content.removeEventListener('input',search);content.removeEventListener('submit',search);
    reduced.removeEventListener('change',preference);doc.removeEventListener('visibilitychange',visibility);
  }};
}

const dialogs=new WeakMap();
export function animateDialog(dialog){
  if(dialogs.has(dialog))return;
  const win=dialog.ownerDocument.defaultView;
  const reduced=win.matchMedia('(prefers-reduced-motion: reduce)');
  const state={animations:[],closing:false,reduced,inert:dialog.inert};
  dialogs.set(dialog,state);dialog.dataset.dialogMotion='';
  const allowed=()=>!reduced.matches&&!dialog.ownerDocument.hidden&&typeof dialog.animate==='function';
  const animate=(element,frames,duration,delay=0)=>{
    if(!element)return;
    const animation=element.animate(frames,{duration,delay,easing,fill:'both'});
    state.animations.push(animation);
    animation.finished.then(()=>animation.cancel()).catch(()=>{});
  };
  if(allowed()){
    animate(dialog,[{opacity:0,scale:dialog.matches('.kd-studio')?'.98':'.97'},{opacity:1,scale:'1'}],
      dialog.matches('.kd-studio')?220:180);
    animate(dialog.querySelector('.kd-inspector,.widget-editor'),
      [{opacity:0,translate:'10px 0'},{opacity:1,translate:'0 0'}],180,40);
  }
  const cancel=event=>{
    if(event.defaultPrevented)return;
    event.preventDefault();closeDialog(dialog);
  };
  const preference=()=>{
    if(!reduced.matches&&!dialog.ownerDocument.hidden)return;
    state.animations.forEach(a=>a.cancel());
    if(state.closing)dialog.close(state.returnValue);
  };
  dialog.addEventListener('cancel',cancel);reduced.addEventListener('change',preference);
  dialog.ownerDocument.addEventListener('visibilitychange',preference);
  dialog.addEventListener('close',()=>{
    state.animations.forEach(a=>a.cancel());
    dialog.inert=state.inert;dialog.removeAttribute('data-dialog-closing');
    dialog.removeAttribute('data-dialog-motion');
    reduced.removeEventListener('change',preference);
    dialog.ownerDocument.removeEventListener('visibilitychange',preference);
    dialog.removeEventListener('cancel',cancel);dialogs.delete(dialog);
  },{once:true});
}

export function previewPaint(element){
  if(!element)return null;
  const style=element.ownerDocument.defaultView.getComputedStyle(element);
  return {color:style.color,backgroundColor:style.backgroundColor,opacity:style.opacity};
}
export function smoothPreviewPaint(element,from){
  if(!element||!from)return;
  const win=element.ownerDocument.defaultView;
  if(win.matchMedia('(prefers-reduced-motion: reduce)').matches||element.ownerDocument.hidden||
    typeof element.animate!=='function')return;
  const to=previewPaint(element);
  if(Object.keys(from).every(key=>from[key]===to[key]))return;
  const animation=element.animate([from,to],{duration:100,easing});
  animation.finished.then(()=>animation.cancel()).catch(()=>{});
}

// Native close/focus behavior is retained after the short visual dismissal.
// Main navigation closes immediately so the next page is usable at once.
export function closeDialog(dialog,{immediate=false,returnValue=dialog.returnValue}={}){
  const state=dialogs.get(dialog);
  if(!dialog.open)return;
  if(immediate||!state||state.reduced.matches||dialog.ownerDocument.hidden||typeof dialog.animate!=='function'){
    dialog.close(returnValue);return;
  }
  if(state.closing)return;
  state.closing=true;state.returnValue=returnValue;
  const style=dialog.ownerDocument.defaultView.getComputedStyle(dialog);
  const from={opacity:style.opacity,scale:style.scale==='none'?'1':style.scale};
  state.animations.forEach(a=>a.cancel());dialog.inert=true;dialog.dataset.dialogClosing='';
  const animation=dialog.animate([from,{opacity:0,scale:'.97'}],{duration:130,easing,fill:'both'});
  state.animations.push(animation);
  animation.finished.then(()=>{if(dialog.open)dialog.close(returnValue);}).catch(()=>{});
}
