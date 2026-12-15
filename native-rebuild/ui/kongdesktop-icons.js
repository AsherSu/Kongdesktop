import {escapeHTML as h} from './dom.js';

const names=new Set(['home','music','todo','quick-launch','clock','notifications','settings','dock','launchpad','control-center']);
export function kongdesktopIcon(name,{selected=false}={}) {
  if(name==='tools') {
    const root=`assets/icons/kongdesktop-rounded-v1/tools-${selected?'selected':'default'}`;
    return `<img class="kongdesktop-ui-icon kongdesktop-ui-icon--tools" src="${h(root)}-24.png" srcset="${h(root)}-48.png 2x, ${h(root)}-72.png 3x" width="24" height="24" alt="" aria-hidden="true" draggable="false">`;
  }
  if(name==='back'||name==='details')return `<img class="kongdesktop-ui-icon" src="assets/icons/kongdesktop-rounded-v1/${name}.svg" width="24" height="24" alt="" aria-hidden="true" draggable="false">`;
  if(!names.has(name))throw new RangeError(`Unknown Kongdesktop icon: ${name}`);
  const root=`assets/icons/kongdesktop-rounded-v1/${name}-${selected?'selected':'default'}`;
  return `<img class="kongdesktop-ui-icon" src="${h(root)}-24.png" srcset="${h(root)}-48.png 2x, ${h(root)}-72.png 3x" width="24" height="24" alt="" aria-hidden="true" draggable="false">`;
}
