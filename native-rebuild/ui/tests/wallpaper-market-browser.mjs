import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
import {createBrowserHarness,createFixturePage} from './component-settings-browser.mjs';
import {validHostMessage} from '../bridge.js';

// Use the bundled artwork to exercise the official list offline. No fixture
// metadata is added to the client catalog or sent to a wallpaper service.
const assets=['dusk','mist','coast','dunes','aurora','silk'];
const titles=['暮色山湖','林间薄雾','海岸微澜','沙丘落日','极光漫游','柔光'];
const url=art=>`https://static.lumedesktop.com/wallpaper/${art}`;
const catalog=['video','image'].flatMap(kind=>assets.map((art,i)=>({
  id:`${kind}-${art}`,title:titles[i],kind,thumbnail:`${url(art)}.jpg`,
  url:`${url(art)}.${kind==='image'?'jpg':'mp4'}`,width:2560,height:1440,
  bytes:(kind==='image'?2:32)*1024*1024+i*100000,libraryId:'',
})));
const harness=await createBrowserHarness('build-artifacts/wallpaper-market');
try{
  for(const viewport of [{width:1160,height:790},{width:680,height:864}]){
    const {page,context,report,output}=await createFixturePage(harness,viewport);
    await page.route('https://static.lumedesktop.com/wallpaper/*.jpg',route=>{
      const art=pathOf(route.request().url());
      assert.ok(assets.includes(art));
      return route.fulfill({path:fileURLToPath(new URL(`../assets/store/${art}.jpg`,import.meta.url))});
    });
    function pathOf(source){return new URL(source).pathname.split('/').at(-1).split('.')[0];}
    const base=await page.evaluate(()=>window.componentFixture.received.find(m=>m.type==='wallpaper-state'));
    const message={...base,revision:base.revision+1,catalog,
      library:[{id:'local-1',title:'本地图片',kind:'image',bytes:4096,missing:false,thumbnail:'',url:''}]};
    assert.equal(validHostMessage(message),true);
    await page.evaluate(state=>window.componentFixture.receive(state),message);
    await page.click('.module-tab[data-view=store]');
    await page.click('#shop-wallpapers');
    assert.equal(await page.locator('.wallpaper-grid [data-wallpaper-source=official]').count(),6);
    assert.equal(await page.locator('.wallpaper-import-card').count(),0);
    await page.click('[data-wallpaper-select-trigger]');
    await page.click('[data-wallpaper-option][data-value=image]');
    await page.waitForSelector('[data-wallpaper-id=image-dusk]');
    await page.evaluate(()=>Promise.all([...document.querySelectorAll('.wallpaper-card img')].map(img=>img.decode())));
    await page.screenshot({path:`${output}/store-${viewport.width}.png`});
    await page.fill('.SearchInput','山湖');
    await page.locator('.SearchInput').press('Enter');
    assert.equal(await page.locator('.wallpaper-grid [data-wallpaper-source=official]').count(),1);
    await page.click('[data-wallpaper-id=image-dusk]');
    await page.waitForSelector('.wallpaper-detail-bar');
    await page.click('.wallpaper-detail-back');
    assert.equal(await page.inputValue('.SearchInput'),'山湖');
    assert.equal(await page.locator('.store-tabs [aria-selected=true]').getAttribute('id'),'shop-wallpapers');
    await page.click('.SearchClear');
    await page.locator('#shop-wallpapers').press('ArrowLeft');
    await page.waitForSelector('#shop-catalog[aria-selected=true]');
    await page.locator('#shop-catalog').press('ArrowRight');
    await page.waitForSelector('#shop-wallpapers[aria-selected=true]');
    await page.locator('#shop-wallpapers').press('ArrowRight');
    await page.waitForSelector('#shop-widgets[aria-selected=true]');
    await page.click('.module-tab[data-view=desktopDesign]');
    await page.click('[data-view=wallpaperLibrary]');
    await page.waitForSelector('.wallpaper-import-card');
    assert.equal(await page.locator('[data-wallpaper-id=local-1]').count(),1);
    await page.click('.module-tab[data-view=wallpaperLocal]');
    assert.equal(await page.locator('[data-wallpaper-drop-zone],.wallpaper-grid').count(),0);
    assert.deepEqual(report.errors,[]);
    assert.deepEqual(report.consoleErrors,[]);
    assert.deepEqual(report.remoteRequests,[]);
    assert.deepEqual(report.httpErrors,[]);
    console.log(viewport,'passed');
    await context.close();
  }
}finally{await harness.close();}
