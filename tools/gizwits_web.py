# -*- coding: utf-8 -*-
"""
机智云 手机/电脑 网页控制台
------------------------------------------------------------------
电脑上运行本脚本后，手机和电脑用浏览器打开打印出来的地址即可：
  - 实时显示 温度 / 湿度 / PM2.5 / 烟雾
  - 开关 RGB灯 / 风扇 / 加湿器
  - 显示当前模式(自动/手动)
  - 第二页: 历史曲线(近1/6/24小时) + 报警记录(本地存档)

用法（在项目根目录执行）：
  python tools/gizwits_web.py
然后浏览器访问   http://127.0.0.1:8000   (电脑)
               http://<电脑局域网IP>:8000  (手机，需同一WiFi)
"""

import json
import os
import socket
import ssl
import subprocess
import sys
import threading
import time
import urllib.parse
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

import websocket  # pip install websocket-client

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gizwits_control import (login, auth_headers, http, TOKEN_FILE, MAC,  # noqa: E402
                             APP_ID, load_uid)

PORT = 8000
WS_FALLBACK = ("stage.gizwits.com", 8880)

# ---------------- 实时数据缓存（WebSocket 推送） ----------------
_lock = threading.Lock()
_st = {"attrs": {}, "online": None, "updated_at": 0, "ws_ok": False, "msg": "", "did": ""}
# 刚下发的控制: 设备上报到云端有 2~4 秒延迟, 这段时间先用本地值顶住,
# 避免网页按钮被云端旧快照"弹回去"(看起来像自己跳回自动)
_pending = {}   # key -> (value, expire_ts)

# ---------------- 历史数据与报警（只存在电脑本地，不改固件/云端协议） ----------------
DATA_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "data")
HIST_FILE = os.path.join(DATA_DIR, "history.jsonl")
ALARM_FILE = os.path.join(DATA_DIR, "alarms.jsonl")
KEEP_DAYS = 7               # 历史数据保留天数
SAMPLE_STEP = 10            # 每 10 秒检查一次是否有新数据
IDLE_SAVE = 300             # 数值长时间不变时，最多 5 分钟也补记一条

# 报警线固定：温度/PM2.5/烟雾与设备默认阈值一致，湿度用较宽的舒适区间
ALARM_DEFAULTS = {"tempHigh": 28, "pm25High": 75, "smogeHigh": 80,
                  "humiHigh": 80, "humiLow": 30}
_settings = dict(ALARM_DEFAULTS)
ALARM_REPEAT = 180          # 同一类型报警最短间隔(秒)


def _alarm_rules():
    s = _settings
    return (
        {"key": "temp",  "high": s["tempHigh"],  "name": "温度过高",   "unit": "℃"},
        {"key": "pm25",  "high": s["pm25High"],  "name": "PM2.5 超标", "unit": "μg/m³"},
        {"key": "smoge", "high": s["smogeHigh"], "name": "烟雾超标",   "unit": ""},
        {"key": "humi",  "high": s["humiHigh"],  "name": "湿度过高",   "unit": "%"},
        {"key": "humi",  "low": s["humiLow"],    "name": "湿度过低",   "unit": "%"},
    )


# ---------------- 微信报警推送（二选一，填了才会推送） ----------------
# 方式一(推荐): 企业微信群机器人。群设置 → 群机器人 → 添加 → 复制 Webhook
#   形如 https://qyapi.weixin.qq.com/cgi-bin/webhook/send?key=xxxxxxxx
WECOM_WEBHOOK = ""
# 方式二: Server酱(推送到个人微信服务号)。https://sct.ftqq.com 登录后复制 SendKey
#   形如 SCTxxxxxxxxxxxxxxxx
SERVERCHAN_KEY = ""

_hist = []                  # [{"t":时间戳, "temp":.., "humi":.., "pm25":.., "smoge":..}]
_alarms = []                # [{"t":.., "name":.., "value":.., "unit":..}]
_alarm_state = {}           # 报警名 -> 当前是否处于报警中
_rec_lock = threading.Lock()  # 采样串行化: WS推送/HTTP兜底/定时线程都会来记一笔
_last_vals = None           # 上一条已记录的数据, 用于判断"有变化就立即记"
_last_ts = 0                # 上一条记录的时刻

PAGE = r"""<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1">
<title>面粉厂环境监测</title>
<style>
  *{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
  body{margin:0;font-family:-apple-system,BlinkMacSystemFont,"PingFang SC","Microsoft YaHei",sans-serif;
       background:#0b1220;color:#e8eefc;min-height:100vh;padding:18px 16px 40px}
  .wrap{max-width:520px;margin:0 auto}
  header{display:flex;align-items:center;justify-content:space-between;margin-bottom:16px}
  h1{font-size:19px;margin:0;font-weight:600;letter-spacing:.5px}
  .dot{display:inline-flex;align-items:center;gap:6px;font-size:12px;color:#8fa3c4}
  .dot i{width:8px;height:8px;border-radius:50%;background:#22c55e;box-shadow:0 0 8px #22c55e}
  .dot.off i{background:#ef4444;box-shadow:0 0 8px #ef4444}
  .grid{display:grid;grid-template-columns:1fr 1fr;gap:12px;margin-bottom:18px}
  .card{background:linear-gradient(160deg,#16233c,#101a2e);border:1px solid #1f2f4d;
        border-radius:16px;padding:14px 16px}
  .card .k{font-size:12px;color:#8fa3c4;margin-bottom:6px}
  .card .v{font-size:28px;font-weight:600;line-height:1.1}
  .card .u{font-size:12px;color:#8fa3c4;margin-left:3px;font-weight:400}
  .pm .v.bad{color:#f87171}
  .panel{background:linear-gradient(160deg,#16233c,#101a2e);border:1px solid #1f2f4d;
         border-radius:16px;overflow:hidden}
  .row{display:flex;align-items:center;justify-content:space-between;
       padding:16px;border-bottom:1px solid #1b2942}
  .row:last-child{border-bottom:none}
  .row .name{display:flex;align-items:center;gap:10px;font-size:15px}
  .row .name em{font-style:normal;font-size:18px}
  .row .sub{font-size:11px;color:#7f92b3;margin-top:3px}
  .sw{position:relative;width:52px;height:30px;flex:0 0 auto}
  .sw input{display:none}
  .sw span{position:absolute;inset:0;border-radius:99px;background:#26344f;transition:.2s;cursor:pointer}
  .sw span:after{content:"";position:absolute;width:24px;height:24px;border-radius:50%;
                 background:#fff;top:3px;left:3px;transition:.2s}
  .sw input:checked+span{background:#2563eb}
  .sw input:checked+span:after{transform:translateX(22px)}
  .sw.busy span{opacity:.5}
  .foot{margin-top:16px;font-size:12px;color:#6d7f9e;text-align:center;line-height:1.7}
  .toast{position:fixed;left:50%;bottom:30px;transform:translateX(-50%);
         background:#1e293b;border:1px solid #334155;color:#e2e8f0;padding:10px 18px;
         border-radius:10px;font-size:13px;opacity:0;transition:.25s;pointer-events:none}
  .toast.show{opacity:1}
  .banner{display:none;background:#3a1d22;border:1px solid #7f1d1d;color:#fca5a5;
          border-radius:12px;padding:11px 14px;font-size:13px;line-height:1.6;margin-bottom:14px}
  .banner.show{display:block}
  .banner b{color:#fecaca}
  .banner.warn{background:#3a2d12;border-color:#a16207;color:#fcd34d;padding:8px 12px;font-size:12px}
  .banner.warn b{color:#fde68a}
  .dim{opacity:.45;filter:grayscale(.5)}
  .mbtn{padding:6px 16px;border-radius:99px;border:1px solid #26344f;background:#182338;
        color:#8fa4c4;font-size:13px;cursor:pointer;transition:.2s}
  .mbtn.on{background:#2563eb;border-color:#2563eb;color:#fff}
  .page{display:none}
  .page.on{display:block}
  .navbar{display:flex;gap:10px;margin-top:18px}
  .navbtn{flex:1;padding:11px 0;border-radius:12px;border:1px solid #26344f;
          background:#152036;color:#9fb2cf;font-size:13px;cursor:pointer;transition:.2s}
  .navbtn.on{background:#1d4ed8;border-color:#1d4ed8;color:#fff}
  .chips{display:flex;gap:8px;flex-wrap:wrap;margin:0 0 12px}
  .chip{padding:5px 13px;border-radius:99px;border:1px solid #26344f;background:#152036;
        color:#8fa4c4;font-size:12px;cursor:pointer;transition:.2s}
  .chip.on{background:#2563eb;border-color:#2563eb;color:#fff}
  .subtitle{font-size:14px;color:#c7d5ee;font-weight:600;margin:2px 0 10px}
  .chartbox{background:linear-gradient(160deg,#16233c,#101a2e);border:1px solid #1f2f4d;
            border-radius:16px;padding:12px 12px 8px}
  canvas{width:100%;height:210px;display:block}
  .stats{display:flex;justify-content:space-between;gap:8px;margin-top:10px;
         font-size:11px;color:#8fa3c4}
  .stats b{display:block;font-size:15px;color:#e8eefc;margin-top:2px;font-weight:600}
  .alist{background:linear-gradient(160deg,#16233c,#101a2e);border:1px solid #1f2f4d;
         border-radius:16px;overflow:hidden;max-height:320px;overflow-y:auto}
  .aitem{display:flex;align-items:center;gap:10px;padding:11px 14px;
         border-bottom:1px solid #1b2942;font-size:13px}
  .aitem:last-child{border-bottom:none}
  .aitem .at{color:#7f92b3;font-size:11px;flex:0 0 auto}
  .aitem .an{flex:1;color:#e8eefc}
  .aitem .av{color:#fca5a5;font-weight:600;flex:0 0 auto}
  .empty{padding:22px;text-align:center;color:#6d7f9e;font-size:13px}
  .hint{font-size:11px;color:#6d7f9e;line-height:1.7;margin-top:12px}
  .today{display:grid;grid-template-columns:1fr 1fr;gap:10px}
  .today div{background:linear-gradient(160deg,#16233c,#101a2e);border:1px solid #1f2f4d;
             border-radius:12px;padding:10px 12px}
  .today span{display:block;font-size:11px;color:#8fa3c4;margin-bottom:4px}
  .today b{font-size:17px;font-weight:600}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <h1>面粉厂环境监测</h1>
    <div class="dot" id="dot"><i></i><span id="online">连接中</span></div>
  </header>

  <div class="banner" id="banner"></div>

  <section class="page on" id="page1">
  <div class="grid" id="grid">
    <div class="card"><div class="k">温度</div><div class="v"><span id="temp">--</span><span class="u">℃</span></div></div>
    <div class="card"><div class="k">湿度</div><div class="v"><span id="humi">--</span><span class="u">%</span></div></div>
    <div class="card"><div class="k">PM2.5</div><div class="v"><span id="pm25">--</span><span class="u">μg/m³</span></div></div>
    <div class="card"><div class="k">烟雾浓度</div><div class="v"><span id="smoge">--</span></div></div>
  </div>

  <div class="panel" id="panel">
    <div class="row">
      <div class="name"><em>💡</em><div>RGB 灯</div></div>
      <label class="sw" id="sw-Led"><input type="checkbox" data-key="Led"><span></span></label>
    </div>
    <div class="row">
      <div class="name"><em>🌀</em><div>风扇</div></div>
      <label class="sw" id="sw-FAN"><input type="checkbox" data-key="FAN"><span></span></label>
    </div>
    <div class="row">
      <div class="name"><em>💧</em><div>加湿器</div></div>
      <label class="sw" id="sw-JSQ"><input type="checkbox" data-key="JSQ"><span></span></label>
    </div>
    <div class="row">
      <div class="name"><em>⚙️</em><div>控制模式<div class="sub">自动：超标自动开风扇/加湿器/照明</div></div></div>
      <div class="modes">
        <button class="mbtn" data-mode="0">自动</button>
        <button class="mbtn" data-mode="1">手动</button>
      </div>
    </div>
  </div>

  <div class="foot">
    每 1.5 秒自动刷新 · 最后更新 <span id="ts">--</span><br>
    数据来源：机智云<br>
    <button class="chip" id="btnAlarm" style="margin-top:10px">开启报警提醒</button>
  </div>
  </section>

  <section class="page" id="page2">
    <div class="subtitle">历史曲线</div>
    <div class="chips" id="rangechips">
      <button class="chip on" data-range="1h">近 1 小时</button>
      <button class="chip" data-range="6h">近 6 小时</button>
      <button class="chip" data-range="24h">近 24 小时</button>
    </div>
    <div class="chips" id="metricchips">
      <button class="chip on" data-metric="temp">温度</button>
      <button class="chip" data-metric="humi">湿度</button>
      <button class="chip" data-metric="pm25">PM2.5</button>
      <button class="chip" data-metric="smoge">烟雾</button>
    </div>
    <div class="chartbox">
      <canvas id="chart"></canvas>
      <div class="stats">
        <div>最小<b id="stMin">--</b></div>
        <div>平均<b id="stAvg">--</b></div>
        <div>最大<b id="stMax">--</b></div>
        <div>数据点<b id="stN">--</b></div>
      </div>
    </div>
    <div class="subtitle" style="margin-top:18px">今日概览</div>
    <div class="today">
      <div><span>今日最高温度</span><b id="tdTemp">--</b></div>
      <div><span>今日最高 PM2.5</span><b id="tdPm">--</b></div>
      <div><span>今日最高烟雾</span><b id="tdSm">--</b></div>
      <div><span>今日报警次数</span><b id="tdAlarm">--</b></div>
    </div>

    <button class="chip" id="btnExport" style="margin-top:12px">导出当前范围 CSV</button>

    <div class="subtitle" style="margin-top:18px">报警记录</div>
    <div class="alist" id="alarmlist"><div class="empty">加载中…</div></div>
    <button class="chip" id="btnNotify" style="margin-top:12px">发送一条测试报警到微信</button>
    <div class="hint">
      数据每 10 秒检查一次：数值有变化就记录，长时间不变每 5 分钟记录一条，最多保留 7 天。<br>
      报警阈值固定（温度/PM2.5/烟雾/湿度），同类型 3 分钟内不重复记录。<br>
      曲线中的灰色竖带表示那段时间设备没有上报数据。
    </div>
  </section>

  <div class="navbar">
    <button class="navbtn on" id="nav1">实时监控</button>
    <button class="navbtn" id="nav2">历史与报警 ›</button>
  </div>
</div>
<div class="toast" id="toast"></div>

<script>
const $ = id => document.getElementById(id);
const KEY_CN = {Led:"RGB灯", FAN:"风扇", JSQ:"加湿器"};
let timer = null, lastTouch = 0, isLive = false, canSend = false;

function toast(msg){
  const t = $("toast"); t.textContent = msg; t.classList.add("show");
  clearTimeout(t._h); t._h = setTimeout(()=>t.classList.remove("show"), 1600);
}

function setVal(id, v){
  const el = $(id);
  if(v === undefined || v === null){ el.textContent = "--"; return; }
  el.textContent = v;
}

function setBanner(html, dimIt, warn){
  const b = $("banner");
  b.classList.toggle("warn", !!warn);
  if(html){ b.innerHTML = html; b.classList.add("show"); }
  else{ b.innerHTML = ""; b.classList.remove("show"); }
  const dim = !!html && dimIt !== false;
  $("grid").classList.toggle("dim", dim);
  $("panel").classList.toggle("dim", dim);
}

async function refresh(){
  if(page !== 1) return;
  try{
    const r = await fetch("/api/state", {cache:"no-store"});
    const d = await r.json();
    if(!d.ok){
      isLive = false;
      $("dot").classList.add("off"); $("online").textContent = "离线";
      setBanner("<b>读取云端数据失败</b><br>" + (d.msg || "请检查网络后刷新页面"));
      return;
    }
    const online = (d.online !== false);
    isLive = online && !d.stale;
    canSend = online;
    if(isLive && d.ws){
      $("dot").classList.remove("off");
      $("online").textContent = "在线";
      setBanner("");
    }else if(isLive){
      /* 数据可用但实时推送通道断开：不影响控制，只提示可能延迟 */
      $("dot").classList.remove("off");
      $("online").textContent = "在线·推送重连中";
      setBanner("<b>实时推送通道在后台重连中</b> · 开关控制正常，数值最多延迟 1~2 分钟。" +
        "把手机上登录的机智云 App 完全退出可恢复实时。", false, true);
    }else if(d.online === false){
      $("dot").classList.add("off");
      $("online").textContent = "设备离线";
      setBanner("<b>设备离线</b><br>" +
        "云端没有收到设备的心跳。请检查：ESP8266 是否连上网络（手机热点 h00 是否开启、有没有网），必要时给整块板断电重启。");
    }else if(d.age === null || d.age === undefined){
      $("dot").classList.add("off");
      $("online").textContent = "同步中";
      setBanner("<b>正在读取设备数据…</b><br>通道已连上，等待设备第一次上报，通常几秒内就有数据。");
    }else{
      $("dot").classList.add("off");
      $("online").textContent = "数据延迟";
      setBanner("<b>数据已 " + d.age + " 秒没有更新</b><br>" +
        "下面显示的是最后一次上报的数据。设备还在线、只是这几秒没有新数据时，可忽略本提示；<br>" +
        "若一直停在这里，请给整块板断电重启。");
    }
    const a = d.attr || {};
    setVal("temp", a.temp);
    setVal("humi", a.humi);
    setVal("pm25", a.pm25);
    setVal("smoge", a.smoge);
    checkLocalAlarms(a, d.thresholds);
    if(Date.now() - lastTouch > 4000){
      ["Led","FAN","JSQ"].forEach(k=>{
        const cb = document.querySelector('input[data-key="'+k+'"]');
        if(cb && !cb.closest(".sw").classList.contains("busy")) cb.checked = !!a[k];
      });
    }
    /* 控制模式: 云端返回形如 "0:自动" / "1:手动", 取首字符判断 */
    let mv = null;
    if(a.control_mode !== undefined && a.control_mode !== null){
      const m = String(a.control_mode).trim().match(/^[01]/);
      if(m) mv = parseInt(m[0], 10);
    }
    document.querySelectorAll("button.mbtn").forEach(b=>{
      b.classList.toggle("on", mv !== null && parseInt(b.dataset.mode, 10) === mv);
    });
    if(d.updated_at){
      $("ts").textContent = new Date(d.updated_at*1000).toLocaleTimeString("zh-CN") +
        "（" + d.age + " 秒前）";
    }else{
      $("ts").textContent = "等待设备上报…";
    }
  }catch(e){
    isLive = false;
    $("dot").classList.add("off"); $("online").textContent = "网络错误";
    setBanner("<b>连不上本机服务</b><br>请确认电脑上的“启动网页控制台”窗口还开着。");
  }
}

async function control(key, value, label){
  const sw = $("sw-" + key);
  if(!canSend){
    toast("云端通道没连上，指令没有发送");
    const cb = document.querySelector('input[data-key="'+key+'"]');
    if(cb) cb.checked = !value;
    return;
  }
  sw.classList.add("busy");
  try{
    const r = await fetch("/api/control", {
      method:"POST",
      headers:{"Content-Type":"application/json"},
      body: JSON.stringify({key:key, value:value})
    });
    const d = await r.json();
    if(d.ok){ toast(d.warn ? d.warn : (label + (value ? " 已打开" : " 已关闭"))); }
    else{ toast("下发失败：" + (d.msg || "未知错误")); }
  }catch(e){ toast("网络错误"); }
  lastTouch = Date.now();
  setTimeout(()=>{ sw.classList.remove("busy"); refresh(); }, 1200);
}

document.querySelectorAll('input[data-key]').forEach(cb=>{
  cb.addEventListener("change", ()=>{
    const k = cb.dataset.key;
    control(k, cb.checked, KEY_CN[k] || k);
  });
});

/* 模式切换: 0=自动 1=手动 */
async function setMode(v){
  if(!canSend){ toast("云端通道没连上，指令没有发送"); return; }
  try{
    const r = await fetch("/api/control", {
      method:"POST",
      headers:{"Content-Type":"application/json"},
      body: JSON.stringify({key:"control_mode", value:v})
    });
    const d = await r.json();
    if(d.ok){ toast(v === 1 ? "已切换到手动模式" : "已切换到自动模式"); }
    else{ toast("切换失败：" + (d.msg || "未知错误")); }
  }catch(e){ toast("网络错误"); }
  lastTouch = Date.now();
  setTimeout(refresh, 1200);
}
document.querySelectorAll("button.mbtn").forEach(b=>{
  b.addEventListener("click", ()=>{
    if(b.classList.contains("on")) return;
    setMode(parseInt(b.dataset.mode, 10));
  });
});

/* ================= 页面切换: 实时监控 / 历史与报警 ================= */
let page = 1;
function showPage(n){
  page = n;
  $("page1").classList.toggle("on", n === 1);
  $("page2").classList.toggle("on", n === 2);
  $("nav1").classList.toggle("on", n === 1);
  $("nav2").classList.toggle("on", n === 2);
  window.scrollTo(0, 0);
  if(n === 2){ loadHistory(); } else { refresh(); }
}
$("nav1").addEventListener("click", ()=>showPage(1));
$("nav2").addEventListener("click", ()=>showPage(2));

/* ================= 历史曲线与报警记录 ================= */
const METRICS = {
  temp : {name:"温度",  unit:"℃",    limit:28, color:"#38bdf8"},
  humi : {name:"湿度",  unit:"%",     limit:80, color:"#34d399"},
  pm25 : {name:"PM2.5", unit:"μg/m³", limit:75, color:"#fbbf24"},
  smoge: {name:"烟雾",  unit:"",      limit:80, color:"#f87171"}
};
let hRange = "1h", hMetric = "temp", hData = [], hBucket = 30;

document.querySelectorAll("#rangechips .chip").forEach(c=>{
  c.addEventListener("click", ()=>{ hRange = c.dataset.range; syncChips(); loadHistory(); });
});
document.querySelectorAll("#metricchips .chip").forEach(c=>{
  c.addEventListener("click", ()=>{ hMetric = c.dataset.metric; syncChips(); drawChart(); });
});
function syncChips(){
  document.querySelectorAll("#rangechips .chip").forEach(
    c=>c.classList.toggle("on", c.dataset.range === hRange));
  document.querySelectorAll("#metricchips .chip").forEach(
    c=>c.classList.toggle("on", c.dataset.metric === hMetric));
}

function fmtNum(v){
  return Math.abs(v) >= 100 ? String(Math.round(v)) : v.toFixed(1);
}
function clock(ts){
  const d = new Date(ts * 1000), p = n => String(n).padStart(2, "0");
  return p(d.getHours()) + ":" + p(d.getMinutes());
}

async function loadHistory(){
  try{
    const r = await fetch("/api/history?range=" + hRange, {cache:"no-store"});
    const d = await r.json();
    hData = d.points || [];
    hBucket = d.bucket || 30;
    renderToday(d.today);
    drawChart();
    loadAlarms();
  }catch(e){
    $("alarmlist").innerHTML = '<div class="empty">读取历史数据失败，请确认电脑上的服务还在运行</div>';
  }
}

function drawChart(){
  const cv = $("chart");
  if(!cv) return;
  const m = METRICS[hMetric];
  const W = Math.max(200, cv.clientWidth || 460);
  const H = Math.max(120, cv.clientHeight || 210);
  const dpr = window.devicePixelRatio || 1;
  cv.width = Math.round(W * dpr);
  cv.height = Math.round(H * dpr);
  const g = cv.getContext("2d");
  g.setTransform(dpr, 0, 0, dpr, 0, 0);
  g.clearRect(0, 0, W, H);

  const padL = 42, padR = 10, padT = 16, padB = 22;
  const iw = W - padL - padR, ih = H - padT - padB;
  const col = {temp:1, humi:2, pm25:3, smoge:4}[hMetric];
  const pts = hData.filter(p => typeof p[col] === "number" && isFinite(p[col]));

  if(pts.length < 2){
    g.fillStyle = "#64748b"; g.font = "13px sans-serif";
    g.textAlign = "center"; g.textBaseline = "middle";
    g.fillText("历史数据还不够，采集几分钟后再来看", W / 2, H / 2);
    ["stMin","stAvg","stMax","stN"].forEach(id => { $(id).textContent = "--"; });
    return;
  }

  const t0 = pts[0][0], t1 = pts[pts.length - 1][0], span = Math.max(1, t1 - t0);
  let rawMin = Infinity, rawMax = -Infinity, sum = 0;
  pts.forEach(p=>{
    rawMin = Math.min(rawMin, p[col]);
    rawMax = Math.max(rawMax, p[col]);
    sum += p[col];
  });
  let vmin = Math.min(rawMin, m.limit), vmax = Math.max(rawMax, m.limit);
  let pad = (vmax - vmin) * 0.18;
  if(pad < 0.5) pad = 0.5;
  vmin -= pad; vmax += pad;

  const X = t => padL + (t - t0) / span * iw;
  const Y = v => padT + (vmax - v) / (vmax - vmin) * ih;

  /* 网格与纵轴刻度 */
  g.font = "10px -apple-system,sans-serif";
  for(let i = 0; i <= 4; i++){
    const v = vmin + (vmax - vmin) * i / 4, y = Y(v);
    g.strokeStyle = "#1b2942"; g.lineWidth = 1;
    g.beginPath(); g.moveTo(padL, y + 0.5); g.lineTo(padL + iw, y + 0.5); g.stroke();
    g.fillStyle = "#64748b"; g.textAlign = "right"; g.textBaseline = "middle";
    g.fillText(fmtNum(v), padL - 6, y);
  }
  g.textAlign = "center"; g.textBaseline = "top"; g.fillStyle = "#64748b";
  [0, 0.5, 1].forEach(f=>{
    g.fillText(clock(Math.round(t0 + span * f)), padL + iw * f, padT + ih + 6);
  });

  /* 未上报区间: 相邻两点间隔超过 3 个采样周期就标灰 */
  g.fillStyle = "rgba(100,116,139,.16)";
  for(let i = 1; i < pts.length; i++){
    if(pts[i][0] - pts[i - 1][0] > hBucket * 3){
      const xa = X(pts[i - 1][0]), xb = X(pts[i][0]);
      g.fillRect(xa, padT, Math.max(1, xb - xa), ih);
    }
  }

  /* 面积 + 折线 */
  const grd = g.createLinearGradient(0, padT, 0, padT + ih);
  grd.addColorStop(0, m.color + "66");
  grd.addColorStop(1, m.color + "00");
  g.beginPath();
  g.moveTo(X(pts[0][0]), padT + ih);
  pts.forEach(p => g.lineTo(X(p[0]), Y(p[col])));
  g.lineTo(X(pts[pts.length - 1][0]), padT + ih);
  g.closePath();
  g.fillStyle = grd; g.fill();

  g.beginPath();
  pts.forEach((p, i)=>{
    const x = X(p[0]), y = Y(p[col]);
    if(i) g.lineTo(x, y); else g.moveTo(x, y);
  });
  g.strokeStyle = m.color; g.lineWidth = 2; g.lineJoin = "round"; g.stroke();

  const last = pts[pts.length - 1];
  g.beginPath(); g.arc(X(last[0]), Y(last[col]), 3, 0, Math.PI * 2);
  g.fillStyle = m.color; g.fill();

  $("stMin").textContent = fmtNum(rawMin) + m.unit;
  $("stAvg").textContent = fmtNum(sum / pts.length) + m.unit;
  $("stMax").textContent = fmtNum(rawMax) + m.unit;
  const expect = Math.max(1, Math.round(span / hBucket));
  const cov = Math.min(100, Math.round(pts.length / expect * 100));
  $("stN").textContent = pts.length + " 点 · 完整度 " + cov + "%";
}

async function loadAlarms(){
  try{
    const r = await fetch("/api/alarms", {cache:"no-store"});
    const d = await r.json();
    const list = d.alarms || [];
    if(!list.length){
      $("alarmlist").innerHTML = '<div class="empty">暂无报警记录</div>';
      return;
    }
    $("alarmlist").innerHTML = list.map(a=>{
      const dt = new Date(a.t * 1000), p = n => String(n).padStart(2, "0");
      const ts = (dt.getMonth() + 1) + "-" + p(dt.getDate()) + " " +
                 p(dt.getHours()) + ":" + p(dt.getMinutes());
      return '<div class="aitem"><span class="at">' + ts + '</span>' +
             '<span class="an">' + a.name + '</span>' +
             '<span class="av">' + a.value + (a.unit || '') + '</span></div>';
    }).join("");
  }catch(e){ /* 报警列表失败不影响曲线 */ }
}

$("btnNotify").addEventListener("click", async ()=>{
  toast("正在发送测试报警…");
  try{
    const r = await fetch("/api/notify-test", {method:"POST"});
    const d = await r.json();
    toast(d.ok ? "已发送，请查看微信" : ("发送失败：" + (d.msg || "未配置微信推送")));
  }catch(e){ toast("请求失败"); }
});

/* ---------- 今日概览 / 导出 ---------- */
function renderToday(t){
  if(!t || !t.n){
    ["tdTemp","tdPm","tdSm"].forEach(id => $(id).textContent = "--");
    $("tdAlarm").textContent = (t && t.alarms !== undefined) ? t.alarms + " 次" : "--";
    return;
  }
  $("tdTemp").textContent = fmtNum(t.tempMax) + "℃";
  $("tdPm").textContent   = fmtNum(t.pm25Max);
  $("tdSm").textContent   = fmtNum(t.smogeMax);
  $("tdAlarm").textContent = t.alarms + " 次";
}

$("btnExport").addEventListener("click", ()=>{
  window.location.href = "/api/export?range=" + hRange;
});

/* ---------- 浏览器/声音报警（需保持本页面打开） ---------- */
let notifyOn = localStorage.getItem("notifyOn") === "1";
let alertState = {}, alertLast = {}, audioCtx = null;

function beep(){
  try{
    audioCtx = audioCtx || new (window.AudioContext || window.webkitAudioContext)();
    if(audioCtx.state === "suspended") audioCtx.resume();
    const o = audioCtx.createOscillator(), g = audioCtx.createGain();
    o.type = "square"; o.frequency.value = 880;
    g.gain.value = 0.06;
    o.connect(g); g.connect(audioCtx.destination);
    o.start(); o.stop(audioCtx.currentTime + 0.3);
  }catch(e){}
}

function checkLocalAlarms(a, th){
  if(!notifyOn || !th) return;
  const now = Date.now();
  const rules = [
    ["t",  a.temp  > th.tempHigh,  "温度过高",   a.temp,  "℃"],
    ["p",  a.pm25  > th.pm25High,  "PM2.5 超标", a.pm25,  "μg/m³"],
    ["s",  a.smoge > th.smogeHigh, "烟雾超标",   a.smoge, ""],
    ["h",  a.humi  > th.humiHigh,  "湿度过高",   a.humi,  "%"],
    ["hl", a.humi  < th.humiLow,   "湿度过低",   a.humi,  "%"]
  ];
  rules.forEach(([k, hit, name, v, u])=>{
    if(hit && !alertState[k] && now - (alertLast[k] || 0) > 180000){
      alertLast[k] = now;
      try{
        if(Notification.permission === "granted")
          new Notification("环境监测报警：" + name, {body: "当前值 " + v + u});
      }catch(e){}
      beep();
    }
    alertState[k] = !!hit;
  });
}

function syncAlarmBtn(){
  $("btnAlarm").textContent = notifyOn ? "关闭报警提醒" : "开启报警提醒";
  $("btnAlarm").classList.toggle("on", notifyOn);
}
$("btnAlarm").addEventListener("click", async ()=>{
  if(notifyOn){
    notifyOn = false; localStorage.setItem("notifyOn", "0");
    syncAlarmBtn(); toast("已关闭本页报警提醒"); return;
  }
  notifyOn = true; localStorage.setItem("notifyOn", "1");
  if("Notification" in window && Notification.permission !== "granted"){
    try{ await Notification.requestPermission(); }catch(e){}
  }
  beep(); syncAlarmBtn();
  toast("报警提醒已开启（本页需保持打开）");
});
syncAlarmBtn();

window.addEventListener("resize", ()=>{ if(page === 2) drawChart(); });
setInterval(()=>{ if(page === 2) loadHistory(); }, 20000);

refresh();
timer = setInterval(refresh, 1500);
document.addEventListener("visibilitychange", ()=>{ if(!document.hidden && page === 1) refresh(); });
</script>
</body>
</html>
"""


def relogin():
    """云端登录过期时清掉本地 token，强制重新登录一次"""
    try:
        os.remove(TOKEN_FILE)
    except Exception:
        pass
    return login()


def api_get(path):
    token = login()
    st, js = http("GET", path, auth_headers(token))
    if st == 401:
        token = relogin()
        st, js = http("GET", path, auth_headers(token))
    return st, js, token


def get_dev():
    st, js, token = api_get("/app/bindings")
    if st != 200:
        return None, token
    for d in js.get("devices", []):
        if str(d.get("mac", "")).upper() == MAC.upper():
            return d, token
    return None, token


def token_uid():
    token = login()
    uid = load_uid()
    if not uid:  # 旧缓存里没有 uid，重新登录一次
        token = relogin()
        uid = load_uid()
    if not uid:
        raise RuntimeError("登录返回里没有 uid")
    return token, uid


def _on_ws_message(raw):
    try:
        obj = json.loads(raw)
    except Exception:
        return
    cmd = obj.get("cmd")
    data = obj.get("data") or {}
    if cmd == "login_res":
        ok = bool(data.get("success"))
        with _lock:
            _st["ws_ok"] = ok
            _st["msg"] = "" if ok else "机智云登录被拒绝"
    elif cmd == "s2c_noti":
        attrs = data.get("attrs") or {}
        if attrs:
            with _lock:
                _st["attrs"].update(attrs)
                _st["updated_at"] = int(time.time())
                _st["ws_ok"] = True
            record_sample()
    elif cmd == "s2c_online_status":
        with _lock:
            _st["online"] = bool(data.get("online"))
    elif cmd == "s2c_invalid_msg":
        with _lock:
            _st["msg"] = "云端返回错误：" + str(data.get("msg") or data.get("error_code"))


def _ws_session():
    token, uid = token_uid()
    dev, _ = get_dev()
    if not dev:
        raise RuntimeError("云端找不到设备")
    did = dev["did"]
    host = dev.get("host") or WS_FALLBACK[0]
    port = dev.get("wss_port") or WS_FALLBACK[1]
    with _lock:
        _st["did"] = did
        _st["online"] = bool(dev.get("is_online"))

    ws = websocket.create_connection("wss://%s:%d/ws/app/v1" % (host, port),
                                     timeout=15,
                                     sslopt={"cert_reqs": ssl.CERT_NONE})
    try:
        ws.settimeout(1.0)
        ws.send(json.dumps({
            "cmd": "login_req",
            "data": {"appid": APP_ID, "uid": uid, "token": token,
                     "p0_type": "attrs_v4", "heartbeat_interval": 60,
                     "auto_subscribe": True},
        }))
        logged_in = False
        last_ping = 0.0
        while True:
            try:
                raw = ws.recv()
            except websocket.WebSocketTimeoutException:
                raw = ""
            if raw:
                _on_ws_message(raw)
                if '"login_res"' in raw and '"success":true' in raw.replace(" ", ""):
                    logged_in = True
            now = time.time()
            # 只发心跳，不做 c2s_read（实测 c2s_read 会让云端主动断开这条连接）
            if now - last_ping > 30:
                ws.send('{"cmd":"ping"}')
                last_ping = now
    finally:
        try:
            ws.close()
        except Exception:
            pass


def http_poll_worker():
    """WS 只是即时推送，偶发被云端断开；这里用云端快照接口做兜底，保证页面总有数据"""
    while True:
        # 实时通道正常时慢一点; 通道断开时加快, 尽量贴近设备上报节奏(6 秒)
        with _lock:
            ws_ok = _st["ws_ok"]
        wait = 15 if ws_ok else 4
        try:
            did = _st.get("did")
            if not did:
                dev, _ = get_dev()
                did = dev.get("did") if dev else None
            if not did:
                time.sleep(5)
                continue
            st, js, _ = api_get("/app/devdata/%s/latest" % did)
            if st == 200 and js.get("attr"):
                with _lock:
                    _st["attrs"].update(js["attr"])
                    _st["updated_at"] = int(js.get("updated_at") or time.time())
                    _st["online"] = True
                record_sample()
            elif st == 429:
                wait = 25          # 被限流了就慢一点
        except Exception:
            wait = 12
        time.sleep(wait)


def ws_worker():
    while True:
        try:
            _ws_session()
        except Exception as e:
            with _lock:
                _st["ws_ok"] = False
                _st["msg"] = str(e)
        time.sleep(8)


def get_state():
    with _lock:
        attrs = dict(_st["attrs"])
        ts = _st["updated_at"]
        online = _st["online"]
        ws_ok = _st["ws_ok"]
        msg = _st["msg"]
        did = _st["did"]
        now = time.time()
        for k, (v, exp) in list(_pending.items()):
            if now < exp:
                attrs[k] = v          # 设备还没上报新值, 先显示刚下发的值
            else:
                _pending.pop(k, None)
    age = int(time.time()) - ts if ts else None
    return {
        "ok": True,
        "did": did,
        "online": online if online is not None else True,
        "ws": ws_ok,
        "msg": msg,
        "updated_at": ts,
        "age": age,
        # 设备每 6 秒上报一次; 数据没变化时云端不会推送, 所以放宽到 180 秒
        "stale": (age is not None and age > 180),
        "attr": attrs,
        "thresholds": dict(_settings),
    }


def do_control(key, value):
    if key not in ("Led", "FAN", "JSQ", "control_mode"):
        return {"ok": False, "msg": "不支持的数据点"}
    dev, token = get_dev()
    if not dev:
        return {"ok": False, "msg": "云端找不到设备"}
    did = dev["did"]
    # control_mode 是枚举(0=自动 1=手动), 其余是布尔
    val = int(1 if value else 0) if key == "control_mode" else bool(value)
    body = {"attrs": {key: val}}
    st, js = http("POST", "/app/control/%s" % did, auth_headers(token), body)
    if st == 401:
        token = relogin()
        st, js = http("POST", "/app/control/%s" % did, auth_headers(token), body)
    if st != 200:
        return {"ok": False, "msg": json.dumps(js, ensure_ascii=False)}

    # 云端已受理: 本地立即回显, 页面不用等云端慢吞吞的快照
    with _lock:
        _st["attrs"][key] = val
        _pending[key] = (val, time.time() + 10)   # 10 秒内不被旧快照覆盖
        online = _st["online"]
    if online is False:
        return {"ok": True, "warn": "设备当前离线，指令要等设备重新上线后才会执行"}
    return {"ok": True}


# ---------------- 历史数据: 采集 / 存档 / 查询 ----------------
RANGE_SEC = {"1h": 3600, "6h": 21600, "24h": 86400}


def _save_line(path, obj):
    try:
        os.makedirs(DATA_DIR, exist_ok=True)
        with open(path, "a", encoding="utf-8") as f:
            f.write(json.dumps(obj, ensure_ascii=False) + "\n")
    except Exception:
        pass


def _rewrite_file(path, rows):
    """启动时重写存档：丢掉过期数据并压缩文件，避免越跑越大"""
    try:
        os.makedirs(DATA_DIR, exist_ok=True)
        tmp = path + ".tmp"
        with open(tmp, "w", encoding="utf-8") as f:
            for o in rows:
                f.write(json.dumps(o, ensure_ascii=False) + "\n")
        os.replace(tmp, path)
    except Exception:
        pass


def load_archive():
    cutoff = time.time() - KEEP_DAYS * 86400
    for path, dest, keep in ((HIST_FILE, _hist, 20000), (ALARM_FILE, _alarms, 2000)):
        try:
            with open(path, "r", encoding="utf-8") as f:
                for line in f:
                    try:
                        o = json.loads(line)
                    except Exception:
                        continue
                    if o.get("t", 0) >= cutoff:
                        dest.append(o)
        except FileNotFoundError:
            pass
        except Exception:
            pass
        del dest[:-keep]
        _rewrite_file(path, dest)


def _num(v):
    try:
        f = float(v)
    except (TypeError, ValueError):
        return None
    return int(f) if f.is_integer() else round(f, 1)


def _check_alarms(rec):
    """数值越过报警线时记一条；回到线内后再次越线才会再记。返回本次新增的报警"""
    now = rec["t"]
    fresh = []
    for r in _alarm_rules():
        v = rec.get(r["key"])
        if v is None:
            continue
        hit = (v > r["high"]) if "high" in r else (v < r["low"])
        name = r["name"]
        was = _alarm_state.get(name, False)
        if hit and not was:
            last = 0
            for a in reversed(_alarms):
                if a.get("name") == name:
                    last = a.get("t", 0)
                    break
            if now - last >= ALARM_REPEAT:
                a = {"t": now, "name": name, "value": v, "unit": r["unit"]}
                _alarms.append(a)
                if len(_alarms) > 2000:
                    del _alarms[:1000]
                _save_line(ALARM_FILE, a)
                fresh.append(a)
        _alarm_state[name] = hit
    return fresh


def record_sample():
    """采样一次云端缓存: 数值有变化就立即记一条(短时尖峰也能进历史曲线),
    数值长时间不变则交给 record_worker 每 5 分钟补一条"""
    global _last_vals, _last_ts
    with _rec_lock:
        with _lock:
            attrs = dict(_st["attrs"])
            stamp = _st["updated_at"] or 0
        # 数据超过 2 分钟没更新(设备离线/通道断开)就不记，避免抄旧值
        if not stamp or time.time() - stamp > 120:
            return
        sample = {k: _num(attrs.get(k)) for k in ("temp", "humi", "pm25", "smoge")}
        if any(v is None for v in sample.values()):
            return
        now = int(time.time())
        changed = (_last_vals is None) or any(sample[k] != _last_vals[k] for k in sample)
        if not changed and now - _last_ts < IDLE_SAVE:
            return
        rec = {"t": now}
        rec.update(sample)
        with _lock:
            _hist.append(rec)
            del _hist[:-20000]
            _save_line(HIST_FILE, rec)
            fresh = _check_alarms(rec)
        _last_vals, _last_ts = sample, now
        # 推送放在锁外，避免网络慢时卡住页面接口
        for a in fresh:
            notify_alarm(a, rec)


def record_worker():
    """定时兜底: 数值长时间不变时每 5 分钟补一条, 保证曲线不断档"""
    while True:
        time.sleep(SAMPLE_STEP)
        try:
            record_sample()
        except Exception:
            pass


# ---------------- 微信报警推送 ----------------
def _alarm_text(a, rec):
    return ("【面粉厂环境监测】报警\n"
            "类型：%s\n"
            "数值：%s%s\n"
            "时间：%s\n"
            "当前：温度 %s℃，湿度 %s%%，PM2.5 %s，烟雾 %s"
            % (a["name"], a["value"], a["unit"],
               time.strftime("%m-%d %H:%M:%S", time.localtime(a["t"])),
               rec.get("temp", "-"), rec.get("humi", "-"),
               rec.get("pm25", "-"), rec.get("smoge", "-")))


def _send_text(text):
    """同步发送一条消息，返回 (是否成功, 云端返回信息)"""
    try:
        if WECOM_WEBHOOK:
            body = json.dumps({"msgtype": "text", "text": {"content": text}},
                              ensure_ascii=False).encode("utf-8")
            req = urllib.request.Request(WECOM_WEBHOOK, data=body,
                                         headers={"Content-Type": "application/json"})
            with urllib.request.urlopen(req, timeout=8) as r:
                msg = r.read().decode("utf-8", "ignore")
            return True, msg[:120]
        if SERVERCHAN_KEY:
            data = urllib.parse.urlencode({
                "title": "面粉厂环境监测报警", "desp": text.replace("\n", "\n\n")
            }).encode("utf-8")
            req = urllib.request.Request(
                "https://sctapi.ftqq.com/%s.send" % SERVERCHAN_KEY, data=data)
            with urllib.request.urlopen(req, timeout=8) as r:
                msg = r.read().decode("utf-8", "ignore")
            return True, msg[:120]
        return False, "未配置微信推送（见脚本顶部 WECOM_WEBHOOK / SERVERCHAN_KEY）"
    except Exception as e:
        return False, str(e)


def notify_alarm(a, rec):
    """报警后异步推送到微信，不阻塞采集"""
    if not (WECOM_WEBHOOK or SERVERCHAN_KEY):
        return

    def _job():
        ok, msg = _send_text(_alarm_text(a, rec))
        print((" [微信报警] 已发送: " if ok else " [微信报警] 发送失败: ") + msg)

    threading.Thread(target=_job, daemon=True).start()


def notify_test():
    rec = {"temp": 25, "humi": 60, "pm25": 96, "smoge": 12}
    a = {"t": int(time.time()), "name": "测试报警", "value": 96, "unit": "μg/m³"}
    return _send_text(_alarm_text(a, rec))


def get_history(range_key):
    span = RANGE_SEC.get(range_key, 3600)
    bucket = span / 120.0            # 每条曲线最多约 120 个点, 手机上也流畅
    start = time.time() - span
    with _lock:
        rows = [r for r in _hist if r["t"] >= start]
    groups = {}
    for r in rows:
        groups.setdefault(int((r["t"] - start) // bucket), []).append(r)
    points = []
    for b in sorted(groups):
        rs = groups[b]
        t = int(start + (b + 0.5) * bucket)
        # 取每段时间内的最大值, 几秒钟的短时尖峰(喷烟雾/粉尘)也能在曲线上显示出来
        points.append([t] + [round(max(x[k] for x in rs), 1)
                             for k in ("temp", "humi", "pm25", "smoge")])
    return {"ok": True, "range": range_key, "points": points, "raw": len(rows),
            "bucket": round(bucket, 2), "thresholds": dict(_settings),
            "today": get_today()}


def get_today():
    """今日概览: 最高温度/最高PM2.5/最高烟雾/报警次数"""
    now = time.localtime()
    start = int(time.mktime((now.tm_year, now.tm_mon, now.tm_mday, 0, 0, 0, 0, 0, -1)))
    with _lock:
        rows = [r for r in _hist if r["t"] >= start]
        alarms = sum(1 for a in _alarms if a["t"] >= start)
    if not rows:
        return {"n": 0, "alarms": alarms}
    def mx(key):
        vals = [r.get(key) for r in rows if isinstance(r.get(key), (int, float))]
        return max(vals) if vals else 0
    return {"n": len(rows), "tempMax": mx("temp"), "pm25Max": mx("pm25"),
            "smogeMax": mx("smoge"), "alarms": alarms}


def export_csv(range_key):
    span = RANGE_SEC.get(range_key, 3600)
    start = time.time() - span
    with _lock:
        rows = [r for r in _hist if r["t"] >= start]
    lines = ["时间,温度(℃),湿度(%),PM2.5(μg/m³),烟雾"]
    for r in rows:
        lines.append("%s,%s,%s,%s,%s" % (
            time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(r["t"])),
            r.get("temp"), r.get("humi"), r.get("pm25"), r.get("smoge")))
    return "\ufeff" + "\r\n".join(lines)


def get_alarms(limit=60):
    with _lock:
        rows = list(_alarms[-limit:])
    rows.reverse()                   # 最新的在最上面
    return {"ok": True, "alarms": rows}


class Handler(BaseHTTPRequestHandler):
    def _send(self, code, body, ctype="application/json; charset=utf-8", extra=None):
        data = body.encode("utf-8") if isinstance(body, str) else body
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        for k, v in (extra or {}).items():
            self.send_header(k, v)
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        if self.path in ("/", "/index.html"):
            self._send(200, PAGE, "text/html; charset=utf-8")
        elif self.path.startswith("/api/state"):
            try:
                self._send(200, json.dumps(get_state(), ensure_ascii=False))
            except Exception as e:
                self._send(200, json.dumps({"ok": False, "msg": str(e)}, ensure_ascii=False))
        elif self.path.startswith("/api/history"):
            try:
                q = urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query)
                key = (q.get("range") or ["1h"])[0]
                self._send(200, json.dumps(get_history(key), ensure_ascii=False))
            except Exception as e:
                self._send(200, json.dumps({"ok": False, "msg": str(e)}, ensure_ascii=False))
        elif self.path.startswith("/api/alarms"):
            try:
                self._send(200, json.dumps(get_alarms(), ensure_ascii=False))
            except Exception as e:
                self._send(200, json.dumps({"ok": False, "msg": str(e)}, ensure_ascii=False))
        elif self.path.startswith("/api/export"):
            try:
                q = urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query)
                key = (q.get("range") or ["24h"])[0]
                # 响应头只能用 ASCII, 中文文件名走 RFC5987 的 filename*
                name = "env_%s_%s.csv" % (key, time.strftime("%Y%m%d_%H%M"))
                disp = ("attachment; filename=\"%s\"; filename*=UTF-8''%s"
                        % (name, urllib.parse.quote(name)))
                self._send(200, export_csv(key), "text/csv; charset=utf-8",
                           {"Content-Disposition": disp})
            except Exception as e:
                self._send(200, "导出失败: %s" % e, "text/plain; charset=utf-8")
        else:
            self._send(404, "not found", "text/plain; charset=utf-8")

    def do_POST(self):
        if self.path.startswith("/api/notify-test"):
            try:
                n = int(self.headers.get("Content-Length", "0") or 0)
                if n:
                    self.rfile.read(n)
                ok, msg = notify_test()
                self._send(200, json.dumps({"ok": ok, "msg": msg}, ensure_ascii=False))
            except Exception as e:
                self._send(200, json.dumps({"ok": False, "msg": str(e)}, ensure_ascii=False))
            return
        if not self.path.startswith("/api/control"):
            self._send(404, "not found", "text/plain; charset=utf-8")
            return
        try:
            n = int(self.headers.get("Content-Length", "0"))
            body = json.loads(self.rfile.read(n).decode("utf-8") or "{}")
            res = do_control(body.get("key"), body.get("value"))
        except Exception as e:
            res = {"ok": False, "msg": str(e)}
        self._send(200, json.dumps(res, ensure_ascii=False))

    def log_message(self, fmt, *args):
        pass


def lan_ip():
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(("8.8.8.8", 80))
        ip = s.getsockname()[0]
        s.close()
        return ip
    except Exception:
        return "127.0.0.1"


def kill_old_instance():
    """启动前结束占用同一端口的旧服务, 避免两个进程同时监听导致页面时新时旧"""
    try:
        out = subprocess.run(["netstat", "-ano"], capture_output=True, text=True,
                             timeout=5).stdout
    except Exception:
        return
    for line in out.splitlines():
        if (":%d" % PORT) not in line or "LISTENING" not in line.upper():
            continue
        parts = line.split()
        pid = parts[-1]
        if pid.isdigit() and int(pid) != os.getpid():
            try:
                subprocess.run(["taskkill", "/F", "/PID", pid],
                               capture_output=True, timeout=5)
                print(" 已结束旧的网页服务进程 PID=%s" % pid)
            except Exception:
                pass


if __name__ == "__main__":
    kill_old_instance()
    ip = lan_ip()
    print("=" * 52)
    print(" 面粉厂环境监测 · 网页控制台已启动")
    print("-" * 52)
    print(" 电脑浏览器： http://127.0.0.1:%d" % PORT)
    print(" 手机浏览器： http://%s:%d    (同一 WiFi)" % (ip, PORT))
    print("=" * 52)
    print(" 微信报警：%s" % ("已配置" if (WECOM_WEBHOOK or SERVERCHAN_KEY)
                             else "未配置（填脚本顶部 WECOM_WEBHOOK 后重启生效）"))
    print(" 正在连接机智云实时通道 ...")
    load_archive()
    print(" 固定报警线：温度>%d℃ · PM2.5>%d · 烟雾>%d · 湿度 %d~%d%%"
          % (_settings["tempHigh"], _settings["pm25High"], _settings["smogeHigh"],
             _settings["humiLow"], _settings["humiHigh"]))
    threading.Thread(target=ws_worker, daemon=True).start()
    threading.Thread(target=http_poll_worker, daemon=True).start()
    threading.Thread(target=record_worker, daemon=True).start()
    print(" 按 Ctrl+C 停止")
    srv = ThreadingHTTPServer(("0.0.0.0", PORT), Handler)
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        print("\n已停止")
