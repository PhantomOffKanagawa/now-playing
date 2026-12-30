// One standalone Home Assistant module. build.sh embeds the firmware renderer.
const faces = 'large|stacked|ring|analog|plain analog|corner|bar|prism|sunset|disco|calendar|split|miami|arcade|vinyl|skyline|orbit|cassette|equalizer|lunar|daylight'.split('|');
// Keep firmware indices and old entity values stable while grouping the digital designs.
const classics=['large','stacked','bar','corner'];
const tileFor=face=>classics.includes(face)?'classic':face;
const gallery=[...new Set(faces.map(tileFor))];
function displayedLayout(face,layout){
  return layout==='original'&&classics.includes(face)&&face!=='large'?face:layout;
}
function target(tile,layout){
  if(tile==='classic'){
    if(['corner','bar','stacked'].includes(layout))return [layout,'original'];
    return ['large',layout];
  }
  return [tile,layout==='corner'?'original':layout];
}
const layouts = ['original','large','stacked','bar','with date'];
const backdrops = ['plate','dark plate','outline','shadow','none'];
const colors = {'from the cover':0xffffff,white:0xffffff,'warm white':0xffc48c,red:0xff281e,orange:0xff8214,yellow:0xffdc28,green:0x3ce65a,blue:0x3c78ff,purple:0xbe50ff};
const names = {background:'clock_background_player',idle:'clock_face',cover:'clock_face_over_the_cover',layout:'clock_layout',coverLayout:'clock_layout_over_the_cover',color:'clock_color',backdrop:'clock_backdrop',hours:'24_hour_clock',always:'clock_over_the_cover',
  progress:'progress_bar',words:'title_and_artist',auto:'auto_brightness',idleMode:'when_nothing_plays',
  paused:'when_paused',fit:'cover_fit',fade:'crossfade',saturation:'color_saturation',redGain:'red_gain',greenGain:'green_gain',blueGain:'blue_gain',brightness:'panel',minimum:'least_brightness',night:'night_brightness',
  nightMode:'night_mode',nightAction:'at_night',nightStart:'night_begins',nightEnd:'night_ends',nightLight:'night_below_room_light'};
const nightTimes=['nightStart','nightEnd'];
const nightModes={off:'Off','by the clock':'Schedule',"by the room's light":'Room light',both:'Schedule or room light'};
const keys = Object.keys(names);
const title = s => s[0].toUpperCase()+s.slice(1);
const instantiate = source => WebAssembly.instantiate(Uint8Array.from(atob(source), c=>c.charCodeAt(0)),
  {wasi_snapshot_preview1:{fd_close:()=>8,fd_seek:()=>8,fd_write:()=>8}}).then(({instance})=>{
  instance.exports._initialize(); return instance.exports;
});
const wasm = instantiate('__WASM__'), wasm64 = instantiate('__WASM64__');
const phases = ['new_moon','waxing_crescent','first_quarter','waxing_gibbous','full_moon','waning_gibbous','last_quarter','waning_crescent'];
function skyValues(h){
  const a=h.states['sun.sun']?.attributes || {};
  const read=name=>parseFloat(a[name] ?? h.states['sensor.sun_solar_'+name]?.state);
  return [read('elevation'),read('azimuth'),phases.indexOf(h.states['sensor.moon_phase']?.state)];
}
const style = `
:host{display:block;--accent:var(--primary-color,#039ac6);--text:var(--primary-text-color,#212121);--muted:var(--secondary-text-color,#666);--edge:var(--divider-color,#8884);--wash:color-mix(in srgb,var(--text) 6%,transparent);--tint:color-mix(in srgb,var(--accent) 15%,transparent)}
*{box-sizing:border-box}
ha-card{display:block;overflow:hidden;color:var(--text);font:400 14px/1.4 var(--ha-font-family-body,Roboto,sans-serif);container-type:inline-size}
header,.row,footer,.tabs{display:flex;align-items:center;justify-content:space-between;gap:8px}
header{padding:16px;flex-wrap:wrap}h2{font-size:20px;font-weight:500;line-height:1.25;margin:0}
small{font-size:12px;color:var(--muted)}.mark{display:flex;align-items:center;gap:10px}
svg{width:27px;height:27px;fill:var(--accent)}
button,select{font:inherit;background:var(--wash);border:1px solid transparent;border-radius:10px;color:var(--text);cursor:pointer;min-height:36px;padding:6px 11px}
button:hover:not(:disabled):not([aria-pressed=true]),select:hover{background:color-mix(in srgb,var(--text) 11%,transparent)}
button:focus-visible,select:focus-visible{outline:2px solid var(--accent);outline-offset:1px}
button[aria-pressed=true],button[aria-pressed=true]:hover{background:var(--tint);color:var(--text);border-color:var(--accent);font-weight:600}
button[aria-pressed=true]:hover{box-shadow:inset 0 0 0 1px var(--accent)}
button:disabled{opacity:.65;cursor:default}
.tabs{flex:auto;gap:2px;border-radius:20px;background:var(--wash);padding:3px}
.tabs button{flex:auto;font-size:13px;min-height:30px;padding:4px 13px;border-radius:18px}
.tabs button:not([aria-pressed=true]){background:transparent}
.stage{position:relative;margin:0 16px;padding:19px 0 13px;border-radius:12px;text-align:center;overflow:hidden;background:var(--wash)}
canvas{display:block;max-width:100%;aspect-ratio:1;background:#100f19}
.main{width:min(49cqw,206px);margin:auto;border:6px solid #171821;border-radius:12px;box-shadow:0 4px #0e0f15,0 10px 20px #10152666}
h3{font-size:18px;font-weight:600;margin:13px 0 0;color:var(--text)}
section{padding:12px 16px 0}.label{font-size:14px;font-weight:500;color:var(--text)}
.strip{display:flex;gap:8px;overflow:auto;padding:7px 2px;scrollbar-width:thin;scrollbar-color:var(--edge) transparent}
.tile{flex:0 0 76px;display:grid;justify-items:center;align-content:start;gap:6px;font-size:12px;line-height:1.2;padding:6px 2px;border:2px solid transparent}
.tile canvas{width:56px;border-radius:7px;border:3px solid #151321}
.arrows button{min-height:30px;padding:0;width:34px;font-size:22px;line-height:1;margin-left:5px;border-radius:18px}
.layouts{display:flex;gap:5px;margin:9px 0 5px;flex-wrap:wrap}
.layouts button{flex:auto;font-size:13px;padding:5px 7px}
[hidden]{display:none!important}
.playing{display:flex;gap:14px;align-items:center;margin:0 16px 16px}
.camera{width:96px;height:96px;flex:none;padding:0;overflow:hidden;border:none;background:#171821}
.snapshot{display:block;width:100%;height:100%;image-rendering:pixelated;color:#ccc}
.metadata{display:grid;min-width:0;flex:1;gap:2px}
.metadata>*{white-space:nowrap;text-overflow:ellipsis;overflow:hidden}
.mode{color:var(--accent);font-weight:600}
.track{font-size:16px}
.elapsed{display:flex;align-items:center;gap:8px;margin-top:5px}
progress{width:0;flex:1;height:7px;accent-color:var(--accent)}
time{font-size:11px;color:var(--muted);font-variant-numeric:tabular-nums}
input[type=range]{width:36%;margin-left:auto}output{min-width:58px;text-align:right;font-variant-numeric:tabular-nums}
details{margin:12px 16px 0;border-top:1px solid var(--edge);padding:12px 0 0}
summary{cursor:pointer;font-weight:500}label.row{font-size:14px;margin-top:8px}
select{min-height:35px;font-size:14px;max-width:60%}option{background:var(--card-background-color);color:var(--text)}input{accent-color:var(--accent);width:20px;height:20px}
footer{padding:13px 16px 10px}.apply{flex:1;min-height:42px}.apply:not(:disabled){background:var(--accent);color:var(--text-primary-color,#fff);font-weight:600}
.apply:hover:not(:disabled):not([aria-pressed=true]){background:var(--accent);filter:brightness(.92)}
.status{padding:0 17px 15px;font-size:12px;color:var(--muted)}
.display>summary{margin-bottom:6px}
.group{border:0;margin:0;padding:0}
.group summary{font-weight:400;list-style:none}
.group summary::-webkit-details-marker{display:none}
.group summary:hover{background:var(--wash);border-radius:10px}
.group[open] summary ha-icon:last-child{transform:rotate(90deg)}
.group summary small{display:block;color:color-mix(in srgb,var(--text) 35%,var(--muted))}
.group label.row{margin:0 4px;min-height:46px}
.group label:last-child{margin-bottom:8px}
.group input[type=range]{min-width:0;flex:1;height:36px}
.group input[role=switch]{appearance:none;flex:none;cursor:pointer;display:grid;align-items:center;width:38px;height:22px;border-radius:16px;padding:3px;background:var(--muted);margin:0}
.group input[role=switch]::before{content:"";width:16px;height:16px;border-radius:50%;background:white}
.group input[role=switch]:checked{background:var(--accent)}
.group input[role=switch]:checked::before{transform:translateX(16px)}
.group select{max-width:55%;min-width:0}
.group input[type=time]{width:auto;max-width:60%;min-width:0;height:36px;padding:0 8px;border:none;border-radius:10px;font:inherit;background:var(--wash);color:inherit}
.schedule .hint{font-size:12px;color:var(--muted);margin:3px 4px 8px}
.playerControls{overflow-wrap:anywhere}
.playerControls summary{margin-bottom:6px}
.playerControls small,.playerControls p{display:block;color:color-mix(in srgb,var(--text) 35%,var(--muted))}
.playerControls small:empty{display:none}
:is(.playerControls,.display) ha-icon{flex:none;color:var(--muted);--mdc-icon-size:21px}
:is(.sources,.display) .setting{display:flex;align-items:center;gap:12px;text-align:left;min-height:56px;width:100%;padding:6px 4px;background:none;border:none}
:is(.sources,.display) .setting>span{flex:1;min-width:0}
:is(.sources,.display) .setting>ha-icon:first-child{color:var(--accent)}
:is(.sources,.display) .setting small{white-space:nowrap;text-overflow:ellipsis;overflow:hidden}
.playerControls .source{max-width:56%;padding:6px;background:transparent;text-align:right}
.playerControls dialog{box-sizing:border-box;border:0;border-radius:var(--ha-dialog-border-radius,22px);background:var(--card-background-color,var(--ha-card-background,#fff));color:var(--text);font:inherit;width:min(440px,calc(100vw - 24px));max-width:none;max-height:90dvh;padding:20px;box-shadow:0 12px 44px #0004}
.playerControls dialog::backdrop{background:#0007}
.playerControls dialog[open]{display:flex;flex-direction:column;gap:14px}
.playerControls dialog>*{flex-shrink:0}
.playerControls .picker[open]{height:min(590px,90dvh)}
.playerControls .search,.playerControls input[type=password]{display:flex;align-items:center;gap:10px;padding:0 12px;height:44px;border-radius:12px;background:var(--wash);border:0;width:100%;color:inherit;font-size:16px}
.playerControls .search:focus-within{outline:2px solid var(--accent)}
.playerControls input[type=search]{min-width:0;width:100%;height:100%;font:inherit;font-size:16px;color:inherit;background:none;border:none;outline:none}
.playerControls input:is([type=checkbox],[type=radio]){flex:none;margin:0;width:18px;height:18px}
.playerControls .chip{display:flex;align-items:center;gap:8px;align-self:flex-start;cursor:pointer;border-radius:20px;padding:7px 12px;border:1px solid var(--edge);font-size:13px}
.playerControls .chip:has(:checked){background:var(--tint);border-color:var(--accent)}
.playerControls .players{flex:1;overflow:auto;overscroll-behavior:contain;min-height:60px}
.chooseBackground small{display:block;color:var(--muted)}
.players label{display:flex;gap:12px;align-items:center;padding:8px;min-height:48px;border-radius:10px;cursor:pointer}
.players label:has(:checked){background:var(--tint)}
.players label:hover{background:var(--wash)}
.players label:has(:checked):hover{background:var(--tint)}
.players label:has(:disabled){color:var(--muted);cursor:default}
.playerControls a{color:var(--accent)}
.playerControls p{margin:0}
.playerControls .spotifyDetail{overflow-wrap:anywhere;color:var(--text)}
.playerControls .actions{display:flex;justify-content:flex-end;gap:4px;align-items:center;flex-wrap:wrap}
.playerControls .actions button{border-radius:24px;padding:8px 16px;background:none;font-weight:500}
.playerControls .actions .forget{margin-right:auto;color:var(--error-color,#c33);padding-inline:6px}
.playerControls .actions :is(.connect,.savePlayers):not(:disabled){background:var(--accent);color:var(--text-primary-color,#fff)}
.sources .loginError{color:var(--error-color,#c33)}
@container(max-width:340px){header{flex-wrap:wrap}}
`;
class PanelClock extends HTMLElement {
  static panelCamera(hass,prefix){
    const states=hass?.states||{}, entities=hass?.entities||{};
    const device=entities['select.'+prefix+'_clock_face']?.device_id;
    const expected='camera.'+prefix+'_panel';
    if(states[expected]&&(!device||!entities[expected]?.device_id||entities[expected].device_id===device))return expected;
    if(device){
      const cameras=Object.keys(entities).filter(id=>id.startsWith('camera.')&&entities[id].device_id===device&&states[id]);
      if(cameras.length===1)return cameras[0];
    }
    return null;
  }
  static getStubConfig(hass){
    const states=hass?.states||{};
    const panels=Object.keys(states).filter(id=>/^select\.[a-z0-9_]+_clock_face$/.test(id)&&
      states[id+'_over_the_cover']&&states[id.replace(/_clock_face$/,'_clock_layout')]);
    const config={type:'custom:now-playing-clock',grid_options:{columns:12,rows:'auto'}};
    if(panels.length===1){
      config.entity=panels[0];
      const camera=this.panelCamera(hass,panels[0].slice(7,-11));
      if(camera)config.camera=camera;
      else if(!hass.entities?.[panels[0]]?.device_id&&states['camera.now_playing_panel'])config.camera='camera.now_playing_panel';
    }
    return config;
  }
  static getConfigForm(){
    return {
      schema:[
        {name:'entity',selector:{entity:{domain:'select'}}},
        {name:'camera',selector:{entity:{domain:'camera'}}},
      ],
      computeLabel:field=>field.name==='entity'?'Panel · choose its Clock face entity':'Panel camera (optional)',
    };
  }
  constructor(){
    super(); this.root=this.attachShadow({mode:'open'}); this.draft={}; this.tab='idle';
    this.root.addEventListener('click',e=>this.onClick(e.target.closest('button')?.dataset));
    this.root.addEventListener('input',({target})=>{
      if(target.type==='range')target.nextElementSibling.textContent=target.value+(target.dataset.key==='fade'?' ms':'%');
    });
    this.root.addEventListener('change',e=>{
      const k=e.target.dataset.key;
      if(nightTimes.includes(k)&&!e.target.value){e.target.value=this.values[k];return;}
      if(k) this.edit(k,e.target.type==='checkbox'?(e.target.checked?'on':'off'):e.target.value);
    });
    this.useRenderer(32);
  }
  useRenderer(side){
    if(this.side===side)return;
    this.side=side;
    this.w=null;
    (side===64?wasm64:wasm).then(w=>{if(this.side===side){this.w=w;this.draw()}}).catch(()=>this.message('This browser could not load the clock renderer.'));
  }
  setConfig(config){
    // Older manual cards use prefix. New cards get a native entity picker.
    const prefix=config.entity ? /^select\.([a-z0-9_]+)_clock_face$/.exec(config.entity)?.[1] : config.prefix;
    const camera=config.camera??null;
    this.legacyCamera=config.prefix&&!config.entity?'camera.now_playing_panel':null;
    if(!prefix||!/^[a-z0-9_]+$/.test(prefix)){
      this.entityPrefix=null; this.signature=null; this.draft={};
      this.root.innerHTML='<ha-card style="padding:18px">Now Playing · Choose the panel’s Clock face entity in the card editor.</ha-card>';
      return;
    }
    if(this.entityPrefix===prefix&&this.configuredCamera===camera)return;
    this.refreshPlayers=null;
    this.configuredCamera=camera; this.camera=camera; this.nextFrame=0;
    this.entityPrefix=prefix; this.signature=null; this.draft={};
    this.root.replaceChildren();
    if(this.h) this.hass=this.h;
  }
  getCardSize(){return 13}
  connectedCallback(){clearInterval(this.tick);this.tick=setInterval(()=>{this.draw(false);this.snapshot()},1000);this.draw();this.restoreStrip()}
  restoreStrip(){
    const strip=this.root.querySelector('.strip');
    if(!strip)return;
    const saved=this.positions?.[this.tab];
    if(saved!=null) strip.scrollLeft=saved;
    else this.reveal();
  }
  reveal(){
    const strip=this.root.querySelector('.strip'), active=strip?.querySelector('[aria-pressed=true]');
    if(!active||!strip.clientWidth)return;
    const a=active.getBoundingClientRect(), b=strip.getBoundingClientRect();
    if(a.left<b.left)strip.scrollLeft+=a.left-b.left-2;
    else if(a.right>b.right)strip.scrollLeft+=a.right-b.right+2;
  }
  disconnectedCallback(){
    clearInterval(this.tick);
    for(const dialog of this.root.querySelectorAll('dialog[open]'))dialog.close();
    const field=this.root.querySelector('[type=password]');
    if(field)field.value='';
  }
  entityId(k){
    if(nightTimes.includes(k))return 'time.'+this.entityPrefix+'_'+names[k];
    if(k==='background')return 'text.'+this.entityPrefix+'_'+names[k];
    if(k==='brightness')return 'light.'+this.entityPrefix+'_panel';
    return (['hours','always','progress','words','auto'].includes(k)?'switch.':['fade','saturation','minimum','night','nightLight','redGain','greenGain','blueGain'].includes(k)?'number.':'select.')+this.entityPrefix+'_'+names[k]}
  set hass(h){
    this.h=h;
    if(!this.entityPrefix) return;
    const camera=this.configuredCamera??PanelClock.panelCamera(h,this.entityPrefix)??this.legacyCamera;
    if(camera!==this.camera){this.camera=camera;this.nextFrame=0;}
    const device=h.entities?.[this.entityId('idle')]?.device_id;
    const board=[h.states['sensor.'+this.entityPrefix+'_display_board']?.state,h.devices?.[device]?.model].join(' ');
    this.useRenderer(/MatrixPortal|esp32[-_ ]?s3/i.test(board)?64:32);
    const sky=skyValues(h);
    if(String(sky)!==String(this.sky)){
      this.sky=sky;
      if(this.state) this.draw();
    }
    const state=Object.fromEntries(keys.map(k=>[k,h.states[this.entityId(k)]?.state]));
    for(const k of ['fade','saturation','minimum','night','nightLight','redGain','greenGain','blueGain'])if(Number.isFinite(Number(state[k])))state[k]=String(Number(state[k]));
    for(const k of nightTimes)state[k]=/^([01]\d|2[0-3]):[0-5]\d(:[0-5]\d)?$/.test(state[k])?state[k].slice(0,5):undefined;
    const light=h.states[this.entityId('brightness')];
    if(light?.state==='on')state.brightness=String(Math.max(1,Math.round(100*light.attributes.brightness/255)));
    else if(light?.state==='off')state.brightness='0';
    this.refreshPlayers?.();
    this.media();
    const sig=JSON.stringify([state,this.side]);
    if(sig===this.signature){
      if(this.root.querySelector('.clock[open]'))this.backgroundOptions();
      return;
    }
    this.signature=sig; this.state=state;
    for(const k of keys) if(this.draft[k]===state[k]) delete this.draft[k];
    if(!faces.includes(state.idle)||!faces.includes(state.cover)||!layouts.includes(state.layout)||!layouts.includes(state.coverLayout)||
      !backdrops.includes(state.backdrop)||!Object.hasOwn(colors,state.color)||!['on','off'].includes(state.hours)||!['on','off'].includes(state.always)){
      this.root.innerHTML='<ha-card style="padding:18px">Now Playing · Waiting for the panel. Check the entity prefix and firmware version.</ha-card>';
      return;
    }
    this.render();
  }
  get values(){return {...this.state,...this.draft}}
  message(s){const el=this.root.querySelector('.status');if(el)el.textContent=s}
  stage(k,v){
    if(v===this.state[k])delete this.draft[k];else this.draft[k]=v;
  }
  edit(k,v){
    if(this.busy)return;
    this.stage(k,v);
    this.render();
  }
  onClick(d){
    if(!d||this.busy)return;
    if(d.camera)this.dispatchEvent(new CustomEvent('hass-more-info',{bubbles:true,composed:true,detail:{entityId:this.camera}}));
    if(d.tab&&d.tab!==this.tab){
      this.positions[this.tab]=this.root.querySelector('.strip').scrollLeft;
      this.tab=d.tab; this.render(); this.restoreStrip();
    }
    if(d.face||d.layout||d.move){
      const v=this.values, key=this.tab==='idle'?'layout':'coverLayout';
      const current=tileFor(v[this.tab]);
      const tile=d.move?gallery[(gallery.indexOf(current)+Number(d.move)+gallery.length)%gallery.length]:d.face||current;
      if(tile===current&&!d.layout)return;
      const [face,layout]=target(tile,d.layout||displayedLayout(v[this.tab],v[key]));
      this.stage(this.tab,face);this.stage(key,layout);
      this.render();
      if(d.move)this.reveal();
    }
    if(d.reset){this.draft={};this.render()}
    if(d.apply)this.apply();
  }
  async apply(){
    // Configure times and behavior before enabling a new trigger.
    const changes=Object.entries(this.draft);
    if(this.draft.nightMode&&this.draft.nightMode!=='off')changes.sort(([a],[b])=>Number(a==='nightMode')-Number(b==='nightMode'));
    this.busy=true;this.render();
    let failed=false;
    try{
      for(const [k,v] of changes){
        const entity_id=this.entityId(k);
        if(k==='brightness'){
          if(Number(v)>0)await this.h.callService('light','turn_on',{entity_id,brightness_pct:Number(v)});
          else await this.h.callService('light','turn_off',{entity_id});
        }else if(entity_id.startsWith('switch.'))await this.h.callService('switch','turn_'+v,{entity_id});
        else if(entity_id.startsWith('text.'))await this.h.callService('text','set_value',{entity_id,value:v});
        else if(nightTimes.includes(k))await this.h.callService('time','set_value',{entity_id,time:v+':00'});
        else if(entity_id.startsWith('number.'))await this.h.callService('number','set_value',{entity_id,value:Number(v)});
        else await this.h.callService('select','select_option',{entity_id,option:v});
      }
    }catch{failed=true}
    finally{
      this.busy=false;this.render();
      if(failed)this.message('A setting failed. Check the panel and retry the remaining changes.');
    }
  }
  backgroundOptions(){
    const button=this.root.querySelector('.chooseBackground');
    const {background,idleMode}=this.values, states=this.h.states;
    button.hidden=background==null||['unknown','unavailable'].includes(background);
    button.disabled=this.busy;
    if(button.hidden)return;
    button.querySelector('small').textContent=states[background]?.attributes?.friendly_name||background||'None';
    const hint=this.root.querySelector('.backgroundHint');
    hint.hidden=!background;
    hint.textContent=idleMode&&idleMode!=='clock'?'Choose Clock under Playback → When idle to show this artwork.':
      !states[background]?.attributes?.entity_picture?'No artwork available. The clock will use its normal background.':
      'Shows this player’s artwork behind the idle clock.';
  }
  render(){
    if(!this.root.querySelector('.strip')||this.mountedSide!==this.side){this.mount();this.mountedSide=this.side;}
    const v=this.values, face=tileFor(v[this.tab]), cover=this.tab==='cover';
    const dirty=Object.keys(this.draft).length;
    const find=q=>this.root.querySelector(q);
    for(const tab of this.root.querySelectorAll('[data-tab]')){
      const k=tab.dataset.tab;
      tab.textContent=title(k)+' · '+title(tileFor(v[k]));
      tab.setAttribute('aria-pressed',k===this.tab);
    }
    for(const item of this.root.querySelectorAll('[data-face]'))item.setAttribute('aria-pressed',item.dataset.face===face);
    const layout=displayedLayout(v[this.tab],cover?v.coverLayout:v.layout);
    for(const item of this.root.querySelectorAll('[data-layout]')){
      item.hidden=item.dataset.layout==='corner'&&face!=='classic';
      item.setAttribute('aria-pressed',item.dataset.layout===layout);
    }
    find('h3').textContent=title(face);
    find('.main').setAttribute('aria-label',title(face)+' preview');
    find('.scope').textContent='Only changes the '+this.tab+' layout.';
    const scheduled=['by the clock','both'].includes(v.nightMode);
    const byLight=this.side===32&&["by the room's light",'both'].includes(v.nightMode);
    const enabled=scheduled||byLight;
    const timesReady=scheduled&&v.nightStart&&v.nightEnd;
    const scheduleLabel=timesReady?(v.nightStart===v.nightEnd?'Matching times disable the schedule':v.nightStart+'–'+v.nightEnd):scheduled?'Times unavailable':'';
    for(const input of this.root.querySelectorAll('[data-key]')){
      const k=input.dataset.key, value=v[k];
      const missing=value==null||value==='unknown'||value==='unavailable';
      const inactive=(nightTimes.includes(k)&&!scheduled)||(k==='nightLight'&&!byLight)||
        (k==='nightAction'&&!enabled)||(k==='night'&&v.nightMode!=null&&(!enabled||v.nightAction!=='dim'));
      input.closest('label').hidden=missing||inactive;
      if(k==='nightMode'&&this.side===64){
        for(const option of input.options)if(!['off','by the clock'].includes(option.value)){
          option.disabled=true;option.hidden=option.value!==value;
          option.textContent=option.value==='both'?'Schedule':'Room light unavailable';
        }
      }
      input.disabled=this.busy||missing;
      if(missing)continue;
      if(input.type==='checkbox')input.checked=value==='on';
      else input.value=value;
      if(input.type==='range')input.nextElementSibling.textContent=value+(k==='fade'?' ms':'%');
    }
    find('.backgroundHint').hidden=true;
    this.backgroundOptions();
    const hint=find('.schedule .hint');
    hint.textContent=scheduled?(!timesReady?'Check the Night begins and Night ends entities.':
      v.nightStart===v.nightEnd?'Choose different times to enable the schedule.':
      'Panel local time'+(v.nightStart>v.nightEnd?' · Ends tomorrow':'')+(byLight?' · Either trigger starts night mode':'')):'';
    hint.hidden=!hint.textContent;
    const summaries={
      schedule:[scheduleLabel,byLight&&(Number.isFinite(+v.nightLight)?'Below '+v.nightLight+'%':'Room light'),
        enabled&&['dim','clock','dark'].includes(v.nightAction)?title(v.nightAction)+(v.nightAction==='dim'&&Number.isFinite(+v.night)?' '+v.night+'%':''):v.nightMode==='off'?'Off':''],
      light:[this.side===32&&v.auto==='on'?'Automatic':'',v.brightness==='0'?'Off':Number.isFinite(+v.brightness)&&v.brightness+'%'],
      clock:[v.hours==='on'?'24-hour':'12-hour',v.always==='on'?'Shown during playback':''],
      playback:[v.progress==='on'?'Progress bar':'',v.words==='on'?'Title and artist':''],
      balance:['redGain','greenGain','blueGain'].map(k=>Number.isFinite(+v[k])&&v[k]+'%'),
      art:[['crop','fit','stretch'].includes(v.fit)&&title(v.fit),Number.isFinite(+v.saturation)&&v.saturation+'% saturation']
    };
    for(const [name,parts] of Object.entries(summaries)){
      const group=find('.group.'+name);
      group.hidden=!group.querySelector('label:not([hidden]),.chooseBackground:not([hidden])');
      group.querySelector('small').textContent=parts.filter(Boolean).join(' · ')||
        (name==='playback'?'Pause and idle behavior':'');
    }
    find('[data-reset]').disabled=find('.apply').disabled=!dirty||this.busy;
    find('.apply').textContent=this.busy?'Applying…':dirty?'Apply to panel':'Up to date';
    this.message(dirty?dirty+' pending change'+(dirty===1?'':'s')+' across both tabs.':'Preview freely. Apply sends changes to the panel.');
    this.media();
    this.snapshot();
    this.draw();
  }
  media(){
    const panel=this.root.querySelector('.playing');
    if(!panel||!this.h)return;
    panel.querySelector('.camera').hidden=!this.camera||!this.h.states[this.camera];
    const value=k=>{
      const v=this.h.states['sensor.'+this.entityPrefix+'_'+k]?.state;
      return !v||v==='unknown'||v==='unavailable'?'':v;
    };
    const state=value('playback_state'), active=['playing','paused','buffering'].includes(state);
    const text=(q,v)=>{const el=panel.querySelector(q);if(el.textContent!==v)el.textContent=v};
    text('.mode',active?title(state):'Panel snapshot');
    text('.track',active?value('track_title')||value('now_playing')||'Untitled':'Nothing playing');
    text('.artist',active?value('track_artist'):'');
    text('.album',active?value('track_album'):'');
    const duration=Number(value('track_duration')), pct=parseFloat(value('track_progress'));
    const show=active&&Number.isFinite(pct)&&duration>0;
    panel.querySelector('.elapsed').hidden=!show;
    if(show){
      const clock=s=>Math.floor(s/60)+':'+String(s%60).padStart(2,'0');
      panel.querySelector('progress').value=pct;
      text('time',clock(Math.round(pct*duration/100))+' / '+clock(Math.round(duration)));
    }
  }
  snapshot(){
    const img=this.root.querySelector('.snapshot');
    if(!this.camera||!this.isConnected||!img||document.hidden||!this.h||!img.complete||Date.now()<this.nextFrame)return;
    const rect=img.getBoundingClientRect();
    if(rect.bottom<0||rect.top>innerHeight)return;
    const path=this.h.states[this.camera]?.attributes.entity_picture;
    if(!path?.startsWith('/api/camera_proxy/'))return;
    this.nextFrame=Date.now()+4000;
    const url=new URL(path,location.origin);
    url.searchParams.set('t',Date.now());
    img.src=url.href;
  }
  mountPlayers(){
    const box=this.root.querySelector('.sources');
    const find=q=>this.root.querySelector(q);
    const h=()=>this.h;
    const id=(domain,key)=>domain+'.'+this.entityPrefix+'_'+key;
    const players=id('text','media_player'), source=id('select','source');
    const login=id('text','spotify_sign_in'), forget=id('button','forget_spotify');
    const state=k=>h().states[k]?.state;
    const online=k=>state(k)!=null&&state(k)!=='unavailable';
    const list=find('.players'), search=find('[type=search]'), filter=find('.filter');
    const secret=find('[type=password]'), note=find('.notice'), mode=find('.source');
    const picker=find('.picker'),spotify=find('.spotify'),warning=find('.warning'),loginError=find('.loginError');
    let draft,base,busy=false,signature,pending;
    let single=false,choice='',savedBackground='',playbackFilter=false;
    const current=()=>[...new Set((state(players)||'').split(/[\s,;]+/).filter(x=>x.startsWith('media_player.')))].join(' ');
    const limit=()=>Math.min(255,h().states[players]?.attributes?.max??255);
    function drawList(){
      const saved=current();
      if(pending!==undefined&&saved===pending){draft=pending=undefined}
      const selected=draft??(saved?saved.split(' '):[]);
      const value=selected.join(' '), conflict=draft&&base!==saved&&saved!==value;
      const disabled=busy||pending!==undefined||!online(players)||state(players)==='unknown';
      const names=saved?saved.split(' ').map(k=>h().states[k]?.attributes?.friendly_name||k):[];
      const summary=find('.selection');
      summary.title=names.join(', ');
      summary.textContent=pending!==undefined?'Saving…':!online(players)?'Unavailable':names.length?summary.title:'Choose up to 4 players';
      find('.choosePlayers').disabled=disabled;
      if(!picker.open||single)return;
      find('.total').textContent=selected.length+' of 4';
      find('.savePlayers').disabled=disabled||!!conflict||saved===value||value.length>limit()||selected.length>4;
      find('.undoPlayers').disabled=busy;
      find('.warning').textContent=conflict?'Players changed elsewhere. Cancel and reopen to refresh.':
        pending!==undefined?'Waiting for panel confirmation…':disabled&&!busy?'Player settings unavailable.':value.length>limit()?'Selected IDs exceed the panel limit.':'';
      drawRows(saved,selected,disabled);
    }
    const drawBackground=()=>{
      const disabled=!online(this.entityId('background'))||state(this.entityId('background'))==='unknown';
      find('.total').textContent=choice?'1 of 1':'0 of 1';
      find('.savePlayers').disabled=disabled||choice===savedBackground;
      find('.undoPlayers').disabled=false;
      warning.textContent=disabled?'Background setting unavailable.':'';
      drawRows(savedBackground,choice?[choice]:[],disabled);
    };
    function drawRows(saved,selected,disabled){
      const labels=h().entities||{};
      const rows=Object.keys(h().states).filter(k=>k.startsWith('media_player.')).map(k=>{
        const entry=labels[k];
        const platform=entry?.platform||h().devices?.[entry?.device_id]?.manufacturer;
        const ma=['music_assistant','mass','Music Assistant'].includes(platform);
        return [k,h().states[k].attributes?.friendly_name||k,ma,state(k),single&&!!h().states[k].attributes?.entity_picture];
      });
      const counts=new Map();
      for(const [,name] of rows)counts.set(name,(counts.get(name)||0)+1);
      const query=search.value.trim().toLowerCase();
      // Keep rows in place as boxes are checked, even deep in a long list.
      const pinned=saved?saved.split(' '):[];
      const visible=rows.filter(([k,name,ma])=>!pinned.includes(k)&&(selected.includes(k)||
        ((!filter.checked||ma)&&(name+' '+k).toLowerCase().includes(query)))).sort((a,b)=>a[1].localeCompare(b[1]));
      const entries=pinned.map(k=>rows.find(row=>row[0]===k)||[k,k,false,'Missing']).concat(visible);
      if(single)entries.unshift(['','None',false,'idle']);
      const next=JSON.stringify([single,entries,selected,disabled,limit(),filter.checked]);
      if(next===signature)return;
      signature=next;
      const offset=list.scrollTop,active=list.getRootNode().activeElement,focus=list.contains(active)?active.value:null;
      const children=entries.map(([k,name,ma,status,hasArtwork])=>{
        const label=document.createElement('label'), check=document.createElement('input');
        check.type=single?'radio':'checkbox';
        if(single)check.name='background';
        check.value=k;check.checked=single?k===choice:selected.includes(k);
        check.disabled=disabled||(!check.checked&&(k.length>=128||(!single&&(selected.length>=4||[...selected,k].join(' ').length>limit()))));
        const info=document.createElement('span'),sub=document.createElement('small');
        label.title=k;
        const detail=counts.get(name)>1&&name!==k?k:'';
        const artwork=hasArtwork?'Artwork':'';
        sub.textContent=[artwork,ma&&!filter.checked?'Music Assistant':'',status==='idle'?'':title(status||'unknown'),detail].filter(Boolean).join(' · ');
        info.append(name,sub);label.append(check,info);
        return label;
      });
      if(!visible.length){
        const msg=document.createElement('small');
        msg.textContent=filter.checked?'No more Music Assistant players found. Try all players.':'No other matching players.';
        children.push(msg);
      }
      list.replaceChildren(...children);
      list.scrollTop=offset;
      if(focus!=null)children.find(row=>row.firstChild?.value===focus)?.firstChild.focus({preventScroll:true});
    }
    const refresh=()=>{
      box.hidden=![players,source,login,forget].some(k=>h().states[k]);
      if(single&&picker.open)drawBackground();
      if(box.hidden||!box.open)return;
      mode.disabled=busy||!online(source);
      mode.value=state(source)||'';
      find('.bothInfo').hidden=mode.value!=='both';
      const status=state(id('sensor','spotify'));
      const message=status?title(status):'Connect account';
      find('.spotifyStatus').textContent=message;
      find('.spotifyStatus').title=message;
      const detail=find('.spotifyDetail');
      if(detail.textContent!==message)detail.textContent=message;
      find('.forget').hidden=!online(forget)||['not signed in','not started'].includes(status);
      secret.disabled=find('.connect').disabled=busy||!online(login);
      find('.forget').disabled=busy||!online(forget);
      find('.cancelLogin').disabled=busy;
      drawList();
    };
    async function send(entity_id,service,data,message){
      if(busy||!online(entity_id))return;
      busy=true;note.textContent='Sending…';loginError.textContent='';refresh();
      try{
        await h().callService(entity_id.split('.')[0],service,{entity_id,...data});
        note.textContent=message;
        if(entity_id===players){
          picker.close();
          const sent=data.value;
          pending=sent;note.textContent='';
          setTimeout(()=>{
            if(pending!==sent)return;
            pending=undefined;
            note.textContent='Selection unconfirmed. Reopen Media players to check.';
            refresh();
          },10000);
        }else if(entity_id===login||entity_id===forget)spotify.close();
      }catch{
        const error='Could not send the change. Check the connection and permissions.';
        note.textContent=error;
        if(spotify.open)loginError.textContent=error;
      }finally{
        busy=false;refresh();
        if(picker.open&&entity_id===players)warning.textContent=note.textContent;
      }
    }
    list.onchange=e=>{
      if(single){choice=e.target.value;drawBackground();return}
      if(!draft){base=current();draft=base?base.split(' '):[]}
      draft=e.target.checked?[...draft,e.target.value]:draft.filter(k=>k!==e.target.value);
      if(draft.join(' ')===base)draft=undefined;
      note.textContent='';drawList();
    };
    search.oninput=filter.onchange=()=>{
      if(single)drawBackground();else drawList();
      list.scrollTop=0;
    };
    const openPicker=background=>{
      single=background;
      if(single){
        savedBackground=choice=this.values.background;
        playbackFilter=filter.checked;filter.checked=false;
      }else{draft=undefined;note.textContent=''}
      find('#player-title').textContent=single?'Background player':'Media players';
      find('.savePlayers').textContent=single?'Preview':'Save';
      search.value='';picker.showModal();
      if(single)drawBackground();else drawList();
      list.scrollTop=0;
    };
    find('.choosePlayers').onclick=()=>openPicker(false);
    find('.chooseBackground').onclick=()=>openPicker(true);
    find('.undoPlayers').onclick=()=>picker.close();
    picker.onclose=()=>{
      if(single)filter.checked=playbackFilter;
      else if(pending===undefined)draft=undefined;
      single=false;
    };
    find('.chooseSpotify').onclick=()=>{
      loginError.textContent='';note.textContent='';spotify.showModal();
    };
    find('.cancelLogin').onclick=()=>spotify.close();
    spotify.onclose=()=>{secret.value='';loginError.textContent=''};
    for(const dialog of [picker,spotify])dialog.oncancel=e=>{if(busy)e.preventDefault()};
    find('.savePlayers').onclick=()=>{
      if(single){picker.close();this.tab='idle';this.edit('background',choice);this.restoreStrip()}
      else send(players,'set_value',{value:draft.join(' ')},'Player selection sent.');
    };
    mode.onchange=()=>send(source,'select_option',{option:mode.value},'Source sent.');
    find('.connect').onclick=()=>{
      const value=secret.value.trim();
      secret.value='';
      if(!/^[a-f0-9]{32}:[A-Za-z0-9_.~+\/=-]{20,}$/i.test(value)||value.length>255){
        loginError.textContent='Paste the complete sign-in from the Spotify setup page.';return;
      }
      send(login,'set_value',{value},'Sign-in sent. Check the Spotify status above.');
    };
    find('.forget').onclick=()=>{
      if(confirm('Remove the saved Spotify sign-in from this panel?')){
        secret.value='';send(forget,'press',{},'Forget request sent.');
      }
    };
    box.ontoggle=()=>{if(!box.open)secret.value='';refresh()};
    this.refreshPlayers=refresh;
    refresh();
  }
  mount(){
    this.positions={};
    const range=(key,label,min,max,step)=>`<label class="row">${label}<input type="range" data-key="${key}" min="${min}" max="${max}" step="${step}"><output></output></label>`;
    const button=(k,x)=>`<button data-${k}="${x}">${title(x)}</button>`;
    const select=(k,label,options)=>`<label class="row">${label}<select data-key="${k}">${options.map(x=>`<option value="${x}">${title(x)}</option>`).join('')}</select></label>`;
    const toggle=(k,label)=>`<label class="row">${label}<input type="checkbox" role="switch" data-key="${k}"></label>`;
    this.root.innerHTML=`<style>${style}</style><ha-card>
      <header><div class="mark"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 2a10 10 0 1 0 0 20 10 10 0 1 0 0-20m0 2a8 8 0 1 1 0 16 8 8 0 1 1 0-16" fill-rule="evenodd"/><path d="M11 6h2v5.5l4 2.5-1 1.7-5-3.2z"/></svg><h2>Now Playing</h2></div>
      <div class="tabs">${button('tab','idle')}${button('tab','cover')}</div></header>
      <div class="playing">
        <button class="camera" data-camera="yes" aria-label="Open panel camera"><img class="snapshot" alt="Panel snapshot"></button>
        <div class="metadata"><small class="mode"></small><strong class="track"></strong><span class="artist"></span><small class="album"></small>
          <div class="elapsed" hidden><progress aria-label="Playback progress" max="100"></progress><time></time></div></div>
      </div>
      <div class="stage">
      <canvas class="main" width="384" height="384"></canvas>
      <h3></h3><small></small></div>
      <section><div class="row"><span class="label">Faces · ${gallery.length}</span><div class="arrows"><button data-move="-1" aria-label="Previous face">‹</button><button data-move="1" aria-label="Next face">›</button></div></div>
      <div class="strip">${gallery.map(f=>`<button class="tile" data-face="${f}"><canvas width="128" height="128"></canvas>${title(f)}</button>`).join('')}</div></section>
      <section><div class="label">Layout</div><div class="layouts">${[...layouts,'corner'].map(l=>button('layout',l)).join('')}</div><small class="scope"></small></section>
      <details class="display"><summary>Display settings</summary>
        <details name="display" class="group light">
          <summary class="setting"><ha-icon icon="mdi:brightness-6"></ha-icon><span>Brightness<small></small></span><ha-icon icon="mdi:chevron-right"></ha-icon></summary>
          ${range('brightness','Brightness',0,100,1)}
          ${this.side===32?toggle('auto','Auto brightness')+range('minimum','Minimum',1,100,1):''}
        </details>
        <details name="display" class="group schedule">
          <summary class="setting"><ha-icon icon="mdi:weather-night"></ha-icon><span>Night mode<small></small></span><ha-icon icon="mdi:chevron-right"></ha-icon></summary>
          <label class="row">Trigger<select data-key="nightMode">${Object.entries(nightModes).map(([value,label])=>`<option value="${value}">${label}</option>`).join('')}</select></label>
          <label class="row">Starts<input type="time" data-key="nightStart" required></label>
          <label class="row">Ends<input type="time" data-key="nightEnd" required></label>
          <div class="hint"></div>
          ${this.side===32?range('nightLight','Below',0,100,1):''}
          ${select('nightAction','At night',['dim','clock','dark'])}
          ${range('night','Brightness',1,100,1)}
        </details>
        <details name="display" class="group clock">
          <summary class="setting"><ha-icon icon="mdi:clock-outline"></ha-icon><span>Clock<small></small></span><ha-icon icon="mdi:chevron-right"></ha-icon></summary>
          ${toggle('hours','24-hour time')}
          ${toggle('always','Show clock while playing')}
          <button class="setting chooseBackground" aria-haspopup="dialog">
            <ha-icon icon="mdi:image-outline"></ha-icon><span>Background player<small></small></span><ha-icon icon="mdi:chevron-right"></ha-icon>
          </button>
          <small class="backgroundHint" hidden></small>
          ${select('backdrop','Cover backdrop',backdrops)}
          ${select('color','Classic face color',Object.keys(colors))}
        </details>
        <details name="display" class="group playback">
          <summary class="setting"><ha-icon icon="mdi:play-circle-outline"></ha-icon><span>Playback<small></small></span><ha-icon icon="mdi:chevron-right"></ha-icon></summary>
          ${toggle('progress','Progress bar')}
          ${toggle('words','Title and artist')}
          ${select('paused','When paused',['cover with clock','cover','dim cover','clock'])}
          ${select('idleMode','When idle',['clock','picture','last cover','dark'])}
        </details>
        <details name="display" class="group balance">
          <summary class="setting"><ha-icon icon="mdi:white-balance-sunny"></ha-icon><span>White balance<small></small></span><ha-icon icon="mdi:chevron-right"></ha-icon></summary>
          ${range('redGain','Red',50,100,1)}
          ${range('greenGain','Green',50,100,1)}
          ${range('blueGain','Blue',50,100,1)}
        </details>
        <details name="display" class="group art">
          <summary class="setting"><ha-icon icon="mdi:image-outline"></ha-icon><span>Cover art<small></small></span><ha-icon icon="mdi:chevron-right"></ha-icon></summary>
          ${select('fit','Cover fit',['crop','fit','stretch'])}
          ${range('saturation','Saturation',50,200,5)}
          ${range('fade','Crossfade',0,5000,100)}
        </details>
      </details>
      <details class="sources playerControls"><summary>Players &amp; Spotify</summary>
        <button class="setting choosePlayers" aria-haspopup="dialog">
          <ha-icon icon="mdi:speaker-multiple"></ha-icon><span>Media players<small class="selection"></small></span><ha-icon icon="mdi:chevron-right"></ha-icon>
        </button>
        <label class="setting"><ha-icon icon="mdi:music-note"></ha-icon><span>Playback source<small class="bothInfo" hidden>Spotify has priority</small></span>
          <select class="source"><option>Home Assistant</option><option>Spotify</option><option value="both">Both</option></select>
        </label>
        <button class="setting chooseSpotify" aria-haspopup="dialog">
          <ha-icon icon="mdi:spotify"></ha-icon><span>Spotify<small class="spotifyStatus"></small></span><ha-icon icon="mdi:chevron-right"></ha-icon>
        </button>
        <small class="notice" role="status"></small>
        <dialog class="spotify" aria-labelledby="spotify-title">
          <h2 id="spotify-title">Spotify</h2>
          <p class="spotifyDetail" role="status"></p>
          <p>Connect Spotify directly to your panel. You can also choose a Home Assistant Spotify player under Media players.</p>
          <a href="https://nowplaying.spooo.ky/install/#spotify" target="_blank" rel="noopener noreferrer">Get a Spotify sign-in ↗</a>
          <p>Paste the setup page’s sign-in, never your password or client secret. Home Assistant may keep it in action history. Use USB for a private transfer.</p>
          <input type="password" aria-label="Spotify sign-in" placeholder="Paste Spotify sign-in" autocomplete="off" spellcheck="false" autocapitalize="none">
          <small class="loginError" role="alert"></small>
          <div class="actions"><button class="forget">Forget</button><button class="cancelLogin">Cancel</button><button class="connect">Sign in</button></div>
        </dialog>
      </details>
      <div class="playerControls">
        <dialog class="picker" aria-labelledby="player-title">
          <div class="row"><h2 id="player-title">Media players</h2><small class="total"></small></div>
          <label class="search"><ha-icon icon="mdi:magnify"></ha-icon><input type="search" aria-label="Search players" placeholder="Search players" autofocus></label>
          <label class="chip"><input class="filter" type="checkbox">Music Assistant only</label>
          <div class="players"></div>
          <small class="warning" role="status"></small>
          <div class="actions"><button class="undoPlayers">Cancel</button><button class="savePlayers">Save</button></div>
        </dialog>
      </div>
      <footer><button data-reset="yes">Reset preview</button><button class="apply" data-apply="yes"></button></footer>
      <div class="status" role="status"></div></ha-card>`;
    this.root.querySelector('.clock').ontoggle=()=>this.backgroundOptions();
    this.mountPlayers();
    const strip=this.root.querySelector('.strip');
    strip.addEventListener('scroll',()=>{if(strip.clientWidth)this.positions[this.tab]=strip.scrollLeft});
    const observer=new ResizeObserver(()=>{
      if(strip.clientWidth){observer.disconnect();this.restoreStrip()}
    });
    observer.observe(strip);
  }
  loadBackground(v){
    const picture=v.idleMode==='clock'&&this.h.states[v.background]?.attributes?.entity_picture;
    const side=this.side;
    const key=picture?JSON.stringify([picture,v.fit,side]):'';
    if(this.pictureKey===key)return;
    this.pictureKey=key;
    this.picturePixels=null;
    if(!picture)return;
    const img=new Image();
    img.crossOrigin='anonymous';
    img.referrerPolicy='no-referrer';
    img.onload=()=>{
      if(this.pictureKey!==key)return;
      const canvas=document.createElement('canvas');
      canvas.width=canvas.height=side;
      const ctx=canvas.getContext('2d');
      const ratio=side/(v.fit==='fit'?Math.max(img.width,img.height):Math.min(img.width,img.height));
      const w=v.fit==='stretch'?side:img.width*ratio,h=v.fit==='stretch'?side:img.height*ratio;
      ctx.drawImage(img,(side-w)/2,(side-h)/2,w,h);
      const rgba=ctx.getImageData(0,0,side,side).data;
      this.picturePixels=new Uint8Array(side*side*3);
      for(let i=0;i<side*side;i++)this.picturePixels.set(rgba.subarray(4*i,4*i+3),3*i);
      this.draw();
    };
    img.src=picture.startsWith('/')&&this.h.hassUrl?this.h.hassUrl(picture):picture;
  }
  draw(all=true){
    if(!this.w||!this.isConnected||!this.root.querySelector('.main'))return;
    const v=this.values, cover=this.tab==='cover';
    this.loadBackground(v);
    const art=!cover&&this.picturePixels;
    const main=this.root.querySelector('.main');
    main.style.filter='brightness('+(this.draft.brightness==null?1:Math.sqrt(Number(v.brightness)/100))+')';
    const parts=Object.fromEntries(new Intl.DateTimeFormat('en-US',{timeZone:this.h.config.time_zone,hourCycle:'h23',hour:'numeric',minute:'numeric',second:'numeric',weekday:'short',month:'numeric',day:'numeric'}).formatToParts(new Date()).map(p=>[p.type,p.value]));
    const weekday=['Sun','Mon','Tue','Wed','Thu','Fri','Sat'].indexOf(parts.weekday);
    const layout=cover?v.coverLayout:v.layout;
    const side=this.side;
    const paint=(canvas,f,mode)=>{
      if(art)new Uint8Array(this.w.memory.buffer,this.w.background(),side*side*3).set(art);
      const ptr=this.w.preview(faces.indexOf(f),layouts.indexOf(mode),backdrops.indexOf(v.backdrop),
        cover&&v.color==='from the cover'?0xffb660:colors[v.color],art?2:+cover,+(v.hours==='on'),parts.hour,parts.minute,parts.second,weekday,parts.day,parts.month,...this.sky,+(cover&&v.progress==='on'),Number(v.saturation)||120,
        Number(v.redGain)||100,Number(v.greenGain)||100,Number(v.blueGain)||100);
      const pixels=new Uint8Array(this.w.memory.buffer,ptr,side*side*3),ctx=canvas.getContext('2d'),step=canvas.width/side;
      ctx.fillStyle='#0b0913';ctx.fillRect(0,0,canvas.width,canvas.height);
      for(let i=0;i<side*side;i++){
        const [r,g,b]=pixels.subarray(i*3,i*3+3);
        ctx.fillStyle=r||g||b?'rgb('+r+','+g+','+b+')':'#1c1826';
        ctx.beginPath();ctx.arc((i%side+.5)*step,(Math.floor(i/side)+.5)*step,step*.436,0,Math.PI*2);ctx.fill();
      }
    };
    const selected=v[this.tab];
    paint(this.root.querySelector('.main'),selected,layout);
    const phase=phases[this.sky[2]]?.replaceAll('_',' ');
    const info=selected==='lunar'?(phase?title(phase):'Moon unavailable'):
      selected==='daylight'?(Number.isFinite(this.sky[0])?(this.sky[0]<-3?'Night':'Sun '+Math.round(this.sky[0])+'°'):'Estimated sky'):'Live preview';
    this.root.querySelector('.stage small').textContent=(cover?'Sample cover':art?'Player artwork':info)+' · '+title(displayedLayout(selected,layout))+' · '+side+'×'+side;
    if(all)this.root.querySelectorAll('.tile').forEach(btn=>{
      const tile=btn.dataset.face;
      const args=tile===tileFor(selected)?[selected,layout]:target(tile,displayedLayout(selected,layout));
      paint(btn.firstChild,...args);
    });
  }
}
if(!customElements.get('now-playing-clock')){
  customElements.define('now-playing-clock',PanelClock);
  window.customCards=window.customCards||[];
  window.customCards.push({
    type:'now-playing-clock',name:'Now Playing Card',
    description:'See what’s playing, control playback and customize the panel’s clocks and display.',
    documentationURL:'https://github.com/PhantomOffKanagawa/now-playing/tree/main/dashboard',
  });
}

// The public clock sampler uses the same renderer and ordering as the card.
export { faces, layouts, wasm, wasm64 };
