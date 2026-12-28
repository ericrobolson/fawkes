const title = "Beacon Siege";
const rules = "Play solo or share the two hands. Each round, Dawn and Dusk play one card each. Both powers damage the gate. Different suits add 2 damage, matching suits block 4. Apply each card’s bonus too. Bolt adds 3 damage only with a different suit. Healing caps at 14. A standing gate strikes back after the pair. Breaking it cancels the strike and clears excess damage. Swap one card with the reserve once per round, before playing. Break all three gates within 11 rounds before your beacon goes dark.";
const suits = ["Flame","Tide","Leaf","Bolt"];
const boosts = ["+2 damage","Block 3","Heal 2","+3 if mixed"];
let swapping = false;
function resetView() { swapping = false; }
function choose(i) {
  if (i===6) {
    swapping = !swapping;
    update();
  } else {
    const swap = swapping;
    swapping = false;
    send(i,Number(swap));
  }
}
function view() {
  const end=value(0), turn=value(1), gate=value(2);
  const teams = ["Dawn","Dusk"];
  const status = ["", "Victory · The citadel falls!", "Defeat · The beacon went dark", "Defeat · Out of time"][end] ||
    `Round ${1+Math.floor(turn/2)} / 11 · ${teams[turn%2]}, ${swapping?"swap a card":"play a card"}`;
  function card(i) {
    const suit=value(6,i), power=value(7,i), tag=i<6?"button":"div";
    const disabled = end || Math.floor(i/3)!==turn%2 || !power;
    return `<${tag} class="card s${suit}" value="${i}" ${i<6&&disabled?"disabled":""}>
      ${power?`<b>${power}</b><div>${suits[suit]}<i>${boosts[suit]}</i></div>`:"—"}</${tag}>`;
  }
  const hands = teams.map((name,t)=>`<div class="hand"><small>${name}</small></div>
    <div class="grid">${[0,1,2].map(i=>card(t*3+i)).join("")}</div>`).join("");
  return [status,`<div class="ramparts"><div><label>Beacon</label><strong>${value(4)} / 14</strong>
    <progress value="${value(4)}" max="14"></progress></div>
    <div><label>${gate<3?`Gate ${gate+1} · Hits ${4+gate}`:"Gates down"}</label>
    <strong>${value(3)} / ${value(8)}</strong><progress value="${value(3)}" max="${value(8)||1}"></progress></div></div>
    <p class="summary">${turn<2?"Mix suits for +2 damage · Match suits to block 4":`Last volley · ${value(9)} damage · ${value(10)} block · ${value(11)} healing · ${value(12)} light lost`}</p>
    ${hands}<div class="row reserve">Reserve ${card(6)}
    <button value="6" ${end||value(5)?"disabled":""}>${value(5)?"Swap used":swapping?"Cancel swap":"Swap"}</button>
    ${turn%2?"Played "+card(7):""}</div>`,end];
}
