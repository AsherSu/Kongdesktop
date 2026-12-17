import test from 'node:test';
import assert from 'node:assert/strict';
import {spawnSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';
import {readFileSync} from 'node:fs';

test('page motion is a presentation adapter with bounded durations and cleanup',()=>{
  const source=readFileSync(new URL('../page-motion.js',import.meta.url),'utf8');
  assert.doesNotMatch(source,/setInterval|requestAnimationFrame|postMessage|innerHTML\s*=/);
  assert.match(source,/prefers-reduced-motion/);
  assert.match(source,/visibilitychange/);
  assert.match(source,/observer\.disconnect\(\)/);
  assert.match(source,/duration:130/);
  assert.match(source,/duration:220/);
});
test('B motion uses the real client navigation, dialogs and reduced motion',{
  skip:process.env.KONGDESKTOP_UI_BROWSER_TESTS!=='1',timeout:90000,
},()=>{
  const result=spawnSync(process.execPath,[fileURLToPath(new URL('./page-motion-browser.mjs',import.meta.url))],
    {encoding:'utf8',timeout:85000});
  assert.equal(result.status,0,result.stdout+result.stderr);
});
