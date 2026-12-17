import test from 'node:test';
import assert from 'node:assert/strict';
import {createBridge,validHostMessage} from '../bridge.js';
import {modules,widgets} from '../catalog.js';
import {initialState} from '../state.js';
import {catalog,search} from '../pages.js';
import {changeStyle,componentChanges,geometry,inspector,ownerScreen,setPosition,validEdits} from '../editor/parameters.js';
import {artwork,face,previewImage} from '../editor/preview.js';

const main={id:'main',primary:true,x:0,y:0,w:1920,h:1080,dpi:96};
const left={id:'second',primary:false,x:-1440,y:-300,w:1440,h:900,dpi:144};
const details={screens:[main,left]};
const id='feda46d9-2604-448b-a2ca-81e387656625';
const sample={kind:'clock',index:2,width:200,height:160,enabled:true,x:-1200,y:60,hasPosition:true};

test('the preview uses monitor origins, physical positions and logical dimensions',()=>{
  assert.equal(ownerScreen(sample,details),left);
  assert.deepEqual(geometry(sample,left),{x:-1200,y:60,w:300,h:240,maxX:-300,maxY:360});
  const c={...sample,hasPosition:false};
  assert.equal(ownerScreen(c,details),main);
  setPosition(c,left,-2000,900);
  assert.deepEqual([c.hasPosition,c.x,c.y],[true,-1440,360]);
  assert.equal(ownerScreen(c,details),left);
  setPosition(c,left,-274.6,-15.8);
  assert.deepEqual([c.x,c.y],[-300,-16]);
  assert.deepEqual(geometry({...sample,width:4000,height:900},left),
    {x:-1440,y:-300,w:1440,h:900,maxX:-1440,maxY:-300});
  assert.doesNotMatch(inspector({...c,locked:true},left,0),/data-param="[xy]"/);
});

test('a draft only serializes changed fields of the correct instance',()=>{
  const items=[{...sample,index:0},sample];
  const draft=structuredClone(items);
  draft[1].x++;
  draft[1].privateText='ignored';
  assert.deepEqual(componentChanges(items,draft),[{kind:'clock',index:2,values:{x:-1199}}]);
  assert.equal(items[1].x,-1200);
  assert.deepEqual(componentChanges(items,items),[]);
  const previous=[{...sample,placed:false}];
  assert.deepEqual(componentChanges(previous,[{...sample,placed:true}]),
    [{kind:'clock',index:2,values:{x:-1200,y:60}}]);
});
test('switching to a card sends dimensions as a pair, returning to the clock strip uses scale',()=>{
  const original={kind:'clock',style:'welfare',index:0,scale:130};
  const next={...original};
  changeStyle(next,'digitalCard');
  assert.deepEqual(componentChanges([original],[next])[0].values,{style:'digitalCard',width:247,height:247});
  changeStyle(next,'simple');
  assert.deepEqual(componentChanges([original],[next])[0].values,{style:'simple'});
  const calendar={kind:'calendar',theme:'tile',index:0,width:190,height:190};
  changeStyle(calendar,'todo');
  assert.deepEqual([calendar.width,calendar.height],[820,500]);
  changeStyle(calendar,'spacious');
  assert.deepEqual([calendar.width,calendar.height],[400,190]);
});

test('template saves have typed values, no arbitrary configuration payloads or file fields',()=>{
  const sent=[],bridge=createBridge({postMessage:command=>sent.push(command)});
  const change={kind:'clock',index:0,values:{style:'analogClassic',color:0xaf7755,alpha:160,locked:false}};
  const paper={display:'main',id:'wall-1',fit:'contain'};
  const fields={name:'My copy',id,changes:[change],papers:[paper],apply:false};
  assert.equal(bridge.desktopTemplates('customize',fields),true);
  assert.deepEqual(sent,[{version:1,scope:'desktop-templates',action:'customize',...fields}]);
  for(const values of [{path:'a'},{},{x:-32769},{y:32768},{locked:1},{alpha:256},{color:-1},{style:'?'},{scale:41},{material:7},{textColor:'red'}])
    assert.equal(validEdits([{...change,values}],[]),false,JSON.stringify(values));
  for(const row of [{...change,kind:'notes'},{...change,index:1.5},{...change,extra:'private'}])
    assert.equal(validEdits([row],[]),false);
  for(const row of [{...paper,fit:'stretch'},{...paper,id:''},{...paper,path:'x'}])
    assert.equal(validEdits([],[row]),false);
  for(const extra of [{apply:'false'},{id:'invalid'},{name:' '},{path:'x'}])
    assert.equal(bridge.desktopTemplates('customize',{...fields,...extra}),false);
  const state={version:1,type:'desktop-templates',createdId:id,items:[],undo:true,notice:'',reopen:false};
  assert.equal(validHostMessage(state),true);
  assert.equal(validHostMessage({...state,createdId:'bad'}),false);
});

test('desktop cards open settings directly and keep independent switches',()=>{
  const state=initialState();
  const grid=catalog(state,false);
  const visible=[...modules,...widgets].filter(item=>!item.hidden&&item.id!=='widgets');
  assert.deepEqual([...grid.matchAll(/class="OpenButton" data-open="([^"]+)"/g)].map(match=>match[1]),visible.map(item=>item.id));
  assert.equal((grid.match(/class="Toggle"/g)||[]).length,visible.length);
  for(const html of [grid,search({...state,query:'日历'})]){
    assert.match(html,/data-open="calendar" aria-label="打开日历设置"/);
    assert.doesNotMatch(html,/data-edit-component|kd-advanced|data-param=|aria-haspopup="dialog"|undefined|NaN/);
  }
});

test('desktop cards, search, toggles and return navigation in Edge',{
  skip:process.env.KONGDESKTOP_UI_BROWSER_TESTS!=='1',timeout:90000,
},async()=>{
  await import('./component-navigation-browser.mjs');
});

test('artwork escapes labels, never renders private content and respects style changes',()=>{
  const now=new Date(2026,10,10,10,21);
  const render=style=>face({kind:'clock',style},now);
  assert.notEqual(render('analogClassic'),render('analogMinimal'));
  assert.notEqual(render('simple'),render('largeDate'));
  assert.doesNotMatch(face({kind:'today',items:['secret']}),/secret/);
  assert.doesNotMatch(face({kind:'weather',city:'<script>'}),/<script>/);
  assert.doesNotMatch(artwork({kind:'calendar',textColor:'";bad',panelColor:'url(x)'}),/bad|url\(x\)/);
  assert.equal(previewImage({thumbnail:'abc=',id:'x'},initialState().wallpaper),'data:image/jpeg;base64,abc=');
});
