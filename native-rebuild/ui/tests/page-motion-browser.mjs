import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
import {createBrowserHarness,createFixturePage} from './component-settings-browser.mjs';

const harness=await createBrowserHarness('build-artifacts/desktop-redesign/motion-b');
async function sample(page,action){
  return page.evaluate(async action=>{
    document.querySelector(action).click();
    await Promise.resolve();await Promise.resolve();await Promise.resolve();
    return [...document.querySelectorAll('[data-page-motion]')].map(element=>{
      const animation=element.getAnimations().find(a=>a.effect.target===element);
      const frames=animation.effect.getKeyframes();
      const translate=value=>value.includes(' ')?value:`${value} 0px`;
      return {kind:element.dataset.pageMotion,duration:animation.effect.getTiming().duration,
        from:translate(frames[0].translate),to:translate(frames.at(-1).translate),
        toolbar:!!element.closest('.ModuleToolbar,.desktop-design-tabs,.store-tabs,#titlebar')};
    });
  },action);
}
const finish=page=>page.evaluate(()=>document.getAnimations().forEach(a=>a.finish()));
try{
  for(const viewport of [{width:1536,height:864},{width:680,height:864}]){
    const {page,context,report,output}=await createFixturePage(harness,viewport);
    await page.route('**/assets/store/catalog.json',route=>route.fulfill({
      path:fileURLToPath(new URL('./desktop-catalog.fixture.json',import.meta.url))
    }));
    await page.evaluate(theme=>document.documentElement.dataset.uiTheme=theme,viewport.width===680?'light-blue':'dark-violet');
    let animations=await sample(page,'.module-tab[data-view=desktopDesign]');
    assert.ok(animations.length);
    assert.ok(animations.every(a=>a.kind==='page'&&a.from==='0px 6px'&&a.duration===180&&!a.toolbar));
    await finish(page);
    await page.evaluate(()=>{
      const state=window.componentFixture.received.find(message=>message.type==='wallpaper-state');
      window.componentFixture.receive({...state,revision:state.revision+1});
    });
    assert.equal(await page.locator('[data-page-motion]').count(),0,'background snapshots do not replay navigation');
    animations=await sample(page,'.desktop-design-tabs [data-view=desktopBeauty]');
    assert.deepEqual(animations.map(a=>[a.kind,a.from,a.duration]),[['category','10px 0px',160]]);
    await finish(page);
    animations=await sample(page,'.desktop-design-tabs [data-view=wallpaperLibrary]');
    assert.equal(animations[0].from,'-10px 0px');
    await finish(page);
    await page.click('.desktop-design-tabs [data-view=desktopBeauty]');await finish(page);
    animations=await sample(page,'[data-open=clock]');
    assert.ok(animations.every(a=>a.kind==='detail'&&a.duration===220&&a.from==='18px 0px'));
    assert.ok(animations.length);
    await finish(page);
    animations=await sample(page,'[data-tab=details]');
    assert.deepEqual(animations.map(a=>[a.kind,a.duration]),[['settings',140]]);
    await finish(page);
    assert.equal(await page.locator('.settings-side-nav').getAttribute('data-page-motion'),null);
    animations=await sample(page,'[data-action=back]');
    assert.ok(animations.length&&animations.every(a=>a.kind==='return'&&a.from==='-18px 0px'));
    await finish(page);
    assert.equal(await page.locator('[data-open=clock]').evaluate(el=>el===document.activeElement),true);
    await page.click('[data-titlebar-settings]');await finish(page);
    animations=await sample(page,'button[data-settings-section=about]');
    assert.deepEqual(animations.map(a=>[a.kind,a.duration]),[['settings',140]]);
    await finish(page);
    await page.click('.module-tab[data-view=store]');await finish(page);
    animations=await sample(page,'#shop-wallpapers');
    assert.equal(animations[0].kind,'category');assert.equal(animations[0].from,'10px 0px');
    await finish(page);
    animations=await sample(page,'#shop-widgets');
    assert.equal(animations[0].from,'10px 0px');await finish(page);
    await page.locator('.store-card').first().click();
    assert.equal(await page.locator('dialog[open]').getAttribute('data-dialog-motion'),'');
    await finish(page);
    await page.evaluate(()=>{
      const input=document.querySelector('[data-option=size]');
      input.value='235';input.dispatchEvent(new Event('input',{bubbles:true}));
    });
    assert.equal(await page.locator('[data-page-motion]').count(),0);
    assert.equal(await page.locator('[data-option=size]').inputValue(),'235');
    const closing=await page.evaluate(()=>{
      document.querySelector('[data-buy=close]').click();
      const dialog=document.querySelector('dialog[open]');
      return {inert:dialog.inert,closing:dialog.hasAttribute('data-dialog-closing'),
        duration:dialog.getAnimations().find(a=>a.effect.target===dialog).effect.getTiming().duration};
    });
    assert.deepEqual(closing,{inert:true,closing:true,duration:130});
    await finish(page);await page.locator('dialog[open]').waitFor({state:'detached'});
    await page.click('#shop-catalog');await finish(page);
    const inspector=await page.evaluate(()=>{
      document.querySelector('.store-card').click();
      const dialog=document.querySelector('.kd-studio');
      const animation=dialog.getAnimations().find(a=>a.effect.target===dialog);
      const panel=dialog.querySelector('.kd-inspector');
      const stagger=panel.getAnimations().find(a=>a.effect.target===panel);
      return {duration:animation.effect.getTiming().duration,delay:stagger.effect.getTiming().delay,
        contentInert:document.querySelector('#content').inert};
    });
    assert.deepEqual(inspector,{duration:220,delay:40,contentInert:true});
    await finish(page);
    await page.screenshot({path:`${output}/${viewport.width}-template.png`,animations:'disabled'});
    await page.keyboard.press('Escape');await finish(page);
    await page.locator('dialog[open]').waitFor({state:'detached'});
    await page.waitForFunction(()=>!document.querySelector('#content').inert);
    assert.equal(await page.locator('#content').evaluate(el=>el.inert),false);
    // Interruptions go directly to the newest route without retaining pages.
    await page.evaluate(()=>{
      for(const view of ['desktopDesign','publish','store'])
        document.querySelector(`.module-tab[data-view="${view}"]`).click();
    });
    assert.equal(await page.locator('.module-tab.active').getAttribute('data-view'),'store');
    await page.emulateMedia({reducedMotion:'reduce'});
    assert.equal(await page.locator('[data-page-motion]').count(),0);
    animations=await sample(page,'.module-tab[data-view=desktopDesign]');
    assert.deepEqual(animations,[]);
    await page.click('.desktop-design-tabs [data-view=desktopBeauty]');
    assert.equal(await page.locator('[data-page-motion]').count(),0);
    await page.click('.module-tab[data-view=store]');await page.click('#shop-widgets');
    await page.locator('.store-card').first().click();
    assert.equal(await page.locator('dialog[open]').evaluate(el=>el.getAnimations().length),0);
    await page.keyboard.press('Escape');await page.locator('dialog[open]').waitFor({state:'detached'});
    assert.deepEqual(report.errors,[]);assert.deepEqual(report.consoleErrors,[]);
    assert.deepEqual(report.httpErrors,[]);
    console.log(`${viewport.width}px B motion, directions, focus, dialogs, rapid navigation and reduced motion passed`);
    await context.close();
  }
}finally{await harness.close();}
