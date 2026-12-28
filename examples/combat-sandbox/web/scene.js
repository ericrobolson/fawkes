const canvas = document.querySelector("canvas");
const ctx = canvas.getContext("2d");
function box(x,y,w,h,color) {
  ctx.fillStyle = color;
  ctx.fillRect(Math.round(x),Math.round(y),w,h);
}

function landscape() {
  let seed = 14;
  const rand = n => (seed = seed * 16807 % 2147483647) % n;
  const sky = ctx.createLinearGradient(0,0,0,92);
  ["#635eac","#db799c","#ffac76","#ffe89a"].forEach((c,i)=>sky.addColorStop(i/3,c));
  box(0,0,360,144,sky);
  for(let y=-20;y<=20;y++){
    const r = Math.round(Math.sqrt(400-y*y));
    box(180-r,51+y,2*r,1,"#fff2ae");
  }
  for(let i=0;i<55;i++) box(rand(360),rand(62),rand(37)+3,rand(3)+1,"#ffd3a946");
  for(const [y,c] of [[72,"#b56386"],[85,"#80537f"],[95,"#4e426c"]]){
    let drift=0;
    for(let x=0;x<360;x++){
      if(x%3===0) drift=Math.max(-5,Math.min(5,drift+rand(5)-2));
      box(x,y-Math.abs(x-180)/7+9*Math.sin(x/16+y)+drift,1,85,c);
    }
  }
  function pine(x,y,h,color){
    box(x-1,y-h,3,h,color);
    for(let i=2;i<h;i+=2){
      const w = Math.floor(i/6 + (i%10)/2);
      box(x-w,y-h+i,w*2+1,2,color);
    }
  }
  for(let x=0;x<360;x+=4) pine(x,107,rand(20)+12+Math.floor(Math.abs(x-180)/5),"#39345a");
  for(let x=0;x<360;x+=9) pine(x,113,rand(14)+9+Math.floor(Math.pow(Math.abs(x-180)/180,4)*100),"#222541");
  box(0,106,360,38,"#744354");
  box(0,104,360,6,"#e89258");
  box(0,110,360,14,"#b36252");
  for(let i=0;i<500;i++) box(rand(360),105+rand(27),rand(10)+1,rand(2)+1,["#ffa95b88","#59284066","#59284044"][rand(3)]);
  for(let x=0;x<360;x++){
    const h=rand(6)+5+Math.floor(Math.pow(Math.abs(x-180)/180,5)*20);
    box(x,144-h,1,h,"#29213d");
    if(rand(5)===0) box(x,140-h,2,3,"#fb9861");
  }
  return ctx.getImageData(0,0,360,144);
}
const background = landscape();
const palette = {X:"#1c1933",s:"#616285",a:"#a6bcdc",w:"#fff6df",r:"#e34544",
  d:"#942b45",g:"#ffc453",b:"#905137",t:"#dc8844",y:"#ffcf72"};
function sprite(x,y,rows){
  rows.forEach((row,j)=>[...row].forEach((p,i)=>{
    if(p!==".") box(x+i*2,y+j*2,2,2,palette[p]);
  }));
}
function drawScene(dead, strike=false) {
  ctx.putImageData(background,0,0);
  for(const x of [101,259]) box(x-24,115,48,4,"#592e47");
  sprite(strike?175:76,66,[
    "....XXXXXXX","...XrrrrrrrX","..XrdXXXXrrrX","..XdX...XXXXXX",
    "..XX...XawwwaaX","......XsawwaaaaX","......XsaaaaaaaX","......XsaaXXXXXX",
    "......XssaXggXgX","......XssaXaaasX","....XXXsssaXaXaX","...XrrrXXXXsssX",
    ".XXdrrrdXXXXXXX","XrrdXXaaawwaaX","XXXdXassaawaaX....X","..XdXsssXaaaX....XwX",
    "..XrdXXXssssX...XwaX",".XrdXasXggggX..XwaX",".XdXXssXbbbbXXXwaX",
    ".XX.XXXXssssXgXwX","......XaaXsaXggX",".....XssX.XssX.XgX",
    ".....XaaX.XaaX..X","....XsssX.XsssX","....XXXXX.XXXXX"
  ]);
  if(dead){
    box(238,110,42,6,"#522d36");
    box(241,110,36,3,"#cc7641");
    sprite(251,97,["XXXXXXXX","XyyyyytX","XtXttXtX","XtbttbtX","XttbbttX","XbttttbX","XXXXXXXX"]);
  } else {
    sprite(strike?243:237,70,[
      ".......XXXXXXXX","......XyyyyyyytX","......XtttytttbX","......XtXtttXtbX",
      "......XtXtttXtbX","......XtttttttbX","......XbbbbbbbbX",".......XXXXXXXX",
      "XXXXXXXXttttttXXXXXXXX","XyttttttXXXXXXtttttttX","XbbbbbbXwwwwwwXbbbbbbX",
      "XXXXXXXwrrrrrrwXXXXXXX","......XwrwwwwrwX","......XwrwrrwrwX","......XwrwrrwrwX",
      "......XwrwwwwrwX","......XwrrrrrrwX",".......XwwwwwwX","........XXXXXX",
      ".........XtbX",".........XtbX",".......XXyttbXX",".....XXttbbbbbbXX",".....XXXXXXXXXXXX"
    ]);
  }
  if(strike) for(let i=0;i<18;i++) box(218+i,104-i*2,5,3,"#fff6ce");
}
drawScene(false);
