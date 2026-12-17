import {publicationPreview} from "./publisher.js";
import {widgetPreview,widgetKind,widgetDetails,editWidget,validWidget} from "./store-widgets.js";
import {escapeHTML as h} from './dom.js';
import {t} from './localization.js';
import {toolbar} from './pages.js';
import {openTemplateEditor} from './editor/template-editor.js';
import {animateDialog,closeDialog} from './page-motion.js';

const title=p=>h(t(p.name,p.en));
const price=p=>p.price ? `¥${p.price}` : t('免费','Free');
const filters=()=>({all:t('全部','All'),free:t('免费','Free'),paid:t('付费','Paid'),owned:t('已获取','Owned')});
export function filterProducts(products,filter,query,owned) {
  const term=query.trim().toLowerCase();
  return products.filter(p=>(filter==='all'||(filter==='owned'?owned.has(p.id):filter===(p.price?'paid':'free'))) &&
    [p.name,p.en,t(p.name),p.author,p.kind?widgetKind(p):''].some(text=>text.toLowerCase().includes(term)));
}

// A miniature of the reference desktop. Keep preview labels independent of the user's real tasks.
function preview(p,details) {
  if(p.source)return publicationPreview(p,details);
  const tile=(pos,width,body)=>`<g transform="translate(${Number(pos.x)} ${Number(pos.y)})">
    <rect width="${width}" height="190" rx="34" fill="#101526" fill-opacity="${p.material==='liquid-glass' ? 0.28 : 0.52}" stroke="#ffffff60" stroke-width="3"/>${body}</g>`;
  const dial=p.clock.style==='digitalCard'?'<text x="95" y="114" font-size="58">10:24</text>':
    '<circle cx="95" cy="95" r="71" fill="none" stroke="white" stroke-width="6"/><path d="M60 68L95 95L128 54" fill="none" stroke="white" stroke-width="9" stroke-linecap="round"/>';
  const calendar=p.calendar.theme==='tile'?'<text x="95" y="58" font-size="32">MON</text><text x="95" y="149" font-size="92">16</text>':
    '<text x="95" y="48" font-size="28">MAY</text>'+Array.from({length:28},(_,i)=>`<circle cx="${32+i%7*21}" cy="${74+Math.floor(i/7)*26}" r="${i===15?12:6}" fill="${i===15?'#ff8668':'white'}"/>`).join('');
  const tasks=[64,101,138].map((y,i)=>`<circle cx="43" cy="${y}" r="10" stroke="white" stroke-width="4" fill="none"/><rect x="73" y="${y-6}" width="${[206,280,148][i]}" height="12" rx="6"/>`).join('');
  return `<span class="store-preview" aria-hidden="true"><img src="assets/store/${h(p.art)}.jpg" alt="" draggable="false">
    <svg viewBox="0 0 1920 1080" fill="white" text-anchor="middle" font-weight="600"><rect x="830" y="16" width="260" height="48" rx="24" fill="#080809"/>
      ${tile(p.clock,190,dial)}${tile(p.calendar,190,calendar)}${tile(p.today,400,tasks)}</svg></span>`;
}
function card(p,owned,options,details) {
  return `<button class="store-card" data-store-action="details" data-product="${h(p.id)}" aria-haspopup="dialog">
    ${p.kind?widgetPreview(p,options):preview(p,details)}<span class="store-caption"><span><strong>${title(p)}</strong><small>${h(p.author)}${p.kind?` · ${Object.keys(p.options).length} ${t('项可调','options')}`:''}</small></span>
    <b class="${owned?'owned':p.price?'paid':'free'}">${owned?'✓ '+t('已获取','Owned'):price(p)}</b></span></button>`;
}
export function productDetails(p) {
  if(p.source){
    const names={clock:t('时钟','Clock'),calendar:t('日历','Calendar'),today:t('今日待办','Tasks'),island:t('灵动岛','Island'),weather:t('天气','Weather'),performance:t('性能','Performance'),spectrum:t('频谱','Spectrum'),taskbar:t('任务栏','Taskbar'),organizer:t('图标收纳','Organizer'),icons:t('桌面图标','Icons'),music:t('音乐','Music'),moments:t('相册','Photos'),countdown:t('倒计时','Countdown'),pomodoro:t('番茄钟','Focus'),almanac:t('黄历','Almanac')};
    return `<div class="store-overview">${preview(p)}<h2 id="store-title">${title(p)}</h2><small>${t('作者','By')} · ${h(p.author)}</small><p>${h(p.intro)}</p></div>
      <div class="store-specs"><h3>${t('模板配置','Template settings')}</h3><dl>
      <div><dt>${t('显示器','Displays')}</dt><dd>${p.screens}</dd></div>
      <div><dt>${t('壁纸','Wallpapers')}</dt><dd>${p.wallpapers}</dd></div>
      <div><dt>${t('媒体资源','Media assets')}</dt><dd>${p.assets}</dd></div>
      <div><dt>${t('组件配置','Components')}</dt><dd>${p.components.map(k=>h(names[k]||k)).join(' · ')||'—'}</dd></div>
      </dl><small>${t('本机发布的 ZIP 模板，不含个人待办内容。','Locally published ZIP, excluding personal tasks.')}</small></div>`;
  }
  const style={digitalCard:t('数字','Digital'),analogMinimal:t('简约','Minimal'),analogClassic:t('经典','Classic')};
  const widgets={'calendar-weather':t('日历天气','Calendar & weather'),todos:t('待办','Tasks'),focus:t('番茄钟','Focus'),music:t('音乐','Music'),system:t('系统状态','System')};
  const geom=(pos,w=190)=>`${w} × 190 · (${Number(pos.x)}, ${Number(pos.y)})`;
  const specs=[
    [t('静态壁纸','Wallpaper'),`2560 × 1440 · JPG · ${t('填充','Cover')}`],
    [t('组件材质','Material'),p.material==='liquid-glass'?t('液态玻璃','Liquid glass'):t('磨砂玻璃','Frosted glass')],
    [t('时钟','Clock'),`${style[p.clock.style]} · ${geom(p.clock)}`],
    [t('日历','Calendar'),`${p.calendar.theme==='grid'?t('月历','Month'):t('日历卡片','Date tile')} · ${geom(p.calendar)}`],
    [t('今日待办','Tasks'),geom(p.today,400)],
    [t('灵动岛','Island'),`${t('顶部居中 · 标准胶囊','Top center · Standard capsule')} · ${Number(p.delay)} ms`],
    [t('展开顺序','Widgets'),p.island.map(key=>widgets[key]).join(' → ')]
  ];
  return `<div class="store-overview">${preview(p)}<h2 id="store-title">${title(p)}</h2>
    <small>${t('作者','By')} · ${h(p.author)}</small><p>${h(t(p.intro,p.introEn))}</p></div>
    <div class="store-specs"><h3>${t('模板配置','Template settings')}</h3>
      <small>${t('以 1920 × 1080 为基准，尺寸后为左上角坐标','Size and top-left position on a 1920 × 1080 desktop')}</small>
      <dl>${specs.map(([key,value])=>`<div><dt>${key}</dt><dd>${value}</dd></div>`).join('')}</dl>
      <small>${t('预览为布局示意。应用时保留你的待办内容。','Layout preview. Your existing tasks will be kept.')}</small></div>`;
}

function catalogLayout(p){
  if(!p.clock||!p.calendar||!p.today)return;
  const tile=(kind,width)=>({kind,index:0,enabled:true,locked:false,width,height:190,material:p.material,...p[kind]});
  return {
    screens:[{id:'1',primary:true,w:1920,h:1080,x:0,y:0,dpi:96}],
    wallpapers:[{display:'1',id:'store-'+p.art,title:t(p.name,p.en),kind:'image',fit:'cover',art:p.art}],
    components:[{...tile('clock',190),color:0xffffff,alpha:255,material:p.material==='liquid-glass'?1:2},
      {...tile('calendar',190),textColor:'#ffffff',highlightColor:'#d89572'},tile('today',400),
      {kind:'island',index:0,enabled:true,locked:true,placed:false,width:260,height:48,hoverExpand:true,autoHide:true,hoverDelayMs:p.delay}]
  };
}
export function createTemplateStore(send,openLibrary,openWallpaperMarket=()=>{},getWallpaper=()=>({library:[],catalog:[]})) {
  const section=file=>({file,filter:'all',query:'',owned:new Map(),published:[]});
  const templates=section('catalog'),widgets=section('widgets');
  let root,active=templates,dialog,selected,pending,draft;
  async function load(tab) {
    if(tab.loading)return;
    tab.loading=true;
    tab.failed=false;
    refresh();
    try {
      const response=await fetch(`assets/store/${tab.file}.json`);
      if(!response.ok)throw new Error();
      const data=await response.json();
      if(!Array.isArray(data)||!data.every(p=>p && [p.name,p.en,p.author,p.id,p.intro,p.introEn].every(v=>typeof v==='string') &&
          /^[a-z]+$/.test(p.art) && Number.isSafeInteger(p.price) && p.price>=0 &&
          (tab===widgets?validWidget(p):!p.kind && p.clock && p.calendar && p.today && Array.isArray(p.island))))throw new Error();
      tab.products=data;
    } catch {tab.failed=true;}
    tab.loading=false;
    if(active===tab)refresh();
  }
  function refresh() {
    if(!root?.isConnected)return;
    const {filter,query,owned,products,failed,loading}=active;
    const grid=root.querySelector('.store-grid');
    for(const button of root.querySelectorAll('[data-filter]'))button.setAttribute('aria-pressed',String(button.dataset.filter===filter));
    const matches=filterProducts(active.published.concat(products||[]),filter,query,owned);
    if(active===templates && !failed && !loading && !products?.length && !active.published.length && filter==='all' && !query){
      grid.innerHTML=`<div class="store-empty" role="status">${t('暂无桌面模板，可在「发布桌面」中发布自己的模板。','No desktop templates yet. Use Publish to share your own.')}</div>`;
      return;
    }
    const empty=failed?t('无法加载商品','Unable to load products'):loading?t('正在加载…','Loading…'):
      filter==='owned'&&!query?t('还没有获取商品','No items acquired yet'):t('没有匹配的商品','No matching products');
    grid.innerHTML=matches.map(p=>card(p,owned.has(p.id),owned.get(p.id),owned.get(p.id)?.details||owned.get(p.source)?.details)).join('') || `<div class="store-empty">${empty}
      ${loading?'':`<button data-store-action="${failed?'retry':'reset'}">${failed?t('重试','Retry'):t('查看全部','Show all')}</button>`}</div>`;
  }
  function switchSection(tab) {
    active=tab;
    const search=root.querySelector('.SearchInput');
    search.value=tab.query;
    search.placeholder=tab===widgets?t('搜索组件或作者','Search widgets or authors'):t('搜索模板或作者','Search templates or authors');
    search.setAttribute('aria-label',search.placeholder);
    root.querySelector('.SearchClear').hidden=!tab.query;
    root.querySelector('.store-content').scrollTop=0;
    root.querySelector('.store-grid').setAttribute('aria-labelledby',`shop-${tab.file}`);
    for(const el of root.querySelectorAll('[role=tab]')) {
      const current=el.dataset.section===tab.file;
      el.setAttribute('aria-selected',String(current));
      el.tabIndex=current?0:-1;
    }
    if(!tab.products&&!tab.loading)load(tab);else refresh();
  }
  function actions(confirm=false,error='') {
    const p=selected,widget=!!p.kind,section=widget?widgets:templates;
    const has=section.owned.has(p.id),busy=!!pending;
    const changed=widget&&has&&Object.keys(draft).some(k=>draft[k]!==section.owned.get(p.id)[k]);
    const operation=has?(widget?(changed?'save':'apply'):'library'):p.price&&!confirm?'confirm':'acquire';
    const labels={library:t('前往我的桌面','My desktop'),save:t('保存设置','Save settings'),apply:t('应用到桌面','Apply to desktop'),
      confirm:`${t('购买','Buy')} · ${price(p)}`,acquire:p.price?`${t('确认模拟购买','Confirm mock purchase')} · ${price(p)}`:t('免费获取','Get for free')};
    const hint=confirm?t('确认模拟购买？不会扣款。','Confirm mock purchase? No charge will be made.'):
      !has?t('模拟交易，不会扣款。获取后不会自动应用。','Demo only. No charge or automatic changes.'):
      !widget?t('已添加到本地桌面模板，可随时应用或导出。','Saved locally. Apply or export it from My desktop.'):
      changed?t('保存后可随时应用到桌面。','Save to apply these settings later.'):
      t(`已保存。应用会启用并更新主${widgetKind(p)}组件，保留壁纸。`,`Saved. Applying updates your main ${widgetKind(p)} widget and keeps your wallpaper.`);
    dialog.querySelector('footer').innerHTML=`<span role="status">${h(error||hint)}</span>
      ${confirm?`<button data-buy="cancel">${t('取消','Cancel')}</button>`:''}
      <button class="store-primary" data-buy="${operation}" ${busy?'disabled':''}>${busy?t('处理中…','Working…'):labels[operation]}</button>`;
    if(widget){
      dialog.querySelector('fieldset').disabled=busy||confirm;
      dialog.querySelector('[data-buy=reset]').disabled=busy||confirm;
    }
  }
  function show(product) {
    if(!product)return;
    selected=product;
    const widget=!!product.kind;
    draft=widget?{...(widgets.owned.get(product.id)||product.options)}:null;
    const details=!widget&&(templates.owned.get(product.id)?.details||templates.owned.get(product.source)?.details||catalogLayout(product));
    if(details){
      dialog=openTemplateEditor({...product,details,name:t(product.name,product.en),intro:t(product.intro,product.introEn)},
        getWallpaper(),send,{store:true,owned:templates.owned.has(product.id)});
    }else{
      dialog=document.createElement('dialog');
      dialog.className='store-dialog'+(widget?' kd-widget-dialog':'');
      dialog.setAttribute('aria-labelledby','store-title');
      dialog.innerHTML=`<button data-buy="close" aria-label="${t('关闭','Close')}">×</button><div class="store-detail">${widget?widgetDetails(product,draft):productDetails(product)}</div><footer></footer>`;
    }
    actions();
    dialog.oninput=event=>{
      if(!event.target.matches('[data-option]'))return;
      editWidget(dialog,product,draft,event.target);
      actions();
    };
    dialog.onclick=event=>{
      const action=event.target.closest('button')?.dataset.buy;
      if(action==='close')closeDialog(dialog);
      if(action==='library'){dialog.close();openLibrary();}
      if(action==='reset') {
        draft={...product.options};
        dialog.querySelector('.store-detail').innerHTML=widgetDetails(product,draft);
        actions();
        dialog.querySelector('[data-buy=reset]').focus();
      }
      if(action==='confirm'||action==='cancel') {
        actions(action==='confirm');
        dialog.querySelector(action==='confirm'?'[data-buy="cancel"]':'.store-primary').focus();
      }
      if(['acquire','save','apply'].includes(action)&&!pending) {
        const command=!widget?'acquire':action==='apply'?'widget-apply':'widget-save';
        const fields={id:product.id};
        if(command==='widget-save')fields.options={...draft};
        if(send(command,fields)){pending={command,...fields};actions();}
        else actions(false,t('暂时无法操作，请稍后重试。','Unable to process. Try again.'));
      }
    };
    dialog.onclose=event=>event.target.remove();
    if(!dialog.open){
      document.body.append(dialog);
      dialog.showModal();
      animateDialog(dialog);
    }
  }
  function undoControl(state) {
    return state?.widgetUndo?`<button class="widget-undo" data-template-action="undo">${t('撤销组件应用','Undo widget')}</button>`:`<small>${t('模拟购买 · 不会扣款','Demo · No charge')}</small>`;
  }
  function sync(message) {
    const local=(message?.published||[]).map(p=>({...p,en:p.name,introEn:p.intro}));
    templates.published=local.filter(p=>!p.kind);
    widgets.published=local.filter(p=>p.kind);
    templates.owned=new Map(message?.items.map(item=>[item.id,item]));
    widgets.owned=new Map(message?.widgets?.map(item=>[item.id,item.options]));
  }
  function tabs(papers=false){
    const options=[['catalog',t('桌面模板','Desktop templates')],['wallpapers',t('桌面壁纸','Desktop wallpapers')],['widgets',t('桌面组件','Desktop widgets')]];
    return `<div class="store-tabs${papers?' desktop-design-tabs':''}" role="tablist" aria-label="${t('商城分类','Store categories')}">${options.map(([key,label])=>`<button role="tab" id="shop-${key}" data-store-action="${key==='wallpapers'?'wallpapers':'section'}" data-section="${key}" aria-selected="${papers?key==='wallpapers':active.file===key}" aria-controls="${papers?'store-wallpapers':'store-products'}">${label}</button>`).join('')}</div>`;
  }
  return {
    wallpaperTabs:()=>tabs(true),
    selectPublication(product) {
      active=product.kind?widgets:templates;
      active.filter='all';active.query=product.name;
    },
    mount(content,state) {
      sync(state);
      content.innerHTML=`<section class="template-store">${toolbar('store',active.query)}
        <div class="store-content"><header>${tabs()}<span class="store-notice">${undoControl(state)}</span>
        <div class="store-filters">${Object.entries(filters()).map(([key,label])=>`<button data-store-action="filter" data-filter="${key}">${label}</button>`).join('')}</div>
        </header><div class="store-grid" id="store-products" role="tabpanel"></div></div></section>`;
      root=content.querySelector('.template-store');
      switchSection(active);
    },
    receive(message) {
      sync(message);
      if(root?.isConnected)root.querySelector('.store-notice').innerHTML=undoControl(message);
      if(message.reopen&&message.widgetUndo)active=widgets;
      const reply=pending;
      pending=null;
      refresh();
      if(dialog?.open){
        const saved=widgets.owned.get(selected.id);
        const ok=selected.kind?saved&&Object.keys(draft).every(k=>saved[k]===draft[k]):templates.owned.has(selected.id);
        actions(false,reply?.id===selected.id&&(!ok||reply.command==='widget-apply')?message.notice:'');
      }
    },
    search(value) {active.query=value;refresh();},
    click(button) {
      const action=button.dataset.storeAction;
      if(action==='section'){
        const tab=button.dataset.section==='widgets'?widgets:templates;
        if(!root?.isConnected){active=tab;return;}
        return switchSection(tab);
      }
      if(action==='wallpapers')return button.getAttribute('aria-selected')==='true'?undefined:openWallpaperMarket();
      if(action==='retry')return load(active);
      if(action==='details')return show(active.published.concat(active.products||[]).find(p=>p.id===button.dataset.product));
      if(action==='reset') {
        root.querySelector('.SearchInput').value=active.query='';
        root.querySelector('.SearchClear').hidden=true;
      }
      active.filter=button.dataset.filter||'all';
      refresh();
    }
  };
}
