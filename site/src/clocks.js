// A local preview. The website never connects to the visitor's panel or Home Assistant.
import { faces, layouts, wasm } from './now-playing-clock.js';

const gallery = document.querySelector('#clock-demo');
const canvas = gallery.querySelector('canvas'), ctx = canvas.getContext('2d');
const [face, layout] = gallery.querySelectorAll('select');
for (const [menu, options] of [[face,faces], [layout,layouts]]) {
  for (const value of options) menu.add(new Option(value[0].toUpperCase()+value.slice(1), value));
}
face.value = 'miami';
wasm.then(renderer => {
  function draw() {
    const now = new Date();
    const ptr = renderer.preview(face.selectedIndex, layout.selectedIndex, 4, 0xffffff, 0, 1,
      now.getHours(), now.getMinutes(), now.getSeconds(), now.getDay(), now.getDate(), now.getMonth()+1,
      NaN, NaN, 7, 0, 120);
    const pixels = new Uint8Array(renderer.memory.buffer,ptr,3072);
    ctx.fillStyle='#06090c';
    ctx.fillRect(0,0,384,384);
    for (let i=0; i<1024; i++) {
      const [r,g,b] = pixels.subarray(i*3,i*3+3);
      ctx.fillStyle = r||g||b ? 'rgb('+r+','+g+','+b+')' : '#121a21';
      ctx.beginPath();
      ctx.arc((i%32)*12+6,(i>>5)*12+6,5.2,0,Math.PI*2);
      ctx.fill();
    }
  }
  gallery.hidden = false;
  gallery.addEventListener('change',draw);
  for (const button of gallery.querySelectorAll('button')) button.addEventListener('click',()=>{
    face.selectedIndex=(face.selectedIndex+Number(button.value)+faces.length)%faces.length;
    draw();
  });
  draw();
  setInterval(()=>{ if (!document.hidden && canvas.getBoundingClientRect().bottom>0) draw(); },1000);
});
