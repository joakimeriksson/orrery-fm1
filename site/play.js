// SPDX-License-Identifier: GPL-3.0-only
// ORRERY's page and an FM-1 or SMK-37: in the browser emulator, or the real one over USB (Web MIDI).
//
// The emulator: fm1-emu's page on this site (joakimeriksson.github.io/fm1-emu/), booting fm1-dock with ORRERY
// installed. fm1-dock's catalog makes that try-out (its tools/tryit.py: tryit/orrery.flash, the module as a deploy
// leaves it, laid out for its latest release) and its tryit.js makes the link, so the link follows fm1-dock's releases.
// Part IV adds a script of this page's own (tryit/oxygene-iv.txt, made by tools/site.py from oxygene-iv.orrery): SELECT
// ORRERY, the scene sent as `tools/dock.py send` sends it, PLAY. The emulator takes files from its own origin only,
// which this page shares.
//
// The real one: fm1-dock's installer (its install/fm1install.js, over Web MIDI in Chrome or Edge) finds fm1-dock on the
// device, adds or updates ORRERY from fm1-dock's catalog (the copy checked against its SHA-256), and sends the Part IV
// scene to ORRERY as `tools/dock.py send` does. The scene goes into ORRERY's RAM: nothing is saved until SAVE is pressed.
// Without this site's fm1-dock (the page served alone) the links stay as they are and the device panel says so.

const FM1DOCK = new URL("../fm1-dock/", import.meta.url);   // fm1-dock's site, beside this one
const SCENE = new URL("oxygene-iv.orrery", import.meta.url);
const SCENE_SCRIPT = new URL("tryit/oxygene-iv.txt", import.meta.url);
const NAME = "ORRERY";
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

// ---- the emulator's links: #try (ORRERY), #try-iv (ORRERY with Part IV loaded and playing)
async function emulatorLinks() {
  const { tryIndex, emulatorUrl } = await import(new URL("tryit.js", FM1DOCK).href);
  const base = new URL("tryit/", FM1DOCK);
  const index = await tryIndex(fetch, base.href);
  const url = emulatorUrl(location.href, index, "orrery", { embed: false, base: base.pathname });
  if (!url) return;
  const a = document.getElementById("try");
  if (a) a.href = url.href;
  const iv = document.getElementById("try-iv");
  if (iv) {
    url.searchParams.set("script", SCENE_SCRIPT.pathname);
    iv.href = url.href;
  }
}

// ---- the device panel (#device)
const MOD_ERR = { 1: "the transfer went wrong: send it again", 2: "this ORRERY does not read this scene file: update it to 2.1 (above)",
  3: "ORRERY is playing: stop it (PLAY, or SEQ PLAY on the SMK-37), then send again" };

function devicePanel(el, fm1) {
  const { findDock, addModule, removeModule, loadModule, catalog, explain } = fm1;
  const $ = (sel) => el.querySelector(sel);
  const status = $(".dev-status"), bar = $("progress"), connect = $(".dev-connect"), install = $(".dev-install"),
    send = $(".dev-send");
  const say = (text) => { status.textContent = text; };
  let midi = null, mod = null, busy = false;

  if (!navigator.requestMIDIAccess) {
    say("This browser has no Web MIDI, so it cannot reach the device: open the page in Chrome or Edge on a computer.");
    connect.disabled = true;
    return;
  }
  const getMidi = async () => {
    if (midi) return midi;
    try { midi = await navigator.requestMIDIAccess({ sysex: true }); } catch (_) { const e = new Error(""); e.code = "denied"; throw e; }
    return midi;
  };
  const getMod = async () => {
    if (mod) return mod;
    const c = await catalog();
    const entry = c.modules && c.modules.orrery;
    if (!entry) throw new Error("fm1-dock's catalog has no ORRERY yet");
    mod = await loadModule(entry);
    mod.version = entry.version;
    return mod;
  };
  // what is on the device: { list, hello, orrery (its entry or undefined), board }
  const look = async () => {
    const found = await findDock(await getMidi());
    if (!found) return null;
    try {
      const info = await found.dock.info();
      return { list: await found.dock.modules(), hello: found.hello, board: info && info.board === "smk37" ? "SMK-37" : "FM-1" };
    } finally { found.dock.close(); }
  };
  const run = async (fn) => {
    if (busy) return;
    busy = true;
    for (const b of [connect, install, send]) b.disabled = true;
    try { await fn(); } catch (e) { bar.hidden = true; say(e.code === "nodock" ? NODOCK : explain(e)); console.error(e); }
    busy = false;
    for (const b of [connect, install, send]) b.disabled = false;
  };
  const NODOCK = "No FM-1 or SMK-37 running fm1-dock found. Plug it in with a USB data cable, switch it on, close other " +
    "programs and tabs that use MIDI, and press Connect again. No fm1-dock yet? Install it from fm1-dock's page.";

  const refresh = async () => {
    say("Looking for fm1-dock …");
    const [dev, m] = await Promise.all([look(), getMod()]);
    if (!dev) { say(NODOCK); install.hidden = send.hidden = true; return null; }
    const there = dev.list.find((x) => x.name === NAME);
    const playing = there && dev.hello.cur === there.index;
    install.hidden = !!there && there.version >= m.info.version;
    install.textContent = there ? `Update ORRERY to ${m.version}` : `Add ORRERY ${m.version}`;
    send.hidden = !there || there.version < m.info.version;
    say(`fm1-dock on the ${dev.board}: ` + (!there ? "ORRERY is not on it yet." :
      there.version < m.info.version ? "an older ORRERY is on it; update it to send Part IV." :
      `ORRERY ${m.version} is on it${playing ? ", playing" : ""}.`));
    return { dev, there, m };
  };

  connect.addEventListener("click", () => run(refresh));

  install.addEventListener("click", () => run(async () => {
    const got = await refresh();
    if (!got) return;
    const { there, m, dev } = got;
    const q = there
      ? `Update ORRERY on the ${dev.board} to ${m.version}? The older one is removed first, then ${m.version} is added ` +
        "(adding over a module that is there has crashed fm1-dock). Your other synths and settings stay."
      : `Add ORRERY ${m.version} (${Math.ceil(m.blob.length / 1024)} KB) to fm1-dock on the ${dev.board}? Your other synths and settings stay.`;
    if (!confirm(q)) { say("Cancelled: nothing was sent."); return; }
    const yes = async () => true;
    if (there) {
      say("Removing the older ORRERY …");
      const st = await removeModule(await getMidi(), NAME, yes);
      if (st !== "done") { say(`The older ORRERY was not removed: ${st}. Nothing was added.`); return; }
    }
    bar.hidden = false;
    const name = await addModule(await getMidi(), m, yes, (x, t) => { bar.value = Math.round(x * 100); say(`Sending ORRERY: ${t}`); });
    bar.hidden = true;
    if (name === null) { say("Cancelled."); return; }
    await refresh();
    say(status.textContent + " Hold HOME and pick it, or send Part IV below.");
  }));

  send.addEventListener("click", () => run(async () => {
    const bytes = new Uint8Array(await (await fetch(SCENE, { cache: "no-cache" })).arrayBuffer());
    const found = await findDock(await getMidi());
    if (!found) { say(NODOCK); return; }
    const { dock } = found;
    try {
      const list = await dock.modules();
      const m = list.find((x) => x.name === NAME);
      if (!m) { say("ORRERY is not on the device: add it first."); return; }
      if ((await dock.hello()).cur !== m.index) {
        say("Switching to ORRERY …");
        await dock.command(0x22, NAME);       // SELECT
        await sleep(2000);                      // (it starts)
        if ((await dock.hello()).cur !== m.index) { say("ORRERY did not start on the device: pick it with HOME and send again."); return; }
      }
      say("Sending Part IV …");
      const bad = await dock.sendFile(bytes);
      if (!bad) {
        say("Part IV is loaded in slot 16, not saved. Press PLAY (SEQ PLAY on the SMK-37) and play the lead on the keys. " +
          "SAVE keeps it in slot 16, in place of what was saved there.");
        return;
      }
      const d = bad.d;
      say(d[0] === 11 ? `ORRERY did not take it: ${MOD_ERR[d[1]] || `its error ${d[1]}`}.` :
        d[0] === 9 ? "This ORRERY takes no scene files: update it to 2.1 (above)." : `fm1-dock: status ${d[0]} (at ${bad.step}).`);
    } finally { dock.close(); }
  }));
}

emulatorLinks().catch(() => { /* (the links stay fm1-dock's catalog card) */ });
const panel = document.getElementById("device");
if (panel) {
  import(new URL("install/fm1install.js", FM1DOCK).href)
    .then((fm1) => devicePanel(panel, fm1))
    .catch(() => {
      panel.querySelector(".dev-status").textContent = "The device panel needs fm1-dock's page beside this one; it is not reachable now.";
      panel.querySelector(".dev-connect").disabled = true;
    });
}
