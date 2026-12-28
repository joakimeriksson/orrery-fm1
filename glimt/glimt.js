// SPDX-License-Identifier: GPL-3.0-only
// GLIMT's page and an FM-1 or SMK-37 over USB (Web MIDI), with fm1-dock's installer (its install/fm1install.js), as ORRERY's
// play.js does. The module is this page's own copy (glimt.json, made by tools/site.py: its file, version, ABI and SHA-256), the
// songs lie beside it. A song goes into GLIMT's RAM: nothing is saved until SAVE is pressed.
const FM1DOCK = new URL("../../fm1-dock/", import.meta.url);   // fm1-dock's site, beside this one
const NAME = "GLIMT", sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const MOD_ERR = { 1: "the transfer went wrong: send it again", 2: "this GLIMT does not read this song: update GLIMT first" };

function devicePanel(el, fm1) {
  const { findDock, addModule, removeModule, loadModule, explain } = fm1;
  const $ = (s) => el.querySelector(s), status = $(".dev-status"), bar = $("progress"), connect = $(".dev-connect"),
    install = $(".dev-install"), sends = [...el.querySelectorAll(".dev-send")], buttons = [connect, install, ...sends];
  const say = (t) => { status.textContent = t; }, NODOCK = "No FM-1 or SMK-37 running fm1-dock found. Plug it in with a USB data " +
    "cable, switch it on, close other programs and tabs that use MIDI, and press Connect again. No fm1-dock yet? Install it from its page.";
  let midi = null, mod = null, busy = false;
  if (!navigator.requestMIDIAccess) {
    say("This browser cannot reach the keyboard: open the page in Chrome or Edge on a computer.");
    connect.disabled = true;
    return;
  }
  const getMidi = async () => {
    if (!midi) try { midi = await navigator.requestMIDIAccess({ sysex: true }); } catch (_) { throw Object.assign(new Error(""), { code: "denied" }); }
    return midi;
  };
  const getMod = async () => {
    if (mod) return mod;
    const r = await fetch(new URL("glimt.json", import.meta.url), { cache: "no-cache" });
    if (!r.ok) throw new Error("GLIMT's file is not on this page yet");
    const e = await r.json(), path = new URL(e.file, import.meta.url).pathname;
    mod = await loadModule({ ...e, file: "../.." + path });       // (fm1-dock's loader reads from its own fw/: two up is the site's root)
    mod.version = e.version;
    return mod;
  };
  const look = async () => {
    const found = await findDock(await getMidi());
    if (!found) return null;
    try {
      const info = await found.dock.info();
      return { list: await found.dock.modules(), board: info && info.board === "smk37" ? "SMK-37" : "FM-1" };
    } finally { found.dock.close(); }
  };
  const run = async (fn) => {
    if (busy) return;
    busy = true;
    for (const b of buttons) b.disabled = true;
    try { await fn(); } catch (e) { bar.hidden = true; say(e.code === "nodock" ? NODOCK : explain(e)); console.error(e); }
    busy = false;
    for (const b of buttons) b.disabled = false;
  };
  const refresh = async () => {
    say("Looking for fm1-dock …");
    const [dev, m] = await Promise.all([look(), getMod()]);
    const there = dev && dev.list.find((x) => x.name === NAME), old = there && there.version < m.info.version;
    install.hidden = !dev || (there && !old);
    install.textContent = `${there ? "Update GLIMT to" : "Add GLIMT"} ${m.version}`;
    for (const b of sends) b.hidden = !there || old;
    say(!dev ? NODOCK : `fm1-dock on the ${dev.board}: ` + (!there ? "GLIMT is not on it yet." : old ? "an older GLIMT is on it." : `GLIMT ${m.version} is on it. Send it a song, or play.`));
    return dev && { dev, there, m };
  };
  connect.addEventListener("click", () => run(refresh));
  install.addEventListener("click", () => run(async () => {
    const got = await refresh();
    if (!got || install.hidden) return;
    const { there, m, dev } = got, yes = async () => true;
    if (!confirm(there ? `Update GLIMT on the ${dev.board} to ${m.version}? The older one is removed first. The scenes you saved stay, and so do your other synths.`
      : `Add GLIMT ${m.version} (${Math.ceil(m.blob.length / 1024)} KB) to the ${dev.board}? Your other synths and settings stay.`)) { say("Cancelled: nothing was sent."); return; }
    if (there) {                                  // (adding over a module that is there has crashed fm1-dock)
      say("Removing the older GLIMT …");
      const st = await removeModule(await getMidi(), NAME, yes);
      if (st !== "done") { say(`The older GLIMT was not removed: ${st}. Nothing was added.`); return; }
    }
    bar.hidden = false;
    const name = await addModule(await getMidi(), m, yes, (x, t) => { bar.value = Math.round(x * 100); say(`Sending GLIMT: ${t}`); });
    bar.hidden = true;
    if (name === null) { say("Cancelled."); return; }
    await refresh();
  }));
  for (const b of sends) b.addEventListener("click", () => run(async () => {
    const r = await fetch(new URL(b.dataset.song, import.meta.url), { cache: "no-cache" });
    if (!r.ok) { say(`${b.dataset.name} is not on this page: ${r.status}.`); return; }
    const bytes = new Uint8Array(await r.arrayBuffer()), found = await findDock(await getMidi());
    if (!found) { say(NODOCK); return; }
    const { dock } = found;
    try {
      const m = (await dock.modules()).find((x) => x.name === NAME);
      if (!m) { say("GLIMT is not on the keyboard: add it first."); return; }
      if ((await dock.hello()).cur !== m.index) {
        say("Switching to GLIMT …");
        await dock.command(0x22, NAME);           // SELECT
        await sleep(2000);
        if ((await dock.hello()).cur !== m.index) { say("GLIMT did not start: pick it with HOME and send again."); return; }
      }
      say(`Sending ${b.dataset.name} …`);
      const bad = await dock.sendFile(bytes);
      if (!bad) { say(`${b.dataset.name} is on the screen. Press PLAY (SEQ PLAY on the SMK-37) and play the lead. SAVE keeps it, in place of the one saved before.`); return; }
      const d = bad.d;
      say(d[0] === 11 ? `GLIMT did not take it: ${MOD_ERR[d[1]] || `its error ${d[1]}`}.` : d[0] === 9 ? "This GLIMT takes no songs: update it first." : `fm1-dock: status ${d[0]} (at ${bad.step}).`);
    } finally { dock.close(); }
  }));
}

const panel = document.getElementById("device");
import(new URL("install/fm1install.js", FM1DOCK).href).then((fm1) => devicePanel(panel, fm1)).catch(() => {
  panel.querySelector(".dev-status").textContent = "This needs fm1-dock's page beside this one; it is not reachable now. Install by hand, below.";
  panel.querySelector(".dev-connect").disabled = true;
});
// the emulator in the browser, once GLIMT is in fm1-dock's catalog
import(new URL("tryit.js", FM1DOCK).href).then(async ({ tryIndex, emulatorUrl }) => {
  const base = new URL("tryit/", FM1DOCK), u = emulatorUrl(location.href, await tryIndex(fetch, base.href), "glimt", { embed: false, base: base.pathname });
  if (u) Object.assign(document.getElementById("try"), { href: u.href, hidden: false });
}).catch(() => {});
