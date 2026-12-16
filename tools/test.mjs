// Offline simulator regression tests. Run with node tools/test.mjs.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import vm from 'node:vm';
const html=fs.readFileSync(new URL('../Expedition-0.html',import.meta.url),'utf8');
const code=html.split('<script>')[1].split('const unit=')[0];
const context=vm.createContext({});
const run=s=>vm.runInContext(s,context);
run(code);
const state=s=>assert.ok(run(s),s);
// The battle test uses a fixed health pool for the original regression cases.
const reset=()=>run('e0_reset();panel=BATTLE;rival=7;target=17;weapon=0;coins=0;quests=0;fish=0;enemy_hp=240;max_health=240;render()');
const step=(dt,key=0)=>context.e0_step(dt,key);
const button=name=>step(0,run('E0_'+name));
const wait=ms=>{while(ms>0){step(Math.min(ms,50));ms-=50}};
function until(mode,limit=220){
    while(!run('mode==='+mode)&&limit-->0)step(25);
    state('mode==='+mode);
}
function defend(key='OK',fraction=.82){
    until('CHARGE');
    const target=run('delay_ms')+Math.round(run('duration')*fraction);
    wait(target-run('elapsed'));
    button(key);
    state('mode===IMPACT');
}
function openSkill(n){
    button('RIGHT');button('OK');state('panel===SKILLS');
    for(let i=0;i<n;i++)button('DOWN');
    assert.equal(run('skill_id'),n);
}
function bitmap(){return Buffer.from(run('e0_pixels')).toString('hex')}
assert.match(html,/<html lang="en">/);
reset();state('e0_language()===E0_EN');
const enMenu=bitmap();
function settings(){
    button('BACK');button('DOWN');button('DOWN');button('OK');state('panel===SETTINGS');
}
settings();button('RIGHT');button('BACK');state('language===E0_EN && panel===PAUSE');button('BACK');
assert.equal(bitmap(),enMenu);
settings();button('RIGHT');button('OK');state('language===E0_RU && panel===PAUSE');button('BACK');
const ruMenu=bitmap();assert.notEqual(ruMenu,enMenu);
reset();assert.equal(bitmap(),ruMenu);
button('OK');until('CHARGE');wait(345);const timing=run('elapsed');
settings();wait(3500);button('RIGHT');button('OK');button('BACK');state('mode===CHARGE && language===E0_EN');
assert.equal(run('elapsed'),timing);
run('e0_set_language(255)');reset();assert.equal(bitmap(),enMenu);
reset();button('UP');button('DOWN');state('mode===CHOICE && panel===BATTLE');
button('BACK');button('DOWN');button('OK');state('panel===ACTION_HELP');
button('RIGHT');state('panel===DEFENSE_HELP');button('BACK');state('panel===PAUSE');
button('BACK');state('panel===BATTLE');
// Changing the position or length of a fixed-speed combo must not change its HUD.
reset();run('pattern=COMBO;strike_count=4;next_strike();elapsed=600;render()');
const charge=bitmap();
run('strike=3;strike_count=5;render()');assert.equal(bitmap(),charge);
run('resolve(E0_DOWN);elapsed=75;render()');const impact=bitmap();
run('strike_count=3;render()');assert.equal(bitmap(),impact);
reset();
assert.equal(run('e0_pixels.length'),1024);
state('hp===100 && enemy_hp===240 && ap===3 && potions===2');
const idle=bitmap();
for(let x=55;x<=71;x++)for(let y=20;y<=26;y++){
    const code=[49,48,48][Math.floor((x-55)/6)],col=(x-55)%6;
    const glyph=run('e0_font')[(code-32)*7+y-20];
    const bit=run('e0_pixels')[16*y+(x>>3)]>>(x%8)&1;
    assert.equal(bit,col===5?1:1-((glyph>>(4-col))&1),'Monolith 100');
}
button('LEFT');button('OK');
state('mode===CHOICE && hp===100 && potions===2 && error_msg===2');
button('RIGHT');openSkill(2);button('OK');
state('skill_error>0 && panel===SKILLS && ap===3 && turn===1');
wait(1000);state('skill_error===0');
button('BACK');state('panel===BATTLE && selected===SKILL');
button('OK');button('UP');state('skill_id===LAST_STAND');
button('RIGHT');state('skill_id===CLEAVE');
button('OK');until('WARNING');
state('panel===BATTLE && enemy_hp===195 && ap===1');
state('mode===WARNING && pattern===NORMAL && strike_count===1');
wait(650);button('BACK');const warned=run('elapsed');
wait(2600);assert.equal(run('elapsed'),warned);
button('OK');wait(1349);state('mode===WARNING');wait(1);state('mode===CHARGE');
wait(200);button('BACK');const stopped=run('elapsed');wait(3000);
assert.equal(run('elapsed'),stopped);button('OK');
defend();state('ap===2 && outcome===PARRIED');until('CHOICE');
state('enemy_hp===153 && counters===1 && turn===2');

reset();openSkill(1);button('OK');
assert.equal(run('ap'),0);
for(const [dt,value] of [[259,240],[1,220],[309,220],[1,200],[309,200],[1,180]]){
    wait(dt);assert.equal(run('enemy_hp'),value);
}
until('WARNING');state('landed===3 && ap===0');
for(const [hp,damage] of [[100,90],[30,90],[29,120],[1,120]]){
    reset();run('hp='+hp+';ap=5');openSkill(2);button('OK');wait(545);
    assert.equal(run('enemy_hp'),240-damage);state('ap===0 && landed===1');
}
reset();run('enemy_hp=10');openSkill(1);button('OK');until('VICTORY');
state('landed===1 && enemy_hp===0 && counters===0');
reset();run('hp=68');button('LEFT');button('OK');until('WARNING');
state('hp===100 && change===32 && potions===1');
reset();run('enemy_hp=140');button('OK');until('SECOND_PHASE');
state('phase===2');until('WARNING');state('pattern===FURY || pattern===COMBO');

const warnings=new Set(),poses=new Set(),impacts=new Set();
for(const [id,hits,speeds] of [
    [0,1,[1450]],[1,1,[740]],[2,2,[1240,1240]],[3,1,[1830]],
    [4,4,[940,940,940,940]],[5,5,[1300,1150,1000,850,700]]
]){
    reset();run('phase='+(id>=4?2:1)+';available='+(1<<id)+';pattern_count=2;prepare_wave()');
    wait(1000);
    assert.equal(run('pattern'),id);assert.equal(run('strike_count'),hits);
    warnings.add(bitmap());poses.add(bitmap().slice(13*32,39*32));
    wait(999);state('mode===WARNING');step(1);
    for(let i=0;i<hits;i++){
        until('CHARGE');assert.equal(run('duration'),Math.trunc(speeds[i]*(id>=4?83:91)/100));
        assert.equal(run('strike'),i+1);
        assert.equal(run('delay_ms'),id===3?650:0);
        defend();state('outcome===PARRIED');
        if(!i){wait(70);impacts.add(bitmap().slice(21*32,50*32))}
    }
    until('CHOICE');
    state('hp===100 && counters===1 && enemy_hp===198 && ap<=6');
    assert.equal(run('parries'),hits);
}
for(const set of [warnings,poses,impacts])assert.equal(set.size,6);
for(let sample=0;sample<32;sample++){
    reset();run('anim='+sample*751);
    const order=(count)=>Array.from({length:count},()=>run('prepare_wave();pattern'));
    const a=order(4);
    assert.equal(a[0],0);assert.equal(new Set(a).size,4);
    assert.ok(a.every(x=>x<4));
    run('enemy_hp=110;phase_changed()');
    const b=order(12);
    assert.deepEqual(b.slice(0,2).sort(),[4,5]);
    assert.equal(new Set(b.slice(0,6)).size,6);
    assert.equal(new Set(b.slice(6)).size,6);
    for(let i=1;i<b.length;i++)assert.notEqual(b[i],b[i-1]);
}
reset();run('pattern=CRUSH;strike_count=1;next_strike()');
wait(450);button('OK');state('outcome===MISSED && hp===86');
reset();run('pattern=CRUSH;strike_count=1;next_strike()');
wait(650);state('mode===CHARGE');defend('DOWN',.67);
state('outcome===EVADED && hp===100');
reset();run('pattern=DOUBLE_THRUST;strike_count=2;next_strike()');
defend('OK',.7);state('outcome===MISSED && hp===86');
defend('DOWN',.85);until('CHOICE');state('counters===0 && dodges===1');
reset();run('phase=2;pattern_count=2;available=32;prepare_wave()');
until('CHOICE',580);state('hp===30 && strike===5 && counters===0');
reset();
for(let i=0;i<1200&&!run('mode===VICTORY');i++){
    if(run('mode===CHOICE && ap>=3')){openSkill(1);button('OK')}
    else if(run('mode===CHOICE'))button('OK');
    else if(run('mode===CHARGE'))defend();
    else step(50);
}
state('mode===VICTORY && hp===100 && enemy_hp===0 && phase===2 && counters>0');
button('OK');state('panel===ENDING');reset();assert.equal(bitmap(),idle);
for(let i=0;i<1800&&!run('mode===DEFEAT');i++){
    if(run('mode===CHOICE'))button('OK');
    else step(50);
}
state('mode===DEFEAT && hp===0');
button('OK');button('BACK');button('UP');button('OK');button('BACK');
assert.equal(context.e0_exit_requested(),false);
button('OK');button('OK');assert.equal(context.e0_exit_requested(),true);
console.log('PASS: English and Russian, optional help, hidden strike counts, monolith, HUD, skills, all waves, defense timing, pause, phase II, results, return and exit.');


{
const ctx=context,sim=run;
const route=[];
function key(k=0,ms=10){ctx.e0_step(ms,k);ctx.e0_audio(ms);route.push([k,ms])}
function presses(s){for(const k of s)key(' LRUDOB'.indexOf(k))}
const check=e=>{if(!sim(e))throw Error(e+' at '+route.length+' '+sim('[panel,mode,menu,target,node,hp,flags,forest_x,forest_y]'))}
function fight(id,win=true){
  check('panel===BATTLE && rival==='+id)
  for(let i=0;i<1600;i++){
    if(sim("mode===VICTORY || mode===DEFEAT"))break;
    if(sim("mode===CHOICE")){
       if(sim("ap>=3"))presses("RODO");else key(5);
    }else if(win&&sim("mode===CHARGE")){
       let remain=sim("delay_ms+Math.round(.82*duration)-elapsed");
       if(remain>100)key(0,100);else key(5,Math.max(1,remain));
    }else key(0,100)
  }
  check(win?'mode===VICTORY && hp===100':'mode===DEFEAT && hp===0');
  check(win?'track===6':'track===7');
  key(5)
}
ctx.e0_load(0,0,2);ctx.e0_set_language(0);ctx.e0_reset();
function readStory(panel){
    let limit=60;
    while(sim('panel==='+panel)&&--limit)key(5);
    assert.ok(limit>0);
}
function visit(keys,id,ui){
    check('panel===MAP');
    presses(keys+'O');
    check('target==='+id+'&&panel==='+ui);
}
presses('DDO');check('panel===GUIDE');presses('OOOB');check('panel===CONFIRM_EXIT');
presses('BUO');check('panel===SETTINGS');presses('ROUO');check('panel===INTRO && language===1');
readStory('INTRO');check('panel===MAP');
visit('U',1,'PLACE');key(5);fight(1);check('quests&CRANK');
visit('D',0,'FIRE');key(6);
visit('D',3,'FISHING');
presses('OO');check('message===UI_MISS');
key(5);for(let t=0;t<45;t++)key(0,100);check('message===UI_MISS && !catch_time');
presses('OB');check('panel===MAP');key(5);
for(let q=1;q<=3;q++){key(5);while(sim('timer<catch_time'))key(0,100);key(5);check('fish==='+q)}
presses('B');visit('R',4,'MERCHANT');presses('ODDOO');check('fish===1&&coins===18');
presses('UO');check('quests&BOUGHT');presses('BBDO');check('panel===BAG');
presses('RO');check('weapon===1&&bag_size()===6&&base_hit()===32');
presses('BB');visit('U',2,'WOODS');presses('RDOU');check('flags&HERB');
presses('B');visit('R',6,'PLACE');key(5);check('node===2 && panel===MAP');
key(5);presses('RRRRRRRRRO');check('flags&PASS');presses('B');
visit('R',6,'STORY');readStory('STORY');check('flags&VILLAGE');
visit('U',8,'PLACE');key(5);fight(4);
visit('L',7,'PLACE');key(5);fight(3);
visit('R',8,'MAP');
visit('R',10,'PLACE');key(5);fight(6);
visit('R',13,'BELLS');presses('LLL');check('message===UI_E3');presses('LRL');check('quests&CHIMES');
presses('OBDOROBB');check('weapon===2&&counter_hit()===64&&panel===MAP');
visit('D',17,'PLACE');check('blocked(17)===3');key(5);check('node===13 && panel===MAP');
visit('L',10,'MAP');visit('L',8,'MAP');visit('D',6,'MAP');
visit('D',9,'STORY');readStory('STORY');check('quests&ARCHIVE');
visit('U',6,'MAP');visit('R',11,'INFO');key(5);check('panel===FIRE&&node===11');key(5);
visit('D',14,'INFO');presses('OO');check('quests&SUPPER');
visit('R',15,'INFO');presses('OO');check('quests===223');
visit('U',17,'PLACE');key(5);fight(7,false);check('panel===MAP && node===11 && hp===100 && weapon===2');
visit('R',17,'PLACE');key(5);fight(7);
check('panel===ENDING && (flags&GATE)');
const ending=[];
while(sim('panel===ENDING')&&ending.length<40){ending.push(sim('page'));key(5)}
assert.deepEqual([...new Set(ending)],[0,1,3,4,5,6,7,8,9]);
check('panel===TITLE');presses('BO');check('mode===EXITING');
if(process.argv.includes('--trace'))fs.writeFileSync('trip.json',JSON.stringify(route));
const savedPair=sim('[saved,extra]');
ctx.e0_load(...savedPair,2);ctx.e0_reset();presses('O');check('panel===ENDING && weapon===2 && quests===223');
sim('quests=1; page=0; leaf=1');
let shortEnding=[];
for(let i=0;i<40&&sim('panel===ENDING');i++){shortEnding.push(sim('page'));key(5)}
assert.deepEqual([...new Set(shortEnding)],[0,2,3,6,7,8,9]);
ctx.e0_load(savedPair[0],savedPair[1]^4,2);check('!saved');
ctx.e0_set_language(0);ctx.e0_reset();key(5);readStory('INTRO');
check('panel===MAP');
console.log('PASS 15 places, story and exploration, trade, fishing, all equipment, checkpoint, 5 fights, ending variants and save validation',route.length);
}
// Old Lighthouse: take two normal turns, let the battle track loop, then
// use the action menu, pause, attack again and recover via long Back.
for(const lang of [0,1]){
    context.e0_set_language(lang);
    context.e0_load(0,0,2);
    context.e0_reset();
    const action=(key=0,ms=10)=>{step(ms,key);context.e0_audio(ms)};
    const press=name=>action(run('E0_'+name));
    for(const k of ['OK','BACK','UP','OK','OK'])press(k);
    state('panel===BATTLE && rival===1 && mode===CHOICE');
    for(let n=0;n<2;n++){
        press('OK');
        state('mode===ATTACK');
        for(let i=0;i<800 && run('mode!==CHOICE');i++)action(0,20);
        state('mode===CHOICE && hp>0');
    }
    state('turn===3 && enemy_hp===64');
    const before=run('saved');
    for(let i=0;i<850;i++)action(0,80);
    state('panel===BATTLE && mode===CHOICE && turn===3 && track===4');
    press('RIGHT');state('selected===SKILL');
    press('OK');state('panel===SKILLS');press('BACK');
    press('DOWN');state('selected===POTION');
    press('UP');state('selected===SKILL');press('LEFT');state('selected===HIT');
    press('BACK');state('panel===PAUSE');press('OK');press('OK');
    state('mode===ATTACK');press('HOME');state('panel===TITLE && menu===0');
    assert.equal(run('saved'),before);press('OK');state('panel===MAP && node===0');
}
console.log('PASS Old Lighthouse in both languages: two attacks, idle, resumed input and safe return.');

// Exercise the actual in-game direction picker, including invalid directions,
// lock conditions, BACK cancellation and the path back from each destination.
{
 const points=Array.from(run('layout_x')).flatMap((x,i)=>x?[i]:[]);
 assert.equal(points.length,15);
 let edges=0,cycles=0;
 const key=(k=0,ms=80)=>{const redraw=context.e0_redraw(ms,k);context.e0_step(ms,k);context.e0_audio(ms);return redraw};
 for(const lang of [0,1]){
  context.e0_set_language(lang);
  run('begin_journey();flags=127;quests=223;go_map()');
  for(const start of points){
   const seen=new Set([start]);
   for(const at of seen)for(let k=1;k<=4;k++)seen.add(context.neighbor(at,k));
   assert.deepEqual([...seen].sort(),[...points].sort());
   for(let k=1;k<=4;k++){
    run('node='+start+';go_map()');key(k);
    const dst=run('target');
    assert.ok(points.includes(dst));
    if(dst===start)continue;
    edges++;
    const reverse=((k-1)^1)+1;
    assert.equal(context.neighbor(dst,reverse),start);
    const delta=run((k<=2?'layout_x':'layout_y')+'['+dst+']')-run((k<=2?'layout_x':'layout_y')+'['+start+']');
    assert.ok(k%2?delta<0:delta>0);
    key(6);state('node===target && panel===MAP');key(k);key(5);
    if(run('panel===PLACE')){state('target===17 && !blocked(target)');key(6);continue}
    assert.equal(run('node'),dst);
    if(run('panel!==MAP'))key(6);
    state('panel===MAP');key(reverse);assert.equal(run('target'),start);
   }
  }
  run('begin_journey();node=6;go_map()');key(2);key(5);state('panel===PLACE && blocked(target)===1');
  key(6);run('quests=CRANK');key(2);key(5);state('panel===PLACE && blocked(target)===2');
  run('begin_journey();go_map();open_bag()');state('bag_size()===3 && bag_item(1)===3 && bag_item(2)===4');
  run('hp=45;potions=1;slot_id=1');key(5);state('hp===85 && !potions && bag_size()===2 && bag_item(slot_id)===4');
  run('coins=0;open_bag()');state('bag_size()===1');key(2);state('slot_id===0');
  for(let level=0;level<4;level++){
   context.e0_load(0,0,level);context.e0_reset();key(5);key(6);key(4);key(5);
   state('panel===FISHING && !catch_time');
   let updates=0;
   for(let i=0;i<850;i++)updates+=+key();
   assert.ok(updates>100 && updates<180);
   for(let i=0;i<15;i++){
    key(5);state('catch_time>0');
    if(i%3===0){key(5);state('!catch_time && message===UI_MISS')}
    else {
     let budget=60,show=0;
     while(run('catch_time && timer<catch_time')&&--budget)show=key();
     assert.ok(budget&&show);state('timer>=catch_time && catch_time>0');
     if(i%3===1){
      while(run('catch_time')&&--budget)show=key();
      assert.ok(budget&&show);state('!catch_time && message===UI_MISS')
     }else{key(5);state('message===UI_CAUGHT && fish==='+Math.floor((i+1)/3))}
    }
    key(6);state('panel===MAP && node===3');key(5);key(5);key(6);state('panel===MAP');key(5);cycles++;
   }
   run('fish=9');key(5);state('message===UI_LIMIT && !catch_time');key(1);state('panel===MAP');key(5);key(7);state('panel===TITLE');key(5);state('panel===MAP&&fish===9');
  }
 }
 console.log('PASS',edges,'direction checks across both languages, inventory, bridge locks,',cycles,'fishing cycles at all volume levels');
}


// The third caption is immediately followed by the map. A preview never
// moves the flag or changes progress, even in the detailed coastal view.
for(const lang of [0,1]){
    context.e0_set_language(lang);
    run('begin_journey()');
    for(let i=0;i<3;i++){
        state('panel===INTRO && page==='+i+' && leaf===0');
        button('OK');
        state('panel===INTRO && page==='+i+' && leaf===1 && !more_text()');
        button('OK');
    }
    state('panel===MAP && node===0 && target===0');
    const original=run('saved');
    for(const [k,dst] of [['UP',1],['RIGHT',2],['DOWN',3]]){
        button(k);state('node===0 && target==='+dst+' && map_action()===UI_TRIP');
        button('BACK');state('node===0 && target===0 && panel===MAP');
    }
    button('UP');button('LEFT');state('target===node && reward===UI_NO_PATH');
    for(const k of ['BACK','DOWN','DOWN','OK','RIGHT','RIGHT'])button(k);
    state('panel===COAST_VIEW && inspect_node===6 && node===0 && target===0');
    button('BACK');button('BACK');state('panel===MAP && node===0 && target===0');
    assert.equal(run('saved'),original);
    button('DOWN');button('OK');state('panel===FISHING && node===3');
}
console.log('PASS three caption pairs, route previews, invalid input and coast browsing in EN/RU');
