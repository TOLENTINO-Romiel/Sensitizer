<?php
require_once __DIR__.'/config.php';browser_session();if(empty($_SESSION['ok'])){header('Location: login.php');exit;}$token=csrf_token();
?>
<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Sensitizer</title>
<style>
:root{color-scheme:dark;font:16px system-ui;background:#101923;color:#eef6fc}body{max-width:1100px;margin:auto;padding:28px 18px}h1{margin-bottom:6px}small,.note{color:#b7c9d9;line-height:1.6}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:12px;margin:22px 0}.card{background:#1a2938;padding:18px;border:1px solid #304254;border-radius:12px}.value{font-size:28px;margin-top:9px}button,a.button{padding:12px 16px;background:#39c8a7;color:#082c23;border:0;border-radius:7px;font:600 15px system-ui;cursor:pointer;margin:4px 5px 4px 0;text-decoration:none;display:inline-block}button.secondary{background:#314c66;color:white}button.stop{background:#e87070;color:#250a0a}button:disabled{opacity:.35;cursor:not-allowed}#message{color:#ffce8e;min-height:26px}.warn{background:#49301e;padding:12px;border-radius:8px}.scroll{overflow:auto}table{width:100%;border-collapse:collapse;font-size:13px}th,td{text-align:left;padding:10px 7px;border-bottom:1px solid #304254}pre{white-space:pre-wrap;overflow-wrap:anywhere}details{margin:18px 0}a{color:#73cfff}
</style>
<h1>Sensitizer</h1><div class="note">Actual sensor readings · Automatic, maintenance and sleep modes</div>
<p id="connection">Connecting…</p><div id="warnings" class="warn" hidden></div>
<div class="grid">
<div class="card">Mode<div class="value" id="mode">—</div><small id="led">—</small></div>
<div class="card">Liquid weight<div class="value" id="weight">—</div><small>200 g minimum to dispense</small></div>
<div class="card">Hand / distance<div class="value" id="distance">—</div><small id="hand">—</small></div>
<div class="card">Pump / spill<div class="value" id="pump">—</div><small id="spill">—</small></div>
</div>
<p><button data-action="U">AUTO</button><button data-action="M" class="secondary">MAINTENANCE</button><button data-action="S" class="secondary">SLEEP</button><button data-action="W">Wake up</button><button data-action="R" class="secondary">Read status</button></p>
<p><label><input type="checkbox" id="ready"> The operator confirms liquid is available and the outlet is ready.</label></p>
<button data-action="D">Dispense</button><button data-action="O" class="stop">Stop pump</button><button data-action="B" class="secondary">Test buzzer</button><button data-action="Q" class="secondary">Toggle debug</button>
<p class="note">AUTO detects a hand. MAINTENANCE pauses automatic dispensing while allowing checked manual tests. SLEEP powers down the Pro Mini; the ESP stays online for wake commands. Mode LED colors remain distinct, including during sleep.</p>
<div role="status" id="message"></div>
<details><summary>Diagnostics and offline storage</summary><pre id="debug">Waiting…</pre></details>
<h2>Dispensing and commands</h2><div class="scroll"><table><thead><tr><th>#</th><th>Action</th><th>Status</th><th>Before</th><th>After</th><th>Change</th><th>Server time</th></tr></thead><tbody id="commands"></tbody></table></div>
<h2>Sensor and system events</h2><a class="button" href="api/complete.php?export=events">Download event CSV</a>
<p class="note">Invalid or sleeping sensor values are blank. Gateway receipt time is recorded separately from MCU uptime and server receipt time; delayed uploads are not assigned invented measurement timestamps.</p>
<div class="scroll"><table><thead><tr><th>Event</th><th>Mode</th><th>Weight</th><th>Distance</th><th>Gateway receipt</th><th>Server receipt</th></tr></thead><tbody id="events"></tbody></table></div>
<h2>Sleep intervals</h2><p class="note">Durations use gateway receipt timestamps and are approximate. Missing timestamps or interrupted sessions remain unconfirmed.</p><div class="scroll"><table><thead><tr><th>Start</th><th>End</th><th>Seconds</th></tr></thead><tbody id="sleep"></tbody></table></div>
<script>
const csrf=<?=json_encode($token)?>,el=id=>document.getElementById(id);
const modes=['SLEEP','AUTO','MAINTENANCE'],actions={A:'Automatic dispense',D:'Website dispense',U:'AUTO',M:'MAINTENANCE',S:'SLEEP',W:'WAKE',R:'Read',O:'Stop',B:'Buzzer',Q:'Debug'};
const types={1:'Boot',2:'Periodic sample',3:'Hand detected',4:'Hand removed',5:'Dispense accepted',6:'Dispense ended',7:'Spill changed',8:'Sensor health changed',9:'Mode changed',10:'Command result',11:'Wake',14:'Sleep heartbeat'};
let latest=null,sending=false;
const grams=v=>v===null||v===undefined?'—':(v/10).toFixed(1)+' g';
const clock=v=>v?new Date(Number(v)*1000).toLocaleString():'Unknown';
function rows(id,values){el(id).replaceChildren();for(const cells of values){let tr=document.createElement('tr');for(const v of cells){let td=document.createElement('td');td.textContent=v;tr.append(td);}el(id).append(tr);}}
function buttons(){let s=latest?.state||{};document.querySelectorAll('[data-action]').forEach(b=>{let a=b.dataset.action;b.disabled=sending||!latest?.online;if(a!=='W')b.disabled||=!s.serial_fresh||s.mode===0;if(a==='D')b.disabled||=s.state===1||s.valid!==3||!!s.spill||s.reading_dg<2000||!s.fs_ok||!s.storage_ok||s.fs_free<8192||s.mcu_queue>20||!el('ready').checked;if(a==='B')b.disabled||=s.mode!==2;});}
el('ready').onchange=buttons;
async function refresh(){try{
 const r=await fetch('api/complete.php',{cache:'no-store'}),d=await r.json();if(!r.ok)throw Error(d.error||'Cannot load dashboard');latest=d;const s=d.state||{};
 el('connection').textContent=d.online?(s.mode===0&&s.sleep_confirmed?'Gateway connected · Arduino sleeping':s.serial_fresh?'Device connected':'Gateway connected · Arduino unconfirmed'):'Gateway offline — last known state';
 el('mode').textContent=modes[s.mode]||'Unknown';el('led').textContent='LED: '+({1:'Blue',2:'Green',4:'Red',6:'Yellow'}[s.rgb]||'Unknown');
 el('weight').textContent=(s.valid&2)&&s.mode!==0?grams(s.reading_dg):'Unavailable';el('distance').textContent=!(s.valid&1)||s.mode===0?'Unavailable':s.distance_mm>=8190?'Out of range':s.distance_mm+' mm';
 el('hand').textContent=(s.valid&1)&&s.mode!==0?(s.distance_mm<120?'Hand detected':'No nearby hand'):'No fresh ToF reading';el('pump').textContent=s.pump?'ON':'OFF';el('spill').textContent=s.mode===0?'Spill sensor asleep':s.spill?'Spill: WET':'Spill: dry';
 const warnings=[];if(s.fs_ok===false)warnings.push('ESP filesystem unavailable/corrupt: events are NOT being acknowledged.');if(s.fs_free<8192)warnings.push('ESP storage full: upload queued events.');if(s.mcu_queue>20)warnings.push('MCU event queue nearly full: dispensing blocked.');if(s.dropped)warnings.push('MCU missed log attempts: '+s.dropped);if(s.failed_writes)warnings.push('ESP failed write attempts: '+s.failed_writes);if(s.storage_ok===0)warnings.push('MCU EEPROM fault.');if(s.mode!==0&&s.valid!==3)warnings.push('Sensor data unavailable/stale.');
 el('warnings').hidden=!warnings.length;el('warnings').textContent=warnings.join(' ');
 el('debug').textContent=JSON.stringify({device:s.device,mode:modes[s.mode],sensor_valid_mask:s.valid,mcu_events:s.mcu_queue,esp_events:s.queued,esp_free_bytes:s.fs_free,missed_mcu_log_attempts:s.dropped,failed_esp_writes:s.failed_writes,rssi:s.rssi,heap:s.heap,flash_bytes:s.flash_bytes,last_http:s.last_http,debug_enabled:s.debug,serial_fresh:s.serial_fresh},null,2);
 rows('commands',d.commands.map(c=>[c.id,actions[c.action]||c.action,c.status,grams(c.before_dg),grams(c.after_dg),c.before_dg===null||c.after_dg===null?'—':grams(c.before_dg-c.after_dg),c.created_at]));
 rows('events',d.events.map(e=>[types[e.type]||e.type,modes[e.mode],grams(e.weight_dg),e.distance_mm===null?'—':e.distance_mm>=8190?'Out of range':e.distance_mm+' mm',clock(e.gateway_received_utc),e.server_received_at]));
 rows('sleep',d.sleep.map(x=>[clock(x.start_utc),clock(x.end_utc),x.duration_s??'Unconfirmed']));
 }catch(e){latest=null;el('connection').textContent=e.message;}buttons();setTimeout(refresh,2000);}
async function send(action){if(sending)return;sending=true;buttons();try{const r=await fetch('api/complete.php',{method:'POST',body:new URLSearchParams({csrf,action,ready:el('ready').checked?'1':'0'})});const d=await r.json();if(!r.ok)throw Error(d.error||'Command failed');el('message').textContent=d.message;}catch(e){el('message').textContent=e.message;}finally{sending=false;if(action==='D')el('ready').checked=false;buttons();}}
document.querySelectorAll('[data-action]').forEach(b=>b.onclick=()=>send(b.dataset.action));refresh();
</script></html>
