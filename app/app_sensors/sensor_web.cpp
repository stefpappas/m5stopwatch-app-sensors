/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "sensor_web.h"

#include <dns_server.h>
#include <esp_err.h>
#include <esp_event.h>
#include <esp_heap_caps.h>
#include <esp_http_server.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/event_groups.h>
#include <freertos/stream_buffer.h>
#include <freertos/task.h>
#include <lwip/ip_addr.h>
#include <nvs_flash.h>

#include <hal/hal.h>
#include <mooncake_log.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

namespace sensor_web {
namespace {

constexpr const char* kTag     = "Sensor-Web";
constexpr const char* kApSsid  = "M5LIVE";
constexpr const char* kApUrl   = "http://192.168.4.1";
constexpr const char* kJsonTyp = "application/json";

constexpr const char* kHtml = R"SENSHTML(<!doctype html>
<html><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Watch Sensors</title>
<style>
body{margin:0;background:#05070c;color:#e6edf5;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif}
header{padding:16px 16px 4px}
h1{font-size:20px;margin:0}
#st{color:#7c8ea3;font-size:12px;padding:2px 16px 8px}
#grid{padding:2px 12px 16px;display:grid;gap:10px}
.card{background:#0d1524;border:1px solid #1a2940;border-radius:14px;padding:10px 12px}
.head{display:flex;align-items:center;justify-content:space-between}
.name{font-weight:600;font-size:15px}
.val{font-family:ui-monospace,Menlo,Consolas,monospace;font-size:13px;color:#9fd8ff;margin-top:4px;white-space:pre-wrap}
canvas{width:100%;height:54px;display:block;margin-top:6px;background:#081018;border-radius:8px}
.switch{position:relative;width:44px;height:26px;flex:none}
.switch input{opacity:0;width:0;height:0}
.slider{position:absolute;inset:0;background:#1a2940;border-radius:13px;cursor:pointer;border:1px solid #1a2940}
.slider:before{content:"";position:absolute;width:18px;height:18px;left:3px;top:3px;background:#7c8ea3;border-radius:50%;transition:.15s}
input:checked + .slider{background:#123044;border-color:#38bdf8}
input:checked + .slider:before{transform:translateX(18px);background:#38bdf8}
.btn{margin-top:8px;padding:9px 16px;border-radius:11px;border:1px solid #2a3b4c;background:#11263a;color:#e6edf5;font:inherit;font-size:14px;cursor:pointer}
.btn.on{border-color:#46c08a;background:#173f34;color:#d9fbe9}
.btnrow{display:flex;gap:8px;flex-wrap:wrap}
.foot{color:#7c8ea3;font-size:12px;padding:0 16px 28px}
</style></head>
<body>
<header><h1>Watch Sensors</h1></header>
<div id="st">connecting...</div>
<div id="grid"></div>
<div class="foot">Live data from the M5Stack StopWatch. Flip a switch to start or stop a sensor. Wi-Fi turns off when you leave the app on the watch.</div>
<script>
var SENS=[
 {k:'accel',bit:1,name:'Accelerometer',graph:1},
 {k:'gyro',bit:2,name:'Gyroscope',graph:1},
 {k:'mic',bit:4,name:'Microphone',graph:2},
 {k:'bat',bit:8,name:'Battery',graph:0},
 {k:'touch',bit:16,name:'Touch',graph:0},
 {k:'btn',bit:32,name:'Buttons',graph:0},
 {k:'time',bit:64,name:'Uptime',graph:0}
];
var mask=127, busy=false, MAXP=90;
var hist={accel:[],gyro:[]};
var V={}, C={};
function build(){
  var g=document.getElementById('grid');
  SENS.forEach(function(s){
    var d=document.createElement('div'); d.className='card';
    var h='<div class="head"><span class="name">'+s.name+'</span><label class="switch"><input type="checkbox" data-bit="'+s.bit+'"><span class="slider"></span></label></div>';
    h+='<div class="val" id="v_'+s.k+'">off</div>';
    if (s.k==='mic') h+='<div class="btnrow"><button class="btn" id="listenBtn">Listen to mic</button><button class="btn" id="recBtn">Record</button></div><div class="val" id="recInfo"></div><audio id="recAudio" controls style="display:none;width:100%;margin-top:8px"></audio><a id="recDl" class="btn" style="display:none;margin-top:8px;text-decoration:none" download>Download WAV</a>';
    if (s.graph) h+='<canvas id="c_'+s.k+'"></canvas>';
    d.innerHTML=h; g.appendChild(d);
    if (s.k==='mic') {
      var lb=d.querySelector('#listenBtn'); if(lb) lb.addEventListener('click', toggleListen);
      var rb=d.querySelector('#recBtn'); if(rb) rb.addEventListener('click', toggleRecord);
    }
    V[s.k]=d.querySelector('.val');
    C[s.k]=d.querySelector('canvas');
    d.querySelector('input').addEventListener('change',function(ev){
      if (ev.target.checked) mask|=s.bit; else mask&=~s.bit;
      hist.accel=[]; hist.gyro=[];
      fetch('/set?m='+mask).catch(function(){});
    });
  });
}
function sync(){ document.querySelectorAll('#grid input').forEach(function(el){ el.checked=(mask & Number(el.dataset.bit))!==0; }); }
function draw(k,series,min,max,cols){
  var cv=C[k]; if(!cv) return;
  var w=cv.clientWidth,h=cv.clientHeight;
  if(cv.width!==w||cv.height!==h){ cv.width=w; cv.height=h; }
  var ctx=cv.getContext('2d'); ctx.clearRect(0,0,w,h);
  var arr=hist[k]; if(arr.length<2) return;
  for(var s=0;s<series;s++){
    ctx.beginPath(); ctx.lineWidth=1.6; ctx.strokeStyle=cols[s];
    for(var i=0;i<arr.length;i++){
      var x=i*w/(MAXP-1), y=h-((arr[i][s]-min)/(max-min))*(h-8)-4;
      if(y<0)y=0; if(y>h)y=h;
      if(i===0)ctx.moveTo(x,y); else ctx.lineTo(x,y);
    }
    ctx.stroke();
  }
}
function clr(k){ var cv=C[k]; if(!cv) return; var c=cv.getContext('2d'); c.clearRect(0,0,cv.width,cv.height); }
function update(d){
  if(d.accel){
    var a=[d.accel[0]/1000,d.accel[1]/1000,d.accel[2]/1000];
    hist.accel.push(a); if(hist.accel.length>MAXP) hist.accel.shift();
    V.accel.textContent='x '+a[0].toFixed(3)+'  y '+a[1].toFixed(3)+'  z '+a[2].toFixed(3)+'  g';
    draw('accel',3,-2,2,['#fb7185','#46c08a','#38bdf8']);
  } else { V.accel.textContent='off'; hist.accel=[]; clr('accel'); }
  if(d.gyro){
    var g=[d.gyro[0]/1000,d.gyro[1]/1000,d.gyro[2]/1000];
    hist.gyro.push(g); if(hist.gyro.length>MAXP) hist.gyro.shift();
    V.gyro.textContent='x '+g[0].toFixed(1)+'  y '+g[1].toFixed(1)+'  z '+g[2].toFixed(1)+'  dps';
    draw('gyro',3,-250,250,['#fb7185','#46c08a','#38bdf8']);
  } else { V.gyro.textContent='off'; hist.gyro=[]; clr('gyro'); }
  if(d.mic){
    V.mic.textContent='level '+(d.mic.db/10).toFixed(1)+' dBFS   peak '+(d.mic.peak/10).toFixed(0)+'%';
    var cv=C.mic; if(cv){
      var w=cv.clientWidth,h=cv.clientHeight;
      if(cv.width!==w||cv.height!==h){ cv.width=w; cv.height=h; }
      var ctx=cv.getContext('2d'); ctx.clearRect(0,0,w,h);
      ctx.beginPath(); ctx.lineWidth=1.6; ctx.strokeStyle='#38bdf8'; ctx.lineJoin='round';
      var arr=d.mic.wave, n=arr.length;
      for(var i=0;i<n;i++){
        var x=i*w/(n-1), y=h/2-(arr[i]/1000)*(h/2-3);
        if(i===0)ctx.moveTo(x,y); else ctx.lineTo(x,y);
      }
      ctx.stroke();
    }
  } else { V.mic.textContent='off'; clr('mic'); }
  V.bat.textContent = d.bat ? (d.bat.pct+' %'+(d.bat.chg?'  charging':'')) : 'off';
  V.touch.textContent = d.touch ? (d.touch.down?('x '+d.touch.x+'  y '+d.touch.y):'not touching') : 'off';
  V.btn.textContent = d.btn ? ('A '+(d.btn.a?'down':'up')+'   B '+(d.btn.b?'down':'up')) : 'off';
  V.time.textContent = (typeof d.t==='number') ? ((d.t/1000).toFixed(1)+' s') : 'off';
}
var ac=null, listenAbort=null, listening=false;
var recOn=false, recChunks=[], recBytes=0, recTimer=null, recT0=0;
var streamActive=false, nextTime=0, pre=0;
function setListenBtn(on){
  var b=document.getElementById('listenBtn');
  if(!b) return;
  b.textContent = on ? 'Stop listening' : 'Listen to mic';
  if(on) b.classList.add('on'); else b.classList.remove('on');
}
function setRecUi(){
  var b=document.getElementById('recBtn');
  if(!b) return;
  b.textContent=recOn?'Stop recording':'Record';
  if(recOn) b.classList.add('on'); else b.classList.remove('on');
}
function finishRecord(){
  var rate=22050, dataBytes=recBytes;
  var info=document.getElementById('recInfo');
  if(dataBytes<2000){ if(info) info.textContent='nothing recorded'; recChunks=[]; recBytes=0; return; }
  var buf=new ArrayBuffer(44+dataBytes), dv=new DataView(buf);
  function wr(o,s){ for(var i=0;i<s.length;i++) dv.setUint8(o+i,s.charCodeAt(i)); }
  wr(0,'RIFF'); dv.setUint32(4,36+dataBytes,true); wr(8,'WAVEfmt ');
  dv.setUint32(16,16,true); dv.setUint16(20,1,true); dv.setUint16(22,1,true);
  dv.setUint32(24,rate,true); dv.setUint32(28,rate*2,true);
  dv.setUint16(32,2,true); dv.setUint16(34,16,true);
  wr(36,'data'); dv.setUint32(40,dataBytes,true);
  var off=44;
  recChunks.forEach(function(ch){ new Uint8Array(buf,off,ch.length).set(ch); off+=ch.length; });
  var blob=new Blob([buf],{type:'audio/wav'});
  var url=URL.createObjectURL(blob);
  var a=document.getElementById('recAudio'); a.src=url; a.style.display='block';
  var d=document.getElementById('recDl');
  d.href=url; d.style.display='inline-block';
  d.download='watch_mic_'+new Date().toISOString().replace(/[-:]/g,'').slice(0,15)+'.wav';
  if(info) info.textContent='saved '+(dataBytes/2/rate).toFixed(1)+' s wav';
  recChunks=[]; recBytes=0;
}
function stopStreamIfIdle(){
  if(listening||recOn||!streamActive) return;
  streamActive=false;
  if(listenAbort){ try{listenAbort.abort();}catch(e){} listenAbort=null; }
}
function resetStreamState(){
  streamActive=false;
  if(listening){ listening=false; setListenBtn(false); }
  if(ac){ try{ac.close();}catch(e){} ac=null; }
  if(recOn){ recOn=false; if(recTimer){clearInterval(recTimer); recTimer=null;} setRecUi(); finishRecord(); }
}
async function runStream(){
  listenAbort=new AbortController();
  var sr=22050;
  try{
    var resp=await fetch('http://192.168.4.1:81/audio',{cache:'no-store',signal:listenAbort.signal});
    if(!resp.ok||!resp.body) throw new Error('no stream');
    var reader=resp.body.getReader(), pending=new Uint8Array(0);
    while(streamActive){
      var r=await reader.read();
      if(r.done) break;
      var ch=r.value;
      var all=new Uint8Array(pending.length+ch.length);
      all.set(pending); all.set(ch,pending.length);
      var nS=Math.floor(all.length/2);
      pending=all.slice(nS*2);
      if(nS===0) continue;
      if(recOn){ recChunks.push(all.slice(0,nS*2)); recBytes+=nS*2; }
      if(listening && ac){
        var dv=new DataView(all.buffer,all.byteOffset,nS*2);
        var f32=new Float32Array(nS);
        for(var i=0;i<nS;i++) f32[i]=dv.getInt16(i*2,true)/32768;
        var ab=ac.createBuffer(1,nS,sr);
        ab.copyToChannel(f32,0);
        var src=ac.createBufferSource(); src.buffer=ab; src.connect(ac.destination);
        var t=ac.currentTime;
        if(pre===0){ nextTime=t+0.12; pre=1; }
        if(nextTime<t+0.02) nextTime=t+0.12;
        src.start(nextTime);
        nextTime+=nS/sr;
      }
    }
  }catch(e){}
  if(streamActive){ resetStreamState(); }
}
function ensureStream(){ if(streamActive) return; streamActive=true; pre=0; nextTime=0; runStream(); }
async function toggleListen(){
  if(listening){
    listening=false;
    if(ac){ try{ac.close();}catch(e){} ac=null; }
    setListenBtn(false); stopStreamIfIdle(); return;
  }
  try{
    ac=new (window.AudioContext||window.webkitAudioContext)();
    if(ac.state==='suspended') await ac.resume();
  }catch(e){ ac=null; return; }
  listening=true; setListenBtn(true); ensureStream();
}
async function toggleRecord(){
  if(recOn){
    recOn=false;
    if(recTimer){ clearInterval(recTimer); recTimer=null; }
    setRecUi(); finishRecord(); stopStreamIfIdle(); return;
  }
  recChunks=[]; recBytes=0; recT0=Date.now();
  var info=document.getElementById('recInfo'); if(info) info.textContent='recording 0.0 s';
  if(recTimer) clearInterval(recTimer);
  recTimer=setInterval(function(){
    var info=document.getElementById('recInfo');
    if(info) info.textContent='recording '+((Date.now()-recT0)/1000).toFixed(1)+' s';
    if(recBytes>=22050*2*60 && recOn){
      recOn=false; clearInterval(recTimer); recTimer=null; setRecUi(); finishRecord(); stopStreamIfIdle();
    }
  },200);
  recOn=true; setRecUi(); ensureStream();
}
async function poll(){
  if(busy) return; busy=true;
  try{
    var ctl=new AbortController(); var tid=setTimeout(function(){ctl.abort();},900);
    var r=await fetch('/data',{cache:'no-store',signal:ctl.signal});
    clearTimeout(tid);
    var d=await r.json();
    if(typeof d.mask==='number'&&d.mask!==mask){ mask=d.mask; sync(); }
    update(d);
    document.getElementById('st').textContent='live - '+new Date().toLocaleTimeString();
  }catch(e){ document.getElementById('st').textContent='waiting for watch...'; }
  busy=false;
}
build(); sync(); poll();
setInterval(poll,150);
</script>
</body></html>
)SENSHTML";

std::atomic<bool> g_stop{false};
TaskHandle_t volatile g_task = nullptr;
EventGroupHandle_t g_done_ev = nullptr;

httpd_handle_t g_server       = nullptr;
httpd_handle_t g_audio_server = nullptr;
std::unique_ptr<DnsServer> g_dns;
esp_netif_t* g_ap_netif = nullptr;

// Live audio stream (port 81): capture task -> stream buffer -> chunked HTTP response.
StreamBufferHandle_t g_audio_sb = nullptr;
std::atomic<bool> g_audio_in_use{false};

bool ensure_wifi_stack_ready()
{
    static bool initialized = false;
    if (initialized) return true;

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    if (ret != ESP_OK) return false;

    ret = esp_netif_init();
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) return false;

    ret = esp_event_loop_create_default();
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) return false;

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    cfg.nvs_enable         = false;
    ret                    = esp_wifi_init(&cfg);
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) return false;

    initialized = true;
    return true;
}

esp_err_t handle_index(httpd_req_t* req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_send(req, kHtml, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

esp_err_t handle_set(httpd_req_t* req)
{
    char query[48] = {};
    uint32_t m     = data().mask.load();
    if (httpd_req_get_url_query_len(req) > 0 &&
        httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK) {
        char v[16] = {};
        if (httpd_query_key_value(query, "m", v, sizeof(v)) == ESP_OK) {
            m = static_cast<uint32_t>(std::strtoul(v, nullptr, 10)) & kSenAll;
        }
    }
    data().mask.store(m);
    char out[48];
    std::snprintf(out, sizeof(out), "{\"ok\":true,\"mask\":%u}", static_cast<unsigned>(m));
    httpd_resp_set_type(req, kJsonTyp);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_send(req, out, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

esp_err_t handle_data(httpd_req_t* req)
{
    auto& d          = data();
    const uint32_t m = d.mask.load();
    char j[1024];
    size_t n = 0;
    const auto ap = [&](const char* fmt, auto... args) {
        if (n >= sizeof(j)) return;
        const int w = std::snprintf(j + n, sizeof(j) - n, fmt, args...);
        if (w > 0) n = std::min(sizeof(j) - 1, n + size_t(w));
    };

    ap("{\"mask\":%u,\"seq\":%u,\"t\":%u,\"asr\":%d,\"heap\":%u,\"iheap\":%u,\"minh\":%u",
       static_cast<unsigned>(m), static_cast<unsigned>(d.seq.load()),
       static_cast<unsigned>(d.uptime_ms.load()), kAudioRate,
       static_cast<unsigned>(esp_get_free_heap_size()),
       static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
       static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
    if (m & kSenAccel) {
        ap(",\"accel\":[%ld,%ld,%ld]", static_cast<long>(d.ax.load()),
           static_cast<long>(d.ay.load()), static_cast<long>(d.az.load()));
    }
    if (m & kSenGyro) {
        ap(",\"gyro\":[%ld,%ld,%ld]", static_cast<long>(d.gx.load()),
           static_cast<long>(d.gy.load()), static_cast<long>(d.gz.load()));
    }
    if (m & kSenMic) {
        ap(",\"mic\":{\"db\":%ld,\"peak\":%ld,\"wave\":[", static_cast<long>(d.mic_db.load()),
           static_cast<long>(d.mic_peak.load()));
        for (int i = 0; i < kMicWavePoints; ++i) {
            ap(i > 0 ? ",%ld" : "%ld", static_cast<long>(d.mic_wave[i].load()));
        }
        ap("]}");
    }
    if (m & kSenBat) {
        ap(",\"bat\":{\"pct\":%ld,\"chg\":%ld}", static_cast<long>(d.bat_pct.load()),
           static_cast<long>(d.bat_chg.load()));
    }
    if (m & kSenTouch) {
        ap(",\"touch\":{\"x\":%ld,\"y\":%ld,\"down\":%ld}", static_cast<long>(d.touch_x.load()),
           static_cast<long>(d.touch_y.load()), static_cast<long>(d.touch_down.load()));
    }
    if (m & kSenBtn) {
        ap(",\"btn\":{\"a\":%ld,\"b\":%ld}", static_cast<long>(d.btn_a.load()),
           static_cast<long>(d.btn_b.load()));
    }
    ap("}");

    httpd_resp_set_type(req, kJsonTyp);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_send(req, j, n);
    return ESP_OK;
}

esp_err_t handle_captive(httpd_req_t* req)
{
    // Windows connectivity probes: answer "online" so a PC does not open a captive browser window.
    if (std::strcmp(req->uri, "/connecttest.txt") == 0 ||
        std::strcmp(req->uri, "/ncsi.txt") == 0 ||
        std::strcmp(req->uri, "/redirect") == 0) {
        httpd_resp_set_type(req, "text/plain");
        httpd_resp_send(req, "Microsoft Connect Test", HTTPD_RESP_USE_STRLEN);
        return ESP_OK;
    }
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", kApUrl);
    httpd_resp_set_hdr(req, "Connection", "close");
    httpd_resp_send(req, nullptr, 0);
    return ESP_OK;
}

esp_err_t handle_audio(httpd_req_t* req)
{
    mclog::tagInfo(kTag, "audio request");
    if (g_audio_in_use.exchange(true)) {
        httpd_resp_set_status(req, "503 Service Unavailable");
        httpd_resp_send(req, "audio already in use", HTTPD_RESP_USE_STRLEN);
        return ESP_FAIL;
    }
    mclog::tagInfo(kTag, "audio stream start, heap {} iheap {}",
                   esp_get_free_heap_size(),
                   heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    if (g_audio_sb != nullptr) xStreamBufferReset(g_audio_sb);
    httpd_resp_set_type(req, "application/octet-stream");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

    uint8_t buf[2048];
    static const uint8_t kSilence[512] = {};
    uint32_t chunks   = 0;
    int idle_polls    = 0;
    while (!g_stop.load()) {
        const size_t n = (g_audio_sb != nullptr)
                             ? xStreamBufferReceive(g_audio_sb, buf, sizeof(buf),
                                                    pdMS_TO_TICKS(100))
                             : 0;
        const uint8_t* out = buf;
        size_t out_len     = n;
        if (n == 0) {
            // Short hiccup: keep waiting (no silence injected mid-stream -> no audible gaps).
            // Really idle: send a little silence so a closed client is detected.
            if (++idle_polls < 8) continue;
            idle_polls = 0;
            out        = kSilence;
            out_len    = sizeof(kSilence);
        } else {
            idle_polls = 0;
        }
        if (httpd_resp_send_chunk(req, reinterpret_cast<const char*>(out), out_len) != ESP_OK) {
            mclog::tagWarn(kTag, "audio send failed after {} chunks", chunks);
            break;
        }
        ++chunks;
    }
    httpd_resp_send_chunk(req, nullptr, 0);
    g_audio_in_use.store(false);
    mclog::tagInfo(kTag, "audio stream end, {} chunks, heap {} iheap {}", chunks,
                   esp_get_free_heap_size(),
                   heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    return ESP_OK;
}

bool start_audio_server()
{
    httpd_config_t config     = HTTPD_DEFAULT_CONFIG();
    config.server_port        = 81;
    config.ctrl_port          = 32769;
    config.max_uri_handlers   = 4;
    config.max_open_sockets   = 2;
    config.stack_size         = 7168;
    config.lru_purge_enable   = true;
    config.recv_wait_timeout  = 3;
    config.send_wait_timeout  = 5;
    if (httpd_start(&g_audio_server, &config) != ESP_OK) {
        g_audio_server = nullptr;
        return false;
    }
    httpd_uri_t audio = {.uri = "/audio", .method = HTTP_GET, .handler = handle_audio,
                         .user_ctx = nullptr};
    if (httpd_register_uri_handler(g_audio_server, &audio) != ESP_OK) {
        mclog::tagError(kTag, "register /audio failed");
        return false;
    }
    mclog::tagInfo(kTag, "audio server on port 81, heap {} iheap {}",
                   esp_get_free_heap_size(),
                   heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    return true;
}

bool start_web_server()
{
    httpd_config_t config           = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers         = 10;
    config.max_open_sockets         = 4;
    config.stack_size               = 5120;
    config.lru_purge_enable         = true;
    config.keep_alive_enable        = true;
    config.keep_alive_idle          = 6;
    config.keep_alive_interval      = 1;
    config.keep_alive_count         = 3;
    config.recv_wait_timeout        = 3;
    config.send_wait_timeout        = 3;
    config.uri_match_fn             = httpd_uri_match_wildcard;

    if (httpd_start(&g_server, &config) != ESP_OK) {
        g_server = nullptr;
        return false;
    }

    const httpd_uri_t routes[] = {
        {.uri = "/", .method = HTTP_GET, .handler = handle_index, .user_ctx = nullptr},
        {.uri = "/data", .method = HTTP_GET, .handler = handle_data, .user_ctx = nullptr},
        {.uri = "/set", .method = HTTP_GET, .handler = handle_set, .user_ctx = nullptr},
        {.uri = "/*", .method = HTTP_GET, .handler = handle_captive, .user_ctx = nullptr},
    };
    for (const auto& r : routes) {
        if (httpd_register_uri_handler(g_server, &r) != ESP_OK) {
            mclog::tagError(kTag, "register route {} failed", r.uri);
            return false;
        }
    }
    return true;
}

bool ap_start()
{
    if (!ensure_wifi_stack_ready()) return false;

    if (g_ap_netif == nullptr) g_ap_netif = esp_netif_create_default_wifi_ap();
    if (g_ap_netif == nullptr) return false;

    esp_netif_ip_info_t ip_info;
    IP4_ADDR(&ip_info.ip, 192, 168, 4, 1);
    IP4_ADDR(&ip_info.gw, 192, 168, 4, 1);
    IP4_ADDR(&ip_info.netmask, 255, 255, 255, 0);
    esp_netif_dhcps_stop(g_ap_netif);
    esp_netif_set_ip_info(g_ap_netif, &ip_info);
    esp_netif_dhcps_start(g_ap_netif);

    g_dns = std::make_unique<DnsServer>();
    g_dns->Start(ip_info.gw);

    wifi_config_t wifi_config = {};
    std::strncpy(reinterpret_cast<char*>(wifi_config.ap.ssid), kApSsid,
                 sizeof(wifi_config.ap.ssid) - 1);
    wifi_config.ap.ssid_len         = uint8_t(std::strlen(kApSsid));
    wifi_config.ap.channel          = 1;
    wifi_config.ap.max_connection   = 4;
    wifi_config.ap.authmode         = WIFI_AUTH_OPEN;
    wifi_config.ap.pmf_cfg.required = false;

    esp_err_t ret = esp_wifi_stop();
    if (ret != ESP_OK && ret != ESP_ERR_WIFI_NOT_STARTED && ret != ESP_ERR_WIFI_MODE) {
        ESP_LOGW(kTag, "wifi stop before ap failed: %s", esp_err_to_name(ret));
    }
    if (esp_wifi_set_mode(WIFI_MODE_AP) != ESP_OK ||
        esp_wifi_set_config(WIFI_IF_AP, &wifi_config) != ESP_OK ||
        esp_wifi_set_ps(WIFI_PS_NONE) != ESP_OK || esp_wifi_start() != ESP_OK) {
        mclog::tagError(kTag, "failed to start AP");
        return false;
    }
    if (!start_web_server()) {
        mclog::tagError(kTag, "web server failed");
        return false;
    }
    if (!start_audio_server()) {
        mclog::tagError(kTag, "audio server failed");
    }
    mclog::tagInfo(kTag, "AP {} up at {}, heap {} iheap {}", kApSsid, kApUrl,
                   esp_get_free_heap_size(),
                   heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    return true;
}

void ap_stop()
{
    if (g_audio_server != nullptr) {
        httpd_stop(g_audio_server);
        g_audio_server = nullptr;
    }
    if (g_server != nullptr) {
        httpd_stop(g_server);
        g_server = nullptr;
    }
    if (g_dns) {
        g_dns->Stop();
        g_dns.reset();
    }
    const esp_err_t ret = esp_wifi_stop();
    if (ret != ESP_OK && ret != ESP_ERR_WIFI_NOT_STARTED && ret != ESP_ERR_WIFI_MODE) {
        ESP_LOGW(kTag, "wifi stop failed: %s", esp_err_to_name(ret));
    }
    if (g_ap_netif != nullptr) {
        esp_netif_destroy_default_wifi(g_ap_netif);
        g_ap_netif = nullptr;
    }
    mclog::tagInfo(kTag, "AP stopped");
}

void ap_task(void*)
{
    if (ap_start()) {
        while (!g_stop.load()) {
            vTaskDelay(pdMS_TO_TICKS(100));
        }
        ap_stop();
    }
    GetHAL().endExclusiveAp();
    g_task = nullptr;
    if (g_done_ev != nullptr) {
        xEventGroupSetBits(g_done_ev, BIT0);
    }
    vTaskDelete(nullptr);
}

}  // namespace

LiveData& data()
{
    static LiveData instance;
    return instance;
}

bool start()
{
    if (g_task != nullptr) return true;

    if (g_done_ev == nullptr) {
        g_done_ev = xEventGroupCreate();
        if (g_done_ev == nullptr) return false;
    }
    g_stop.store(false);
    data().mask.store(kSenAll);

    GetHAL().beginExclusiveAp();

    TaskHandle_t handle = nullptr;
    if (xTaskCreate(&ap_task, "sensor_web_ap", 8192, nullptr, 2, &handle) != pdPASS) {
        g_task = nullptr;
        GetHAL().endExclusiveAp();
        mclog::tagError(kTag, "task create failed");
        return false;
    }
    g_task = handle;

    if (g_audio_sb == nullptr) {
        g_audio_sb = xStreamBufferCreate(12288, 512);
    }
    return true;
}

void stop()
{
    if (g_task == nullptr) return;
    g_stop.store(true);
    if (g_done_ev != nullptr) {
        xEventGroupWaitBits(g_done_ev, BIT0, pdTRUE, pdTRUE, pdMS_TO_TICKS(2500));
    }
}

bool running()
{
    return g_task != nullptr;
}

bool audio_active()
{
    return g_audio_in_use.load();
}

void push_audio(const int16_t* samples, size_t count)
{
    if (samples == nullptr || count == 0 || g_audio_sb == nullptr) return;
    if (!g_audio_in_use.load()) return;
    xStreamBufferSend(g_audio_sb, samples, count * sizeof(int16_t), pdMS_TO_TICKS(15));
}

}  // namespace sensor_web
