import {createBrowserHarness,createFixturePage,viewports} from "./component-settings-browser.mjs";
import assert from "node:assert/strict";
import {readFile} from "node:fs/promises";

const asset=file=>readFile(new URL("../assets/store/"+file,import.meta.url));
const items=await Promise.all(JSON.parse(await asset("catalog.json")).slice(0,3).map(async product=>{
  const {id,name,art,material}=product;
  const tile=(kind,width)=>({kind,index:0,enabled:true,locked:false,width,height:190,material,...product[kind]});
  const details={
    screens:[{id:"1",primary:true,w:1920,h:1080,x:0,y:0,dpi:96}],
    wallpapers:[{id:art,title:name,display:"1",fit:"cover",volume:0,paused:false,width:2560,height:1440,
      source:"local",kind:"image",thumbnail:(await asset(art+".jpg")).toString("base64")}],
    components:[tile("calendar",190),tile("clock",190),{kind:"island",index:0,width:260,height:48,placed:false,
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
    const add=await page.locator(".wallpaper-import-card").boundingBox();
    const tile=await card.boundingBox();
    assert.ok(Math.abs(add.width-tile.width)<1 && Math.abs(add.height-tile.height)<1);
    await page.evaluate(()=>Promise.all([...document.querySelectorAll(".template-card img")].map(i=>i.decode())));
    await page.screenshot({path:`${output}/grid-${viewport.width}.png`});
    const count=await page.evaluate(()=>window.componentFixture.commands.length);
    await card.click();
    const dialog=page.locator(".template-detail");
    await dialog.waitFor();
    assert.equal(await page.evaluate(()=>window.componentFixture.commands.length),count);
    assert.equal(await dialog.locator(".layout-mark").count(),4);
    assert.ok(await dialog.evaluate(d=>d.scrollWidth<=d.clientWidth && d.scrollHeight<=d.clientHeight));
    await page.screenshot({path:`${output}/detail-${viewport.width}.png`});
    await dialog.locator('[data-component-index="2"]').click();
    assert.equal(await dialog.locator("details[open]").count(),1);
    assert.match(await dialog.innerText(),/300 ms/);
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
