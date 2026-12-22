#pragma once

#include <Arduino.h>

static const char WEB_UI_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>Fall-E Balancing Robot</title>
<style>
:root{
  --bg:#0d1117;--card:#161b22;--card2:#1c232d;--border:#30363d;
  --text:#e6edf3;--muted:#8b949e;--accent:#58a6ff;--green:#3fb950;
  --amber:#d29922;--red:#f85149;--purple:#bc8cff;
}
*{box-sizing:border-box;margin:0;padding:0}
body{font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--text);line-height:1.4;padding:12px;max-width:1040px;margin:0 auto}
header{display:flex;flex-wrap:wrap;align-items:center;justify-content:space-between;gap:10px;background:var(--card);border:1px solid var(--border);border-radius:12px;padding:12px 16px;margin-bottom:12px}
.brand{display:flex;align-items:center;gap:10px}
.brand h1{font-size:1.25rem;letter-spacing:.4px}
.badge{padding:3px 10px;border-radius:999px;font-size:.75rem;font-weight:700;letter-spacing:.5px;border:1px solid var(--border)}
.b-DISARMED{background:#21262d;color:var(--muted)}
.b-ARMED{background:rgba(63,185,80,.18);color:var(--green);border-color:var(--green)}
.b-FALLEN,.b-FAULT_IMU{background:rgba(248,81,73,.2);color:var(--red);border-color:var(--red)}
.b-CALIBRATING,.b-OTA_LOCKED{background:rgba(210,153,34,.2);color:var(--amber);border-color:var(--amber)}
.meta{font-size:.78rem;color:var(--muted)}
.arm-btn{border:none;border-radius:8px;padding:10px 18px;font-weight:700;font-size:.9rem;cursor:pointer;transition:transform .08s,opacity .15s;color:#fff;min-width:145px}
.arm-btn:active{transform:scale(.97)}
.arm-off{background:var(--green)}.arm-on{background:var(--red)}
.kpis{display:grid;grid-template-columns:repeat(auto-fit,minmax(120px,1fr));gap:8px;margin-bottom:12px}
.kpi{background:var(--card);border:1px solid var(--border);border-radius:10px;padding:9px 12px}
.kpi .lbl{font-size:.7rem;color:var(--muted);text-transform:uppercase;letter-spacing:.5px}
.kpi .val{font-size:1.18rem;font-weight:700;font-variant-numeric:tabular-nums;margin-top:2px}
.card{background:var(--card);border:1px solid var(--border);border-radius:12px;padding:14px;margin-bottom:12px}
.card-hdr{display:flex;justify-content:space-between;align-items:center;margin-bottom:8px;gap:8px;flex-wrap:wrap}
.card-hdr h2{font-size:.95rem;color:var(--text)}
.legend{display:flex;gap:12px;font-size:.75rem;color:var(--muted)}
.dot{display:inline-block;width:9px;height:9px;border-radius:50%;margin-right:4px;vertical-align:middle}
canvas{width:100%;height:190px;background:#0a0e14;border:1px solid var(--border);border-radius:8px;display:block}
.tabs{display:flex;gap:6px;flex-wrap:wrap;margin-bottom:12px}
.tab{flex:1;min-width:110px;padding:9px 12px;border-radius:8px;border:1px solid var(--border);background:var(--card);color:var(--muted);font-weight:600;font-size:.85rem;cursor:pointer}
.tab.active{background:var(--accent);color:#0d1117;border-color:var(--accent)}
.pane{display:none}.pane.active{display:block}
.grid2{display:grid;grid-template-columns:repeat(auto-fit,minmax(290px,1fr));gap:12px}
.section{background:var(--card2);border:1px solid var(--border);border-radius:10px;padding:12px}
.section h3{font-size:.85rem;color:var(--accent);margin-bottom:10px;text-transform:uppercase;letter-spacing:.4px}
.row{margin-bottom:10px}
.row-top{display:flex;justify-content:space-between;align-items:center;font-size:.82rem;margin-bottom:3px;gap:6px}
.row-top input[type=number]{width:82px;background:#0d1117;color:var(--text);border:1px solid var(--border);border-radius:6px;padding:3px 6px;font-size:.82rem;text-align:right;font-variant-numeric:tabular-nums}
input[type=range]{width:100%;accent-color:var(--accent);cursor:pointer}
select,input[type=text],input[type=password],input[type=file]{width:100%;background:#0d1117;color:var(--text);border:1px solid var(--border);border-radius:6px;padding:7px 9px;font-size:.85rem}
.toggle{display:flex;align-items:center;justify-content:space-between;padding:5px 0;font-size:.84rem}
.toggle input{width:18px;height:18px;accent-color:var(--accent);cursor:pointer}
.btns{display:flex;flex-wrap:wrap;gap:8px;margin-top:10px}
button.btn{padding:8px 13px;border-radius:7px;border:1px solid var(--border);background:#21262d;color:var(--text);font-size:.82rem;font-weight:600;cursor:pointer}
button.btn:hover{border-color:var(--accent)}
button.primary{background:var(--accent);color:#0d1117;border-color:var(--accent)}
button.danger{background:rgba(248,81,73,.18);color:var(--red);border-color:var(--red)}
button.warn{background:rgba(210,153,34,.18);color:var(--amber);border-color:var(--amber)}
.dpad{display:grid;grid-template-columns:repeat(3,72px);grid-template-rows:repeat(3,64px);gap:8px;justify-content:center;margin:12px auto}
.dpad button{border-radius:10px;border:1px solid var(--border);background:#21262d;color:var(--text);font-size:1.2rem;font-weight:700;cursor:pointer;user-select:none;touch-action:none}
.dpad button.held,.dpad button:active{background:var(--accent);color:#0d1117;border-color:var(--accent)}
.dpad .empty{visibility:hidden}
.progress{width:100%;height:14px;background:#0d1117;border:1px solid var(--border);border-radius:999px;overflow:hidden;margin-top:8px}
.progress-bar{height:100%;width:0%;background:var(--green);transition:width .15s}
.code{background:#0d1117;border:1px solid var(--border);border-radius:6px;padding:8px 10px;font-family:ui-monospace,Consolas,monospace;font-size:.78rem;color:#79c0ff;overflow-x:auto;margin-top:6px}
.toast{position:fixed;bottom:14px;right:14px;background:#1f6feb;color:#fff;padding:9px 14px;border-radius:8px;font-size:.82rem;font-weight:600;opacity:0;pointer-events:none;transition:opacity .2s;z-index:99}
.toast.show{opacity:1}
.toast.err{background:var(--red)}
.small{font-size:.76rem;color:var(--muted)}
</style>
</head>
<body>

<header>
  <div>
    <div class="brand">
      <h1>Fall-E Control Panel</h1>
      <span id="stateBadge" class="badge b-DISARMED">DISARMED</span>
    </div>
    <div class="meta">IP: <span id="netInfo">--</span> &nbsp;|&nbsp; Heap: <span id="heapInfo">--</span> &nbsp;|&nbsp; Spacebar = E-Stop</div>
  </div>
  <button id="armBtn" class="arm-btn arm-off" onclick="toggleArm()">ARM ROBOT</button>
</header>

<div class="kpis">
  <div class="kpi"><div class="lbl">Pitch Angle</div><div class="val" id="kPitch">0.00&deg;</div></div>
  <div class="kpi"><div class="lbl">Target Angle</div><div class="val" id="kTarget">0.00&deg;</div></div>
  <div class="kpi"><div class="lbl">Left / Right RPM</div><div class="val" id="kRpm">0 / 0</div></div>
  <div class="kpi"><div class="lbl">Left / Right PWM</div><div class="val" id="kPwm">0 / 0</div></div>
  <div class="kpi"><div class="lbl">Loop Rate</div><div class="val" id="kHz">0 Hz</div></div>
</div>

<div class="card">
  <div class="card-hdr">
    <h2>Live Telemetry</h2>
    <div class="legend">
      <span><i class="dot" style="background:#58a6ff"></i>Pitch (&deg;)</span>
      <span><i class="dot" style="background:#3fb950"></i>Target (&deg;)</span>
      <span><i class="dot" style="background:#d29922"></i>Motor (%)</span>
      <button class="btn" style="padding:3px 9px" onclick="togglePlot()" id="pauseBtn">Pause</button>
      <button class="btn" style="padding:3px 9px" onclick="clearPlot()">Clear</button>
    </div>
  </div>
  <canvas id="plot" width="960" height="190"></canvas>
</div>

<div class="tabs">
  <button class="tab active" onclick="showTab('pid',this)">PID Tuning</button>
  <button class="tab" onclick="showTab('drive',this)">Drive</button>
  <button class="tab" onclick="showTab('hw',this)">Hardware &amp; Cal</button>
  <button class="tab" onclick="showTab('ota',this)">OTA &amp; Wi-Fi</button>
</div>

<div id="tab-pid" class="pane active card">
  <div class="grid2">
    <div class="section">
      <h3>Inner Angle PID (200 Hz)</h3>
      <div class="row"><div class="row-top"><label>Angle Kp</label><input type="number" step="0.1" id="n_angleKp"></div><input type="range" min="0" max="80" step="0.1" id="r_angleKp"></div>
      <div class="row"><div class="row-top"><label>Angle Ki</label><input type="number" step="0.1" id="n_angleKi"></div><input type="range" min="0" max="150" step="0.1" id="r_angleKi"></div>
      <div class="row"><div class="row-top"><label>Angle Kd</label><input type="number" step="0.01" id="n_angleKd"></div><input type="range" min="0" max="8" step="0.01" id="r_angleKd"></div>
      <div class="row"><div class="row-top"><label>Zero Offset (&deg;)</label><input type="number" step="0.1" id="n_angleOffset"></div><input type="range" min="-15" max="15" step="0.1" id="r_angleOffset"></div>
      <div class="row"><div class="row-top"><label>Max Fall Angle (&deg;)</label><input type="number" step="1" id="n_maxFallAngle"></div><input type="range" min="15" max="75" step="1" id="r_maxFallAngle"></div>
    </div>
    <div class="section">
      <h3>Outer Velocity PID (50 Hz) &amp; Yaw</h3>
      <div class="toggle"><label>Enable Velocity Loop (uses encoders)</label><input type="checkbox" id="c_velEnabled"></div>
      <div class="row"><div class="row-top"><label>Velocity Kp</label><input type="number" step="0.005" id="n_velKp"></div><input type="range" min="0" max="1" step="0.005" id="r_velKp"></div>
      <div class="row"><div class="row-top"><label>Velocity Ki</label><input type="number" step="0.005" id="n_velKi"></div><input type="range" min="0" max="0.5" step="0.005" id="r_velKi"></div>
      <div class="row"><div class="row-top"><label>Velocity Kd</label><input type="number" step="0.005" id="n_velKd"></div><input type="range" min="0" max="0.5" step="0.005" id="r_velKd"></div>
      <div class="row"><div class="row-top"><label>Max Tilt Cmd (&deg;)</label><input type="number" step="0.5" id="n_maxTiltCmd"></div><input type="range" min="1" max="18" step="0.5" id="r_maxTiltCmd"></div>
      <div class="row"><div class="row-top"><label>Yaw Damping Kd</label><input type="number" step="0.02" id="n_yawKd"></div><input type="range" min="0" max="4" step="0.02" id="r_yawKd"></div>
    </div>
  </div>
  <div class="btns">
    <button class="btn primary" onclick="applyAllConfig()">Apply Live</button>
    <button class="btn" onclick="saveFlash()">Save to Flash</button>
    <button class="btn" onclick="reloadFlash()">Reload Flash</button>
    <button class="btn danger" onclick="resetDefaults()">Reset Defaults</button>
  </div>
  <p class="small" style="margin-top:8px">Tip: Sliders apply live on release. Save to Flash to persist across reboots.</p>
</div>

<div id="tab-drive" class="pane card">
  <div class="grid2">
    <div class="section" style="text-align:center">
      <h3>Virtual Pad (or WASD / Arrow Keys)</h3>
      <div class="dpad">
        <div class="empty"></div>
        <button data-spd="1" data-trn="0" aria-label="Forward">&#9650;</button>
        <div class="empty"></div>
        <button data-spd="0" data-trn="-1" aria-label="Left">&#9664;</button>
        <button data-spd="0" data-trn="0" class="danger" aria-label="Stop">&#9632;</button>
        <button data-spd="0" data-trn="1" aria-label="Right">&#9654;</button>
        <div class="empty"></div>
        <button data-spd="-1" data-trn="0" aria-label="Backward">&#9660;</button>
        <div class="empty"></div>
      </div>
      <div class="small">Hold to move. Release stops automatically (600 ms watchdog).</div>
    </div>
    <div class="section">
      <h3>Drive Limits</h3>
      <div class="row"><div class="row-top"><label>Speed Scale</label><span id="lblSpeedScale">60%</span></div><input type="range" min="10" max="100" step="5" value="60" id="speedScale" oninput="document.getElementById('lblSpeedScale').textContent=this.value+'%'"></div>
      <div class="row"><div class="row-top"><label>Turn Scale</label><span id="lblTurnScale">50%</span></div><input type="range" min="10" max="100" step="5" value="50" id="turnScale" oninput="document.getElementById('lblTurnScale').textContent=this.value+'%'"></div>
      <div class="row"><div class="row-top"><label>Max Drive RPM</label><input type="number" step="5" id="n_maxDriveRpm"></div><input type="range" min="20" max="250" step="5" id="r_maxDriveRpm"></div>
      <div class="row"><div class="row-top"><label>Max Turn PWM</label><input type="number" step="5" id="n_maxTurnPwm"></div><input type="range" min="10" max="180" step="5" id="r_maxTurnPwm"></div>
      <div class="btns"><button class="btn primary" onclick="applyAllConfig()">Apply Limits</button></div>
    </div>
  </div>
</div>

<div id="tab-hw" class="pane card">
  <div class="grid2">
    <div class="section">
      <h3>IMU Orientation &amp; Direction</h3>
      <div class="row">
        <div class="row-top"><label>MPU6050 Pitch Axis</label></div>
        <select id="s_pitchAxis" onchange="applyAllConfig()">
          <option value="0">Flat, wheel axle on X (ay/az, gx)</option>
          <option value="1">Flat, wheel axle on Y (ax/az, gy)</option>
          <option value="2">Upright, wheel axle on X (az/ay, gx)</option>
          <option value="3">Upright, wheel axle on Y (az/ax, gy)</option>
        </select>
      </div>
      <div class="toggle"><label>Invert Pitch Sign</label><input type="checkbox" id="c_invertPitch" onchange="applyAllConfig()"></div>
      <div class="toggle"><label>Invert Left Motor</label><input type="checkbox" id="c_invertLeftMotor" onchange="applyAllConfig()"></div>
      <div class="toggle"><label>Invert Right Motor</label><input type="checkbox" id="c_invertRightMotor" onchange="applyAllConfig()"></div>
      <div class="toggle"><label>Invert Left Encoder</label><input type="checkbox" id="c_invertLeftEncoder" onchange="applyAllConfig()"></div>
      <div class="toggle"><label>Invert Right Encoder</label><input type="checkbox" id="c_invertRightEncoder" onchange="applyAllConfig()"></div>
      <div class="toggle"><label>Auto-Rearm when Upright</label><input type="checkbox" id="c_autoRearm" onchange="applyAllConfig()"></div>
    </div>
    <div class="section">
      <h3>Motors &amp; Encoders</h3>
      <div class="row"><div class="row-top"><label>Left Deadzone PWM</label><input type="number" id="n_leftDeadzone"></div><input type="range" min="0" max="120" step="1" id="r_leftDeadzone"></div>
      <div class="row"><div class="row-top"><label>Right Deadzone PWM</label><input type="number" id="n_rightDeadzone"></div><input type="range" min="0" max="120" step="1" id="r_rightDeadzone"></div>
      <div class="row"><div class="row-top"><label>Max Motor PWM</label><input type="number" id="n_maxPwm"></div><input type="range" min="60" max="255" step="1" id="r_maxPwm"></div>
      <div class="row"><div class="row-top"><label>Encoder CPR (4x)</label><input type="number" step="1" id="n_encoderCpr"></div><input type="range" min="100" max="3000" step="1" id="r_encoderCpr"></div>
      <div class="small">Live Ticks — Left: <b id="tLeft">0</b> &nbsp;|&nbsp; Right: <b id="tRight">0</b> &nbsp;|&nbsp; Vel: <b id="tVel">0.000</b> m/s</div>
      <div class="small">Gyro Offsets (dps): <span id="gOff">0, 0, 0</span></div>
    </div>
  </div>
  <div class="btns">
    <button class="btn warn" onclick="postAction('/api/calibrate','Calibrating gyro — keep robot still!')">Calibrate Gyro</button>
    <button class="btn primary" onclick="postAction('/api/zero','Current angle set as zero')">Set Angle as Zero</button>
    <button class="btn" onclick="postAction('/api/reset-encoders','Encoders reset')">Reset Encoders</button>
    <button class="btn" onclick="motorTest(0,110)">Left +110</button>
    <button class="btn" onclick="motorTest(0,-110)">Left -110</button>
    <button class="btn" onclick="motorTest(1,110)">Right +110</button>
    <button class="btn" onclick="motorTest(1,-110)">Right -110</button>
    <button class="btn primary" onclick="saveFlash()">Save to Flash</button>
  </div>
</div>

<div id="tab-ota" class="pane card">
  <div class="grid2">
    <div class="section">
      <h3>Web Firmware Upload (OTA .bin)</h3>
      <p class="small" style="margin-bottom:8px">Motors automatically lock &amp; stop before flashing. Select <code>.pio/build/nodemcu-32s/firmware.bin</code>.</p>
      <input type="file" id="otaFile" accept=".bin">
      <div class="btns"><button class="btn primary" onclick="uploadOta()">Upload Firmware</button></div>
      <div class="progress"><div class="progress-bar" id="otaBar"></div></div>
      <div class="small" id="otaStatus" style="margin-top:6px">Idle</div>
      <h3 style="margin-top:16px">PlatformIO Wireless Upload</h3>
      <div class="code">pio run -e nodemcu-32s-ota -t upload</div>
      <p class="small" style="margin-top:4px">Targets <code>fall-e.local</code> (or edit <code>upload_port</code> in <code>platformio.ini</code>).</p>
    </div>
    <div class="section">
      <h3>Wi-Fi Station (Optional)</h3>
      <p class="small" style="margin-bottom:8px">Leave SSID blank for standalone AP mode (<code>Fall-E-Bot</code> / <code>12345678</code>). If STA fails after 8 s, it falls back to AP.</p>
      <div class="row"><div class="row-top"><label>Wi-Fi SSID (2.4 GHz)</label></div><input type="text" id="w_ssid" maxlength="32" placeholder="Router SSID"></div>
      <div class="row"><div class="row-top"><label>Password</label></div><input type="password" id="w_pass" maxlength="64" placeholder="Leave unchanged or enter password"></div>
      <div class="btns">
        <button class="btn primary" onclick="saveWifi()">Save Wi-Fi</button>
        <button class="btn danger" onclick="postAction('/api/reboot','Rebooting ESP32...')">Reboot ESP32</button>
      </div>
    </div>
  </div>
</div>

<div id="toast" class="toast"></div>

<script>
const NUM_FIELDS=['angleKp','angleKi','angleKd','angleOffset','maxFallAngle','velKp','velKi','velKd','maxTiltCmd','yawKd','maxDriveRpm','maxTurnPwm','leftDeadzone','rightDeadzone','maxPwm','encoderCpr'];
const BOOL_FIELDS=['velEnabled','invertPitch','invertLeftMotor','invertRightMotor','invertLeftEncoder','invertRightEncoder','autoRearm'];
let currentState='DISARMED', plotPaused=false, driveTimer=null, activeDrive={s:0,t:0};
const MAX_PTS=180;
const hist={p:[],t:[],m:[]};

function toast(msg,err=false){
  const el=document.getElementById('toast');
  el.textContent=msg;el.className='toast show'+(err?' err':'');
  clearTimeout(toast._t);toast._t=setTimeout(()=>el.className='toast',2400);
}

function showTab(id,btn){
  document.querySelectorAll('.pane').forEach(p=>p.classList.remove('active'));
  document.querySelectorAll('.tab').forEach(t=>t.classList.remove('active'));
  document.getElementById('tab-'+id).classList.add('active');
  btn.classList.add('active');
}

function bindPairs(){
  NUM_FIELDS.forEach(k=>{
    const r=document.getElementById('r_'+k), n=document.getElementById('n_'+k);
    if(!r||!n) return;
    r.addEventListener('input',()=>{n.value=r.value});
    r.addEventListener('change',()=>{n.value=r.value;applySingle(k,r.value)});
    n.addEventListener('change',()=>{r.value=n.value;applySingle(k,n.value)});
  });
}

function populateConfig(c){
  NUM_FIELDS.forEach(k=>{
    const r=document.getElementById('r_'+k), n=document.getElementById('n_'+k);
    if(r&&c[k]!==undefined) r.value=c[k];
    if(n&&c[k]!==undefined) n.value=c[k];
  });
  BOOL_FIELDS.forEach(k=>{
    const el=document.getElementById('c_'+k);
    if(el&&c[k]!==undefined) el.checked=!!c[k];
  });
  if(c.pitchAxis!==undefined) document.getElementById('s_pitchAxis').value=String(c.pitchAxis);
  if(c.wifiSsid!==undefined) document.getElementById('w_ssid').value=c.wifiSsid;
  if(c.gyroOffsetX!==undefined) document.getElementById('gOff').textContent=`${c.gyroOffsetX.toFixed(2)}, ${c.gyroOffsetY.toFixed(2)}, ${c.gyroOffsetZ.toFixed(2)}`;
}

async function fetchConfig(){
  try{const r=await fetch('/api/config');populateConfig(await r.json());}catch(e){}
}

async function postForm(url,obj){
  const body=new URLSearchParams();
  Object.entries(obj).forEach(([k,v])=>body.append(k,v));
  const r=await fetch(url,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body});
  return r.json();
}

async function applySingle(k,v){
  try{const d=await postForm('/api/config',{[k]:v});if(d.angleKp!==undefined) populateConfig(d);}catch(e){toast('Update failed',true)}
}

async function applyAllConfig(){
  const obj={pitchAxis:document.getElementById('s_pitchAxis').value};
  NUM_FIELDS.forEach(k=>{const n=document.getElementById('n_'+k);if(n) obj[k]=n.value;});
  BOOL_FIELDS.forEach(k=>{const c=document.getElementById('c_'+k);if(c) obj[k]=c.checked?'1':'0';});
  try{const d=await postForm('/api/config',obj);populateConfig(d);toast('Applied live');}catch(e){toast('Apply failed',true)}
}

async function saveFlash(){
  try{await applyAllConfig();const d=await postForm('/api/save',{});toast(d.ok?'Saved to flash':d.msg,!d.ok);}catch(e){toast('Save failed',true)}
}
async function reloadFlash(){
  try{const r=await fetch('/api/load',{method:'POST'});const d=await r.json();if(d.angleKp!==undefined){populateConfig(d);toast('Reloaded from flash')}else toast(d.msg,true)}catch(e){toast('Reload failed',true)}
}
async function resetDefaults(){
  if(!confirm('Reset PID & motor parameters to defaults? (Keeps gyro calibration & Wi-Fi)')) return;
  try{const d=await postForm('/api/defaults',{keepCal:'1'});populateConfig(d);toast('Reset to defaults');}catch(e){toast('Reset failed',true)}
}

async function toggleArm(){
  const want=(currentState!=='ARMED');
  try{await postForm('/api/arm',{armed:want?'1':'0'});toast(want?'ARMED':'DISARMED');}catch(e){toast('Arm command failed',true)}
}

async function postAction(url,okMsg){
  try{const d=await postForm(url,{});toast(d.ok?okMsg:d.msg,!d.ok);if(url==='/api/calibrate'||url==='/api/zero') setTimeout(fetchConfig,1500);}catch(e){toast('Request failed',true)}
}

async function motorTest(side,pwm){
  try{const d=await postForm('/api/motor-test',{side,pwm});toast(d.ok?`Pulse ${side?'Right':'Left'} ${pwm}`:d.msg,!d.ok);}catch(e){toast('Test failed',true)}
}

async function saveWifi(){
  const ssid=document.getElementById('w_ssid').value.trim();
  const pass=document.getElementById('w_pass').value;
  try{const d=await postForm('/api/wifi',{ssid,pass});toast(d.ok?'Wi-Fi saved — reboot to apply':d.msg,!d.ok);}catch(e){toast('Save Wi-Fi failed',true)}
}

function sendDrive(s,t){
  const sc=Number(document.getElementById('speedScale').value)/100;
  const tc=Number(document.getElementById('turnScale').value)/100;
  postForm('/api/drive',{speed:(s*sc).toFixed(2),turn:(t*tc).toFixed(2)}).catch(()=>{});
}
function startDrive(s,t){
  activeDrive={s,t};
  sendDrive(s,t);
  clearInterval(driveTimer);
  if(s!==0||t!==0) driveTimer=setInterval(()=>sendDrive(activeDrive.s,activeDrive.t),120);
}
function stopDrive(){
  clearInterval(driveTimer);driveTimer=null;activeDrive={s:0,t:0};sendDrive(0,0);
}

document.querySelectorAll('.dpad button').forEach(b=>{
  const s=Number(b.dataset.spd), t=Number(b.dataset.trn);
  b.addEventListener('pointerdown',e=>{e.preventDefault();b.classList.add('held');startDrive(s,t)});
  ['pointerup','pointerleave','pointercancel'].forEach(ev=>b.addEventListener(ev,()=>{b.classList.remove('held');stopDrive()}));
});

const heldKeys=new Set();
function updateKeyDrive(){
  let s=0,t=0;
  if(heldKeys.has('w')||heldKeys.has('arrowup')) s+=1;
  if(heldKeys.has('s')||heldKeys.has('arrowdown')) s-=1;
  if(heldKeys.has('a')||heldKeys.has('arrowleft')) t-=1;
  if(heldKeys.has('d')||heldKeys.has('arrowright')) t+=1;
  if(s||t) startDrive(s,t); else stopDrive();
}
window.addEventListener('keydown',e=>{
  if(e.target.tagName==='INPUT'||e.target.tagName==='SELECT') return;
  if(e.code==='Space'){e.preventDefault();toggleArm();return;}
  const k=e.key.toLowerCase();
  if(['w','a','s','d','arrowup','arrowdown','arrowleft','arrowright'].includes(k)){
    e.preventDefault();
    if(!heldKeys.has(k)){heldKeys.add(k);updateKeyDrive();}
  }
});
window.addEventListener('keyup',e=>{
  const k=e.key.toLowerCase();
  if(heldKeys.delete(k)) updateKeyDrive();
});

function togglePlot(){plotPaused=!plotPaused;document.getElementById('pauseBtn').textContent=plotPaused?'Resume':'Pause'}
function clearPlot(){hist.p=[];hist.t=[];hist.m=[];drawPlot()}

function drawPlot(){
  const cv=document.getElementById('plot'),ctx=cv.getContext('2d');
  const W=cv.width,H=cv.height,mid=H/2;
  ctx.clearRect(0,0,W,H);
  ctx.strokeStyle='#1f2630';ctx.lineWidth=1;
  for(let y=1;y<4;y++){ctx.beginPath();ctx.moveTo(0,H*y/4);ctx.lineTo(W,H*y/4);ctx.stroke();}
  ctx.strokeStyle='#30363d';ctx.beginPath();ctx.moveTo(0,mid);ctx.lineTo(W,mid);ctx.stroke();

  const drawLine=(arr,color,scale)=>{
    if(arr.length<2) return;
    ctx.strokeStyle=color;ctx.lineWidth=2;ctx.beginPath();
    arr.forEach((v,i)=>{
      const x=(i/(MAX_PTS-1))*W;
      const y=mid-Math.max(-1,Math.min(1,v/scale))*(H*0.44);
      if(i===0) ctx.moveTo(x,y); else ctx.lineTo(x,y);
    });
    ctx.stroke();
  };
  drawLine(hist.m,'#d29922',100);
  drawLine(hist.t,'#3fb950',45);
  drawLine(hist.p,'#58a6ff',45);

  ctx.fillStyle='#8b949e';ctx.font='11px monospace';
  ctx.fillText('+45° / +100%',6,13);ctx.fillText('0°',6,mid-4);ctx.fillText('-45° / -100%',6,H-6);
}

async function pollTelemetry(){
  try{
    const r=await fetch('/api/telemetry');
    const t=await r.json();
    currentState=t.state;
    const badge=document.getElementById('stateBadge');
    badge.textContent=t.state;badge.className='badge b-'+t.state;
    const ab=document.getElementById('armBtn');
    if(t.state==='ARMED'){ab.textContent='E-STOP (DISARM)';ab.className='arm-btn arm-on';}
    else{ab.textContent='ARM ROBOT';ab.className='arm-btn arm-off';}

    document.getElementById('netInfo').textContent=`${t.ip} (${t.mode})`;
    document.getElementById('heapInfo').textContent=`${Math.round(t.heap/1024)} KB`;
    document.getElementById('kPitch').innerHTML=t.pitch.toFixed(2)+'&deg;';
    document.getElementById('kTarget').innerHTML=t.target.toFixed(2)+'&deg;';
    document.getElementById('kRpm').textContent=`${t.lRpm.toFixed(0)} / ${t.rRpm.toFixed(0)}`;
    document.getElementById('kPwm').textContent=`${t.lPwm} / ${t.rPwm}`;
    document.getElementById('kHz').textContent=`${t.hz.toFixed(0)} Hz`;
    document.getElementById('tLeft').textContent=t.lTicks;
    document.getElementById('tRight').textContent=t.rTicks;
    document.getElementById('tVel').textContent=t.vel.toFixed(3);

    if(!plotPaused){
      const avgPct=((t.lPwm+t.rPwm)/2/255)*100;
      hist.p.push(t.pitch);hist.t.push(t.target);hist.m.push(avgPct);
      if(hist.p.length>MAX_PTS){hist.p.shift();hist.t.shift();hist.m.shift();}
      drawPlot();
    }
  }catch(e){}
  setTimeout(pollTelemetry,50);
}

function uploadOta(){
  const input=document.getElementById('otaFile');
  if(!input.files.length){toast('Select a .bin file first',true);return;}
  const file=input.files[0];
  const bar=document.getElementById('otaBar'), st=document.getElementById('otaStatus');
  const xhr=new XMLHttpRequest();
  const fd=new FormData();
  fd.append('firmware',file,file.name);
  xhr.open('POST','/api/ota',true);
  xhr.upload.onprogress=e=>{
    if(e.lengthComputable){
      const pct=Math.round((e.loaded/e.total)*100);
      bar.style.width=pct+'%';st.textContent=`Uploading... ${pct}%`;
    }
  };
  xhr.onload=()=>{
    if(xhr.status===200){
      bar.style.width='100%';st.textContent='Success! Robot is rebooting...';
      toast('OTA complete — rebooting');
      setTimeout(()=>location.reload(),6000);
    }else{
      st.textContent='Error: '+xhr.responseText;toast('OTA failed',true);
    }
  };
  xhr.onerror=()=>{st.textContent='Network error during upload';toast('OTA failed',true);};
  st.textContent='Starting upload (motors locked)...';
  xhr.send(fd);
}

bindPairs();
fetchConfig();
pollTelemetry();
</script>
</body>
</html>
)rawliteral";
