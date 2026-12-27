"""Build a self-contained, local HUD diagram using the production C++ renderer."""
from pathlib import Path
import json
import re
import subprocess

import build
from package import OUT


build.toolchain()
build.run("clang-cl.exe", "/nologo", "/std:c++20", "/EHsc", "/MD", "/utf-8",
          "/Fe:showcase.exe", build.ROOT/"tests/showcase.cpp")
rows = subprocess.check_output([build.BUILD/"showcase.exe"]).decode("utf8").splitlines()


def elements(kind):
    return "\n".join(row for row in rows if row.startswith("<"+kind))


cards = elements("template")
tiles = elements("button data-inst")
objects = elements("button data-type")
plants = elements("option data-stage")
notes = re.findall(r"<option data-note>([^<]+)</option>", elements("option data-note"))
stages = re.findall(r"data-stage='(\d+)' value='([^']+)'", plants)
keys = re.findall("data-key='(.*?)'", cards)
expected = ({f"compost{n}" for n in range(9)}
            | {f"{t}{n}" for t in ("water", "lava", "dye", "potion", "powder_snow") for n in range(7)}
            | {f"beacon{t}-{n}" for t in (3, 10) for n in range(5)}
            | {f"note{n}" for n in range(20)}
            | {f"age{n}" for n in range(6)}
            | {f"{base}{n}" for count, base in stages for n in range(int(count)+1)})
expected.update(f"storage{mode}-{bar}-{used}" for mode in range(3) for bar in (0,1) for used in (0,6,14,22,27))
expected.add("jukebox")
expected.update(f"wire{n}" for n in range(16))
expected.update(("repeater","comparator","hopper","crafter","hive","nest","spawn","oven","brew"))
assert len(keys) == len(expected) and set(keys) == expected
assert len(notes) == len(set(notes)) == 25 and tiles.count("<button") == 20
assert len(stages) >= 16 and cards.count("class='pitch'") == 20 and cards.count("class='age'") == 6
entries = re.findall("data-type='(.*?)'", objects)
groups = set(re.findall("data-group='(.*?)'", objects))
assert len(entries) == len(set(entries)) and len(groups) >= 10
assert all(key in entries for _,key in stages)

page = """<!DOCTYPE html>
<html lang="zh-Hans">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>ContainerPeek · 26.60 布局示意</title>
<style>
:root{color-scheme:dark;--mint:#9aefba;--dim:#abc2b7;--line:#354b41;--tile:#1d2a25}
*{box-sizing:border-box}body{background:#101815;color:#f5faf8;font:16px/1.55 system-ui,"Microsoft YaHei",sans-serif;margin:0}
main{max-width:1120px;margin:0 auto;padding:32px 24px 50px}
header,nav,.head,.row{display:flex;align-items:center;flex-wrap:wrap;gap:12px}header{justify-content:space-between;padding-bottom:18px;border-bottom:1px solid var(--line);font:700 15px system-ui;letter-spacing:.04em}
header span{font:600 13px system-ui;letter-spacing:.06em;color:var(--mint)}
nav{gap:18px;font-size:14px;letter-spacing:0}a{color:#dcece4;text-underline-offset:5px;text-decoration:none}a:hover{text-decoration:underline;color:var(--mint)}
h1{font-size:clamp(28px,4vw,40px);margin:24px 0 4px;letter-spacing:-.03em}
p,footer,aside{color:var(--dim)}p{margin:0 0 22px}aside,footer{font-size:14px}aside{min-height:24px}footer{margin-top:24px}footer a{text-decoration:underline}
section{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:16px;margin:16px 0}
article{border:1px solid var(--line);border-radius:14px;background:var(--tile);padding:19px;min-width:0}
.head{justify-content:space-between;margin-bottom:14px}.head>span{font-size:14px;color:var(--dim)}
h2{font-size:19px;margin:0}b{font-variant-numeric:tabular-nums;color:var(--mint);font-weight:600}
button,select{color:#edf7f3;background:#14201b;border:1px solid #42584d;border-radius:7px;font:inherit;font-size:14px;padding:7px 10px;cursor:pointer;transition:background .12s ease,border-color .12s ease}
select{width:100%}button:hover,select:hover{border-color:var(--mint);background:#2c3d33}
button[aria-pressed=true]{border-color:#9aefba;background:#254c3b;color:#ddffea}
button:focus-visible,input:focus-visible,select:focus-visible{outline:2px solid #ffe096;outline-offset:3px}
input[hidden]{display:none}input{display:block;width:100%;accent-color:#94e7b3;cursor:pointer;margin:12px 0 0}
.body{display:grid;align-items:center;height:176px;background-color:#15201c;background-image:linear-gradient(#7694820d 1px,transparent 1px),linear-gradient(to right,#7694820d 1px,transparent 1px);background-size:20px 20px;border-radius:8px;border:1px solid #0f1714;padding:16px;margin-bottom:14px}
svg{display:block;width:100%;max-height:142px;shape-rendering:crispEdges}
svg text{font-family:"Microsoft YaHei",sans-serif;white-space:pre}
#sound .body{height:236px}#sound .body svg{max-height:202px}
#sound .split{display:grid;grid-template-columns:minmax(280px,.75fr) 1.25fr;gap:18px;align-items:center}
#instruments{display:grid;grid-template-columns:repeat(5,minmax(0,1fr));gap:6px}
#instruments button{display:grid;place-items:center;gap:4px;font-size:13px;padding:7px 1px;border-radius:7px}
#instruments svg{width:32px;height:32px}#instruments [aria-pressed=true]{box-shadow:inset 0 -3px #9aefba}
#pitch-bar{justify-content:space-between;font-size:14px}#pitch-bar b{font-size:16px}
#juke .body svg{max-width:378px;max-height:78px;margin:auto}#storage .body{height:218px}#storage .body svg{max-height:184px}
#storage aside{margin-top:10px}#store .row select{width:auto;flex:1}
#animal .row{flex-wrap:nowrap}#animal .row button{white-space:nowrap}
#animal aside{margin-top:9px}
.cells{width:min(100%,330px);margin:auto;border:3px solid #111;padding:10px;font-size:17px;font-weight:600;color:#302a34}
#grid{display:grid;grid-template-columns:repeat(9,1fr);margin-top:5px}i{aspect-ratio:1;background:#888b;border:2px solid;border-color:#0008 #fff9 #fff9 #0008}
#filters .split{display:grid;grid-template-columns:135px 1fr;gap:16px}
#tabs{display:grid;gap:4px}#tabs button{text-align:left;padding:5px 12px}
#switches{display:grid;align-content:start;grid-template-columns:repeat(2,minmax(0,1fr));gap:8px}
#switches button{text-align:left;font-weight:500;display:flex;gap:3px;align-items:center;justify-content:space-between;min-height:42px}
#switches button[role=switch]::after{content:"";width:30px;height:16px;border-radius:3px;border:2px solid #738078;background:linear-gradient(to right,#dce3df 46%,transparent 46%);flex:none}
#switches button[aria-checked=true]::after{border-color:#578e69;background:linear-gradient(to left,#e9ffdf 46%,#578e69 46%)}
#switches button[aria-checked=false]{color:var(--dim)}
#switches .option{display:flex;gap:0;align-items:stretch}#switches .option button[role=switch]{min-width:0;flex:1;border-radius:0 5px 5px 0}
#switches button.favorite{width:46px;flex:none;justify-content:center;padding:0;border-radius:5px 0 0 5px;border-right:none;color:#a8b6c0}
#switches button.favorite[aria-pressed=true]{color:#ffcf56;background:#483c22}
#switches button.favorite:hover{color:#ffecad;background:#344959}
#star-filter{min-width:120px;min-height:40px;font-size:16px}
#switches [hidden]{display:none}#filters .row{margin-top:12px}#filters .row span{font-size:14px;color:var(--mint)}
@media(max-width:860px){#sound .split{grid-template-columns:1fr}#sound .body{height:218px}#sound .body svg{max-height:184px}#sound .body,#pitch-bar,#pitch{max-width:500px;margin-inline:auto}}
@media(max-width:680px){main{padding:18px 12px 32px}section{grid-template-columns:1fr}article{padding:13px}#filters .split{grid-template-columns:1fr}#tabs{display:flex;flex-wrap:wrap}#tabs button{padding:5px 8px}#instruments button{font-size:12px}#switches button{padding:6px;font-size:13px}.head{gap:5px}}
@media(max-width:420px){#instruments{grid-template-columns:repeat(4,minmax(0,1fr))}#switches{grid-template-columns:1fr}}
</style>
<main>
<header><div>ContainerPeek &nbsp;<span>1.1.2 &nbsp; · &nbsp; 基岩版 26.60</span></div><nav><a href="#storage">储物与生电</a><a href="#sound">音符盒</a><a href="#grow">生长状态</a><a href="#blocks">容器</a><a href="#filters">预览对象</a></nav></header>
<h1>容器预览 · 布局示意</h1>
<p>点选乐器、调整生长阶段，或试试分类开关。这里使用示例数据，操作只影响本页。</p>
<section id="storage">
<article id="store"><div class="head"><h2>储物模式</h2><b></b></div><div class="body"></div>
<div class="row"><select aria-label="储物界面模式"><option value="0">原始布局</option><option value="1">隐藏空格</option><option value="2" selected>合并列表</option></select>
<button aria-pressed="true">容量条</button></div>
<input type="range" aria-label="箱内物品量" min="0" max="4" value="2">
<aside>拖动滑块模拟不同装载量。合并显示不会改变物品位置。</aside></article>
<article id="machine"><div class="head"><h2>生电与装置</h2><b></b></div><div class="body"></div>
<select aria-label="装置示例"><option value="wire">红石粉</option><option value="repeater">红石中继器</option><option value="comparator">红石比较器</option><option value="hopper">漏斗</option><option value="crafter">合成器</option><option value="hive">蜂箱</option><option value="nest">蜂巢</option><option value="spawn">刷怪笼</option><option value="oven">熔炉</option><option value="brew">酿造台</option></select>
<input type="range" aria-label="红石信号" min="0" max="15" value="11">
<aside>切换装置查看状态示例。联机时仅显示游戏能读取的数据。</aside></article>
</section>
<article id="juke" style="margin-bottom:16px">
<div class="head"><h2>唱片机</h2><span>唱片机使用原先的单格布局。</span></div>
<div class="body" style="height:106px"></div>
</article>
<article id="sound">
<div class="head"><h2>音符盒</h2><span>选择音色查看下方方块示例，页面无声。</span></div>
<div class="split">
<div><div class="body"></div><div class="row" id="pitch-bar"><label for="pitch">调音档位</label><b></b></div><input id="pitch" type="range" min="0" max="24" value="6"></div>
<div id="instruments" role="group" aria-label="乐器与音色">__TILES__</div>
</div></article>
<section id="grow">
<article id="plant"><div class="head"><h2>植物生长</h2><b></b></div><div class="body"></div>
<select aria-label="植物种类">__PLANTS__</select><input type="range" aria-label="植物生长阶段" min="0" max="7" value="5"></article>
<article id="animal"><div class="head"><h2>动物生长</h2><span>以鸡为例</span></div><div class="body"></div>
<div class="row"><select aria-label="动物生长状态"><option value="0">幼年 · 倒计时</option><option value="1">暂停生长</option><option value="2">仅有幼年状态</option><option value="3">仅显示成年</option><option value="4" selected>可繁殖</option><option value="5">繁殖冷却</option></select><button>重置示例</button></div>
<aside>红心表示繁殖冷却已结束。没有繁殖数据时只显示成长阶段。</aside></article>
</section>
<section id="blocks">
<article id="pot"><div class="head"><h2>炼药锅</h2><b></b></div><div class="body"></div>
<select aria-label="锅内物品"><option value="potion">迅捷药水</option><option value="dye">染色水</option><option value="water">水</option><option value="lava">熔岩</option><option value="powder_snow">细雪</option></select><input aria-label="液位" type="range" min="0" max="6" value="4"></article>
<article id="compost"><div class="head"><h2>堆肥桶</h2><b></b></div><div class="body"></div><aside>第 7 格进入熟化，第 8 格可收取骨粉。</aside><input aria-label="堆肥进度" type="range" min="0" max="8" value="8"></article>
<article id="beacon"><div class="head"><h2>信标</h2><b></b></div><div class="body"></div>
<select aria-label="效果"><option value="beacon3-">急迫增强</option><option value="beacon10-">急迫与生命恢复</option></select><input aria-label="基座等级" type="range" min="0" max="4" value="4"></article>
<article><div class="head"><h2>潜影盒</h2><span>17 种配色</span></div><div class="body"><div class="cells"><span></span><div id="grid"></div></div></div><select aria-label="潜影盒颜色" id="colors"></select><aside>标题和边框随染色变化，物品保留原色。</aside></article>
</section>
<article id="filters"><div class="head"><h2>预览对象</h2><button id="star-filter" aria-pressed="false">收藏</button></div>
<aside>点击星标收藏，点击名称切换预览。示意页的选择仅本次有效。</aside>
<div style="margin:0 0 21px"><label for="reach">自由摄像机距离　<output id="blocksAway">15</output> 格</label>
<input type="range" min="1" max="64" value="15" id="reach" aria-label="自由摄像机距离" oninput="document.getElementById('blocksAway').textContent=this.value">
<small>仅调节镜头前方的预览范围，人物准星仍为 6 格。联机实时内容受服务器范围限制。</small></div>
<div class="split"><div id="tabs" role="group" aria-label="选择分类"></div><div><div id="switches">__OBJECTS__</div><p id="no-stars" hidden>点击对象左侧的星标添加收藏。</p>
<div class="row"><button id="all-on">本类全开</button><button id="all-off">本类全关</button><span aria-live="polite"></span></div></div></div></article>
<footer>本页沿用模组的布局和乐器图标。方块、物品与效果图标用色块示意，游戏中的材质与字体依资源包而定。<a href="#storage">返回储物模式</a></footer>
__CARDS__
</main>
<script>
const $=(query,element=document)=>element.querySelector(query);
const $$=(query,element=document)=>Array.from(element.querySelectorAll(query));
const sheets=new Map($$('template[data-key]').map(t=>[t.dataset.key,t]));
function show(card,key){
 const copy=sheets.get(key).content.firstElementChild.cloneNode(true);
 $('.body',card).replaceChildren(copy);
 return copy;
}
show($('#juke'),'jukebox');
const store=$('#store'),meter=$('button',store),machine=$('#machine');
function drawStore(){
 const mode=$('select',store).value,n=[0,6,14,22,27][+$('input',store).value];
 const bar=meter.getAttribute('aria-pressed')==='true';
 $('b',store).textContent=n+' / 27 格';
 show(store,'storage'+mode+'-'+Number(bar)+'-'+n);
}
meter.onclick=()=>{
 meter.setAttribute('aria-pressed',String(meter.getAttribute('aria-pressed')!=='true'));
 drawStore();
};
function drawMachine(){
 const id=$('select',machine).value,slider=$('input',machine);
 slider.hidden=id!=='wire';
 $('b',machine).textContent=slider.hidden?'':slider.value+' / 15';
 show(machine,id+(slider.hidden?'':slider.value));
}
store.oninput=drawStore;machine.oninput=drawMachine;
drawStore();drawMachine();
const pitch=$('#pitch'),labels=__NOTES__,instruments=$$('[data-inst]');
function tune(){
 const label=labels[+pitch.value];
 $('#sound .pitch').textContent=label;
 $('#pitch-bar b').textContent=label;
 pitch.setAttribute('aria-valuetext',label);
}
function chooseInstrument(tile){
 for(const other of instruments)other.setAttribute('aria-pressed',String(other===tile));
 show($('#sound'),'note'+tile.dataset.inst);
 tune();
}
for(const tile of instruments)tile.onclick=()=>chooseInstrument(tile);
pitch.oninput=tune;
chooseInstrument(instruments[4]);

for(const card of [$('#pot'),$('#beacon'),$('#compost'),$('#plant')]){
 const select=$('select',card),slider=$('input',card);
 function draw(){
   const stage=select?.selectedOptions[0]?.dataset.stage;
   if(stage){slider.max=stage; slider.value=Math.min(+slider.value,+stage);}
   const key=(select?select.value:'compost')+slider.value;
   $('b',card).textContent=slider.value+' / '+slider.max;
   show(card,key);
 }
 card.oninput=draw;draw();
}
const state=$('#animal select');
let seconds=167;
function drawAge(){
 const v=state.value;
 const text=$('.age',show($('#animal'),'age'+v));
 if(+v<=1)text.textContent=text.textContent.replace('2:47',Math.floor(seconds/60)+':'+String(seconds%60).padStart(2,'0'));
}
state.onchange=()=>{if(!seconds)seconds=167;drawAge()};
$('#animal button').onclick=()=>{seconds=167;state.value='0';drawAge()};
drawAge();
setInterval(()=>{
 if(state.value==='0' && !document.hidden){
   if(--seconds===0)state.value='4';
   drawAge();
 }
},1000);

const palette=['白','橙','品红','淡蓝','黄','黄绿','粉红','灰','淡灰','青','紫','蓝','棕','绿','红','黑','未染'];
const rgb=[__RGB__],select=$('#colors'),box=$('.cells');
palette.forEach((name,i)=>select.add(new Option(name+'色潜影盒',i)));
function color(){
 const n=rgb[+select.value],channels=[16,8,0].map(i=>Math.round(198*.7+((n>>i)&255)*.3));
 box.style.background='rgb('+channels.join(',')+')';
 box.style.boxShadow='inset 0 5px #'+n.toString(16).padStart(6,'0')+',inset 3px 3px #fff8,inset -3px -3px #0006';
 $('span',box).textContent=select.selectedOptions[0].text;
}
$('#grid').innerHTML='<i></i>'.repeat(27);select.onchange=color;select.value='10';color();

const entries=$$('[data-type]'),groups=[...new Set(entries.map(e=>e.dataset.group))];
const starred=$('#star-filter'),favorites=new Set();
let selectedGroup=groups[0];
const starGlyph=__STAR_GLYPH__;
for(const e of entries){
 const row=document.createElement('div'),star=document.createElement('button');
 row.className='option';star.className='favorite';
 star.setAttribute('aria-label','收藏'+e.textContent);star.setAttribute('aria-pressed','false');
 star.innerHTML=starGlyph[0];e.replaceWith(row);row.append(star,e);
 star.onclick=()=>{
  if(favorites.has(e))favorites.delete(e);else favorites.add(e);
  star.setAttribute('aria-pressed',String(favorites.has(e)));
  star.innerHTML=starGlyph[Number(favorites.has(e))];switchGroup(selectedGroup);
 };
}
starred.onclick=()=>switchGroup(selectedGroup===null?groups[0]:null);
const buttons=groups.map(group=>{
 const button=document.createElement('button');
 button.textContent=group;button.onclick=()=>switchGroup(group);
 $('#tabs').append(button);
 return button;
});
function updateCount(){
 const items=entries.filter(e=>!e.hidden);
 const enabled=items.filter(e=>e.getAttribute('aria-checked')==='true').length;
 $('#filters .row span').textContent='已开启 '+enabled+' / '+items.length;
}
function switchGroup(group){
 for(const button of buttons)button.setAttribute('aria-pressed',String(button.textContent===group));
 selectedGroup=group;
 starred.setAttribute('aria-pressed',String(group===null));
 for(const e of entries)e.parentElement.hidden=e.hidden=group===null?!favorites.has(e):e.dataset.group!==group;
 $('#no-stars').hidden=group!==null || favorites.size>0;
 updateCount();
}
function switchAll(on){
 for(const e of entries)if(!e.hidden)e.setAttribute('aria-checked',String(on));
 updateCount();
}
for(const e of entries)e.onclick=()=>{
 e.setAttribute('aria-checked',String(e.getAttribute('aria-checked')!=='true'));
 updateCount();
};
$('#all-on').onclick=()=>switchAll(true);$('#all-off').onclick=()=>switchAll(false);
switchGroup(groups[0]);
</script></html>"""
src = (build.ROOT/"src/Appearance.h").read_text(encoding="utf8")
colors = re.findall(r'0x[0-9a-f]{6}', src.split('rgb[]={')[1].split('};')[0])
assert len(colors) == 16
layout = (build.ROOT/"src/MenuLayout.h").read_text(encoding="utf8")
star_rows = re.findall(r'"([.#\+]{11})"',layout.split("shape[]={",1)[1].split("};",1)[0])
assert len(star_rows)==11
def star_svg(chars):
    path = ''.join(f'M{x} {y}h1v1h-1z' for y,row in enumerate(star_rows) for x,c in enumerate(row) if c in chars)
    return f'<svg viewBox="0 0 11 11" width="22" height="22" shape-rendering="crispEdges" aria-hidden="true"><path d="{path}" fill="currentColor"/></svg>'
for key,content in {
    "STAR_GLYPH":json.dumps([star_svg("#"),star_svg("#+")]),
    "RGB": ",".join(colors+["0x956fa8"]), "NOTES": json.dumps(notes), "TILES": tiles,
    "PLANTS": plants, "OBJECTS": objects, "CARDS": cards
}.items():
    assert page.count("__"+key+"__") == 1
    page = page.replace("__"+key+"__", content)
script = page.split("<script>")[1].split("</script>")[0]
subprocess.run(["node.exe","--check","-"], input=script.encode("utf8"), check=True)
OUT.mkdir(parents=True, exist_ok=True)
(OUT/"Layout-Preview.html").write_bytes(page.encode("utf-8"))
print(f"PASS: {len(keys)} status examples, 20 instruments x 25 pitch labels, 17 colors, "
      f"30 storage layouts, 10 devices, {len(stages)} plants, 6 animal states, {len(entries)} switches in {len(groups)} groups")
