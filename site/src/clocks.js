// A local preview. The website never connects to the visitor's panel or Home Assistant.
import { faces, layouts, wasm, wasm64 } from './now-playing-clock.js';

const gallery = document.querySelector('#clock-demo');
const canvas = gallery.querySelector('canvas'), ctx = canvas.getContext('2d');
const [face, layout, board] = gallery.querySelectorAll('select');
for (const [menu, options] of [[face,faces], [layout,layouts]]) {
  for (const value of options) menu.add(new Option(value[0].toUpperCase()+value.slice(1), value));
}
face.value = 'miami';
Promise.all([wasm,wasm64]).then(renderers => {
  function draw() {
    const now = new Date(), side = Number(board.value), step = canvas.width / side;
    const renderer = renderers[board.selectedIndex];
    const ptr = renderer.preview(face.selectedIndex, layout.selectedIndex, 4, 0xffffff, 0, 1,
      now.getHours(), now.getMinutes(), now.getSeconds(), now.getDay(), now.getDate(), now.getMonth()+1,
      NaN, NaN, 7, 0, 120);
    const pixels = new Uint8Array(renderer.memory.buffer,ptr,side*side*3);
    ctx.fillStyle='#06090c';
    ctx.fillRect(0,0,384,384);
    for (let i=0; i<side*side; i++) {
      const [r,g,b] = pixels.subarray(i*3,i*3+3);
      ctx.fillStyle = r||g||b ? 'rgb('+r+','+g+','+b+')' : '#121a21';
      ctx.beginPath();
      ctx.arc((i%side+.5)*step,(Math.floor(i/side)+.5)*step,.435*step,0,Math.PI*2);
      ctx.fill();
    }
  }
  gallery.hidden = false;
  const links = [...document.querySelectorAll('a[href^="install/"]')];
  function syncBoard() {
    for (const link of links) {
      const target = new URL(link.href);
      target.searchParams.set('board', board.value==='64'?'matrix_portal_s3':'cosmic_unicorn');
      link.href = target.href;
    }
  }
  board.addEventListener('change',syncBoard);
  gallery.addEventListener('change',draw);
  for (const button of gallery.querySelectorAll('button')) button.addEventListener('click',()=>{
    face.selectedIndex=(face.selectedIndex+Number(button.value)+faces.length)%faces.length;
    draw();
  });
  draw();
  setInterval(()=>{ if (!document.hidden && canvas.getBoundingClientRect().bottom>0) draw(); },1000);
});
