// Captures an HTML page frame by frame with headless Chrome. No npm packages.
//   node capture.mjs page.html <frames> <outdir> [firstFrame=0]
// The page must define window.renderFrame(n). It may return a promise.
import { spawn } from "node:child_process";
import { mkdirSync, writeFileSync, mkdtempSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";

const [page, framesArg, outdir, firstArg] = process.argv.slice(2);
const frames = Number(framesArg), first = Number(firstArg || 0);
mkdirSync(outdir, { recursive: true });
const port = 9300 + Math.floor(Math.random() * 500);
const chrome = spawn("/Applications/Google Chrome.app/Contents/MacOS/Google Chrome", [
  "--headless=new", `--remote-debugging-port=${port}`, `--user-data-dir=${mkdtempSync(join(tmpdir(), "cap-"))}`,
  "--window-size=1920,1080", "--hide-scrollbars", "--force-device-scale-factor=1", "--allow-file-access-from-files",
  "--no-first-run", "--disable-gpu", "about:blank",
], { stdio: "ignore" });
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

let target;
for (let i = 0; i < 50 && !target; i++) {
  await sleep(200);
  try { target = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find((t) => t.type === "page"); } catch {}
}
const ws = new WebSocket(target.webSocketDebuggerUrl);
await new Promise((r) => (ws.onopen = r));
let id = 0; const pending = new Map(); const waiters = [];
ws.onmessage = (m) => {
  const d = JSON.parse(m.data);
  if (d.id && pending.has(d.id)) { pending.get(d.id)(d); pending.delete(d.id); }
  else if (d.method) waiters.filter((w) => w.method === d.method).forEach((w) => w.done(d));
};
const send = (method, params = {}) => new Promise((r) => { pending.set(++id, r); ws.send(JSON.stringify({ id, method, params })); });
const once = (method) => new Promise((done) => waiters.push({ method, done }));

await send("Page.enable");
await send("Emulation.setDeviceMetricsOverride", { width: 1920, height: 1080, deviceScaleFactor: 1, mobile: false });
const loaded = once("Page.loadEventFired");
await send("Page.navigate", { url: "file://" + resolve(page) });
await loaded;
await send("Runtime.evaluate", { expression: "document.fonts.ready.then(() => 1)", awaitPromise: true });
for (let f = first; f < frames; f++) {
  const r = await send("Runtime.evaluate", { expression: `Promise.resolve(window.renderFrame(${f})).then(() => new Promise(r => requestAnimationFrame(() => requestAnimationFrame(r))))`, awaitPromise: true });
  if (r.result?.exceptionDetails) { console.error("frame", f, JSON.stringify(r.result.exceptionDetails).slice(0, 400)); break; }
  const shot = await send("Page.captureScreenshot", { format: "jpeg", quality: 95 });
  writeFileSync(join(outdir, `f_${String(f).padStart(5, "0")}.jpg`), Buffer.from(shot.result.data, "base64"));
  if (f % 100 === 0) console.log("frame", f);
}
ws.close(); chrome.kill();
console.log("done");
