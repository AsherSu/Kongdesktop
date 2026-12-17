import {escapeHTML as h} from './dom.js';
import {t,getLanguage} from './localization.js';
import {toolbar} from './pages.js';
import {templatePreview} from './editor/template-editor.js';
import {widgetPreview,widgetControls,editWidget,validWidget} from './store-widgets.js';

const coverKey=id=>`kongdesktop.publication.cover.${id}`;
export function publicationPreview(p,details) {
  let image=p.cover;
  if(!image&&p.id)try {image=localStorage.getItem(coverKey(p.id));}catch {}
  if(image?.startsWith('data:image/webp;base64,'))return `<span class="store-preview"><img src="${h(image)}" alt=""></span>`;
  if(details)return templatePreview(details);
  return `<span class="store-preview publish-art"><svg viewBox="0 0 480 270" fill="white">
    <path fill="#c8d9b6" opacity=".34" d="M0 219Q95 60 252 155T480 90V270H0Z"/>
    <path fill="#1e3d31" opacity=".36" d="M0 168Q115 265 284 157T480 150V270H0Z"/>
    <g transform="translate(186 88)" stroke="white" stroke-width="5" fill="none" stroke-linecap="round"><rect width="108" height="75" rx="11"/><path d="M54 75V94M32 94H76"/><rect x="13" y="14" width="32" height="19" rx="4" stroke-width="3"/><path d="M14 45H44M14 55H34" stroke-width="3"/></g>
  </svg></span>`;
}
export function parseWidgetFile(text,choices) {
  const data=JSON.parse(text);
  if(!data||!validWidget(data))throw new Error();
  const base=choices.find(p=>p.kind===data.kind&&p.style===data.style);
  if(!base)throw new Error();
  return {base,options:{...data.options},name:typeof data.name==='string'?data.name.trim().slice(0,60):''};
}
async function readCover(file) {
  if(!['image/jpeg','image/png','image/webp'].includes(file.type)||file.size>10*1024*1024)throw new Error();
  const bmp=await createImageBitmap(file);
  const canvas=document.createElement('canvas');
  canvas.width=720;canvas.height=405;
  const scale=Math.max(720/bmp.width,405/bmp.height);
  const w=bmp.width*scale,h=bmp.height*scale;
  canvas.getContext('2d').drawImage(bmp,(720-w)/2,(405-h)/2,w,h);
  bmp.close();
  return canvas.toDataURL('image/webp',.83);
}
const empty=author=>({name:'',author,intro:'',price:0,source:'',cover:''});
export function createPublisher(send,visit) {
  let state,root,language,choices=[],waiting,reading=false,widget=false,defaults;
  const drafts=[empty(''),empty('')];
  const current=()=>drafts[Number(widget)];
  const base=()=>choices.find(p=>p.id===current().source);
  const busy=()=>!!waiting||reading;
  function feedback(text='') {root.querySelector('[role=status]').textContent=text;}
  function lock() {root.querySelector('fieldset.publish-body').disabled=busy();}
  function request(action,fields={}) {
    if(busy())return;
    if(!send(action,fields))return feedback(t('暂时无法提交，请稍后重试。','Unable to submit. Try again.'));
    waiting={action,fields};lock();feedback(t('正在处理…','Working…'));
  }
  function preview() {
    const d=current();
    const area=root.querySelector('.publish-preview');
    const source=!widget&&state.items.find(item=>item.id===d.source&&!item.todos);
    area.innerHTML=`${widget&&base()?widgetPreview(base(),defaults):publicationPreview(d,source?.details)}
      <div class="store-caption"><span><strong>${h(d.name||t('作品名称','Your title'))}</strong><small>${h(d.author||t('作者昵称','Creator'))}</small></span>
        <b class="${d.price?'paid':'free'}">${d.price?'¥'+h(d.price):t('免费','Free')}</b></div>`;
  }
  function sources() {
    const d=current();
    const items=widget?choices:state.items;
    const select=root.querySelector('[name=source]');
    select.innerHTML=`<option value="">${widget?t('选择组件样式','Choose a widget'):t('选择本地桌面模板','Choose a local desktop')}</option>`+
      items.map(item=>`<option value="${h(item.id)}" ${item.todos?'disabled':''}>${h(widget?t(item.name,item.en):item.name)}${item.todos?t('（含待办，不能发布）',' (contains tasks)'):''}</option>`).join('');
    select.value=d.source;
    if(widget)root.querySelector('.widget-editor').innerHTML=base()?widgetControls(base(),defaults):'';
    preview();
  }
  function history() {
    const list=state.published||[];
    root.querySelector('.publish-history').innerHTML=list.length?`<h2>${t('已发布','Published')} · ${list.length}</h2>`+list.map(p=>`<div>
      <span>${p.kind?t('组件','Widget'):t('桌面','Desktop')}</span><strong>${h(p.name)}</strong><small>${h(p.author)}</small>
      <button type="button" data-visit="${h(p.id)}">${t('在商城查看','View in store')}</button>
      <button type="button" data-remove="${h(p.id)}">${t('下架','Unlist')}</button></div>`).join(''):'';
  }
  function render() {
    const d=current();
    const btn=(key,label)=>`<button type="button" data-pub="${key}">${label}</button>`;
    root.innerHTML=`${toolbar('publish')}<div class="store-content publish-content">
      <header><h1>${t('发布桌面','Publish')}</h1><small>${t('模拟发布 · 仅本机商城可见','Demo · Visible only in your local store')}</small></header>
      <form><fieldset class="publish-body"><div class="publish-main">
        <div class="publish-choices">${[t('桌面模板','Desktop template'),t('自定义组件','Custom widget')].map((label,i)=>`<button type="button" aria-pressed="${Number(widget)===i}" data-type="${i}">${label}</button>`).join('')}</div>
        <div class="publish-source"><select name="source" required aria-label="${t('作品来源','Source')}"></select>
          ${widget?btn('json',t('上传 JSON','Upload JSON')):btn('zip',t('导入 ZIP','Import ZIP'))}</div>
        <div class="publish-help">${widget?t('上传含 kind、style、options 的 JSON，或选择样式调整默认值。','Upload JSON with kind, style and options, or customize a style.'):t('可使用「我的桌面」中不含待办的模板，导入的 ZIP 也会保存在本地。','Use a template without tasks. Imported ZIPs are also saved locally.')}
          ${widget?btn('example',t('查看示例','Example')):btn('snapshot',t('保存当前桌面','Save current desktop'))}</div>
        <input hidden type="file" accept=".json" data-file="json"><input hidden type="file" accept="image/jpeg,image/webp,image/png" data-file="cover">
        <div class="publish-fields"><label>${t('作品名称','Title')}<input name="title" required maxlength="60" placeholder="${t('给作品起个名字','Name your creation')}" value="${h(d.name)}"></label>
        <label>${t('作者昵称','Creator')}<input name="author" required maxlength="36" placeholder="${t('在商城展示的署名','Your display name')}" value="${h(d.author)}"></label></div>
        <label>${t('作品介绍','Description')}<textarea name="intro" required maxlength="300" rows="3" placeholder="${t('介绍设计思路、使用场景和特色…','Describe your design and what makes it useful…')}">${h(d.intro)}</textarea></label>
        <label class="publish-price">${t('售价（元）','Price (CNY)')}<input type="number" name="price" min="0" max="9999" step="1" required value="${h(d.price)}"><small>${t('填 0 免费获取','Set to 0 for free')}</small></label>
      </div><div class="publish-side"><h2>${t('商城预览','Store preview')}</h2><div class="publish-preview"></div>
        ${widget?'<fieldset class="widget-editor"></fieldset>':`<div class="publish-cover">${btn('cover',t('上传封面','Upload cover'))}${d.cover?btn('clear',t('移除','Remove')):'<small>16:9 · JPG / PNG / WebP</small>'}</div>`}
      </div></fieldset><footer><span role="status"></span><button type="submit" class="store-primary">${t('发布到商城','Publish to store')}</button></footer></form>
      <section class="publish-history"></section></div>`;
    const form=root.querySelector('form');
    sources();history();lock();
    form.onsubmit=e=>{
      e.preventDefault();
      const fields={name:d.name.trim(),author:d.author.trim(),intro:d.intro.trim(),price:d.price,source:d.source};
      if(!fields.name||!fields.author||!fields.intro)return feedback(t('请完整填写作品信息。','Complete the listing details.'));
      if(widget)fields.options={...defaults};
      request('publish',fields);
    };
    form.oninput=e=>{
      const el=e.target;
      if(el.dataset.option)return editWidget(root,base(),defaults,el);
      if(el.name==='source') {
        d.source=el.value;
        if(widget)defaults={...base()?.options};
        else if(!d.name){d.name=state.items.find(p=>p.id===d.source)?.name.slice(0,60)||'';form.elements.title.value=d.name;}
        sources();return;
      }
      if(['author','title','price','intro'].includes(el.name)){
        d[el.name==='title'?'name':el.name]=el.name==='price'?el.valueAsNumber:el.value;
        if(el.name!=='intro')preview();
      }
    };
    form.onchange=async e=>{
      const input=e.target,file=input.files?.[0];
      if(!file||busy())return;
      reading=true;lock();feedback();
      try {
        if(input.dataset.file==='cover')d.cover=await readCover(file);
        else {
          if(file.size>65536||!file.name.toLowerCase().endsWith('.json'))throw new Error();
          const parsed=parseWidgetFile(await file.text(),choices);
          d.source=parsed.base.id;defaults=parsed.options;d.name=parsed.name||d.name;
        }
        render();feedback(t('文件已载入，可继续编辑。','File loaded. You can keep editing.'));
      } catch {
        feedback(input.dataset.file==='cover'?t('请选择 10 MB 以内的 JPG、PNG 或 WebP 图片。','Choose a JPG, PNG or WebP up to 10 MB.'):t('组件文件无效，请按示例上传 64 KB 以内的 JSON。','Upload a valid widget JSON up to 64 KB. See the example.'));
      } finally {input.value='';reading=false;lock();}
    };
  }
  function example() {
    const p=base()||choices[0];
    if(!p)return feedback(t('组件样式尚未加载。','Widget styles are not loaded.'));
    const dialog=document.createElement('dialog');dialog.className='store-dialog publish-example';
    dialog.innerHTML=`<h2>${t('组件 JSON 示例','Widget JSON example')}</h2><p>${t('切换样式可查看对应的字段。将下方内容另存为 .json 即可上传。','Select a style to see its fields. Save this text as a .json file to upload it.')}</p><pre></pre><form method="dialog"><button>${t('关闭','Close')}</button></form>`;
    dialog.querySelector('pre').textContent=JSON.stringify({name:current().name||p.name,kind:p.kind,style:p.style,options:defaults||p.options},null,2);
    document.body.append(dialog);dialog.onclose=()=>dialog.remove();dialog.showModal();
  }
  function click(e) {
    const el=e.target.closest('button');
    if(!el||busy())return;
    const {type,pub,remove,visit:id}=el.dataset;
    if(type!==undefined){widget=type==='1';if(!current().author)current().author=drafts[Number(!widget)].author;render();return;}
    if(pub==='snapshot')request('save',{name:current().name.trim()||t('我的桌面','My desktop'),todos:false});
    if(pub==='zip')request('import');
    if(pub==='json'||pub==='cover')root.querySelector(`[data-file="${pub}"]`).click();
    if(pub==='clear'){current().cover='';render();}
    if(pub==='example')example();
    if(id)visit(state.published.find(p=>p.id===id));
    if(remove){
      if(el.dataset.confirm)request('unpublish',{id:remove});
      else {el.dataset.confirm='1';el.textContent=t('确认下架','Confirm');el.onblur=()=>{el.textContent=t('下架','Unlist');delete el.dataset.confirm;};}
    }
  }
  return {
    mount(host,message) {
      state=message||{items:[]};
      if(root?.isConnected&&language===getLanguage())return;
      language=getLanguage();
      root=document.createElement('section');root.className='template-store publisher';root.onclick=click;
      host.replaceChildren(root);render();
      if(!choices.length)fetch('assets/store/widgets.json').then(r=>r.json()).then(items=>{
        choices=items.filter(validWidget);if(widget)sources();
      }).catch(()=>feedback(t('组件目录加载失败，请重新进入。','Could not load widget styles. Reopen this tab.')));
    },
    receive(message) {
      if(!root)return;
      const before=state,action=waiting?.action;
      state=message;waiting=null;
      if(action==='publish'){
        const listing=message.published?.find(p=>!before.published?.some(old=>old.id===p.id));
        if(listing){
          const d=current();let failed=false;
          if(d.cover)try{localStorage.setItem(coverKey(listing.id),d.cover);}catch {failed=true;}
          drafts[Number(widget)]=empty(d.author);defaults=undefined;render();
          feedback(failed?t('已发布，封面空间不足，已使用默认封面。','Published with default cover. Storage is full.'):t('发布成功，可在下方查看作品。','Published. See your work below.'));
          root.querySelector('.publish-history')?.scrollIntoView({block:'nearest'});return;
        }
      }
      if(action==='save'||action==='import'){
        const added=message.items.find(p=>!before.items.some(item=>item.id===p.id));
        if(added&&!added.todos){current().source=added.id;current().name||=added.name.slice(0,60);render();}
        if(added?.todos){render();feedback(t('该模板包含待办，请另存无待办版本。','Save a copy without tasks first.'));return;}
      }
      if(!root.isConnected)return;
      sources();history();lock();if(action)feedback(message.notice);
    }
  };
}
