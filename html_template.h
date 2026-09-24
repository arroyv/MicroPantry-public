// ---------- HTML (simple UI, UTF-8) ----------
// Extracted from web_server.h for readability
static const char HTML[] PROGMEM = R"UIX(
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no">
<title>MicroPantry</title>
<style>
  :root{--bg:#f4f4f5;--card:#fff;--text:#18181b;--sub:#71717a;--ok:#22c55e;--warn:#eab308;--err:#ef4444;--border:#e4e4e7;}
  body{font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Helvetica,Arial,sans-serif;background:var(--bg);color:var(--text);margin:0;padding:12px;line-height:1.5}
  .wrap{max-width:600px;margin:0 auto;display:grid;gap:16px}

  /* HEADER */
  .head{display:flex;justify-content:space-between;align-items:center;padding:0 4px;margin-bottom:4px}
  .brand{font-weight:700;font-size:1.1rem;letter-spacing:-0.5px}

  /* STATUS PILLS */
  .status-bar{display:flex;gap:6px;font-size:0.75rem;font-weight:700}
  .pill{padding:4px 8px;border-radius:6px;background:#e4e4e7;color:#a1a1aa}
  .pill.on{background:var(--ok);color:#fff}
  .pill.busy{background:var(--warn);color:#fff}
  .pill.batt{background:#3f3f46;color:#fff}

  /* TIMESTAMP BAR */
  .ts-bar{display:flex;justify-content:space-between;align-items:center;font-size:0.7rem;color:var(--sub);padding:0 4px;margin-bottom:4px}
  .conn-lost{background:var(--err);color:#fff;padding:6px 12px;border-radius:8px;font-weight:700;font-size:0.8rem;text-align:center;display:none;animation:pulse 1.5s infinite}

  /* CARDS */
  .card{background:var(--card);border:1px solid var(--border);border-radius:16px;padding:20px;box-shadow:0 1px 3px rgba(0,0,0,0.05)}
  .c-head{display:flex;justify-content:space-between;margin-bottom:8px;align-items:baseline}
  .lbl{font-size:0.75rem;font-weight:700;color:var(--sub);text-transform:uppercase;letter-spacing:0.5px}
  .val{font-size:2.2rem;font-weight:700;letter-spacing:-1px}
  .sub-val{font-size:0.9rem;color:var(--sub);margin-top:4px}

  /* ALERTS */
  .alert-box{background:var(--err);color:#fff;padding:12px;border-radius:12px;font-weight:600;text-align:center;display:none;animation:pulse 2s infinite}
  @keyframes pulse{0%{opacity:1}50%{opacity:0.8}100%{opacity:1}}

  /* GRID DATA */
  .g3{display:grid;grid-template-columns:repeat(3,1fr);gap:12px;margin-top:12px}
  .g2{display:grid;grid-template-columns:repeat(2,1fr);gap:12px;margin-top:12px}
  .g-item{text-align:center;background:#fafafa;padding:8px;border-radius:8px;border:1px solid #f0f0f0}
  .g-lbl{font-size:0.65rem;font-weight:700;color:var(--sub);margin-bottom:2px}
  .g-val{font-weight:600;font-size:1.1rem}

  /* CONTROLS */
  details{background:#fff;border:1px solid var(--border);border-radius:12px;overflow:hidden;margin-top:8px}
  summary{padding:16px;font-weight:600;cursor:pointer;list-style:none;display:flex;justify-content:space-between;align-items:center}
  summary::-webkit-details-marker{display:none}
  summary::after{content:'+';font-size:1.2rem;color:var(--sub)}
  details[open] summary::after{content:'-'}
  .tools{padding:16px;border-top:1px solid var(--border);display:grid;gap:12px}

  .btn{border:none;background:var(--card);border:1px solid var(--border);padding:14px;border-radius:10px;font-weight:600;color:var(--text);cursor:pointer;width:100%;font-size:0.95rem}
  .btn:active{transform:scale(0.98);background:#f4f4f5}
  .btn.primary{background:var(--text);color:#fff;border-color:var(--text)}
  .btn.done{background:var(--ok);color:#fff;border-color:var(--ok);font-size:1.1rem;padding:16px;box-shadow:0 4px 12px rgba(34,197,94,0.2)}
  .btn.bad{color:var(--err);border-color:var(--err);background:#fff}
  .btn.warn{background:#fffbeb;color:#b45309;border-color:#fcd34d}
  .btn.finish{background:#f0fdf4;color:#166534;border-color:#bbf7d0;font-size:0.9rem;padding:12px}

  input,select{width:100%;padding:10px;border:1px solid var(--border);border-radius:8px;font-size:1rem;margin-bottom:8px;box-sizing:border-box}
  label{font-size:0.85rem;font-weight:600;color:var(--sub);display:block;margin-bottom:4px}
  input[type="checkbox"]{accent-color:var(--ok)}

  .pin{font-weight:400;font-size:0.7rem;color:#999}
  .row-opt { display: flex; justify-content: space-between; align-items: center; margin-bottom: 8px; }
  .row-opt label { margin-bottom: 0; }
  .row-opt input { width: 100px; text-align:right; margin-bottom: 0; }

  .test-row{display:flex;justify-content:space-between;align-items:center;padding:10px 0;border-bottom:1px solid var(--border)}
  .test-row:last-child{border-bottom:none}
  .test-name{font-weight:600;font-size:0.9rem}
  .test-result{font-size:0.85rem;font-weight:700;min-width:60px;text-align:right}
  .test-result.pass{color:var(--ok)}
  .test-result.fail{color:var(--err)}
  .test-result.running{color:var(--sub)}

  .cal-row{background:#fafafa;border:1px solid #f0f0f0;border-radius:10px;padding:12px;margin-bottom:8px}
  .cal-row .cal-head{display:flex;justify-content:space-between;align-items:center}
  .cal-row .cal-name{font-weight:700;font-size:0.85rem}
  .cal-row .cal-live{font-family:monospace;font-size:0.8rem;color:var(--sub)}
  .cal-row .cal-actions{display:flex;gap:6px}
  .cal-row .cal-actions .btn{width:auto;padding:8px 14px;font-size:0.8rem}
  .cal-row .cal-expand{display:none;margin-top:10px;padding-top:10px;border-top:1px solid var(--border)}
  .cal-row.open .cal-expand{display:block}
  .cal-row .cal-status{font-size:0.75rem;font-weight:600;margin-top:6px;min-height:1.2em}

  .mute{font-size:0.75rem;color:var(--sub);text-align:center;margin-top:16px}

  #advOverlay{display:none;position:fixed;top:0;left:0;width:100%;height:100%;background:#fcfcfc;z-index:99;overflow-y:auto;padding:20px;box-sizing:border-box}
  .adv-head{max-width:600px;margin:0 auto 20px;display:flex;justify-content:space-between;align-items:center}
  .adv-wrap{max-width:600px;margin:0 auto}
</style>
</head>
<body>

<div class="wrap">
  <div class="head">
    <div class="brand" id="brandName">MicroPantry</div>
    <div class="status-bar">
      <div id="pWifi" class="pill">WiFi</div>
      <div id="pBatt" class="pill batt">Batt: --%</div>
    </div>
  </div>

  <div class="ts-bar">
    <span id="tsDevice">--</span>
    <span id="tsAge">Updated just now</span>
  </div>

  <div id="connLost" class="conn-lost">Connection Lost</div>

  <div id="doorAlert" class="alert-box">DOOR OPEN</div>
  <div id="sdAlert" class="alert-box">SD CARD FAILURE — DATA NOT BEING LOGGED</div>

  <div class="card" id="card-ds18">
    <div class="c-head"><span class="lbl">Product Temp (Probe)</span></div>
    <div class="val"><span id="vFood">--</span><span style="font-size:1.2rem;color:var(--sub)">&deg;F</span></div>
  </div>

  <div class="card" id="card-scales">
    <div class="c-head"><span class="lbl">Total Content</span></div>
    <div class="val"><span id="vWeight">--</span><span style="font-size:1.2rem;color:var(--sub)" id="uWeight">lb</span></div>
    <div class="sub-val" id="rawScales" style="font-family:monospace;font-size:0.7rem;color:var(--sub)">Wait...</div>

    <details id="calTools" style="border:none;margin-top:12px;background:transparent">
      <summary style="padding:10px 0;font-size:0.85rem">Calibration Tools</summary>
      <div class="tools" style="padding:12px 0 0 0;border-top:1px solid var(--border)">
        <div id="calScaleRows"></div>
        <button id="btnTareAll" class="btn warn" onclick="tareAll()">Zero ALL Scales</button>
      </div>
    </details>
  </div>

  <div class="card" id="card-doors" style="display:none">
    <div class="c-head"><span class="lbl">Door Status</span></div>
    <div class="g2">
      <div class="g-item" id="gdoor1">
        <div class="g-lbl">DOOR 1</div>
        <div class="g-val" id="vDoor1">--</div>
      </div>
      <div class="g-item" id="gdoor2">
        <div class="g-lbl">DOOR 2</div>
        <div class="g-val" id="vDoor2">--</div>
      </div>
    </div>
  </div>

  <div style="display:grid;gap:8px;margin-top:8px">
    <button class="btn" onclick="openAdv()">Settings & Maintenance</button>
    <button class="btn finish" onclick="finishOp()">Finish & Resume Monitoring</button>
  </div>

  <div class="mute" id="foot">--</div>
</div>

<div id="advOverlay">
  <div class="adv-head">
    <h2>Settings</h2>
    <button class="btn" style="width:auto;padding:8px 16px" onclick="closeAdv()">Close</button>
  </div>
  <div class="adv-wrap">
  <form id="cfg" onsubmit="return submitConfig(event)">

    <details>
      <summary>Wi-Fi & Identity</summary><div class="tools">
      <button type="button" class="btn" onclick="useDeviceTime()" style="margin-bottom:12px">Sync Time from Phone</button>
        <div class="row-opt"><label>Internet Connection</label><label><input type="checkbox" name="net_en" style="width:auto"> Enable</label></div>
        <div><label>Device Name</label><input name="device_name"></div>
        <div><label>Wi-Fi SSID</label><input name="wifi_ssid"></div>
        <div><label>Wi-Fi Password</label><input name="wifi_pass" type="password" placeholder="(Unchanged)"></div>
      </div>
    </details>


    <details><summary>Sensors & Peripherals</summary><div class="tools">
      <div class="row-opt"><label>Food Probe (DS18) <span class="pin">(Pin 13)</span></label><label><input type="checkbox" name="ds18_enabled" style="width:auto"> Enable</label></div>

      <hr style="border:0;border-top:1px solid var(--border); width:100%; margin:8px 0;">
      <div class="row-opt"><label>Scale 1 <span class="pin">(DOUT:5 SCK:6)</span></label><label><input type="checkbox" name="s1_en" style="width:auto"> Enable</label></div>
      <div class="row-opt"><label>Scale 2 <span class="pin">(DOUT:18 SCK:17)</span></label><label><input type="checkbox" name="s2_en" style="width:auto"> Enable</label></div>
      <div class="row-opt"><label>Scale 3 <span class="pin">(DOUT:16 SCK:15)</span></label><label><input type="checkbox" name="s3_en" style="width:auto"> Enable</label></div>
      <div class="row-opt"><label>Scale 4 <span class="pin">(DOUT:14 SCK:8)</span></label><label><input type="checkbox" name="s4_en" style="width:auto"> Enable</label></div>
      <div class="row-opt"><label>Scale Units</label><input name="scale_units"></div>

      <hr style="border:0;border-top:1px solid var(--border); width:100%; margin:8px 0;">
      <div class="row-opt"><label>Door 1 <span class="pin">(Pin 11)</span></label><label><input type="checkbox" name="d1_en" style="width:auto"> Enable</label></div>
      <div class="row-opt"><label>Door 2 <span class="pin">(Pin 12)</span></label><label><input type="checkbox" name="d2_en" style="width:auto"> Enable</label></div>
    </div></details>

    <details><summary>System</summary><div class="tools">
      <div class="row-opt">
        <label>Sleep Duration (Sec)</label>
        <input name="sleep_sec" type="number" step="1" placeholder="e.g. 5">
      </div>
      <div class="row-opt">
        <label>Log Interval (sec)</label><input name="log_interval_sec" type="number">
      </div>
      <div class="row-opt"><label>Serial (USB) Output</label><label><input type="checkbox" id="serial_en" name="serial_en" style="width:auto"> Enable</label></div>
      <div class="row-opt"><label>Plugged-In Mode <span class="pin">(continuous EMA, no sleep)</span></label><label><input type="checkbox" name="plugged_in_mode" style="width:auto"> Enable</label></div>
    </div></details>

    <details><summary>Cloud (Azure IoT)</summary><div class="tools">
       <div class="row-opt"><label>Azure IoT</label><label><input type="checkbox" name="azure_en" style="width:auto"> Enable</label></div>
       <div><label>Connection String</label>
       <input name="azure_cs" type="password" placeholder="HostName=...;DeviceId=..."></div>
    </div></details>

    <details><summary>Data & Logs</summary><div class="tools">
       <button type="button" class="btn" id="btnLog" onclick="toggleLog()">Toggle Logging</button>
       <button type="button" class="btn" onclick="toggleLogs()">View/Download Logs</button>
       <div id="logsBox" style="display:none;margin-top:8px;max-height:150px;overflow-y:auto;border:1px solid var(--border);padding:8px"></div>
    </div></details>

    <details><summary>Hardware Tests</summary><div class="tools">
      <button type="button" class="btn" onclick="runAllTests()" id="btnRunAll">Run All Tests</button>
      <div id="testResults">
        <div class="test-row"><span class="test-name">SD Card</span><span class="test-result" id="tSD">--</span></div>
        <div class="test-row"><span class="test-name">RTC Clock</span><span class="test-result" id="tRTC">--</span></div>
        <div class="test-row"><span class="test-name">Wi-Fi</span><span class="test-result" id="tWifi">--</span></div>
        <div class="test-row"><span class="test-name">Door Sensors</span><span class="test-result" id="tDoor">--</span></div>
        <div class="test-row"><span class="test-name">Scale 1</span><span class="test-result" id="tScale0">--</span></div>
        <div class="test-row"><span class="test-name">Scale 2</span><span class="test-result" id="tScale1">--</span></div>
        <div class="test-row"><span class="test-name">Scale 3</span><span class="test-result" id="tScale2">--</span></div>
        <div class="test-row"><span class="test-name">Scale 4</span><span class="test-result" id="tScale3">--</span></div>
        <div class="test-row"><span class="test-name">Config Sync</span><span class="test-result" id="tConfig">--</span></div>
      </div>
      <div id="testDetail" style="display:none;margin-top:8px;font-size:0.8rem;color:var(--sub);background:#fafafa;padding:10px;border-radius:8px;white-space:pre-wrap"></div>
    </div></details>

    <div style="margin-top:20px;padding-bottom:40px">
      <button class="btn primary">Save All Settings</button>
      <button type="button" class="btn bad" onclick="if(confirm('Factory Reset?')) { fetch('/factory_reset',{method:'POST'}); alert('Resetting...'); }" style="margin-top:12px">Factory Reset</button>
    </div>
  </form>
  </div>
</div>

<script>
const $ = (id) => document.getElementById(id);
let _cfg = null;
let lastOkMs = Date.now();
let scaleDropdownBuilt = false;
async function tareAll() {
  let btn = $('btnTareAll');
  if(btn) {
      btn.innerText = "Zeroing All... (5s)";
      btn.disabled = true;
  }
  try {
    let r = await fetch('/tare',{method:'POST'});
    let t = await r.text();
    console.log(t);
    setTimeout(() => { if(btn){btn.innerText="Zero ALL Scales";btn.disabled=false;} }, 5000);
  } catch(e) {
    alert("Network Error: " + e);
    if(btn) { btn.innerText = "Zero ALL Scales"; btn.disabled = false; }
  }
}

function buildCalRows(scaleStatus) {
  let box = $('calScaleRows');
  if (!box || box.children.length > 0) return;
  scaleStatus.forEach((en, i) => {
    if (!en) return;
    let row = document.createElement('div');
    row.className = 'cal-row';
    row.id = 'calRow' + i;
    row.innerHTML =
      '<div class="cal-head">' +
        '<div><span class="cal-name">Scale ' + (i+1) + '</span> <span class="cal-live" id="calLive'+i+'">--</span></div>' +
        '<div class="cal-actions">' +
          '<button class="btn" onclick="doTare('+i+',this)">Zero</button>' +
          '<button class="btn primary" onclick="toggleCalExpand('+i+')">Calibrate</button>' +
        '</div>' +
      '</div>' +
      '<div class="cal-status" id="calStat'+i+'"></div>' +
      '<div class="cal-expand" id="calExp'+i+'">' +
        '<label>Known Weight (lbs):</label>' +
        '<input type="number" id="calWt'+i+'" placeholder="e.g. 5.0" style="margin-bottom:8px">' +
        '<button class="btn primary" onclick="doCal('+i+')">Apply Calibration</button>' +
      '</div>';
    box.appendChild(row);
  });
}

function toggleCalExpand(idx) {
  let row = $('calRow' + idx);
  if (row) row.classList.toggle('open');
}

async function doTare(idx, btn) {
  let stat = $('calStat' + idx);
  let orig = btn.innerText;
  btn.innerText = 'Zeroing...';
  btn.disabled = true;
  if (stat) { stat.innerText = 'Zeroing...'; stat.style.color = 'var(--sub)'; }
  try {
    await fetch('/tare?idx=' + idx, {method:'POST'});
    setTimeout(() => {
      if (stat) { stat.innerText = 'Zeroed'; stat.style.color = 'var(--ok)'; }
      btn.innerText = orig;
      btn.disabled = false;
      setTimeout(() => { if(stat) stat.innerText = ''; }, 3000);
    }, 5000);
  } catch(e) {
    if (stat) { stat.innerText = 'Error'; stat.style.color = 'var(--err)'; }
    btn.innerText = orig;
    btn.disabled = false;
  }
}

async function tick(){
  try {
    let r = await fetch('/status');
    let j = await r.json();
    lastOkMs = Date.now();
    $('connLost').style.display = 'none';

    $('brandName').innerText = j.device_name || 'MicroPantry';

    // Timestamp bar
    $('tsDevice').innerText = j.now || '--';
    $('tsAge').innerText = 'Updated just now';

    let pw = $('pWifi');
    if(j.wifi.connected) { pw.className='pill on'; pw.innerText='WiFi: ON'; }
    else if(j.wifi.ap_mode) { pw.className='pill busy'; pw.innerText='AP Mode'; }
    else { pw.className='pill'; pw.innerText='WiFi: OFF'; }

    if (j.batt_type > 0) {
      let bp = j.batt_pct != null ? j.batt_pct : 0;
      if (bp > 100) bp = 100;
      $('pBatt').innerText = 'Batt: ' + bp.toFixed(0) + '%';
      if(bp < 20) $('pBatt').style.background = '#ef4444';
      else if(bp > 50) $('pBatt').style.background = '#22c55e';
      else $('pBatt').style.background = '#eab308';
    } else {
      $('pBatt').innerText = 'USB Power';
      $('pBatt').style.background = '#3f3f46';
    }

    let doorOpen = false;
    if(j.doors && j.d_en) j.doors.forEach((d,i) => { if(d && j.d_en[i]) doorOpen=true; });
    $('doorAlert').style.display = doorOpen ? 'block' : 'none';

    let sdDead = (j.sd_ok === false) || (j.health && j.health.sd);
    $('sdAlert').style.display = sdDead ? 'block' : 'none';

    // Door status card
    if (j.d_en) {
      let anyDoorOn = j.d_en.some(d => d);
      $('card-doors').style.display = anyDoorOn ? 'block' : 'none';
      let d1 = $('gdoor1'), d2 = $('gdoor2');
      if (j.d_en[0]) {
        d1.style.display = '';
        let open1 = j.doors && j.doors[0];
        $('vDoor1').innerText = open1 ? 'OPEN' : 'Closed';
        $('vDoor1').style.color = open1 ? 'var(--err)' : 'var(--ok)';
      } else { d1.style.display = 'none'; }
      if (j.d_en[1]) {
        d2.style.display = '';
        let open2 = j.doors && j.doors[1];
        $('vDoor2').innerText = open2 ? 'OPEN' : 'Closed';
        $('vDoor2').style.color = open2 ? 'var(--err)' : 'var(--ok)';
      } else { d2.style.display = 'none'; }
    }

    let tVal = j.ds18 || (j.ds18_debug ? j.ds18_debug.lastGoodC : null);
    if(j.ds18_en){
        $('card-ds18').style.display = 'block';
        if(tVal != null) {
            let tf = (tVal*1.8+32);
            $('vFood').innerText = tf.toFixed(1);
            if(tf > 45) $('vFood').style.color = 'var(--err)';
            else $('vFood').style.color = 'var(--text)';
        } else { $('vFood').innerText = '--'; }
    } else { $('card-ds18').style.display = 'none'; }

    // Scales
    if(j.scales){
        let tot = 0;
        let txt = "";
        j.scales.forEach((s,i) => {
           let isCut = j.health && j.health.cut && j.health.cut[i];
           if (isCut) { txt += `S${i+1}:ERR `; }
           else if(s != null) { tot += Number(s); txt += `S${i+1}:${Number(s).toFixed(1)} `; }
           else { txt += `S${i+1}:OFF `; }
        });
        if(txt.includes("ERR")) $('rawScales').style.color = 'var(--err)';
        else $('rawScales').style.color = 'var(--sub)';
        $('vWeight').innerText = tot.toFixed(1);
        $('uWeight').innerText = j.units || 'lb';
        $('rawScales').innerText = txt;

        // Build per-scale calibration rows (once) and update live readings
        if (j.scale_status && !scaleDropdownBuilt) {
          buildCalRows(j.scale_status);
          scaleDropdownBuilt = true;
        }
        j.scales.forEach((s, i) => {
          let el = $('calLive' + i);
          if (el) el.innerText = (s != null) ? Number(s).toFixed(1) + ' ' + (j.units||'lb') : '--';
        });
    }

    // Conditional visibility: scales card (calibration tools are inside)
    let anyScaleOn = j.scale_status && j.scale_status.some(s => s);
    $('card-scales').style.display = anyScaleOn ? 'block' : 'none';

    let btn = $('btnLog');
    if(btn) {
      btn.innerText = j.logging_enabled ? "Stop Logging" : "Start Logging";
      btn.className = j.logging_enabled ? "btn primary" : "btn";
    }

    // Footer with logging status
    let logIcon = j.logging_enabled ? 'REC' : 'LOG OFF';
    $('foot').innerText = `${j.mode} \u2022 ${logIcon}`;

  } catch(e) {
    console.log('tick error:', e);
    let ageSec = Math.round((Date.now() - lastOkMs) / 1000);
    $('tsAge').innerText = ageSec + 's ago';
    if (ageSec > 6) {
      $('connLost').style.display = 'block';
    }
  }
}

async function finishOp(){
  if(!confirm("Finish monitoring?\n\nThis will stop the AP/Wi-Fi to save battery and resume background logging.")) return;
  await fetch('/stop_ap', {method:'POST'});
  document.body.innerHTML = "<div style='text-align:center;padding:50px'><h2>Monitoring Resumed</h2><p>Wi-Fi AP is stopping.<br>Device is entering Low Power mode.</p></div>";
}

async function useDeviceTime(){
  var epoch = Math.floor(Date.now()/1000);
  var dt = new Date(epoch * 1000);
  var body = new URLSearchParams({ epoch:String(epoch) });
  await fetch('/set_time', { method:'POST', headers:{'Content-Type':'application/x-www-form-urlencoded'}, body });
  alert('Synced to: ' + dt.toLocaleString() + '\n(epoch: ' + epoch + ')');
}

async function doCal(idx){
  let w = $('calWt' + idx).value;
  if(!w || Number(w) <= 0) { alert('Enter a valid known weight first'); return; }
  let stat = $('calStat' + idx);
  if (stat) { stat.innerText = 'Calibrating...'; stat.style.color = 'var(--sub)'; }
  try {
    let body = new URLSearchParams({ idx: idx, known: w });
    let r = await fetch('/calibrate', { method:'POST', headers:{'Content-Type':'application/x-www-form-urlencoded'}, body });
    let t = await r.text();
    if (r.ok) {
      if (stat) { stat.innerText = t; stat.style.color = 'var(--ok)'; }
      $('calRow' + idx).classList.remove('open');
    } else {
      if (stat) { stat.innerText = t; stat.style.color = 'var(--err)'; }
    }
  } catch(e) {
    if (stat) { stat.innerText = 'Network error'; stat.style.color = 'var(--err)'; }
  }
}

async function toggleLog(){ await fetch('/toggle_logging', {method:'POST'}); tick(); }
async function toggleLogs(){
    let b = $('logsBox');
    if(b.style.display=='none'){
        let r=await fetch('/logs'); let j=await r.json();
        let files = (j.files||[]).sort().reverse();
        b.innerHTML = files.map(f=>`<div><a href="/download?f=${f}">${f}</a></div>`).join('') || 'No logs.';
        b.style.display='block';
    } else b.style.display='none';
}

async function openAdv(){
    $('advOverlay').style.display='block';
    if(!_cfg) {
        try {
            let r = await fetch('/config');
            _cfg = await r.json();
        } catch(e) {
            $('advOverlay').style.display='none';
            return;
        }
        let f = $('cfg');

        for(let k in _cfg){
            let el = f.querySelector(`[name="${k}"]`);
            if(!el) continue;
            if(el.type=='checkbox') el.checked = !!_cfg[k];
            else el.value = _cfg[k];
        }

        if(_cfg.sleep_sec) f.sleep_sec.value = _cfg.sleep_sec;
    }
}
function closeAdv(){ $('advOverlay').style.display='none'; }

async function submitConfig(e) {
  e.preventDefault();
  if (!confirm('Save and Reboot?')) return false;
  let form = $('cfg');
  let body = new URLSearchParams(new FormData(form));
  try {
    let r = await fetch('/config', { method:'POST', headers:{'Content-Type':'application/x-www-form-urlencoded'}, body });
    if (r.ok) {
      let html = await r.text();
      document.body.innerHTML = "<div style='text-align:center;padding:50px'><h2>Saved! Rebooting...</h2><p>Redirecting in 5s...</p></div>";
      setTimeout(() => { window.location = '/'; }, 5000);
    } else {
      alert('Save failed: ' + r.status);
    }
  } catch(err) { alert('Network error: ' + err); }
  return false;
}

async function runTest(endpoint, elId) {
  let el = $(elId);
  el.innerText = '...';
  el.className = 'test-result running';
  try {
    let r = await fetch(endpoint);
    let j = await r.json();
    if (j.pass) {
      el.innerText = '\u2713 Pass';
      el.className = 'test-result pass';
    } else {
      el.innerText = '\u2717 Fail';
      el.className = 'test-result fail';
    }
    return j;
  } catch(e) {
    el.innerText = '\u2717 Error';
    el.className = 'test-result fail';
    return {pass:false, detail:'Network error'};
  }
}

async function runAllTests() {
  let btn = $('btnRunAll');
  btn.innerText = 'Running...';
  btn.disabled = true;
  let detail = $('testDetail');
  detail.style.display = 'none';
  detail.innerText = '';
  let log = [];

  let sd = await runTest('/test/sd', 'tSD');
  if (sd.detail) log.push('SD: ' + sd.detail);

  let rtc = await runTest('/test/rtc', 'tRTC');
  if (rtc.detail) log.push('RTC: ' + rtc.detail);

  let wifi = await runTest('/test/wifi', 'tWifi');
  if (wifi.detail) log.push('WiFi: ' + wifi.detail);

  let door = await runTest('/test/door', 'tDoor');
  if (door.detail) log.push('Door: ' + door.detail);

  for (let i = 0; i < 4; i++) {
    let s = await runTest('/test/scale?idx=' + i, 'tScale' + i);
    if (s.detail) log.push('Scale ' + (i+1) + ': ' + s.detail);
  }

  let cfg = await runTest('/test/config', 'tConfig');
  if (cfg.detail) log.push('Config: ' + cfg.detail);

  if (log.length) {
    detail.innerText = log.join('\n');
    detail.style.display = 'block';
  }
  btn.innerText = 'Run All Tests';
  btn.disabled = false;
}

window.addEventListener('DOMContentLoaded', ()=>{ tick(); setInterval(tick, 2000); });
</script>
</body>
</html>
)UIX";
