/*
Temperature and humidity
ESP32 DEVKIT V1 board (ESP32 Dev Module).
AM2302 sensor – connect to pin 4.
On your phone:
PageEditor – name of the backup access point
12345678 – password (minimum 8 characters)
Control panel: http://192.168.4.1

For computer:
Your network name — access point mode
Your Password — network password
Control panel: http://192.168.0.123
*/

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <map>
#include "DHT.h"

DHT dht(4, DHT22);
float temp;
int hum;

/* ====== НАСТРОЙКИ Wi-Fi — отредактируйте под свою сеть ====== */
const char* WIFI_SSID = "ВашWiFi";    // имя сети; "" — сразу режим точки доступа
const char* WIFI_PASS = "ВашПароль";  // пароль сети
const char* AP_SSID   = "PageEditor"; // имя резервной точки доступа
const char* AP_PASS   = "12345678";   // её пароль (минимум 8 символов)

WebServer server(80);
std::map<String, String> stateMap;  // значения по именам переменных виджетов

/* ====== Привязки виджетов к GPIO (задаются в редакторе) ====== */
/* режим выхода: 1 — цифровой, 2 — ШИМ; режим входа: 3 — цифровой, 4 — аналоговый */
struct OutBind { const char* key; int pin; int mode; int inv; int mn; int mx; };
struct InBind  { const char* key; int pin; int mode; int inv; int mn; int mx; };
OutBind OUTS[] = {
  {"led", 2, 1, 0, 0, 100},
};
InBind  INB[]  = {
};

/* Записать значения переменных в пины (выполняется после каждого /set) */
void applyOutputs(){
  for (auto &o : OUTS){
    int v = stateMap[o.key].toInt();
    if (o.mode == 1){
      if (o.inv) v = !v;
      digitalWrite(o.pin, v ? HIGH : LOW);
    } else {
      int d = map(constrain(v, o.mn, o.mx), o.mn, o.mx, 0, 255);
      if (o.inv) d = 255 - d;
      analogWrite(o.pin, d);
    }
  }
}

/* Проект, собранный в редакторе */
static const char PROJ[] PROGMEM = R"projjson(
[{"name":"Страница 1","widgets":[{"id":"w18","type":"gauge","x":1420,"y":0,"w":500,"h":500,"text":"Элемент","color":"#3a7bd5","min":0,"max":100,"value":50,"zones":[{"a":0,"b":32,"n":"Холодно","c":"#4aa3ff"},{"a":33,"b":66,"n":"Норма","c":"#2ecc71"},{"a":67,"b":100,"n":"Жарко","c":"#e74c3c"}],"var":"Hum","int":0},{"id":"w20","type":"slider","x":1220,"y":1020,"w":700,"h":60,"text":"Элемент","color":"#3a7bd5","int":1,"inv":0},{"id":"w33","type":"dd","x":872,"y":377,"w":150,"h":36,"text":"Элемент","color":"#3a7bd5","int":0,"opts":"Вариант 1,Вариант 2,Вариант 3","value":"Вариант 1"},{"id":"w47","type":"label","x":107,"y":20,"w":150,"h":28,"text":"Temperature and humidity","color":"#ffffff","int":0},{"id":"w48","type":"gauge","x":30,"y":101,"w":170,"h":170,"text":"Кнопка","color":"#3a7bd5","int":0,"min":-40,"max":40,"value":0,"zones":[{"a":-40,"b":10,"n":"","c":"#4aa3ff"},{"a":10,"b":25,"n":"","c":"#2ecc71"},{"a":25,"b":40,"n":"","c":"#e74c3c"}],"step":1,"nStep":5,"var":"temp","gpio":""},{"id":"w49","type":"gauge","x":275,"y":101,"w":170,"h":170,"text":"Кнопка","color":"#3a7bd5","int":0,"min":0,"max":100,"value":0,"zones":[{"a":0,"b":32,"n":"","c":"#4aa3ff"},{"a":33,"b":66,"n":"","c":"#2ecc71"},{"a":67,"b":100,"n":"","c":"#e74c3c"}],"step":2,"nStep":10,"var":"hum","gpio":""},{"id":"w50","type":"clk","x":291,"y":376,"w":150,"h":40,"text":"Кнопка","color":"#3a7bd5","int":0},{"id":"w51","type":"switch","x":188,"y":310,"w":101,"h":31,"text":"","color":"#3a7bd5","int":1,"gpio":2,"gpioMode":"out","var":"led"}],"h":800}]
)projjson";

/* Веб-страница управления */
static const char HTML[] PROGMEM = R"pagehtml(
<!DOCTYPE html>
<html><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Управление ESP32</title>
<style>
 :root{--s:1}
 body{margin:0;background:#0c0c1e;color:#e8e8f0;font-family:'Segoe UI',sans-serif;
      height:100vh;display:flex;flex-direction:column;overflow:hidden}
 #tabs{display:flex;gap:calc(4px*var(--s));padding:calc(6px*var(--s)) calc(8px*var(--s));
       background:#1e1e3c;overflow-x:auto;flex:none}
 .tab{padding:calc(8px*var(--s)) calc(14px*var(--s));background:#2a2a52;
      border-radius:calc(8px*var(--s));color:#999;font-size:calc(13px*var(--s));
      white-space:nowrap;cursor:pointer}
 .tab.on{background:#26264a;color:#00d4aa}
  #stage{flex:1;position:relative;overflow-y:auto;overflow-x:hidden}
  #wrap{position:absolute;background:#0c0c1e}
 .w{position:absolute;touch-action:none;user-select:none;-webkit-user-select:none}
 .w.inp{cursor:pointer}
 .btn{border-radius:calc(8px*var(--s));display:flex;align-items:center;justify-content:center;
      color:#fff;transition:filter .1s}
 .btn.press{filter:brightness(1.5)}
 .lbl{display:flex;align-items:center;white-space:nowrap}
 .sl{background:#3a3a5e;border-radius:calc(8px*var(--s));position:relative}
 .sl .f{position:absolute;left:0;top:0;bottom:0;background:#00d4aa;
        border-radius:calc(8px*var(--s));pointer-events:none}
 .sl .k{position:absolute;top:50%;transform:translate(-50%,-50%);
        width:calc(22px*var(--s));height:calc(22px*var(--s));border-radius:50%;
        background:#fff;pointer-events:none}
 .sw{background:#555;border-radius:calc(16px*var(--s))}
 .sw::after{content:'';position:absolute;border-radius:50%;background:#fff;transition:.2s;
            width:calc(26px*var(--s));height:calc(26px*var(--s));
            top:calc(2px*var(--s));left:calc(2px*var(--s))}
 .sw.on{background:#00d4aa}
 .sw.on::after{left:calc(100% - calc(28px*var(--s)))}
 .led{border-radius:50%;transition:.2s}
 .led.off{opacity:.25}
 .g svg{width:100%;height:100%;display:block}
 .num{background:#0c0c1e;border-radius:calc(8px*var(--s))}
 .num input{width:100%;height:100%;background:transparent;border:0;color:#eee;
            font-size:inherit;padding:0 calc(8px*var(--s));outline:none;
            box-sizing:border-box}
 .chk{display:flex;align-items:center;gap:calc(8px*var(--s));
      white-space:nowrap;overflow:hidden}
 .chk .box{border:calc(2px*var(--s)) solid #4a4a80;border-radius:calc(5px*var(--s));flex:none;
           display:flex;align-items:center;justify-content:center;
           color:#00d4aa;font-weight:bold}
 .chk.on .box::after{content:'✓'}
 .dd{background:#0c0c1e;border-radius:calc(8px*var(--s))}
 .dd select{width:100%;height:100%;background:transparent;border:0;color:#eee;
            font-size:inherit;padding:0 calc(8px*var(--s));outline:none;
            box-sizing:border-box}
 .clk{display:flex;align-items:center;justify-content:center;
      font-family:Consolas,monospace;color:#eee}
</style></head>
<body>
<div id="tabs"></div>
<div id="stage"><div id="wrap"></div></div>
<script>
const P = __PROJECT__;
let cur = 0;
var SC = 1;
const S = {};
/* панель подстраивается под любой экран: шрифты и мелкие детали — через --s */
function fit(){
  const st = document.getElementById('stage');
  const wr = document.getElementById('wrap');
  const ph = (P[cur] && P[cur].h) || 320;
  const s = Math.min(st.clientWidth/480, st.clientHeight/320);
  SC = s;
  document.documentElement.style.setProperty('--s', Math.max(0.4, s).toFixed(4));
  wr.style.width  = Math.round(480*s)+'px';
  wr.style.height = Math.round(ph*s)+'px';
  wr.style.left   = Math.round((st.clientWidth - 480*s)/2)+'px';
  /* страница выше экрана — от верхнего края со скроллом, иначе центрируем */
  wr.style.top    = Math.round(Math.max(0,(st.clientHeight - ph*s)/2))+'px';
  /* шрифты виджетов зависят от их текущей высоты в пикселях */
  document.querySelectorAll('.w').forEach(el => {
    const w = (P[cur].widgets || []).find(x => x.id === el.dataset.id);
    if (w) applyFontEl(w, el);
  });
  document.querySelectorAll('.w').forEach(el => {
    const w = (P[cur].widgets || []).find(x => x.id === el.dataset.id);
    if (!w) return;
    applyFontEl(w, el);
    if (w.type == 'numin' && +w.int){
      el.style.width = (w.w / 480 * 100) + '%';
      fitNumIn(w, el);
    }
  });
}


window.addEventListener('resize', fit);
/* ключ = имя переменной, а если оно не задано — идентификатор виджета */
function send(key, v){
  S[key] = v;
  fetch('/set?i=' + encodeURIComponent(key) + '&v=' + encodeURIComponent(v));
}
function timeStr(){
  var d = new Date(), p = function(n){ return (n<10?'0':'')+n; };
  return p(d.getHours()) + ':' + p(d.getMinutes()) + ':' + p(d.getSeconds());
}
setInterval(function(){
  document.querySelectorAll('.clk').forEach(function(el){ el.textContent = timeStr(); });
}, 1000);
/* истинно ли условие видимости на текущих значениях состояния платы */
function visOk(w){
  if (!w.vis || !String(w.vis).trim()) return true;
  try {
    const keys = Object.keys(S);
    const fn = new Function(...keys, 'return (' + w.vis + ');');
    return !!fn(...keys.map(k => S[k]));
  } catch(e){ return true; }   /* ошибка в условии — показываем виджет */
}
/* показать/скрыть все виджеты страницы по их условиям */
function applyVisibility(){
  document.querySelectorAll('.w').forEach(el => {
    const w = (P[cur].widgets || []).find(x => x.id === el.dataset.id);
    if (!w) return;
    el.style.display = visOk(w) ? '' : 'none';
  });
}
function gSVG(v, zones, mn, mx, stp, nsp){
  /* диапазон и шаги берём из настроек виджета; при отсутствии — авто-подбор */
  mn = (mn === undefined || isNaN(+mn)) ? 0 : +mn;
  mx = (mx === undefined || isNaN(+mx)) ? 100 : +mx;
  zones = zones || (mn === -50
    ? [{a:-50,b:-18,c:'#4aa3ff',n:'Холодно'},{a:-17,b:16,c:'#2ecc71',n:'Норма'},{a:17,b:50,c:'#e74c3c',n:'Жарко'}]
    : [{a:mn,b:mn+(mx-mn)/3,c:'#4aa3ff',n:''},{a:mn+(mx-mn)/3,b:mn+2*(mx-mn)/3,c:'#2ecc71',n:''},{a:mn+2*(mx-mn)/3,b:mx,c:'#e74c3c',n:''}]);
  var d = Math.max(1, mx - mn);
  var auto = function(limit){
    var cands = [1,2,5,10,20,25,50,100,200,250,500,1000,2000,5000];
    for (var j=0; j<cands.length; j++) if (d/cands[j] <= limit) return cands[j];
    return Math.ceil(d/limit);
  };
  stp = (+stp > 0) ? +stp : auto(54);
  nsp = (+nsp > 0) ? +nsp : auto(10);
  v = Math.max(mn, Math.min(mx, Math.round(+v||0)));
  function ang(x){ return 225 + 270*(Math.max(mn, Math.min(mx, x)) - mn)/(mx - mn); }
  function pt(rr, deg){ var a=(deg-90)*Math.PI/180; return [85+rr*Math.cos(a), 96+rr*Math.sin(a)]; }
  function seg(a0,a1,c){ var p0=pt(68,a0), p1=pt(68,a1);
    return '<path d="M '+p0[0]+' '+p0[1]+' A 68 68 0 '+((a1-a0)>180?1:0)+' 1 '+p1[0]+' '+p1[1]+'" stroke="'+c+'" stroke-width="14" fill="none" stroke-linecap="round"/>'; }
  var s = '<svg viewBox="-12 0 194 170" width="100%" height="100%">';
  zones.forEach(function(z){ s += seg(ang(z.a), ang(z.b), z.c); });
  for (var i=mn;i<=mx;i+=stp){
    var maj = (i%10===0);
    var p0 = pt(77, ang(i)), p1 = pt(68+(maj?16:12), ang(i));
    s += '<line x1="'+p0[0]+'" y1="'+p0[1]+'" x2="'+p1[0]+'" y2="'+p1[1]+'" stroke="'+(maj?'#e8e8f0':'#55557a')+'" stroke-width="'+(maj?2:1)+'"/>';
  }
  for (var n=mn;n<=mx;n+=nsp){
    var pn = pt(90, ang(n));
    s += '<text x="'+pn[0]+'" y="'+pn[1]+'" font-size="9" fill="#8a8ab0" text-anchor="middle" dominant-baseline="middle">'+n+'</text>';
  }
  var nd = pt(52, ang(v));
  var cap = zones[zones.length-1].n || '';
  zones.forEach(function(z){ if (v>=z.a && v<=z.b) cap = z.n; });
  s += '<text x="85" y="120" text-anchor="middle" fill="#e8e8f0" font-size="24" font-weight="bold">'+Math.round(v)+'</text>';
  s += '<text x="85" y="142" text-anchor="middle" fill="#8a8ab0" font-size="11">'+cap+'</text>';
  s += '<line x1="85" y1="96" x2="'+nd[0]+'" y2="'+nd[1]+'" stroke="#fff" stroke-width="3" stroke-linecap="round"/>';
  s += '<circle cx="85" cy="96" r="5" fill="#fff"/></svg>';
  return s;
}
function gPoint(el, e, mn, mx){
  mn = (mn === undefined || isNaN(+mn)) ? 0 : +mn;
  mx = (mx === undefined || isNaN(+mx)) ? 100 : +mx;
  var r = el.getBoundingClientRect();
  var dx = e.clientX - (r.left + r.width/2);
  var dy = e.clientY - (r.top + r.height*96/170);
  var a = Math.atan2(dy, dx)*180/Math.PI;
  if (a <= 45) a += 360;
  else if (a < 135) a = (a > 90 ? 135 : 405);
  var raw = (a-135)*(mx-mn)/270 + mn;
  return Math.round(Math.max(mn, Math.min(mx, raw)));
}
/* доля высоты виджета, которую занимает текст */
function fontK(t){
  var f = {button:0.5, label:0.75, numin:0.5, chk:0.55, dd:0.5, clk:0.65};
  return f[t] || 0;
}
/* шрифт виджета пропорционален его высоте на экране */
function applyFontEl(w, el){
  var k = fontK(w.type);
  if (!k) return;
  var hpx = SC * w.h;
  el.style.fontSize = Math.max(8, Math.round(hpx * k)) + 'px';
  if (w.type == 'chk'){
    var bs = Math.max(14, Math.round(hpx * 0.55)) + 'px';
    var bx = el.querySelector('.box');
    if (bx){
      bx.style.width = bs; bx.style.height = bs;
      bx.style.fontSize = Math.round(Math.max(14, Math.round(hpx * 0.55)) * 0.8) + 'px';
    }
  }
}

/* подгонка ширины поля «Ввод» под набранный текст */
const measCtx = document.createElement('canvas').getContext('2d');
function fitNumIn(w, el){
  const inp = el.querySelector('input');
  if (!inp) return;
  const wr = document.getElementById('wrap');
  const wrapW = wr ? wr.clientWidth : 480;
  const minW = w.w / 480 * wrapW;
  if (!inp.value){ el.style.width = minW + 'px'; return; }
  const cs = getComputedStyle(inp);
  measCtx.font = cs.fontWeight + ' ' + cs.fontSize + ' ' + cs.fontFamily;
  const need = Math.ceil(measCtx.measureText(inp.value).width) +
               parseFloat(cs.paddingLeft) + parseFloat(cs.paddingRight) + 4;
  const leftPx = w.x / 480 * wrapW;
  el.style.width = Math.max(minW, Math.min(wrapW - leftPx, need)) + 'px';
}


/* применить значение переменной ко всем виджетам с этим ключом */
function applyKey(k){
  document.querySelectorAll('.w[data-key="' + k + '"]').forEach(el => {
    const t = el.dataset.type;
    const n = +S[k] || 0;
    if (t == 'switch') el.classList.toggle('on', !!n);
    if (t == 'chk') el.classList.toggle('on', !!n);
    if (t == 'led'){
      const on = !!n;
      el.classList.toggle('off', !on);
      el.style.boxShadow = on ? ('0 0 calc(16px*var(--s)) ' + el._c) : 'none';
    }
    if (t == 'slider'){
      const f = el.querySelector('.f'), kk = el.querySelector('.k');
      if (f) f.style.width = n + '%';
      if (kk) kk.style.left = n + '%';
    }
    if (t == 'button') el.classList.toggle('press', !!n);
    if (t == 'gauge') el.innerHTML = gSVG(n, el._zones, el._mn, el._mx, el._stp, el._nsp);
    if (t == 'numin'){
      const inp = el.querySelector('input');
      if (inp){
        /* поле под пальцем не перезаписываем, чтобы не мешать вводу */
        if (document.activeElement !== inp) inp.value = (S[k] || '');
      } else {
        const v = (S[k] !== undefined ? S[k] : '');
        if (v !== '') el.textContent = v;
        else el.innerHTML = '<span style="color:#66668c">' + (el._ph || '') + '</span>';
      }
    }
    if (t == 'dd'){
      const sl = el.querySelector('select');
      if (sl){
        /* открытый список не перезаписываем */
        if (document.activeElement !== sl && S[k] !== undefined){
          for (let i = 0; i < sl.options.length; i++)
            if (sl.options[i].value === S[k]){ sl.selectedIndex = i; break; }
        }
      } else {
        const w2 = (P[cur].widgets || []).find(x => x.id === el.dataset.id);
        const opts = String((w2 && w2.opts) || '').split(',').map(x => x.trim()).filter(x => x !== '');
        const arr = opts.length ? opts : ['Вариант 1'];
        el.textContent = arr.includes(S[k]) ? S[k] : arr[0];
      }
    }
    if (t == 'label'){
      /* надпись с той же переменной показывает её значение */
      if (S[k] !== undefined) el.textContent = S[k];
    }
  });
}
function widgetEl(w){
  const el = document.createElement('div');
  el.className = 'w';
  el.dataset.id = w.id;
  el.dataset.type = w.type;
  const key = w.var || w.id;
  el.dataset.key = key;
  /* координаты в процентах от страницы 480x320 — панель растягивается под любой экран */
  const ph = (P[cur].h || 320);
  el.style.left   = (w.x / 480 * 100) + '%';
  el.style.top    = (w.y / ph * 100) + '%';
  el.style.width  = (w.w / 480 * 100) + '%';
  el.style.height = (w.h / ph * 100) + '%';

  const col = w.color || '#4a4a80';
  if (w.type == 'button'){
    el.classList.add('btn');
    el.style.background = col;
    el.textContent = w.text || 'Кнопка';
    if (+w.int){
      el.classList.add('inp');
      el.addEventListener('pointerdown', e => { e.preventDefault();
        el.setPointerCapture(e.pointerId); send(key, 1); });
      const rel = () => send(key, 0);
      el.addEventListener('pointerup', rel);
      el.addEventListener('pointercancel', rel);
    }
  }
  if (w.type == 'label'){
    el.classList.add('lbl');
    el.style.color = col;
    el.textContent = w.text || '';
  }
  if (w.type == 'slider'){
    el.classList.add('sl');
    const f = document.createElement('div'); f.className = 'f';
    const k = document.createElement('div'); k.className = 'k';
    el.appendChild(f); el.appendChild(k);
    if (+w.int){
      const mv = e => {
        const r = el.getBoundingClientRect();
        const p = Math.round(Math.max(0, Math.min(100, (e.clientX - r.left) / r.width * 100)));
        f.style.width = p + '%'; k.style.left = p + '%';
        send(key, p);
      };
      el.classList.add('inp');
      el.addEventListener('pointerdown', e => {
        el.setPointerCapture(e.pointerId); mv(e);
        const m = ev => mv(ev);
        const u = () => { el.removeEventListener('pointermove', m);
                          el.removeEventListener('pointerup', u);
                          el.removeEventListener('pointercancel', u); };
        el.addEventListener('pointermove', m);
        el.addEventListener('pointerup', u);
        el.addEventListener('pointercancel', u);
      });
    }
  }
  if (w.type == 'switch'){
    el.classList.add('sw');
    if (+w.int){
      el.classList.add('inp');
      el.addEventListener('pointerdown', e => { e.preventDefault();
        const v = (+S[key] || 0) ? 0 : 1; send(key, v); });
    }
  }
  if (w.type == 'led'){
    el.classList.add('led');
    el.style.background = col; el.style.color = col; el._c = col;
    if (+w.int){
      el.classList.add('inp');
      el.addEventListener('pointerdown', e => { e.preventDefault();
        const v = (+S[key] || 0) ? 0 : 1; send(key, v); });
    }
  }
  if (w.type == 'gauge'){
    el.classList.add('g');
    /* диапазон, зоны и шаги берутся из настроек виджета */
    el._mn = (w.min === undefined || w.min === null) ? 0 : w.min;
    el._mx = (w.max === undefined || w.max === null) ? 100 : w.max;
    el._zones = (w.zones && w.zones.length === 3) ? w.zones : null;
    el._stp = w.step; el._nsp = w.nStep;
    el.innerHTML = gSVG(el._mn, el._zones, el._mn, el._mx, el._stp, el._nsp);
    if (+w.int){
      el.classList.add('inp');
      el.addEventListener('pointerdown', e => {
        e.preventDefault();
        el.setPointerCapture(e.pointerId);
        const mv = ev => { const p = gPoint(el, ev, el._mn, el._mx);
          el.innerHTML = gSVG(p, el._zones, el._mn, el._mx, el._stp, el._nsp);
          send(key, p); };
        mv(e);
        const u = () => { el.removeEventListener('pointermove', mv);
                          el.removeEventListener('pointerup', u);
                          el.removeEventListener('pointercancel', u); };
        el.addEventListener('pointermove', mv);
        el.addEventListener('pointerup', u);
        el.addEventListener('pointercancel', u);
      });
    }
  }
  if (w.type == 'numin'){
    el.classList.add('num');
    el.style.border = '1px solid ' + col;
    el._ph = w.text || '';
    if (!(key in S)) S[key] = (w.value === undefined || w.value === null) ? '' : w.value;
    if (+w.int){
      el.classList.add('inp');
      const inp = document.createElement('input');
      inp.type = 'text';
      inp.placeholder = w.text || '';
      inp.value = S[key] || '';
      el.appendChild(inp);
      /* значение отправляется по выходу из поля или по Enter */
      /* пустое значение не отправляется вовсе */
      inp.addEventListener('change', () => { if (inp.value !== '') send(key, inp.value); });
      inp.addEventListener('keydown', e => { if (e.key === 'Enter') inp.blur(); });

      el.addEventListener('pointerdown', e => {
        if (e.target === inp) return;
        e.preventDefault();
        inp.focus();
      });
    } else {
      const v = S[key];
      if (v !== '') el.textContent = v;
      else el.innerHTML = '<span style="color:#66668c">' + (w.text||'') + '</span>';
    }
  }
  if (w.type == 'chk'){
    el.classList.add('chk');
    const box = document.createElement('div'); box.className = 'box';
    el.appendChild(box);
    const t = document.createElement('span'); t.textContent = w.text || '';
    el.appendChild(t);
    if (!(key in S)) S[key] = (+w.value || 0);
    if (+w.int){
      el.classList.add('inp');
      el.addEventListener('pointerdown', e => { e.preventDefault();
        const v = (+S[key] || 0) ? 0 : 1; send(key, v); });
    }
  }
  if (w.type == 'dd'){
    el.classList.add('dd');
    el.style.border = '1px solid ' + col;
    const opts = String(w.opts||'').split(',').map(x => x.trim()).filter(x => x !== '');
    const arr = opts.length ? opts : ['Вариант 1'];
    if (w.value !== undefined && w.value !== null && w.value !== '' && arr.includes(w.value)) S[key] = w.value;
    if (!(key in S)) S[key] = arr[0];
    if (+w.int){
      el.classList.add('inp');
      const sl = document.createElement('select');
      arr.forEach(o => {
        const op = document.createElement('option');
        op.value = o; op.textContent = o;
        sl.appendChild(op);
      });
      for (let i = 0; i < sl.options.length; i++)
        if (sl.options[i].value === S[key]){ sl.selectedIndex = i; break; }
      el.appendChild(sl);
      sl.addEventListener('change', () => send(key, sl.value));
      el.addEventListener('pointerdown', e => {
        if (e.target === sl) return;
        e.preventDefault();
        sl.focus();
      });
    } else {
      el.textContent = arr.includes(S[key]) ? S[key] : arr[0];
    }
  }
  if (w.type == 'clk'){
    el.classList.add('clk');
    el.textContent = timeStr();
  }
  if (!(key in S) && w.type != 'clk' && w.type != 'label'){ S[key] = 0; }
  applyFontEl(w, el);
  return el;
}
function renderPage(){
  const wr = document.getElementById('wrap');
  wr.innerHTML = '';
  (P[cur].widgets || []).forEach(w => wr.appendChild(widgetEl(w)));
  for (const k in S) applyKey(k);
  applyVisibility();
  fit();
}
function renderTabs(){
  const tb = document.getElementById('tabs');
  tb.innerHTML = '';
  P.forEach((p, i) => {
    const t = document.createElement('div');
    t.className = 'tab' + (i == cur ? ' on' : '');
    t.textContent = p.name;
    t.onclick = () => { cur = i; renderPage(); renderTabs(); };
    tb.appendChild(t);
  });
}
function poll(){
  fetch('/state').then(r => r.json()).then(d => {
    let ch = false;
    for (const k in d) if (S[k] !== d[k]){ S[k] = d[k]; ch = true; }
    if (ch){
      for (const k in S) applyKey(k);
      applyVisibility();
    }
  }).catch(() => {});
}
setInterval(poll, 400);
renderTabs(); renderPage(); fit();
</script>
</body></html>
)pagehtml";

void handleRoot(){
  String s = HTML;
  String p = PROJ;
  s.replace("__PROJECT__", p);
  server.send(200, "text/html", s);
}

void handleSet(){
  if (!server.hasArg("i") || !server.hasArg("v")){ server.send(400, "text/plain", "bad"); return; }
  stateMap[server.arg("i")] = server.arg("v");
  /* данные виджета в монитор порта */
  Serial.print("[");
  Serial.print(server.arg("i"));
  Serial.print("] = ");
  Serial.println(server.arg("v"));
  applyOutputs();  // обновить GPIO-выходы
  server.send(200, "text/plain", "ok");
}

void handleState(){
  String s = "{";
  bool first = true;
  for (auto &kv : stateMap){
    if (!first) s += ",";
    first = false;
    s += "\"" + kv.first + "\":\"" + kv.second + "\"";
  }
  s += "}";
  server.send(200, "application/json", s);
}


void setup(){
  Serial.begin(115200);
  dht.begin();
  pinMode(2, OUTPUT);   // выход: led
  WiFi.mode(WIFI_STA);
  if (strlen(WIFI_SSID)){
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    Serial.print("Подключение к Wi-Fi");
    for (int i = 0; i < 30 && WiFi.status() != WL_CONNECTED; i++){
      delay(500); Serial.print(".");
    }
    Serial.println();
  }
  if (WiFi.status() == WL_CONNECTED){
    Serial.print("Панель управления: http://"); Serial.println(WiFi.localIP());
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    Serial.print("Сеть недоступна — открыта точка доступа "); Serial.println(AP_SSID);
    Serial.print("Панель управления: http://"); Serial.println(WiFi.softAPIP());
  }
  if (MDNS.begin("editor")) MDNS.addService("http", "tcp", 80);
  /* адрес также доступен как http://editor.local */
  server.on("/", handleRoot);
  server.on("/set", handleSet);
  server.on("/state", handleState);
  server.begin();
  applyOutputs();  // выставить пины по стартовым значениям
}

void loop(){
  server.handleClient();
  static uint32_t last = 0;
  if (millis() - last > 2000) {
    last = millis();
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t)) {
      temp = t;
      stateMap["temp"] = String(t, 1);   // панель ждёт именно ключ "temp"
    }
    if (!isnan(h) && h > 0) {
      hum = (int)h;
      stateMap["hum"] = String(hum);     // ключ "hum" — как в var виджета
    }
  }
}
