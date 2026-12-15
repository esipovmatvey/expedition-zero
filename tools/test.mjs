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
const reset=()=>context.e0_reset();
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
settings();button('DOWN');button('BACK');state('language===E0_EN && panel===PAUSE');button('BACK');
assert.equal(bitmap(),enMenu);
settings();button('RIGHT');button('OK');state('language===E0_RU && panel===PAUSE');button('BACK');
const ruMenu=bitmap();assert.notEqual(ruMenu,enMenu);
reset();assert.equal(bitmap(),ruMenu);
button('OK');until('CHARGE');wait(345);const timing=run('elapsed');
settings();wait(3500);button('UP');button('OK');button('BACK');state('mode===CHARGE && language===E0_EN');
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
        until('CHARGE');assert.equal(run('duration'),speeds[i]);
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
until('CHOICE',580);state('hp===55 && strike===5 && counters===0');
reset();
for(let i=0;i<1200&&!run('mode===VICTORY');i++){
    if(run('mode===CHOICE && ap>=3')){openSkill(1);button('OK')}
    else if(run('mode===CHOICE'))button('OK');
    else if(run('mode===CHARGE'))defend();
    else step(50);
}
state('mode===VICTORY && hp===100 && enemy_hp===0 && phase===2 && counters>0');
button('OK');assert.equal(bitmap(),idle);
for(let i=0;i<1800&&!run('mode===DEFEAT');i++){
    if(run('mode===CHOICE'))button('OK');
    else step(50);
}
state('mode===DEFEAT && hp===0');
button('OK');button('BACK');button('UP');button('OK');button('BACK');
assert.equal(context.e0_exit_requested(),false);
button('OK');button('OK');assert.equal(context.e0_exit_requested(),true);
console.log('PASS: English and Russian, optional help, hidden strike counts, monolith, HUD, skills, all waves, defense timing, pause, phase II, results, replay and exit.');

