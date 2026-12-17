import {validOptions,validWidget} from "./store-widgets.js";
import {validDetails} from "./template-details.js";
import {validEdits} from "./editor/parameters.js";
import {t} from "./localization.js";

const validId = id => typeof id === "string" && /^[a-f0-9-]{36}$/i.test(id);
export function validTemplateCommand(action, fields) {
  const keys=Object.keys(fields);
  if(action==="customize")return keys.length===5&&validId(fields.id)&&typeof fields.apply==="boolean"&&
    typeof fields.name==="string"&&fields.name.trim().length>0&&fields.name.length<=60&&validEdits(fields.changes,fields.papers);
  if(action==="publish")return keys.length===(fields.options===undefined?5:6) && validId(fields.source) &&
    [fields.name,fields.author,fields.intro].every((v,i)=>typeof v==="string" && v.trim() && v.length<=[60,36,300][i]) &&
    Number.isInteger(fields.price) && fields.price>=0 && fields.price<=9999 &&
    (fields.options===undefined || validOptions(fields.options));
  if(action==="save")return keys.length===2 && typeof fields.name==="string" &&
    fields.name.trim().length>0 && fields.name.length<=60 && typeof fields.todos==="boolean";
  if(action==="widget-save")return keys.length===2 && validId(fields.id) && validOptions(fields.options);
  if(action==="unpublish"||action==="widget-apply"||action==="apply"||action==="export"||action==="acquire")return keys.length===1 && validId(fields.id);
  return keys.length===0 && ["list","import","import-apply","undo"].includes(action);
}
export function validTemplateState(m) {
  return (m.createdId===undefined||m.createdId===""||validId(m.createdId))&&
    (m.widgetUndo===undefined || typeof m.widgetUndo==="boolean") && typeof m.notice==="string" && typeof m.reopen==="boolean" && typeof m.undo==="boolean" &&
    (m.published===undefined || (Array.isArray(m.published) && m.published.every(p=>p && validId(p.id) && validId(p.source) &&
      [p.name,p.author,p.intro].every(v=>typeof v==="string") && Number.isInteger(p.price) && p.price>=0 && p.price<=9999 &&
      (p.kind ? validWidget(p) && /^[a-z]+$/.test(p.art) : Array.isArray(p.components) && p.components.every(k=>typeof k==="string") &&
        [p.screens,p.wallpapers,p.assets].every(v=>Number.isSafeInteger(v)&&v>=0))))) &&
    (m.widgets===undefined || (Array.isArray(m.widgets) && m.widgets.every(w=>w && validId(w.id) && validOptions(w.options)))) &&
    Array.isArray(m.items) && m.items.every(item=>item && validId(item.id) && typeof item.name==="string" &&
      typeof item.todos==="boolean" && Number.isSafeInteger(item.count) && item.count>=0 &&
      (item.details===undefined || validDetails(item.details)));
}
export function templatePanel({items=[],undo=false,widgetUndo=false}={}) {
  const button=(action,label)=>`<button type="button" data-template-action="${action}">${label}</button>`;
  return `<div class="desktop-templates" data-template-panel>
    <div class="template-bar">
      ${undo?button("undo",widgetUndo?t("撤销组件应用","Undo widget"):t("撤销上次应用","Undo last apply")):""}
      ${button("import",t("导入模板","Import template"))}
      ${button("import-apply",t("导入并应用","Import and apply"))}
      ${button("save",t("＋ 保存当前桌面","＋ Save desktop"))}
    </div>
  </div>`;
}

// Keep the dialog outside the wallpaper grid so host updates cannot erase an
// in-progress name or change the user's choice about including private tasks.
export function saveTemplateDialog(send) {
  const dialog=document.createElement("dialog");
  dialog.className="template-dialog";
  dialog.setAttribute("aria-labelledby","template-title");
  dialog.innerHTML=`<form>
    <h2 id="template-title">${t("保存当前桌面","Save desktop")}</h2>
    <p>${t("保存壁纸、组件位置和样式、灵动岛及待办布局。导出的 ZIP 包含 template.json 和本地媒体资源。","Save wallpaper, widget positions and styles, Dynamic Island and task layout. The ZIP includes template.json and local media.")}</p>
    <label>${t("模板名称","Template name")}<input name="title" type="text" required maxlength="60" autocomplete="off" autofocus placeholder="${t("例如，工作桌面","e.g. Work")}"></label>
    <label><input name="todos" type="checkbox">${t("包含本地待办内容","Include local tasks")}</label>
    <p>${t("勾选后，导出的文件会包含任务和提醒，应用时会替换本地待办。","If selected, exports contain tasks and reminders. Applying the template replaces local tasks.")}</p>
    <div class="template-bar"><button type="button">${t("取消","Cancel")}</button><button type="submit">${t("保存","Save")}</button></div>
  </form>`;
  const form=dialog.querySelector("form");
  form.querySelector("button").onclick=()=>dialog.close();
  form.onsubmit=event=>{
    event.preventDefault();
    const name=form.elements.title.value.trim();
    if(!name){form.elements.title.value="";form.reportValidity();return;}
    if(send("save",{name,todos:form.elements.todos.checked}))dialog.close();
  };
  dialog.onclose=()=>dialog.remove();
  document.body.append(dialog);
  dialog.showModal();
}
