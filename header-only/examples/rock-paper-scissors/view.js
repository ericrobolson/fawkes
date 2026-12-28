const title = "Rock Paper Scissors";
const rules = "First to three wins. Rock beats scissors, scissors beat paper, and paper beats rock. The computer chooses independently each round. Ties score nothing.";
const names = ["Rock","Paper","Scissors"];
const icons = ["✊","✋","✌️"];
function choose(move) {
  // Supply both choices to the deterministic game, keeping randomness outside its rules.
  let rival;
  do { rival = random(); } while (rival === 0xffffffff);
  send(move,rival%3);
}
function view() {
  const done = value(0) === 3 || value(1) === 3;
  const status = done ? (value(0)===3 ? "You won the match!" : "Computer wins the match")
    : value(5) ? ["Tie! Throw again.","You won the round!","Computer takes the round"][value(4)]
    : "Choose your throw · First to 3";
  const side = (i,name) => `<div class="${i?"red":"blue"}"><b>${name}</b>
    <span class="gesture">${value(5)?icons[value(2+i)]:"?"}</span><strong>${value(i)}</strong></div>`;
  return [status,`<div class="duel">${side(0,"You")}<label>VS</label>${side(1,"Computer")}</div>
    <div class="grid">${names.map((n,i)=>`<button value="${i}" ${done?"disabled":""}><span>${icons[i]}</span>${n}</button>`).join("")}</div>`,done];
}
