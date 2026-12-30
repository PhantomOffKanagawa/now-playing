// Run from the project root after dashboard/build.sh. No live Home Assistant connection is used.
const {chromium}=require('../.tools/dashboard-test/node_modules/playwright-core'),assert=require('assert');
(async()=>{
const browser=await chromium.launch();
try{
const p=await browser.newPage({viewport:{width:390,height:850}});
p.on('pageerror',console.error);
await p.route('https://ha.test/**',route=>route.fulfill({contentType:'text/html',body:'<body></body>'}));
await p.goto('https://ha.test/');
await p.setContent('<body style="margin:6px"><now-playing-clock></now-playing-clock></body>');
await p.addScriptTag({path:'build/now-playing-clock.js',type:'module'});
await p.evaluate(async()=>{
await customElements.whenDefined('now-playing-clock');
const c=document.querySelector('now-playing-clock'); c.setConfig({prefix:'now_playing_example'});
window.actions=[]; const states={};
for (const [k,v] of Object.entries({idle:'miami',cover:'large',layout:'original',coverLayout:'original',color:'from the cover',backdrop:'plate',hours:'on',always:'off',progress:'on',auto:'off',fade:'800.0',saturation:'145.0',redGain:'100.0',greenGain:'100',blueGain:'100',words:'on',fit:'crop',paused:'cover',idleMode:'clock',night:'10',nightMode:'off',nightAction:'dim',nightStart:'22:00:00',nightEnd:'07:00:00',nightLight:'3.0',minimum:'8'}))states[c.entityId(k)]={state:v};
states[c.entityId('brightness')]={state:'on',attributes:{brightness:76}};
for(const [k,v] of Object.entries({track_title:'Sunlight',track_album:'Clouds',track_artist:'Test',track_duration:'200',track_progress:'60',playback_state:'playing'}))states['sensor.now_playing_example_'+k]={state:v};
c.hass={config:{time_zone:'America/Chicago'},states,callService:async(d,s,a)=>window.actions.push([d,s,a])};
});
assert.deepEqual(await p.evaluate(()=>{
 const C=customElements.get('now-playing-clock'), prefix='now_playing_example';
 const states={'camera.now_playing_example_panel':{}, 'camera.kitchen':{}};
 const entities={'select.now_playing_example_clock_face':{device_id:'a'},'camera.kitchen':{device_id:'a'}};
 const first=C.panelCamera({states,entities},prefix);
 entities['camera.now_playing_example_panel']={device_id:'b'};
 return [first,C.panelCamera({states,entities},prefix)];
}),['camera.now_playing_example_panel','camera.kitchen']);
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
assert.equal(await p.evaluate(()=>window.customCards.find(e=>e.type==='now-playing-clock').name),require('../hacs.json').name);
assert.equal(await p.locator('header h2').textContent(),'Now Playing');
for (const [board,side] of [['MatrixPortal S3',64],['Cosmic Unicorn',32]]) {
  await p.evaluate(board=>{
    const c=document.querySelector('now-playing-clock');
    c.hass={...c.h,states:{...c.h.states,'sensor.now_playing_example_display_board':{state:board}}};
  },board);
  await p.waitForFunction(side=>{
    const c=document.querySelector('now-playing-clock');
    return c.w && c.side===side && c.root.querySelector('.stage small').textContent.includes(side+'×'+side);
  },side);
  assert.equal(await p.locator('[data-key="auto"]').count(),side===32?1:0);
  await p.click('.display>summary');
  await p.click('.schedule>summary');
  const key=k=>p.locator('[data-key="'+k+'"]');
  assert(!await key('nightStart').isVisible());
  assert.equal(await key('nightMode').locator('option:enabled').count(),side===32?4:2);
  await key('nightMode').selectOption('by the clock');
  assert.equal(await key('nightStart').inputValue(),'22:00');
  assert.equal(await key('nightEnd').inputValue(),'07:00');
  assert.match(await p.locator('.schedule summary small').textContent(),/22:00–07:00/);
  assert(await key('night').isVisible());
  await key('nightAction').selectOption('dark');
  assert(!await key('night').isVisible());
  await key('nightStart').fill('23:15');
  await key('nightEnd').fill('06:45');
  await p.click('[data-apply]');
  assert.deepEqual(await p.evaluate(()=>actions),[
    ['select','select_option',{entity_id:'select.now_playing_example_at_night',option:'dark'}],
    ['time','set_value',{entity_id:'time.now_playing_example_night_begins',time:'23:15:00'}],
    ['time','set_value',{entity_id:'time.now_playing_example_night_ends',time:'06:45:00'}],
    ['select','select_option',{entity_id:'select.now_playing_example_night_mode',option:'by the clock'}]
  ]);
  await p.evaluate(()=>{window.actions=[]});
  await key('nightEnd').fill('23:15');
  assert.match(await p.locator('.schedule .hint').textContent(),/different times/);
  if(side===32){
    await key('nightMode').selectOption('both');
    assert(await key('nightLight').isVisible());
    await key('nightMode').selectOption("by the room's light");
    assert(!await key('nightStart').isVisible());
  }
  await p.click('[data-reset]');
  await p.click('.schedule>summary');
  await p.click('.display>summary');
}
assert.equal(await p.locator('time').textContent(),'2:00 / 3:20');
assert.equal(await p.locator('.tile').count(),18);
await p.click('[data-move="1"]');
assert.equal(await p.locator('h3').textContent(),'Arcade');
await p.click('[data-move="-1"]');
assert.equal(await p.locator('h3').textContent(),'Miami');
await p.click('.display>summary');
assert.equal(await p.locator('.group[open]').count(),0);
await p.click('.playback>summary');
await p.click('[data-key=progress]');
await p.click('.light>summary');
assert.equal(await p.locator('.group[open]').count(),1);
await p.locator('[data-key=brightness]').press('ArrowRight');
await p.click('.art>summary');
await p.locator('[data-key=saturation]').press('ArrowRight');
assert.deepEqual(await p.evaluate(()=>document.querySelector('now-playing-clock').draft),{progress:'off',brightness:'31',saturation:'150'});
assert.equal(await p.locator('.art summary small').textContent(),'Crop · 150% saturation');
await p.click('[data-reset]');
await p.click('.balance>summary');
await p.locator('[data-key=redGain]').press('ArrowLeft');
assert.equal(await p.locator('.balance summary small').textContent(),'99% · 100% · 100%');
await p.click('[data-reset]');
await p.setViewportSize({width:320,height:750});
for(const group of ['clock','light','playback','balance','schedule','art']){
  await p.click('.'+group+'>summary');
  assert(await p.locator('.group.'+group).evaluate(el=>el.open&&el.scrollWidth<=el.clientWidth+1));
}
await p.setViewportSize({width:390,height:850});
await p.click('.display>summary');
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
// Exercise panel services locally with synthetic states and a dummy sign-in.
await p.evaluate(()=>{
 const c=document.querySelector('now-playing-clock'),states=c.h.states;
 window.actions=[];
 for(const [key,state] of Object.entries({
  'text.now_playing_example_media_player':'media_player.tv media_player.missing',
  'select.now_playing_example_source':'Home Assistant','text.now_playing_example_spotify_sign_in':'',
  'button.now_playing_example_forget_spotify':'unknown','sensor.now_playing_example_spotify':'not signed in'
 }))states[key]={state,attributes:{}};
 const entities={};
 for(const [name,platform] of Object.entries({tv:'cast',kitchen:'music_assistant',bedroom:'mass',office:'sonos',deck:'cast'})){
  const key='media_player.'+name;
  states[key]={state:'idle',attributes:{friendly_name:name}};
  entities[key]={platform};
 }
 c.hass={...c.h,entities};
});
await p.click('.sources summary');
assert.equal(await p.locator('dialog[open]').count(),0);
await p.click('.choosePlayers');
await p.check('[value="media_player.deck"]');
await p.click('.undoPlayers');
await p.click('.choosePlayers');
assert.equal(await p.locator('.players input:checked').count(),2);
const options=()=>p.locator('.players input').evaluateAll(inputs=>inputs.map(i=>i.value));
await p.check('.filter');
assert.deepEqual(await options(),['media_player.tv','media_player.missing','media_player.bedroom','media_player.kitchen']);
await p.fill('.picker input[type=search]','kitch');
assert.equal((await options()).length,3);
await p.check('[value="media_player.kitchen"]');
await p.fill('.picker input[type=search]','');
await p.check('[value="media_player.bedroom"]');
await p.uncheck('.filter');
assert(await p.locator('[value="media_player.deck"]').isDisabled());
await p.click('[value="media_player.missing"]');
assert.equal(await p.evaluate(()=>actions.length),0);
await p.click('.savePlayers');
assert.deepEqual(await p.evaluate(()=>actions[0]),['text','set_value',{entity_id:'text.now_playing_example_media_player',value:'media_player.tv media_player.kitchen media_player.bedroom'}]);
assert.equal(await p.locator('.players input:checked').count(),3);
await p.evaluate(()=>{
 const c=document.querySelector('now-playing-clock');
 c.h.states[actions[0][2].entity_id].state=actions[0][2].value;
 c.hass=c.h;
});
assert.equal(await p.locator('dialog[open]').count(),0);
assert.match(await p.locator('.selection').textContent(),/kitchen/);
await p.selectOption('.source','both');
assert.deepEqual(await p.evaluate(()=>actions[1]),['select','select_option',{entity_id:'select.now_playing_example_source',option:'both'}]);
await p.click('.chooseSpotify');
const field=p.locator('.sources input[type=password]');
assert.equal(await p.locator('.spotify a').getAttribute('href'),'https://nowplaying.spooo.ky/install/#spotify');
const failure='Could not reach accounts.spotify.com:443. Check the panel’s internet access. Retrying automatically.';
await p.evaluate(message=>{
  const c=document.querySelector('now-playing-clock');
  c.h.states['sensor.now_playing_example_spotify'].state=message;
  c.hass=c.h;
},failure);
assert.equal(await p.locator('.spotifyDetail').textContent(),failure);
assert(await p.locator('.spotifyDetail').evaluate(el=>el.scrollWidth<=el.clientWidth+1 && el.clientHeight>20));
await field.fill('discard');
await p.keyboard.press('Escape');
await p.click('.chooseSpotify');
assert.equal(await field.inputValue(),'');
await field.fill('invalid');
await p.click('.connect');
assert.equal(await p.evaluate(()=>actions.length),2);
const fake='a'.repeat(32)+':'+ 'x'.repeat(64);
await field.fill(fake);
await p.click('.connect');
assert.equal(await field.inputValue(),'');
assert.deepEqual(await p.evaluate(()=>actions[2]),['text','set_value',{entity_id:'text.now_playing_example_spotify_sign_in',value:fake}]);
await p.evaluate(()=>{
 const c=document.querySelector('now-playing-clock');
 c.h.states['sensor.now_playing_example_spotify'].state='connected';
 c.hass=c.h;
});
await p.click('.chooseSpotify');
await p.click('.forget');
assert.equal(await p.evaluate(()=>actions.length),3);
p.once('dialog',d=>d.accept());
await p.click('.forget');
assert.deepEqual(await p.evaluate(()=>actions[3]),['button','press',{entity_id:'button.now_playing_example_forget_spotify'}]);
await p.setViewportSize({width:320,height:750});
assert(await p.locator('.sources').evaluate(el=>el.scrollWidth<=el.clientWidth+1));
await p.click('.choosePlayers');
assert(await p.locator('.picker').evaluate(el=>el.scrollWidth<=el.clientWidth+1&&el.getBoundingClientRect().right<=innerWidth));
await p.keyboard.press('Escape');
await p.click('.chooseSpotify');
assert(await p.locator('.spotify').evaluate(el=>el.scrollWidth<=el.clientWidth+1&&el.getBoundingClientRect().right<=innerWidth));
await p.keyboard.press('Escape');
await p.click('[data-reset]');
await p.route('https://ha.test/api/media_player_proxy/**',route=>route.fulfill({contentType:'image/svg+xml',body:'<svg xmlns="http://www.w3.org/2000/svg" width="80" height="40"><rect width="80" height="40" fill="red"/></svg>'}));
const bg=p.locator('.chooseBackground');
assert(await bg.evaluate(el=>el.hidden));
await p.evaluate(()=>{
 const c=document.querySelector('now-playing-clock');
 c.h.states['text.now_playing_example_clock_background_player']={state:'',attributes:{}};
 c.h.states['media_player.example_frame_tv']={state:'on',attributes:{friendly_name:'Example Frame TV',media_title:'Art Mode',art_mode_status:'on',entity_picture:'/api/media_player_proxy/media_player.example_frame_tv?token=dummy&cache=a'}};
 c.hass=c.h;
});
await p.click('.display>summary');
await p.click('.clock>summary');
await p.click('[data-tab=idle]');
await p.click('.sources>summary');
await bg.click();
await p.fill('.picker input[type=search]','example frame');
const tv=p.locator('.players input[value="media_player.example_frame_tv"]');
assert(await tv.isVisible());
assert.match(await p.locator('.players').textContent(),/Artwork/);
assert(await p.locator('.picker').evaluate(el=>el.scrollWidth<=el.clientWidth+1));
await p.check('.filter');
assert(!await tv.isVisible());
await p.uncheck('.filter');
await p.fill('.picker input[type=search]','example_frame');
await tv.check();
await p.click('.undoPlayers');
assert.equal(await bg.locator('small').textContent(),'None');
await bg.click();
await tv.check();
assert.equal(await p.locator('.players input:checked').count(),1);
await p.click('.savePlayers');
assert.equal(await bg.locator('small').textContent(),'Example Frame TV');
await p.waitForFunction(()=>document.querySelector('now-playing-clock').picturePixels?.[0]===255);
assert.match(await p.locator('.stage small').textContent(),/Player artwork/);
const request=p.waitForRequest(r=>r.url().endsWith('&cache=b'));
await p.evaluate(()=>{
 const c=document.querySelector('now-playing-clock');
 c.h.states['media_player.example_frame_tv'].attributes.entity_picture='/api/media_player_proxy/media_player.example_frame_tv?token=dummy&cache=b';
 c.hass=c.h;
});
await request;
await p.click('[data-apply]');
assert.deepEqual(await p.evaluate(()=>actions.at(-1)),['text','set_value',{entity_id:'text.now_playing_example_clock_background_player',value:'media_player.example_frame_tv'}]);
await p.evaluate(()=>{
 const c=document.querySelector('now-playing-clock');
 c.h.states['text.now_playing_example_clock_background_player'].state='media_player.example_frame_tv';
 delete c.h.states['media_player.example_frame_tv'].attributes.entity_picture;
 c.hass=c.h;
});
assert.match(await p.locator('.backgroundHint').textContent(),/No artwork/);
await bg.click();
await p.check('.players input[value=""]');
await p.click('.savePlayers');
await p.click('[data-apply]');
assert.deepEqual(await p.evaluate(()=>actions.at(-1)),['text','set_value',{entity_id:'text.now_playing_example_clock_background_player',value:''}]);
}finally{await browser.close()}
})();
