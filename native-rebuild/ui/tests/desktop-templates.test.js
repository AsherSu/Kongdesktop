import test from "node:test";
import assert from "node:assert/strict";
import {createBridge,validHostMessage} from "../bridge.js";
import {initialState} from "../state.js";
import {library} from "../pages.js";
import {detailContent} from "../template-details.js";

const id="58a47053-050d-47ba-b4a4-bfc80e20541a";
const item={id,name:'<img src="fake">',todos:true,count:0};
const desktopTemplates={type:"desktop-templates",version:1,items:[item],notice:"",reopen:false,undo:true};
test("template controls live only under My desktop and escape template names",()=>{
  const state={...initialState(),desktopTemplates};
  const local=library({...state,view:"wallpaperLocal"});
  assert.match(local,/我的桌面/);
  assert.match(local,/kd-current[\s\S]+wallpaper-card template-card/);
  assert.doesNotMatch(local,/wallpaper-import-card|wallpaper-grid|我的壁纸/);
  const papers=library({...state,view:"wallpaperLibrary"});
  assert.match(papers,/wallpaper-import-card/);
  assert.doesNotMatch(papers,/template-card|data-template-panel/);
  assert.doesNotMatch(local,/data-template-action="apply"|template-row/);
  assert.match(local,/含 0 条待办/);
  assert.match(local,/&lt;img/);
  assert.doesNotMatch(local,/<img src="fake">/);
  for(const action of ["save","details","import","import-apply","undo"])
    assert.ok(local.includes(`data-template-action="${action}"`),action);
  assert.doesNotMatch(library({...state,view:"wallpaperOfficial"}),/data-template-panel/);
});
test("multi-display layouts map negative coordinates and DPI, without rendering paused widgets",()=>{
  const details={
    screens:[{id:"1",primary:true,x:0,y:0,w:1920,h:1080,dpi:96},{id:"2",primary:false,x:-1000,y:0,w:1000,h:800,dpi:144}],
    wallpapers:[{id:"vid",display:"2",title:"<video>",kind:"video",source:"local",fit:"contain",paused:true,volume:25}],
    components:[{kind:"clock",index:0,style:"<a>",enabled:true,x:-900,y:80,width:200,height:160},
      {kind:"clock",index:1,enabled:true,paused:true,x:30,y:30}]
  };
  const message={...desktopTemplates,items:[{...item,details}]};
  assert.ok(validHostMessage(message));
  const html=detailContent(message.items[0],initialState().wallpaper);
  assert.match(html,/left:10%;top:10%;width:30%;height:30%/);
  assert.equal(html.match(/data-component-index=/g).length,1);
  assert.match(html,/&lt;video&gt;/);
  assert.match(html,/&lt;a&gt;/);
  assert.match(html,/音量 25%/);
  details.screens[0].w=0;
  assert.equal(validHostMessage(message),false);
});
test("template messages accept only known operations with typed fields",()=>{
  const posted=[];
  const bridge=createBridge({postMessage:message=>posted.push(message)});
  assert.ok(bridge.desktopTemplates("save",{name:"A",todos:false}));
  assert.ok(bridge.desktopTemplates("apply",{id}));
  assert.ok(bridge.desktopTemplates("undo"));
  assert.equal(bridge.desktopTemplates("save",{name:" ",todos:true}),false);
  assert.equal(bridge.desktopTemplates("apply",{id:"undo"}),false);
  assert.equal(bridge.desktopTemplates("export",{id,path:"a"}),false);
  assert.equal(bridge.desktopTemplates("import",{scope:"different"}),false);
  assert.deepEqual(posted[0],{version:1,scope:"desktop-templates",action:"save",name:"A",todos:false});
  assert.equal(posted.length,3);
  assert.ok(validHostMessage(desktopTemplates));
  assert.equal(validHostMessage({...desktopTemplates,items:[{...item,count:-1}]}),false);
  assert.equal(validHostMessage({...desktopTemplates,items:[{...item,todos:"false"}]}),false);
});
