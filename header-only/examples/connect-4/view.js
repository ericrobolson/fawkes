const title = "Connect 4";
const rules = "Take turns on one device. Choose a column to drop your disc. Connect four of your color in a line horizontally, vertically or diagonally to win. A full board with no line is a draw.";
const choose = col => send(col);
function view() {
  const result = value(0), side = result || value(1);
  const status = result===3 ? "Draw · Board full" :
    (side===1?"Coral":"Sky")+(result?" wins!":" to move");
  let board = "";
  for(let x=0;x<7;x++) {
    let cells = "", description = "";
    for(let y=5;y>=0;y--) {
      const piece = value(2,y*7+x);
      description += ["empty ","coral ","sky "][piece];
      cells += `<span class="disc ${["","red","blue"][piece]}"></span>`;
    }
    board += `<button value="${x}" aria-label="Column ${x+1}, top down: ${description}" ${result||value(2,35+x)?"disabled":""}>
      <b class="${side===1?"red":"blue"}">${x+1}</b>${cells}</button>`;
  }
  return [status,`<div class="board">${board}</div>`,result];
}
