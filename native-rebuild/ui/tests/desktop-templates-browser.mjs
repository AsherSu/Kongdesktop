import {createBrowserHarness,createFixturePage,viewports} from "./component-settings-browser.mjs";
import assert from "node:assert/strict";
import {readFile} from "node:fs/promises";

const asset=file=>readFile(new URL("../assets/store/"+file,import.meta.url));
const items=await Promise.all(JSON.parse(await readFile(new URL("./desktop-catalog.fixture.json",import.meta.url))).slice(0,3).map(async product=>{
  const {id,name,art,material}=product;
  const tile=(kind,width)=>({kind,index:0,enabled:true,locked:false,width,height:190,material,...product[kind]});
  const details={
    screens:[{id:"1",primary:true,w:1920,h:1080,x:0,y:0,dpi:96}],
    wallpapers:[{id:art,title:name,display:"1",fit:"cover",volume:0,paused:false,width:2560,height:1440,
      source:"local",kind:"image",thumbnail:(await asset(art+".jpg")).toString("base64")}],
    components:[tile("calendar",190),{...tile("clock",190),material:2,color:0xffffff,alpha:255},{kind:"island",index:0,width:260,height:48,placed:false,
      enabled:true,hoverDelayMs:product.delay,expandedLayout:product.island.join(",")},tile("today",400)]
  };
  return {id,name,details,todos:false,count:0};
}));
const harness=await createBrowserHarness("build-artifacts/desktop-detail");
try {
  for(const viewport of viewports){
    const {page,context,output,report}=await createFixturePage(harness,viewport);
    if(viewport.width===680)await page.evaluate(()=>document.documentElement.dataset.uiTheme="light-blue");
    await page.evaluate(items=>window.componentFixture.receive({type:"desktop-templates",version:1,items,notice:"",reopen:false,undo:false}),items);
    const card=page.locator(".template-card").first();
    await card.waitFor();
    // The native wallpaper library can arrive after the template list on startup.
    await page.evaluate(()=>{
      const {received,receive}=window.componentFixture;
      const wallpaper=received.find(message=>message.type==="wallpaper-state");
      receive({...wallpaper,revision:wallpaper.revision+1,library:[
        {id:"local-1",title:"Hills",kind:"video",bytes:1024,thumbnail:"",url:"",missing:false}
      ]});
    });
    const gridIds=()=>page.locator(".kd-my-templates .template-card,.wallpaper-grid .wallpaper-card").evaluateAll(cards=>
      cards.map(({dataset})=>dataset.templateId||dataset.wallpaperId||dataset.wallpaperAction));
    const firstVisit=await gridIds();
    assert.deepEqual(firstVisit,items.map(item=>item.id));
    assert.equal(await page.locator('.wallpaper-import-card').count(),0);
    await page.click('.module-tab[data-view="desktopDesign"]');
    await page.click('[data-view="wallpaperLibrary"]');
    assert.deepEqual(await gridIds(),['import','local-1']);
    await page.click('.module-tab[data-view="wallpaperLocal"]');
    assert.deepEqual(await gridIds(),firstVisit);
    await page.evaluate(()=>Promise.all([...document.querySelectorAll(".template-card img")].map(i=>i.decode())));
    await page.screenshot({path:`${output}/grid-${viewport.width}.png`});
    const count=await page.evaluate(()=>window.componentFixture.commands.length);
    await card.click();
    const dialog=page.locator(".template-detail");
    await dialog.waitFor();
    assert.equal(await page.evaluate(()=>window.componentFixture.commands.length),count);
    assert.equal(await dialog.locator(".kd-node").count(),4);
    assert.equal(await dialog.locator("[data-piece]").count(),4);
    assert.ok(await dialog.evaluate(d=>d.scrollWidth<=d.clientWidth && d.scrollHeight<=d.clientHeight));
    await page.screenshot({path:`${output}/detail-${viewport.width}.png`});
    await dialog.locator('[data-component-index="2"]').click();
    assert.equal(await dialog.locator('[data-piece="2"]').getAttribute("aria-pressed"),"true");
    assert.match(await dialog.innerText(),/300 ms/);
    await page.click('[data-piece="1"]');
    const clock=page.locator('[data-component-index="1"]');
    const original=await clock.innerHTML();
    await page.selectOption('[data-param=style]','analogClassic');
    await page.selectOption('[data-param=material]','acrylic');
    await page.locator('[data-param=size]').press('ArrowRight');
    assert.notEqual(await clock.innerHTML(),original);
    assert.equal(await clock.locator('.kd-piece').getAttribute('data-material'),'acrylic');
    await page.click('[data-param=enabled]');
    assert.equal(await clock.count(),0);
    await page.click('[data-param=enabled]');
    await page.click('[data-reset]');
    assert.equal(await clock.innerHTML(),original);
    const box=await clock.boundingBox();
    await page.mouse.move(box.x+box.width/2,box.y+box.height/2);
    await page.mouse.down();
    await page.mouse.move(box.x+box.width/2+24,box.y+box.height/2+19,{steps:5});
    await page.mouse.up();
    const moved=await clock.boundingBox();
    assert.ok(moved.x>box.x+20&&moved.y>box.y+15);
    const x=Number(await page.inputValue('[data-param=x]'));
    await clock.press('Shift+ArrowRight');
    assert.equal(Number(await page.inputValue('[data-param=x]')),x+10);
    await page.selectOption('[data-fit]','contain');
    assert.equal(await dialog.locator('[data-stage] img').evaluate(img=>img.style.objectFit),'contain');
    assert.equal(await page.evaluate(()=>window.componentFixture.commands.length),count,'preview is local');
    const apply=viewport.width===960;
    await dialog.locator(apply?'[data-template-action=apply]':'[data-save-copy]').click();
    const name=dialog.locator('input[name=name]');
    await name.fill('副本');
    await name.press('Enter');
    const submitted=await page.evaluate(()=>window.componentFixture.commands.at(-1));
    assert.equal(submitted.action,'customize');
    assert.equal(submitted.apply,apply);
    assert.equal(submitted.id,items[0].id);
    assert.equal(submitted.name,'副本');
    assert.deepEqual(submitted.papers,[{display:'1',id:null,fit:'contain'}]);
    assert.deepEqual(submitted.changes,[{kind:'clock',index:0,values:{x:x+10,y:Number(await page.inputValue('[data-param=y]'))}}]);
    await page.evaluate(items=>{
      const copy={...items[0],id:'73ca47a3-5345-4ac0-9a5f-6daa4f000100',name:'副本'};
      window.componentFixture.receive({type:'desktop-templates',version:1,createdId:copy.id,items:[...items,copy],undo:true,notice:'',reopen:false});
    },items);
    await dialog.waitFor({state:"detached"});
    assert.equal(await page.locator('.template-card').count(),4);
    await card.click();
    await page.click('[data-piece="1"]');
    assert.equal(await page.inputValue('[data-param=x]'),String(items[0].details.components[1].x));
    await page.keyboard.press("Escape");
    await dialog.waitFor({state:"detached"});
    await card.click();
    const action=viewport.width===680?"apply":"export";
    await page.click(`[data-template-action="${action}"]`);
    assert.deepEqual(await page.evaluate(()=>window.componentFixture.commands.at(-1)),
      {scope:"desktop-templates",version:1,action,id:items[0].id});
    assert.deepEqual(report.errors,[]);
    assert.deepEqual(report.consoleErrors,[]);
    console.log(viewport,"passed");
    await context.close();
  }
} finally {await harness.close();}
