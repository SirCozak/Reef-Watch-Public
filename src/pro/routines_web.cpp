// Reef Watch Pro – routine editor page (see routines_web.h).
#include "web.h"
#include "routines_web.h"
#include "routines.h"
#include "config.h"

static const char PAGE_R[] PROGMEM = R"HTML(<!doctype html><html><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Routines - )HTML" PRODUCT_NAME R"HTML(</title><style>
:root{--bg:#04121A;--card:#0B2430;--tx:#E6F1F5;--mu:#7F97A3;--ac:#2EC4B6;--al:#FF4D4F}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--tx);font:15px/1.45 system-ui,sans-serif}
main{max-width:720px;margin:auto;padding:16px}h1{font-size:22px;margin:4px 0}h2{font-size:15px;color:var(--ac);margin:0 0 10px}
a{color:var(--ac)}.card{background:var(--card);border-radius:12px;padding:14px 16px;margin:14px 0}
label{display:block;color:var(--mu);font-size:13px;margin-top:8px}
select,input{padding:6px 8px;border-radius:8px;border:1px solid #1E4252;background:#061A23;color:var(--tx);font:inherit}
input.num{width:70px}input.w{width:100%}
button{background:var(--ac);color:#03222A;border:0;border-radius:8px;padding:9px 16px;font:600 14px system-ui;cursor:pointer;margin:12px 6px 0 0}
button.sec{background:#1E4252;color:var(--tx)}small,.mu{color:var(--mu)}
table{width:100%;border-collapse:collapse}th{text-align:left;color:var(--mu);font-weight:500;font-size:13px;padding:4px 6px 4px 0}
td{padding:5px 6px 5px 0;vertical-align:middle}.tabs{display:flex;flex-wrap:wrap;gap:6px}
.tab{padding:6px 12px;border-radius:999px;background:#1E4252;font-size:13px;cursor:pointer;border:0;color:var(--tx);margin:0}
.tab.on{background:var(--ac);color:#03222A;font-weight:600}.al{color:var(--al)}
</style></head><body><main>
<h1>Routines</h1><div class="mu"><a href="/">&larr; settings</a> &middot; shown as buttons under the System dial (up to 6)</div>
<div class="card"><div class="tabs" id="tabs"></div>
<label>Name</label><input class="w" id="nm">
<table style="margin-top:12px"><thead><tr><th></th><th>Item</th><th>Off for</th><th>Back on after the return pump</th></tr></thead><tbody id="rows"></tbody></table>
<small>&ldquo;Off for&rdquo; is a number of minutes, or until you press Finished. The return pump always comes back first;
every other item waits its own number of minutes after the return pump has been confirmed running (0 = straight away with it).</small><br>
<button id="save">Save routines</button><button class="sec" id="del">Delete this routine</button>
<div id="msg" class="mu"></div></div>
</main><script>
let R=[],CAT=[],cur=0;const $=i=>document.getElementById(i);
const key=it=>it.k+(it.s?':'+it.s:'');
function load(){fetch('/api/routines').then(r=>r.json()).then(d=>{R=d.routines||[];CAT=d.items||[];if(d.running)$('msg').innerHTML='<span class=al>A routine is running - changes can be saved once it has finished.</span>';draw()})}
function grab(){const r=R[cur];if(!r)return;r.name=$('nm').value;const items=[];
 document.querySelectorAll('#rows tr').forEach(tr=>{if(!tr.querySelector('.on').checked)return;
  const it={k:tr.dataset.k};if(tr.dataset.s)it.s=tr.dataset.s;
  it.off=tr.querySelector('.mode').value=='f'?0:Math.max(1,+tr.querySelector('.off').value||1);
  const b=tr.querySelector('.back');it.back=b?Math.max(0,+b.value||0):0;items.push(it)});r.items=items}
function draw(){const t=$('tabs');t.innerHTML='';
 R.forEach((r,i)=>{const b=document.createElement('button');b.className='tab'+(i==cur?' on':'');b.textContent=r.name||'(no name)';b.onclick=()=>{grab();cur=i;draw()};t.appendChild(b)});
 if(R.length<6){const b=document.createElement('button');b.className='tab';b.textContent='+ New routine';b.onclick=()=>{grab();R.push({name:'New routine',items:[]});cur=R.length-1;draw()};t.appendChild(b)}
 const r=R[cur];$('nm').value=r?r.name:'';$('nm').disabled=!r;const tb=$('rows');tb.innerHTML='';if(!r)return;
 const list=CAT.slice();r.items.forEach(it=>{if(!list.find(c=>key(c)==key(it)))list.push({k:it.k,s:it.s,label:(it.s||it.k)+' (not found)'})});
 list.forEach(c=>{const it=r.items.find(x=>key(x)==key(c));const tr=document.createElement('tr');tr.dataset.k=c.k;if(c.s)tr.dataset.s=c.s;
  const until=it?it.off==0:true,off=it&&it.off?it.off:30,back=it?it.back:15;
  tr.innerHTML='<td><input type=checkbox class=on '+(it?'checked':'')+'></td><td>'+c.label+'</td>'+
   '<td><select class=mode><option value=f>Until Finished</option><option value=m>Minutes</option></select> <input class="num off" type=number min=1 value='+off+'></td>'+
   (c.k=='return'?'<td><b>Comes back first</b></td>':'<td><input class="num back" type=number min=0 value='+back+'> min</td>');
  const m=tr.querySelector('.mode'),o=tr.querySelector('.off');m.value=until?'f':'m';o.style.display=until?'none':'';m.onchange=()=>{o.style.display=m.value=='f'?'none':''};
  tb.appendChild(tr)})}
$('save').onclick=()=>{grab();fetch('/api/routines',{method:'POST',body:JSON.stringify({routines:R})}).then(r=>r.text()).then(t=>{$('msg').textContent=t;load()})};
$('del').onclick=()=>{if(!R[cur]||!confirm('Delete "'+R[cur].name+'"? Press Save to keep the change.'))return;R.splice(cur,1);cur=0;draw()};
load();
</script></body></html>)HTML";

void proWebRoutes(WebServer& server) {
  server.on("/routines", HTTP_GET, [&server] { if (!webAuthOk()) return; server.send_P(200, "text/html", PAGE_R); });
  server.on("/api/routines", HTTP_GET, [&server] { if (!webAuthOk()) return; server.send(200, "application/json", routinesJson()); });
  server.on("/api/routines", HTTP_POST, [&server] {
    if (!webAuthOk()) return;
    String err;
    if (routinesSaveJson(server.arg("plain"), err)) server.send(200, "text/plain", "Routines saved.");
    else server.send(400, "text/plain", "Not saved: " + err);
  });
}
