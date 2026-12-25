// Tests src/index.html in headless Chrome against a stand-in for the clip. No board needed.
//   node tools/test_page.mjs        (needs Node 22+; set CHROME if Chrome isn't in the usual place)
// Writes a full-page screenshot to preview/phone-page.png.
import http from 'node:http';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {spawn} from 'node:child_process';
import {fileURLToPath} from 'node:url';
const ROOT = path.join(path.dirname(fileURLToPath(import.meta.url)), '..');
const PAGE = path.join(ROOT, 'src/index.html');
const CHROME =
  process.env.CHROME ||
  {
    darwin: '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',
    win32: 'C:/Program Files/Google/Chrome/Application/chrome.exe',
  }[process.platform] ||
  'google-chrome';
const PROFILE = fs.mkdtempSync(path.join(os.tmpdir(), 'hairclip-test-'));
let failed = 0;
const names = ['Hangry', 'Fed', 'Sleepy', 'Happy', 'Face', 'Heart', 'Sparkles', 'Message', 'Clock', 'Drawing', 'Photo'];
const st = {
  w: 240,
  h: 135,
  gw: 48,
  gh: 27,
  screen: 0,
  bg: '#1b1035',
  fg: '#ff7ab6',
  accent: '#7de2d1',
  bright: 60,
  speed: 100,
  flip: 0,
  text: 'say "hi" <3',
  battery: 87,
  usb: false,
};
let drawing = null,
  photo = null,
  timeSet = false;
const log = [];
http
  .createServer(async (q, r) => {
    const chunks = [];
    for await (const c of q) chunks.push(c);
    const body = Buffer.concat(chunks);
    const send = (c, t, b) => {
      r.writeHead(c, {'Content-Type': t});
      r.end(b);
    };
    if (q.url === '/') return send(200, 'text/html; charset=utf-8', fs.readFileSync(PAGE));
    if (q.url === '/state')
      return send(
        200,
        'application/json',
        JSON.stringify({
          ...st,
          screens: names
            .map((name, id) => ({id, name}))
            .filter((s) => s.id < 8 || (s.id === 8 && timeSet) || (s.id === 9 && drawing) || (s.id === 10 && photo)),
        }),
      );
    if (q.url === '/drawing')
      return drawing ? send(200, 'application/octet-stream', drawing) : send(404, 'text/plain', 'none');
    if (q.url === '/upload') {
      const t = body.toString('latin1');
      const name = /name="(\w+)"; filename=/.exec(t)[1];
      const a = t.indexOf('\r\n\r\n') + 4,
        z = t.lastIndexOf('\r\n--');
      const f = body.subarray(a, z);
      log.push(['upload', name, f.length, [...f.subarray(0, 6)]]);
      if (name === 'photo') {
        if (f.length !== 64800) return send(400, 'text/plain', 'bad size');
        photo = f;
        st.screen = 10;
      } else {
        if (f.length !== 6 + f[2] * 48 * 27 || f[3] !== 48 || f[4] !== 27 || f[5] < 5)
          return send(400, 'text/plain', 'bad drawing');
        drawing = Buffer.from(f);
        st.screen = 9;
      }
      return send(200, 'text/plain', 'ok');
    }
    const a = Object.fromEntries(new URLSearchParams(body.toString()));
    log.push([q.url, a]);
    if (q.url === '/time') {
      timeSet = true;
      return send(200, 'text/plain', 'ok');
    }
    if (q.url === '/set') {
      for (const k in a) st[k] = /^\d+$/.test(a[k]) && k !== 'text' ? +a[k] : a[k];
      return send(200, 'text/plain', 'ok');
    }
    if (q.url === '/wifi-off') return send(200, 'text/plain', 'ok');
    send(404, 'text/plain', 'not found');
  })
  .listen(8123, '127.0.0.1');
const chrome = spawn(
  CHROME,
  [
    '--headless=new',
    '--remote-debugging-port=9333',
    '--user-data-dir=' + PROFILE,
    '--no-first-run',
    '--window-size=390,844',
    'about:blank',
  ],
  {stdio: 'ignore'},
);
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
setTimeout(() => {
  console.log('TIMEOUT');
  chrome.kill();
  process.exit(1);
}, 45000);
let tabs;
for (let i = 0; i < 60; i++) {
  try {
    tabs = await (await fetch('http://127.0.0.1:9333/json')).json();
    if (tabs.some((t) => t.type === 'page')) break;
  } catch {}
  await sleep(200);
}
const ws = new WebSocket(tabs.find((t) => t.type === 'page').webSocketDebuggerUrl);
await new Promise((r) => (ws.onopen = r));
let id = 0;
const wait = {};
const errs = [];
ws.onmessage = (e) => {
  const m = JSON.parse(e.data);
  if (m.id) wait[m.id](m);
  else if (m.method === 'Runtime.exceptionThrown')
    errs.push(m.params.exceptionDetails.exception?.description || m.params.exceptionDetails.text);
  else if (m.method === 'Runtime.consoleAPICalled' && m.params.type === 'error')
    errs.push(JSON.stringify(m.params.args));
};
const cmd = (method, params = {}) =>
  new Promise((r) => {
    wait[++id] = r;
    ws.send(JSON.stringify({id, method, params}));
  });
const js = async (x) => {
  const m = await cmd('Runtime.evaluate', {expression: x, awaitPromise: true, returnByValue: true});
  if (m.result.exceptionDetails) errs.push('eval: ' + m.result.exceptionDetails.exception?.description);
  return m.result.result?.value;
};
await cmd('Runtime.enable');
await cmd('Emulation.setDeviceMetricsOverride', {width: 390, height: 844, deviceScaleFactor: 2, mobile: true});
const shot = async (n) => {
  const h = await js('document.documentElement.scrollHeight');
  const m = await cmd('Page.captureScreenshot', {
    format: 'png',
    captureBeyondViewport: true,
    clip: {x: 0, y: 0, width: 390, height: h, scale: 1},
  });
  fs.writeFileSync(n, Buffer.from(m.result.data, 'base64'));
};
const ok = (n, c, x = '') => {
  if (!c) failed++;
  console.log(c ? 'PASS' : 'FAIL', n, x);
};
await cmd('Page.navigate', {url: 'http://127.0.0.1:8123/'});
await sleep(900);
ok('loads state', (await js('$("text").value')) === 'say "hi" <3');
ok('clock appears after time sync', await js('$("screens").textContent.includes("Clock")'));
ok(
  'time is local epoch',
  Math.abs(+log.find((l) => l[0] === '/time')[1].t - (Date.now() / 1000 - new Date().getTimezoneOffset() * 60)) < 5,
  JSON.stringify(log[0][1]),
);
ok(
  'no sideways scroll',
  await js('document.documentElement.scrollWidth<=390'),
  await js('document.documentElement.scrollWidth'),
);
await js('[...document.querySelectorAll("#screens button")].find(b=>b.textContent=="Fed").click()');
await sleep(150);
ok('screen button', st.screen === 1);
await js('$("text").value="FEED ME";$("textForm").requestSubmit()');
await sleep(150);
ok('message sets text+screen', st.text === 'FEED ME' && st.screen === 7);
await js('$("text").value="hi 😀";$("textForm").requestSubmit()');
await sleep(100);
ok('emoji rejected with a message', st.text === 'FEED ME', await js('$("msg").textContent'));
await js('document.querySelectorAll("#presets button")[2].click()');
await sleep(150);
ok('preset', st.bg === '#fff0f3' && st.fg === '#e0315a');
await js('for(let i=10;i<=90;i++){$("bright").value=i;$("bright").oninput()}');
await sleep(400);
ok('slider ends on last value', st.bright === 90, 'requests ' + log.filter((l) => l[1]?.bright).length);
await js('$("flip").click()');
await sleep(100);
ok('flip', st.flip === 1);
// real pointer strokes on the canvas
await js('$("pad").scrollIntoView({block:"center"})');
const r = JSON.parse(await js('JSON.stringify($("pad").getBoundingClientRect())'));
const mouse = (type, fx, fy) =>
  cmd('Input.dispatchMouseEvent', {
    type,
    x: r.x + r.width * fx,
    y: r.y + r.height * fy,
    button: 'left',
    buttons: 1,
    clickCount: 1,
  });
await mouse('mousePressed', 0.1, 0.2);
await mouse('mouseMoved', 0.5, 0.8);
await mouse('mouseMoved', 0.9, 0.2);
await mouse('mouseReleased', 0.9, 0.2);
await js('$("addFrame").click();ink=6;drawInks()');
await mouse('mousePressed', 0.1, 0.8);
await mouse('mouseMoved', 0.9, 0.8);
await mouse('mouseReleased', 0.9, 0.8);
ok(
  'two frames differ',
  await js('frames.length===2&&frames[0].some((v,i)=>v!==frames[1][i])&&frames[0].some(v=>v==1)'),
);
await js('$("sendDraw").click()');
await sleep(500);
ok('drawing accepted', !!drawing && st.screen === 9, JSON.stringify(log.at(-1)));
await js(
  `(async()=>{const c=document.createElement('canvas');c.width=600;c.height=800;const g=c.getContext('2d');g.fillStyle='#f00';g.fillRect(0,0,600,400);g.fillStyle='#00f';g.fillRect(0,400,600,400);const b=await new Promise(r=>c.toBlob(r));const d=new DataTransfer();d.items.add(new File([b],'p.png',{type:'image/png'}));$('pickPhoto').files=d.files;await $('pickPhoto').onchange({target:$('pickPhoto')})})()`,
);
await sleep(200);
await js('$("sendPhoto").click()');
await sleep(500);
ok(
  'photo accepted, RGB565 big-endian',
  !!photo && photo.readUInt16BE(0) === 0xf800 && photo.readUInt16BE(64798) === 0x001f,
  photo && photo.length,
);
fs.mkdirSync(path.join(ROOT, 'preview'), {recursive: true});
await shot(path.join(ROOT, 'preview/phone-page.png'));
await cmd('Page.navigate', {url: 'http://127.0.0.1:8123/'});
await sleep(900);
ok('saved drawing reloads', await js('frames.length===2&&$("delay").value==="250"'));
await js('$("wifiOff").click()');
await sleep(100);
ok('wifi off', log.at(-1)[0] === '/wifi-off');
ok('no page errors', errs.length === 0, errs.join(' | '));
chrome.kill();
process.exit(failed ? 1 : 0);
