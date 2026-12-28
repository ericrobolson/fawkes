const get = id => document.getElementById(id);
const dialog = document.querySelector("dialog");
function popup(title, message, victory=false) {
  get("title").textContent = title;
  dialog.querySelector("p").textContent = message;
  dialog.querySelector(".gold").hidden = !victory;
  dialog.returnValue = "";
  dialog.showModal();
}
get("help").onclick = () => popup("How to play",
  "Press Attack to strike the training dummy. Bring its health to zero to win. The dummy won’t fight back. The log shows the events produced by each command. Restart begins a fresh session.");

async function play() {
  const bytes = Uint8Array.from(atob("COMBAT_WASM"), c => c.charCodeAt(0));
  // The reactor has no filesystem or console. Return WASI EBADF for stdio.
  const badFile = () => 8;
  const {instance} = await WebAssembly.instantiate(bytes, {
    wasi_snapshot_preview1: {fd_close:badFile, fd_seek:badFile, fd_write:badFile}
  });
  const game = instance.exports;
  game._initialize();
  const log = get("events");
  const decoder = new TextDecoder();
  let session, index, timer;
  function refresh() {
    for(const [name,id] of [["hero",1],["dummy",2]]) {
      const hp = game.health(session,id), max = game.maximum(session,id);
      get(name).max = max;
      get(name).value = hp;
      get(name+"HP").textContent = hp+" / "+max+" HP";
    }
    for(let ptr; (ptr = game.event_text(session,index));) {
      const memory = new Uint8Array(game.memory.buffer);
      const text = decoder.decode(memory.subarray(ptr,memory.indexOf(0,ptr)));
      game.release_text(ptr);
      if(!index) log.replaceChildren();
      const line = document.createElement("div");
      const number = document.createElement("span");
      number.textContent = String(++index).padStart(2,"0");
      line.append(number,text);
      log.append(line);
    }
    log.scrollTop = log.scrollHeight;
    const dead = !!game.over(session);
    drawScene(dead);
    get("phase").textContent = dead ? "Victory" : "Active";
    get("attack").disabled = dead;
    if(dead && dialog.open) dialog.close();
    if(dead) popup("Victory!", "The training dummy is down. Close to inspect the event log or play again.",true);
  }
  function restart() {
    clearTimeout(timer);
    if(session) game.gc_destroy(session);
    session = game.gc_create();
    index = 0;
    log.textContent = "Ready. Attack the training dummy to begin.";
    refresh();
  }
  get("attack").onclick = () => {
    if(game.gc_submit(session,1,2)) return popup("Attack rejected","The game declined this command.");
    get("attack").disabled = true;
    if(matchMedia("(prefers-reduced-motion: reduce)").matches) return refresh();
    drawScene(false,true);
    timer = setTimeout(refresh,160);
  };
  dialog.querySelector(".gold").onclick = restart;
  get("reset").onclick = restart;
  get("reset").disabled = false;
  restart();
}
play().catch(error => {
  get("events").textContent = "Could not load the game. Open the built combat.html in a browser with WebAssembly enabled.";
  get("phase").textContent = "Unavailable";
  console.error(error);
});
