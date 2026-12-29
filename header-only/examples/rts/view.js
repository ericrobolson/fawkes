const title = "Frontline · RTS stress test";
const rules = "Click the map to rally the blue army. Coral pushes toward the center. The side with more units in the gold square earns one point every 30 ticks. Units fire every six ticks at enemies in their own or adjacent tiles, then reinforce after defeat. The battle runs continuously. Changing population restarts it. Tick p95 measures the last 180 simulation commands. Paint includes reading unit positions and drawing the canvas. Missed ticks are discarded when the browser falls behind.";
let population = 5000, rate = 30;
const initialValue = () => population;
function view() {
  return ["Hold the central square",`
    <style>
      main{width:min(96%,1000px);padding:2vh 0}
      section{padding:14px;margin-top:14px}
      canvas{display:block;width:100%;cursor:crosshair;border-radius:8px;image-rendering:pixelated}
      .tools,.metrics,.teams{display:flex;gap:12px;align-items:center;justify-content:space-between;flex-wrap:wrap}
      .tools{margin:14px 0;justify-content:center}
      .tools button,select{padding:8px 12px;font:600 14px system-ui;color:var(--ink);background:#292c46;border:1px solid var(--edge);border-radius:8px}
      .tools button:disabled{opacity:.5}
      .teams{font:600 14px monospace;margin-bottom:10px}
      .metrics{background:#111324;padding:12px;border-radius:8px}
      .metrics b{display:block;font:600 17px monospace;margin-top:6px}
      .metrics label{font-size:10px}
      #status{font-size:15px;color:var(--gold);margin-bottom:10px}
      #reset{margin:0}
      @media(max-width:630px){.teams{font-size:11px}.metrics div{width:28%}.tools{gap:6px}}
    </style>
    <div class="teams"><span class="blue" id="blue"></span><span class="red" id="red"></span></div>
    <canvas width="1024" height="576" aria-label="Click to rally blue units"></canvas>
    <div class="tools">
      <label>Units <select id="units">${[500,2000,5000,10000,25000,50000].map(n=>`<option value="${n}" ${population===n?"selected":""}>${n.toLocaleString()}</option>`).join("")}</select></label>
      <label>Hz <select id="rate">${[15,30,60,120].map(n=>`<option ${rate===n?"selected":""}>${n}</option>`).join("")}</select></label>
      <button value="0" id="pause">Pause</button><button value="1" id="step" disabled>Step</button>
      <span id="restartSlot"></span>
    </div>
    <div class="metrics">${["Ticks / sec","Tick p95","Budget","Paint","FPS","Missed"].map((n,i)=>`<div><label>${n}</label><b id="m${i}">—</b></div>`).join("")}</div>`,false];
}

let frame, paused, last, debt, since, frames, ticks, missed, costs, paintCost;
let canvas, ctx, pixels, words;
function resetView() {
  cancelAnimationFrame(frame);
  // Return the shared reset button before the page replaces the controls.
  $("section").append($("#reset"));
  paused = false;
  clearStats();
}
function clearStats() {
  last = since = performance.now();
  debt = ticks = frames = missed = paintCost = 0;
  costs = [];
}
function mount() {
  $("#restartSlot").append($("#reset"));
  $("#reset").textContent = "Reset";
  $("#units").onchange = e => { population = Number(e.target.value); restart(); };
  $("#rate").onchange = e => { rate = Number(e.target.value); clearStats(); metrics(); };
  canvas = $("canvas");
  ctx = canvas.getContext("2d",{alpha:false});
  pixels = ctx.createImageData(1024,576);
  words = new Uint32Array(pixels.data.buffer);
  canvas.onclick = e => {
    const rect = canvas.getBoundingClientRect();
    const x = Math.min(1023,Math.floor((e.clientX-rect.left)*1024/rect.width));
    const y = Math.min(575,Math.floor((e.clientY-rect.top)*576/rect.height));
    if(wasm.submit(session,1,y*1024+x)) throw Error("Order rejected");
    draw();
  };
  draw();
  metrics();
  last = since = performance.now();
  frame = requestAnimationFrame(loop);
}
function choose(action) {
  if(action===0) {
    paused=!paused;
    $("#pause").textContent=paused?"Resume":"Pause";
    $("#step").disabled=!paused;
    last=since=performance.now();
    frames=ticks=debt=0;
  } else if(paused) {
    tick();
    draw();
  }
  metrics();
}
function tick() {
  const start=performance.now();
  if(wasm.submit(session,0,0)) throw Error("Tick rejected");
  costs.push(performance.now()-start);
  if(costs.length>180) costs.shift();
  ticks++;
}
function paintUnit(buffer,p,color,large) {
  const x=p%1024;
  buffer[p]=color;
  if(x<1023) buffer[p+1]=color;
  if(p+1024<buffer.length) {
    buffer[p+1024]=color;
    if(x<1023) buffer[p+1025]=color;
  }
  if(large) {
    if(x>0) buffer[p-1]=color;
    if(p>=1024) buffer[p-1024]=color;
  }
}
function draw() {
  const start=performance.now();
  // Pack RGBA in the browser's native byte order once per palette.
  words.fill(palette[0]);
  const read=wasm.read_value;
  for(let i=0;i<population;i++) {
    const location=read(session,6,i);
    const p=location&0xfffff;
    const color=palette[location>>20?3:1+i%2];
    paintUnit(words,p,color,population<=5000);
  }
  ctx.putImageData(pixels,0,0);
  ctx.strokeStyle="#a3bde01a";
  ctx.beginPath();
  for(let x=0;x<=1024;x+=64){ctx.moveTo(x,0);ctx.lineTo(x,576);}
  for(let y=0;y<=576;y+=64){ctx.moveTo(0,y);ctx.lineTo(1024,y);}
  ctx.stroke();
  ctx.strokeStyle="#ffcf70";
  ctx.lineWidth=2;
  ctx.strokeRect(460,236,104,104);
  const order=value(5), x=order%1024, y=order>>10;
  ctx.strokeStyle="#6cdeef";
  ctx.beginPath();
  ctx.arc(x,y,13,0,Math.PI*2);
  ctx.moveTo(x-20,y);ctx.lineTo(x+20,y);
  ctx.moveTo(x,y-20);ctx.lineTo(x,y+20);
  ctx.stroke();
  paintCost=performance.now()-start;
  $("#blue").textContent=`Blue ${value(2)} · ${value(4)} inside · ${value(3)} kills`;
  $("#red").textContent=`Coral ${value(2,1)} · ${value(4,1)} inside · ${value(3,1)} kills`;
  $("#count").textContent=`Tick ${value(0)} · ${wasm.event_count(session)} events`;
}
const palette = [[13,19,34],[82,223,255],[255,113,98],[255,250,195]].map(
  rgb=>new Uint32Array(new Uint8Array([...rgb,255]).buffer)[0]);
function metrics() {
  const sorted=[...costs].sort((a,b)=>a-b);
  const p95=sorted[Math.ceil(sorted.length*.95)-1]||0;
  const elapsed=Math.max(1,performance.now()-since);
  const ms=n=>n.toFixed(2)+" ms";
  const entries=[paused?"—":(ticks*1000/elapsed).toFixed(1),ms(p95),ms(1000/rate),ms(paintCost),paused?"—":Math.round(frames*1000/elapsed),missed];
  entries.forEach((v,i)=>$("#m"+i).textContent=v);
  $("#m1").className=p95>1000/rate?"red":"blue";
  $("#status").textContent=paused?"Paused · Step advances one tick":"Hold the gold square · Click to rally Blue";
}
function missedTicks() { return missed; }
function loop(now) {
  if(!paused && !document.hidden && !$("dialog").open) {
    debt+=Math.max(0,now-last)*rate/1000;
    const due=Math.floor(debt);
    debt-=due;
    // Cap catch-up work so overloaded runs still accept controls.
    const start=performance.now();
    let ran=0;
    while(ran<due && ran<6 && performance.now()-start<20) { tick(); ran++; }
    missed+=due-ran;
    if(ran) draw();
    frames++;
    if(now-since>=1000) {
      metrics();
      since=now;
      frames=ticks=0;
    }
  } else {
    since=now;
    frames=ticks=0;
  }
  last=now;
  frame=requestAnimationFrame(loop);
}
document.addEventListener("visibilitychange",()=>{last=performance.now();});
