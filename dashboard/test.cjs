// Run from the project root after dashboard/build.sh. No live Home Assistant connection is used.
const {chromium}=require('../.tools/dashboard-test/node_modules/playwright-core'),assert=require('assert');
(async()=>{
const browser=await chromium.launch();
try{
const p=await browser.newPage({viewport:{width:390,height:850}});
p.on('pageerror',console.error);
await p.setContent('<body style="margin:6px"><now-playing-clock></now-playing-clock></body>');
await p.addScriptTag({path:'build/now-playing-clock.js',type:'module'});
await p.evaluate(async()=>{
await customElements.whenDefined('now-playing-clock');
const c=document.querySelector('now-playing-clock'); c.setConfig({prefix:'now_playing_example'});
window.actions=[]; const states={};
for (const [k,v] of Object.entries({idle:'miami',cover:'large',layout:'original',coverLayout:'original',color:'from the cover',backdrop:'plate',hours:'on',always:'off',progress:'on',auto:'off',fade:'800.0',saturation:'145.0',words:'on',fit:'crop',paused:'cover',idleMode:'clock',night:'10',minimum:'8'}))states[c.entityId(k)]={state:v};
states[c.entityId('brightness')]={state:'on',attributes:{brightness:76}};
for(const [k,v] of Object.entries({track_title:'Sunlight',track_album:'Clouds',track_artist:'Test',track_duration:'200',track_progress:'60',playback_state:'playing'}))states['sensor.now_playing_example_'+k]={state:v};
c.hass={config:{time_zone:'America/Chicago'},states,callService:async(d,s,a)=>window.actions.push([d,s,a])};
});
const picker=await p.evaluate(()=>{
 const C=customElements.get('now-playing-clock');
 const c=document.querySelector('now-playing-clock');
 const states={...c.h.states,'camera.now_playing_panel':{attributes:{}}};
 const one=C.getStubConfig({states});
 const another=Object.fromEntries(Object.entries(states).filter(([id])=>id.startsWith('select.')).map(([id,s])=>[id.replace('example','other'),s]));
 const many=C.getStubConfig({states:{...states,...another}});
 const empty=C.getStubConfig({states:{}});
 const sample=document.createElement('now-playing-clock');
 sample.setConfig(empty); sample.hass=c.h;
 sample.setConfig(one);
 return [window.customCards.filter(e=>e.type==='now-playing-clock').length,one.entity,one.camera,
   many.entity??null,empty.entity??null,sample.entityPrefix,C.getConfigForm().schema.map(f=>f.name)];
});
assert.deepEqual(picker,[1,'select.now_playing_example_clock_face','camera.now_playing_panel',null,null,'now_playing_example',['entity','camera']]);
await p.waitForFunction(()=>document.querySelector('now-playing-clock').w);
assert.equal(await p.locator('time').textContent(),'2:00 / 3:20');
assert.equal(await p.locator('.tile').count(),18);
await p.click('[data-move="1"]');
assert.equal(await p.locator('h3').textContent(),'Arcade');
await p.click('[data-move="-1"]');
assert.equal(await p.locator('h3').textContent(),'Miami');
await p.click('summary');
await p.click('[data-key=progress]');
await p.locator('[data-key=brightness]').press('ArrowRight');
await p.locator('[data-key=saturation]').press('ArrowRight');
assert.deepEqual(await p.evaluate(()=>document.querySelector('now-playing-clock').draft),{progress:'off',brightness:'31',saturation:'150'});
await p.click('[data-reset]');await p.click('summary');
await p.evaluate(()=>{document.querySelector('now-playing-clock').root.querySelector('.strip').scrollLeft=2000});
const offset=()=>p.locator('.strip').evaluate(el=>el.scrollLeft);
const before=await offset();
await p.click('[data-face=daylight]');
assert.equal(await offset(),before);
await p.evaluate(()=>{
const c=document.querySelector('now-playing-clock');
c.hass={...c.h,states:{...c.h.states,[c.entityId('words')]:{state:'off'}}};
});
assert.equal(await offset(),before);
await p.click('[data-move="1"]');assert.equal(await p.locator('h3').textContent(),'Classic');
await p.click('[data-layout=corner]');assert.equal(await p.evaluate(()=>document.querySelector('now-playing-clock').values.idle),'corner');
await p.click('[data-move="-1"]');assert.equal(await p.locator('h3').textContent(),'Daylight');
await p.hover('[data-face=daylight]');
for(const dark of [false,true]){
 await p.evaluate(d=>{document.body.style.background=d?'#222':'white';document.body.style.setProperty('--primary-text-color',d?'#eee':'#141414')},dark);
 const color=await p.locator('[data-face=daylight]').evaluate(el=>getComputedStyle(el).color);
 assert.equal(color,dark?'rgb(238, 238, 238)':'rgb(20, 20, 20)');
}
await p.evaluate(()=>{const c=document.querySelector('now-playing-clock');c.hass={...c.h,states:{...c.h.states,'sun.sun':{attributes:{elevation:-22,azimuth:345}},'sensor.moon_phase':{state:'waxing_gibbous'}}}});
await p.locator('.strip').evaluate((el,n)=>el.scrollLeft=n,before);
await p.click('[data-layout=stacked]');assert.equal(await offset(),before);await p.click('[data-reset]');
assert.equal(await p.locator('h3').textContent(),'Miami');
await p.click('[data-tab=cover]');await p.click('[data-face=lunar]');await p.click('[data-layout=bar]');
assert.equal(await p.evaluate(()=>actions.length),0);
await p.click('[data-apply]');
assert.deepEqual(await p.evaluate(()=>actions.map(a=>a[2])),[
  {entity_id:'select.now_playing_example_clock_face_over_the_cover',option:'lunar'},
  {entity_id:'select.now_playing_example_clock_layout_over_the_cover',option:'bar'}
]);
assert.equal(await p.evaluate(()=>actions.length),2);
}finally{await browser.close()}
})();
