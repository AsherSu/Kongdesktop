import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {createBridge} from '../bridge.js';
import {toolbar} from '../pages.js';
import {navigation} from '../design/shell.js';
import {initialState,reduce} from '../state.js';
import {filterProducts,productDetails} from '../template-store.js';
const catalog=JSON.parse(readFileSync(new URL('./desktop-catalog.fixture.json',import.meta.url),'utf8'));

test('the desktop store ships without example templates',()=>{
  assert.deepEqual(JSON.parse(readFileSync(new URL('../assets/store/catalog.json',import.meta.url),'utf8')),[]);
});

test('main navigation starts on My desktop and hides Home',()=>{
  const state=initialState();
  assert.equal(state.view,'wallpaperLocal');
  assert.equal(reduce(state,{type:'back'}).view,'wallpaperLocal');
  assert.equal(reduce(state,{type:'navigate',view:'home'}),state);
  for(const view of ['wallpaperLocal','desktopDesign','wallpaperLibrary','wallpaperOfficial','desktopBeauty','store','publish']) {
    const nav=navigation(view);
    assert.doesNotMatch(nav,/data-view="home"/);
    assert.match(nav,/我的桌面.*桌面设计.*商城.*发布桌面/);
    assert.equal((nav.match(/aria-current="page"/g)||[]).length,1);
  }
});

test('desktop design groups wallpapers and widgets under one main tab',async()=>{
  const {desktopDesignTabs}=await import('../pages.js');
  assert.match(desktopDesignTabs('wallpaperLibrary'),/桌面壁纸[\s\S]*data-view="desktopBeauty">桌面组件/);
  const design=reduce(initialState(),{type:'navigate',view:'desktopDesign'});
  assert.equal(design.view,'wallpaperLibrary');
  assert.equal(reduce(design,{type:'navigate',view:'desktopDesign'}),design);
  assert.match(desktopDesignTabs('desktopBeauty'),/role="tab" aria-selected="true" class="active" data-view="desktopBeauty"/);
  assert.match(navigation('wallpaperLibrary'),/data-view="desktopDesign"[^>]+aria-current="page">桌面设计/);
  assert.match(navigation('wallpaperOfficial'),/data-view="store"[^>]+aria-current="page">商城/);
});

test('store is a navigable tab with scoped search',()=>{
  const store=reduce(initialState(),{type:'navigate',view:'store'});
  assert.equal(store.view,'store');
  assert.equal(reduce(store,{type:'back'}).view,'wallpaperLocal');
  assert.match(navigation('store'),/data-view="store"[^>]+aria-current="page">商城/);
  assert.match(toolbar('store'),/搜索模板或作者/);
});
test('store filters by author, title, price and local ownership',()=>{
  const owned=new Set([catalog[0].id]);
  assert.deepEqual(filterProducts(catalog,'owned','',owned),[catalog[0]]);
  assert.equal(filterProducts(catalog,'free','青禾',owned).length,2);
  assert.equal(filterProducts(catalog,'paid',' nORi ',owned).length,2);
  assert.equal(filterProducts(catalog,'all','山湖',owned).length,1);
  assert.equal(filterProducts(catalog,'owned','nori',owned).length,0);
});
test('each product has its own art and details matching its coordinates',()=>{
  assert.equal(new Set(catalog.map(p=>p.id)).size,catalog.length);
  for(const p of catalog){
    assert.ok(readFileSync(new URL(`../assets/store/${p.art}.jpg`,import.meta.url)).length>0);
    const html=productDetails(p);
    for(const part of [p.author,p.name,`${p.delay} ms`,`${p.today.x}, ${p.today.y}`,`${p.clock.x}, ${p.clock.y}`,`${p.calendar.x}, ${p.calendar.y}`])assert.ok(html.includes(part));
    assert.doesNotMatch(html,/undefined|NaN/);
  }
});
test('mock fulfillment accepts a product ID alone',()=>{
  const sent=[],bridge=createBridge({postMessage:m=>sent.push(m)}),id=catalog[1].id;
  assert.equal(bridge.desktopTemplates('acquire',{id,price:0}),false);
  assert.equal(bridge.desktopTemplates('acquire',{id:'invalid'}),false);
  assert.ok(bridge.desktopTemplates('acquire',{id}));
  assert.deepEqual(sent,[{version:1,scope:'desktop-templates',action:'acquire',id}]);
});

import {validWidget,widgetDetails,widgetPreview} from '../store-widgets.js';
const widgets=JSON.parse(readFileSync(new URL('../assets/store/widgets.json',import.meta.url),'utf8'));
test('widget previews expose exactly the controls declared by their authors',()=>{
  assert.equal(filterProducts(widgets,'all','频谱',new Map()).length,2);
  for(const widget of widgets){
    assert.ok(validWidget(widget));
    const html=widgetDetails(widget,widget.options);
    for(const key of Object.keys(widget.options))assert.ok(html.includes(`data-option="${key}"`));
    assert.doesNotMatch(html,/undefined|NaN/);
    assert.notEqual(widgetPreview(widget),widgetPreview(widget,{...widget.options,locked:true}));
  }
});
test('widget commands reject unsupported settings and out-of-range values',()=>{
  const sent=[],bridge=createBridge({postMessage:m=>sent.push(m)}),{id,options}=widgets[0];
  for(const invalid of [{size:321},{color:'bad'},{material:'bad'},{opacity:-1},{locked:1},{unknown:true}])
    assert.equal(bridge.desktopTemplates('widget-save',{id,options:{...options,...invalid}}),false);
  assert.ok(bridge.desktopTemplates('widget-save',{id,options}));
  assert.ok(bridge.desktopTemplates('widget-apply',{id}));
  assert.equal(sent.length,2);
});
