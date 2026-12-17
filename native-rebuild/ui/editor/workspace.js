import {escapeHTML as h} from '../dom.js';
import {animateDialog,closeDialog} from '../page-motion.js';

// Keep the native title bar, window buttons and main navigation accessible while
// taking the covered page out of the tab order. Nested native dialogs stay modal.
export function showWorkspace(dialog){
  const content=document.getElementById('content');
  const opener=document.activeElement;
  document.body.append(dialog);
  content.inert=true;
  const onKey=event=>{
    if(event.key!=='Escape'||event.defaultPrevented||!dialog.open||document.querySelector('dialog:modal'))return;
    event.preventDefault();
    if(dialog.dispatchEvent(new Event('cancel',{cancelable:true})))closeDialog(dialog);
  };
  const onNavigate=event=>{
    if(!event.target.closest('.kd-navigation button,[data-titlebar-settings],[data-account-command]'))return;
    if(dialog.getAttribute('aria-busy')==='true'){
      event.preventDefault();event.stopPropagation();
    }else closeDialog(dialog,{immediate:true});
  };
  document.addEventListener('keydown',onKey);
  document.addEventListener('click',onNavigate,true);
  dialog.addEventListener('close',()=>{
    document.removeEventListener('keydown',onKey);
    document.removeEventListener('click',onNavigate,true);
    dialog.remove();
    if(!document.querySelector('dialog.kd-studio[open]')){
      content.inert=false;
      if(opener?.isConnected&&document.activeElement===document.body)opener.focus({preventScroll:true});
    }
  },{once:true});
  dialog.show();
  animateDialog(dialog);
}

export const choiceField=(key,label,options,current)=>
  `<label class="kd-field"><span>${h(label)}</span><select data-param="${key}">${options.map(([v,title])=>`<option value="${h(v)}" ${v===current?'selected':''}>${h(title)}</option>`).join('')}</select></label>`;
export const toggleField=(key,label,value)=>typeof value==='boolean'?
  `<label class="kd-field"><span>${h(label)}</span><input data-param="${key}" type="checkbox" role="switch" ${value?'checked':''}></label>`:'';
export const rangeField=(key,label,value,min,max,step=1,unit='')=>Number.isFinite(value)?
  `<label class="kd-slider"><span>${h(label)}<output data-read="${key}">${value}${h(unit)}</output></span><input type="range" data-param="${key}" data-unit="${h(unit)}" min="${min}" max="${max}" step="${step}" value="${value}"></label>`:'';

export function inputValue(root,input){
  const key=input.dataset.param;
  const value=input.type==='checkbox'?input.checked:input.type==='range'?input.valueAsNumber:input.value;
  const output=root.querySelector(`[data-read="${key}"]`);
  if(output)output.textContent=input.type==='color'?value.toUpperCase():value+(input.dataset.unit||'');
  return value;
}
