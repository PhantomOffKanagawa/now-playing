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
const names = {idle:'clock_face',cover:'clock_face_over_the_cover',layout:'clock_layout',coverLayout:'clock_layout_over_the_cover',color:'clock_color',backdrop:'clock_backdrop',hours:'24_hour_clock',always:'clock_over_the_cover',
  progress:'progress_bar',words:'title_and_artist',auto:'auto_brightness',idleMode:'when_nothing_plays',
  paused:'when_paused',fit:'cover_fit',fade:'crossfade',saturation:'color_saturation',brightness:'panel',minimum:'least_brightness',night:'night_brightness'};
const keys = Object.keys(names);
const title = s => s[0].toUpperCase()+s.slice(1);
const wasm = WebAssembly.instantiate(Uint8Array.from(atob('__WASM__'), c=>c.charCodeAt(0)),
  {wasi_snapshot_preview1:{fd_close:()=>8,fd_seek:()=>8,fd_write:()=>8}}).then(({instance})=>{
  instance.exports._initialize(); return instance.exports;
});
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
@container(max-width:340px){header{flex-wrap:wrap}}
`;
class PanelClock extends HTMLElement {
  static getStubConfig(hass){
    const states=hass?.states||{};
    const panels=Object.keys(states).filter(id=>/^select\.[a-z0-9_]+_clock_face$/.test(id)&&
      states[id+'_over_the_cover']&&states[id.replace(/_clock_face$/,'_clock_layout')]);
    const config={type:'custom:now-playing-clock',grid_options:{columns:12,rows:'auto'}};
    if(panels.length===1){
      config.entity=panels[0];
      if(states['camera.now_playing_panel'])config.camera='camera.now_playing_panel';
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
      if(k) this.edit(k,e.target.type==='checkbox'?(e.target.checked?'on':'off'):e.target.value);
    });
    wasm.then(w=>{this.w=w;this.draw()}).catch(()=>this.message('This browser could not load the clock renderer.'));
  }
  setConfig(config){
    // Older manual cards use prefix. New cards get a native entity picker.
    const prefix=config.entity ? /^select\.([a-z0-9_]+)_clock_face$/.exec(config.entity)?.[1] : config.prefix;
    const camera=config.camera??(config.prefix?'camera.now_playing_panel':null);
    if(!prefix||!/^[a-z0-9_]+$/.test(prefix)){
      this.entityPrefix=null; this.signature=null; this.draft={};
      this.root.innerHTML='<ha-card style="padding:18px">Clock Studio · Choose the panel’s Clock face entity in the card editor.</ha-card>';
      return;
    }
    if(this.entityPrefix===prefix&&this.camera===camera)return;
    this.camera=camera; this.nextFrame=0;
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
  disconnectedCallback(){clearInterval(this.tick)}
  entityId(k){
    if(k==='brightness')return 'light.'+this.entityPrefix+'_panel';
    return (['hours','always','progress','words','auto'].includes(k)?'switch.':['fade','saturation','minimum','night'].includes(k)?'number.':'select.')+this.entityPrefix+'_'+names[k]}
  set hass(h){
    this.h=h;
    if(!this.entityPrefix) return;
    const sky=skyValues(h);
    if(String(sky)!==String(this.sky)){
      this.sky=sky;
      if(this.state) this.draw();
    }
    const state=Object.fromEntries(keys.map(k=>[k,h.states[this.entityId(k)]?.state]));
    for(const k of ['fade','saturation','minimum','night'])if(Number.isFinite(Number(state[k])))state[k]=String(Number(state[k]));
    const light=h.states[this.entityId('brightness')];
    if(light?.state==='on')state.brightness=String(Math.max(1,Math.round(100*light.attributes.brightness/255)));
    else if(light?.state==='off')state.brightness='0';
    this.media();
    const sig=JSON.stringify(state);
    if(sig===this.signature)return;
    this.signature=sig; this.state=state;
    for(const k of keys) if(this.draft[k]===state[k]) delete this.draft[k];
    if(!faces.includes(state.idle)||!faces.includes(state.cover)||!layouts.includes(state.layout)||!layouts.includes(state.coverLayout)||
      !backdrops.includes(state.backdrop)||!Object.hasOwn(colors,state.color)||!['on','off'].includes(state.hours)||!['on','off'].includes(state.always)){
      this.root.innerHTML='<ha-card style="padding:18px">Clock studio · Waiting for the panel. Check the entity prefix and firmware version.</ha-card>';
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
    const changes=Object.entries(this.draft);
    this.busy=true;this.render();
    let failed=false;
    try{
      for(const [k,v] of changes){
        const entity_id=this.entityId(k);
        if(k==='brightness'){
          if(Number(v)>0)await this.h.callService('light','turn_on',{entity_id,brightness_pct:Number(v)});
          else await this.h.callService('light','turn_off',{entity_id});
        }else if(entity_id.startsWith('switch.'))await this.h.callService('switch','turn_'+v,{entity_id});
        else if(entity_id.startsWith('number.'))await this.h.callService('number','set_value',{entity_id,value:Number(v)});
        else await this.h.callService('select','select_option',{entity_id,option:v});
      }
    }catch{failed=true}
    finally{
      this.busy=false;this.render();
      if(failed)this.message('A setting failed. Check the panel and retry the remaining changes.');
    }
  }
  render(){
    if(!this.root.querySelector('.strip'))this.mount();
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
    for(const input of this.root.querySelectorAll('[data-key]')){
      const k=input.dataset.key, value=v[k];
      const missing=value==null||value==='unknown'||value==='unavailable';
      input.closest('label').hidden=missing;
      input.disabled=this.busy||missing;
      if(missing)continue;
      if(input.type==='checkbox')input.checked=value==='on';
      else input.value=value;
      if(input.type==='range')input.nextElementSibling.textContent=value+(k==='fade'?' ms':'%');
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
  mount(){
    this.positions={};
    const range=(key,label,min,max,step)=>`<label class="row">${label}<input type="range" data-key="${key}" min="${min}" max="${max}" step="${step}"><output></output></label>`;
    const button=(k,x)=>`<button data-${k}="${x}">${title(x)}</button>`;
    const select=(k,label,options)=>`<label class="row">${label}<select data-key="${k}">${options.map(x=>`<option value="${x}">${title(x)}</option>`).join('')}</select></label>`;
    const toggle=(k,label)=>`<label class="row">${label}<input type="checkbox" data-key="${k}"></label>`;
    this.root.innerHTML=`<style>${style}</style><ha-card>
      <header><div class="mark"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 2a10 10 0 1 0 0 20 10 10 0 1 0 0-20m0 2a8 8 0 1 1 0 16 8 8 0 1 1 0-16" fill-rule="evenodd"/><path d="M11 6h2v5.5l4 2.5-1 1.7-5-3.2z"/></svg><h2>Clock Studio</h2></div>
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
      <details><summary>Display settings</summary>
      ${range('brightness','Brightness',0,100,1)}${range('saturation','Color saturation',50,200,5)}
      ${toggle('hours','24-hour time')}${toggle('always','Show clock while playing')}
      ${toggle('progress','Progress bar')}${toggle('words','Title and artist')}${toggle('auto','Auto brightness')}
      ${select('idleMode','When nothing plays',['clock','picture','last cover','dark'])}
      ${select('paused','When paused',['cover with clock','cover','dim cover','clock'])}
      ${select('fit','Cover fit',['crop','fit','stretch'])}
      ${select('backdrop','Cover backdrop',backdrops)}${select('color','Classic face color',Object.keys(colors))}
      ${range('fade','Crossfade',0,5000,100)}${range('minimum','Minimum brightness',1,100,1)}${range('night','Night brightness',1,100,1)}</details>
      <footer><button data-reset="yes">Reset preview</button><button class="apply" data-apply="yes"></button></footer>
      <div class="status" role="status"></div></ha-card>`;
    const strip=this.root.querySelector('.strip');
    strip.addEventListener('scroll',()=>{if(strip.clientWidth)this.positions[this.tab]=strip.scrollLeft});
    const observer=new ResizeObserver(()=>{
      if(strip.clientWidth){observer.disconnect();this.restoreStrip()}
    });
    observer.observe(strip);
  }
  draw(all=true){
    if(!this.w||!this.isConnected||!this.root.querySelector('.main'))return;
    const v=this.values, cover=this.tab==='cover';
    const main=this.root.querySelector('.main');
    main.style.filter='brightness('+(this.draft.brightness==null?1:Math.sqrt(Number(v.brightness)/100))+')';
    const parts=Object.fromEntries(new Intl.DateTimeFormat('en-US',{timeZone:this.h.config.time_zone,hourCycle:'h23',hour:'numeric',minute:'numeric',second:'numeric',weekday:'short',month:'numeric',day:'numeric'}).formatToParts(new Date()).map(p=>[p.type,p.value]));
    const weekday=['Sun','Mon','Tue','Wed','Thu','Fri','Sat'].indexOf(parts.weekday);
    const layout=cover?v.coverLayout:v.layout;
    const paint=(canvas,f,mode)=>{
      const ptr=this.w.preview(faces.indexOf(f),layouts.indexOf(mode),backdrops.indexOf(v.backdrop),
        cover&&v.color==='from the cover'?0xffb660:colors[v.color],+cover,+(v.hours==='on'),parts.hour,parts.minute,parts.second,weekday,parts.day,parts.month,...this.sky,+(v.progress==='on'),Number(v.saturation)||120);
      const pixels=new Uint8Array(this.w.memory.buffer,ptr,3072),ctx=canvas.getContext('2d'),step=canvas.width/32;
      ctx.fillStyle='#0b0913';ctx.fillRect(0,0,canvas.width,canvas.height);
      for(let i=0;i<1024;i++){
        const [r,g,b]=pixels.subarray(i*3,i*3+3);
        ctx.fillStyle=r||g||b?'rgb('+r+','+g+','+b+')':'#1c1826';
        ctx.beginPath();ctx.arc((i%32+.5)*step,((i>>5)+.5)*step,step*.436,0,Math.PI*2);ctx.fill();
      }
    };
    const selected=v[this.tab];
    paint(this.root.querySelector('.main'),selected,layout);
    const phase=phases[this.sky[2]]?.replaceAll('_',' ');
    const info=selected==='lunar'?(phase?title(phase):'Moon unavailable'):
      selected==='daylight'?(Number.isFinite(this.sky[0])?(this.sky[0]<-3?'Night':'Sun '+Math.round(this.sky[0])+'°'):'Estimated sky'):'Live preview';
    this.root.querySelector('.stage small').textContent=(cover?'Sample cover':info)+' · '+title(displayedLayout(selected,layout));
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
    type:'now-playing-clock',name:'Clock Studio for Now Playing',
    description:'Preview clocks, adjust the LED panel and follow the current track.',
    documentationURL:'https://github.com/PhantomOffKanagawa/now-playing/tree/main/dashboard',
  });
}

// The public clock sampler uses the same renderer and ordering as the card.
export { faces, layouts, wasm };
