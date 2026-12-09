(() => {
  const ICONS = {
    play: '<path d="M7.5 5.6v12.8c0 .8.9 1.3 1.6.9l10.2-6.4c.6-.4.6-1.4 0-1.8L9.1 4.7c-.7-.4-1.6.1-1.6.9z"/>',
    copy: '<rect x="9" y="9" width="11" height="11" rx="2"/><path d="M15 9V6a2 2 0 0 0-2-2H6a2 2 0 0 0-2 2v7a2 2 0 0 0 2 2h3"/>',
    check: '<path d="m5 12.5 4.5 4.5L19 7.5"/>',
    search: '<circle cx="11" cy="11" r="6.5"/><path d="m20 20-4.2-4.2"/>',
    back: '<path d="M15 5l-7 7 7 7"/>',
    lock: '<rect x="5" y="11" width="14" height="9" rx="2"/><path d="M8 11V8a4 4 0 0 1 8 0v3"/>',
    list: '<path d="M4 6h16M4 12h16M4 18h16"/>',
    clock: '<circle cx="12" cy="12" r="8.5"/><path d="M12 7.5V12l3 2"/>',
    cog: '<path d="M12.22 2h-.44a2 2 0 0 0-2 2v.18a2 2 0 0 1-1 1.73l-.43.25a2 2 0 0 1-2 0l-.15-.08a2 2 0 0 0-2.73.73l-.22.38a2 2 0 0 0 .73 2.73l.15.1a2 2 0 0 1 1 1.72v.51a2 2 0 0 1-1 1.74l-.15.09a2 2 0 0 0-.73 2.73l.22.38a2 2 0 0 0 2.73.73l.15-.08a2 2 0 0 1 2 0l.43.25a2 2 0 0 1 1 1.73V20a2 2 0 0 0 2 2h.44a2 2 0 0 0 2-2v-.18a2 2 0 0 1 1-1.73l.43-.25a2 2 0 0 1 2 0l.15.08a2 2 0 0 0 2.73-.73l.22-.39a2 2 0 0 0-.73-2.73l-.15-.08a2 2 0 0 1-1-1.74v-.5a2 2 0 0 1 1-1.74l.15-.09a2 2 0 0 0 .73-2.73l-.22-.38a2 2 0 0 0-2.73-.73l-.15.08a2 2 0 0 1-2 0l-.43-.25a2 2 0 0 1-1-1.73V4a2 2 0 0 0-2-2z"/><circle cx="12" cy="12" r="3"/>',
    x: '<path d="M6 6l12 12M18 6 6 18"/>',
    alert: '<path d="M12 4 2.8 19.5h18.4z"/><path d="M12 10v4.5M12 17.2v.3"/>',
    power: '<path d="M12 3.5v8"/><path d="M7.1 6.6a7.5 7.5 0 1 0 9.8 0"/>',
    trash: '<path d="M4.5 7h15M10 11v6M14 11v6M6 7l1 12a2 2 0 0 0 2 2h6a2 2 0 0 0 2-2l1-12M9 7V4.5h6V7"/>',
    signal: '<path d="M5 18v-2M9.5 18v-5M14 18v-8M18.5 18V6"/>',
    monitor: '<rect x="3" y="4.5" width="18" height="12" rx="2"/><path d="M8.5 20h7M12 16.5V20"/>',
    sun: '<circle cx="12" cy="12" r="4"/><path d="M12 2.5v2M12 19.5v2M2.5 12h2M19.5 12h2M5.3 5.3l1.4 1.4M17.3 17.3l1.4 1.4M5.3 18.7l1.4-1.4M17.3 6.7l1.4-1.4"/>',
    volume: '<path d="M4 9.5h3.5L12 5.5v13l-4.5-4H4z"/><path d="M15.5 9a4 4 0 0 1 0 6M18 6.5a7.5 7.5 0 0 1 0 11"/>',
    mouse: '<rect x="6.5" y="3.5" width="11" height="17" rx="5.5"/><path d="M12 7.5v3"/>',
    msg: '<path d="M20 15a2 2 0 0 1-2 2H8l-4 3V6a2 2 0 0 1 2-2h12a2 2 0 0 1 2 2z"/>',
    cpu: '<rect x="6.5" y="6.5" width="11" height="11" rx="1.5"/><path d="M9.5 3v3.5M14.5 3v3.5M9.5 17.5V21M14.5 17.5V21M3 9.5h3.5M3 14.5h3.5M17.5 9.5H21M17.5 14.5H21"/>',
    user: '<circle cx="12" cy="8.5" r="3.8"/><path d="M4.5 20c1.3-3.6 4.2-5.5 7.5-5.5s6.2 1.9 7.5 5.5"/>',
    info: '<circle cx="12" cy="12" r="8.5"/><path d="M12 11v5.5M12 7.8v.2"/>',
    chev: '<path d="m7 10 5 5 5-5"/>',
    term: '<rect x="3.5" y="5" width="17" height="14" rx="2"/><path d="m7.5 10 3 2.5-3 2.5M12.5 15.5h4"/>',
    kbd: '<rect x="2.5" y="6" width="19" height="12" rx="2"/><path d="M6 10h.01M10 10h.01M14 10h.01M18 10h.01M7 14h10"/>',
    popout: '<rect x="3.5" y="6.5" width="13" height="11" rx="1.5"/><path d="M13 3.5h7.5V11M20.5 3.5 11.5 12.5"/>',
    home: '<path d="M4 11 12 4l8 7M6.5 9.5V19h11V9.5"/>',
    unplug: '<path d="M10 3.5h-4a2 2 0 0 0-2 2v13a2 2 0 0 0 2 2h4"/><path d="m15 8 4 4-4 4M19 12H9"/>',
    plug: '<path d="M9 3.5V8M15 3.5V8M6.5 8h11v2.5a5.5 5.5 0 0 1-11 0zM12 16v4.5"/>',
    star: '<path d="m12 3.9 2.5 5.1 5.6.8-4.05 3.95.95 5.6L12 16.7l-5 2.65.95-5.6L3.9 9.8l5.6-.8z"/>',
    refresh: '<path d="M19.5 12a7.5 7.5 0 1 1-2.2-5.3M19.5 4.5v4h-4"/>',
    user: '<circle cx="12" cy="8.5" r="3.5"/><path d="M5 19.5c.6-3.3 3.4-5 7-5s6.4 1.7 7 5"/>',
    up: '<path d="M12 19V6M6.5 11 12 5.5 17.5 11"/>',
    plus: '<path d="M12 5.5v13M5.5 12h13"/>'
  };
  document.body.insertAdjacentHTML("afterbegin", `<svg width="0" height="0" style="position:absolute" aria-hidden="true">${Object.entries(ICONS).map(([k, v]) => `<symbol id="i-${k}" viewBox="0 0 24 24">${v}</symbol>`).join("")}</svg>`);

  const $ = id => document.getElementById(id);
  const esc = s => String(s ?? "").replace(/[&<>"']/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
  const ic = n => `<svg class="ic"><use href="#i-${n}"/></svg>`;
  const send = (action, arg) => { if (typeof mta !== "undefined" && mta.triggerEvent) mta.triggerEvent("cm:menu", String(action), String(arg ?? "")); };
  const plural = (n, one, few, many) => n === 1 ? one : n % 10 >= 2 && n % 10 <= 4 && (n % 100 < 12 || n % 100 > 14) ? few : many;
  const hhmm = t => { const d = new Date(t); return `${d.getHours()}:${String(d.getMinutes()).padStart(2, "0")}`; };
  const hash = s => { let h = 2166136261; for (const c of s) { h ^= c.charCodeAt(0); h = Math.imul(h, 16777619); } return h >>> 0; };

  const LOCAL = "127.0.0.1:22020";
  const PAGE = 30;
  const LIVE_MS = 10000;
  const PROBE_MS = 300000;
  const PAL = ["#d4553c", "#2f7de1", "#16a374", "#c4861a", "#d1447f", "#2aa0b5", "#6d5bd0", "#5d7088", "#b0532f", "#3d8f5a"];
  const SEP = /\s*(?:[|»«►◄•▬❱❰█❤➤❋·:◆♦︱▌▐★☆✦✪➜→]+|\s[-–]\s|\s\/\/\s)\s*/;
  const IP_RE = /^(25[0-5]|2[0-4]\d|1?\d?\d)(\.(25[0-5]|2[0-4]\d|1?\d?\d)){3}$/;
  const ID_RE = /^(25[0-5]|2[0-4]\d|1?\d?\d)(\.(25[0-5]|2[0-4]\d|1?\d?\d)){3}:\d{1,5}$/;
  const POL_RE = /polsk|polish|\bPL\b|\.pl\b/i;
  const SCOPES = {
    cml: { t: "Serwery z CM Turbo", ic: "plug", d: "Serwery z listy, które obsługują CM Turbo. Wchodzisz na nie od razu." },
    fav: { t: "Ulubione", ic: "star", d: "Serwery oznaczone gwiazdką, które obsługują CM Turbo. Ulubione ze zwykłego MTA zostają w CM Launcherze." },
    recent: { t: "Ostatnio grane", ic: "clock", d: "Serwery, na których grałeś w CM Turbo, od najnowszego." },
    all: { t: "Wszystkie serwery", ic: "list", d: "Pełna lista serwerów MTA. Zagrasz tylko na tych, które obsługują CM Turbo." },
    add: { t: "Dodaj serwer", ic: "plus", d: "Serwera nie ma na liście albo nie widać go w Serwerach z CM Turbo? Wpisz jego adres i port. Gra sprawdzi, czy serwer obsługuje CM Turbo, i doda go do ulubionych." }
  };

  const st = {
    feedAt: 0, wantProbe: false, ownAt: new Map(), feedIds: new Set(), favLocal: new Set(), menu: true, connected: false, server: "", address: "", last: "", lastAddress: "", version: "", error: "", nick: "", sfx: 50,
    favs: [], recent: [], custom: "", update: "", syncUid: "", acct: null, avatars: new Map(), logoMap: new Map(), logoImg: new Map(), favAt: 0, updSeen: "",
    tab: "srv", view: "home", scope: "cml", cur: "", from: "home", since: 0, busy: "",
    servers: [], byId: new Map(), ghosts: new Map(), listAt: 0, listErr: false, loading: true, bots: new Set(), down: new Set(), launcher: null,
    fork: new Map(), noFork: new Set(), miss: new Map(), manual: new Map(), add: { ip: "", port: "22003", fport: "", busy: "", res: null }, probing: false, probeAt: 0, probeIds: new Set(), probeHit: new Set(),
    free: false, open: false, pol: false, q: "", keepQ: "", filterIn: false, sort: { k: "pl", d: -1 }, shown: PAGE,
    con: { open: false, input: "" }, lines: [], chat: [], modal: "", ping: -1, fps: -1
  };

  const sfx = (() => {
    let ac = null, out = null, nbuf = null;
    const last = {};
    function ctx() {
      if (!ac) {
        try { ac = new (window.AudioContext || window.webkitAudioContext)(); out = ac.createGain(); out.connect(ac.destination); } catch { ac = null; return null; }
      }
      if (ac.state === "suspended") ac.resume().catch(() => {});
      return ac;
    }
    function tone(t0, f0, f1, dur, type, g) {
      const o = ac.createOscillator(), v = ac.createGain();
      o.type = type;
      o.frequency.setValueAtTime(f0, t0);
      if (f1 !== f0) o.frequency.exponentialRampToValueAtTime(f1, t0 + dur);
      v.gain.setValueAtTime(0.0001, t0);
      v.gain.exponentialRampToValueAtTime(g, t0 + 0.004);
      v.gain.exponentialRampToValueAtTime(0.0001, t0 + dur);
      o.connect(v); v.connect(out);
      o.start(t0); o.stop(t0 + dur + 0.02);
    }
    function noise(t0, dur, f, q, g) {
      if (!nbuf) {
        nbuf = ac.createBuffer(1, Math.round(ac.sampleRate * 0.1), ac.sampleRate);
        const d = nbuf.getChannelData(0);
        for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
      }
      const s = ac.createBufferSource(), bp = ac.createBiquadFilter(), v = ac.createGain();
      s.buffer = nbuf; bp.type = "bandpass"; bp.frequency.value = f; bp.Q.value = q;
      v.gain.setValueAtTime(g, t0);
      v.gain.exponentialRampToValueAtTime(0.0001, t0 + dur);
      s.connect(bp); bp.connect(v); v.connect(out);
      s.start(t0); s.stop(t0 + dur + 0.02);
    }
    const SND = {
      hover: t => tone(t, 2300, 2100, 0.022, "sine", 0.045),
      click: t => { noise(t, 0.022, 3300, 1.4, 0.2); tone(t, 1250, 900, 0.05, "sine", 0.14); },
      nav: t => { tone(t, 680, 1020, 0.08, "sine", 0.15); noise(t, 0.018, 4200, 2, 0.07); },
      on: t => { tone(t, 880, 880, 0.07, "triangle", 0.15); tone(t + 0.055, 1320, 1320, 0.1, "triangle", 0.13); },
      off: t => { tone(t, 1040, 1040, 0.06, "triangle", 0.13); tone(t + 0.05, 700, 700, 0.09, "triangle", 0.11); },
      play: t => { tone(t, 523, 523, 0.1, "triangle", 0.16); tone(t + 0.07, 784, 784, 0.1, "triangle", 0.15); tone(t + 0.14, 1046, 1046, 0.22, "triangle", 0.14); },
      open: t => tone(t, 520, 820, 0.1, "sine", 0.13),
      close: t => tone(t, 820, 520, 0.1, "sine", 0.11),
      error: t => { tone(t, 240, 200, 0.11, "square", 0.045); tone(t + 0.12, 200, 160, 0.15, "square", 0.045); },
      tick: t => tone(t, 1600, 1600, 0.02, "sine", 0.08)
    };
    return {
      play(name) {
        if (!(st.sfx > 0) || !SND[name]) return;
        const now = performance.now();
        if (now - (last[name] || 0) < (name === "hover" ? 45 : 30)) return;
        last[name] = now;
        const c = ctx();
        if (!c) return;
        out.gain.value = Math.min(1, st.sfx / 100);
        try { SND[name](c.currentTime + 0.005); } catch {}
      }
    };
  })();

  function splitName(name) {
    const parts = name.split(SEP).map(s => s.replace(/^[^\p{L}\p{N}\[\(#]+/u, "").replace(/[^\p{L}\p{N}\]\)!.]+$/u, "").trim()).filter(s => s.length > 1 && /\p{L}|\p{N}/u.test(s));
    if (!parts.length) return { t: name.trim() || "Serwer bez nazwy", sub: "" };
    return { t: parts[0].slice(0, 60), sub: parts.slice(1).join(", ") };
  }

  function makeServer(row) {
    if (!Array.isArray(row) || row.length !== 7) return null;
    const [ip, port, pl, mx, name, ver, pw] = row;
    if (typeof ip !== "string" || !IP_RE.test(ip) || !Number.isInteger(port) || port < 1 || port > 65535 || !Number.isInteger(pl) || !Number.isInteger(mx) || mx < 1) return null;
    const { t, sub } = splitName(String(name));
    const id = `${ip}:${port}`;
    return { id, ip, pl, mx, raw: String(name), t, sub, ver: String(ver), pw: !!pw, pol: POL_RE.test(String(name)), col: PAL[hash(t) % PAL.length], live: 0 };
  }

  const localServer = () => ({ id: LOCAL, ip: "127.0.0.1", pl: 0, mx: 0, raw: "Serwer testowy na tym komputerze", t: "Lokalny serwer testowy", sub: "Serwer testowy na tym komputerze", ver: "1.6", pw: false, col: "#8a2be2", live: 0, pinned: true });
  function ghost(id, name) {
    const nm = String(name || "").trim();
    const { t, sub } = nm ? splitName(nm) : { t: id, sub: "" };
    return { id, ip: id.split(":")[0], pl: 0, mx: 0, raw: nm || id, t, sub, ver: "", pw: false, col: PAL[hash(t) % PAL.length], live: 0, ghost: true };
  }
  const initials = s => { const w = String(s).replace(/[^\p{L}\p{N} _]/gu, " ").replace(/_/g, " ").trim().split(/\s+/).filter(Boolean); if (!w.length) return "?"; return (w.length > 1 ? w[0][0] + w[1][0] : w[0].slice(0, 2)).toUpperCase(); };
  const LOGO_RE = /^\/logo\/[0-9a-f]{24}\.png$/;
  const sq = s => {
    const p = s.pinned ? "" : st.logoMap.get(s.id);
    if (p) {
      const d = st.logoImg.get(p);
      if (d) return `<span class="sq lg"><img src="${d}" alt=""></span>`;
      if (d === undefined && st.logoImg.size < 200) { st.logoImg.set(p, ""); send("acct_avatar", p); }
    }
    return `<span class="sq"${p ? ` data-lg="${p}"` : ""} style="background:${s.col}">${s.pinned ? ic("home") : esc(initials(s.t))}</span>`;
  };
  const srv = id => st.byId.get(id) || st.ghosts.get(id);
  const isBot = id => st.bots.has(id);
  const isDown = id => st.down.has(id);
  const fresh = s => !!s.live && Date.now() - s.live < 60000;
  const forkState = id => st.fork.has(id) ? "yes" : st.noFork.has(id) ? "no" : "wait";
  const isFav = id => st.favs.some(f => f[0] === id);
  const connOf = id => { const fp = st.fork.get(id); return fp ? `${id.split(":")[0]}:${fp}` : ""; };

  function idForConn(addr) {
    if (!addr) return "";
    for (const [id] of st.fork) if (connOf(id) === addr) return id;
    const r = st.recent.find(x => x[3] === addr && x[0] !== addr);
    return r ? r[0] : addr;
  }
  const recentId = r => r[0] !== r[3] ? r[0] : idForConn(r[3]) || r[0];
  const curId = () => st.connected ? idForConn(st.address) : "";
  const here = id => !!id && st.connected && curId() === id;
  const rank = s => (s.pinned ? -1 : 0) + (isBot(s.id) ? 1 : 0) + (isDown(s.id) ? 2 : 0);

  const alias = { busy: "", conn: "", next: [], tried: new Set() };
  function aliasNext() {
    if (alias.busy || st.add.busy) return;
    if (alias.next.length) {
      alias.busy = alias.next.shift();
      send("probe_one", alias.busy);
      return;
    }
    alias.conn = "";
    const list = [];
    if (st.connected && st.address) list.push(st.address);
    for (const r of st.recent) if (r[0] === r[3]) list.push(r[3]);
    for (const conn of list) {
      if (alias.tried.has(conn) || !ID_RE.test(conn) || idForConn(conn) !== conn || st.fork.has(conn) || st.byId.has(conn)) continue;
      alias.tried.add(conn);
      const i = conn.lastIndexOf(":"), port = Number(conn.slice(i + 1));
      const ids = [port - 1, port + 1].filter(x => x >= 1 && x <= 65412).map(x => `${conn.slice(0, i)}:${x}`).filter(x => ID_RE.test(x));
      if (!ids.length) continue;
      alias.conn = conn;
      alias.busy = ids[0];
      alias.next = ids.slice(1);
      send("probe_one", alias.busy);
      return;
    }
  }

  function rebuildGhosts() {
    st.ghosts = new Map();
    for (const [id, name] of st.favs) if (!st.byId.has(id)) st.ghosts.set(id, ghost(id, name));
    for (const r of st.recent) { const id = recentId(r); if (!st.byId.has(id) && !st.ghosts.has(id)) st.ghosts.set(id, ghost(id, r[1])); }
  }

  function draw(cv, seedKey, c) {
    if (!cv) return;
    const r = cv.getBoundingClientRect(), dpr = Math.min(2, devicePixelRatio || 1);
    if (!r.width || !r.height) return;
    cv.width = Math.round(r.width * dpr); cv.height = Math.round(r.height * dpr);
    const x = cv.getContext("2d"), W = r.width, H = r.height;
    x.scale(dpr, dpr);
    let seed = hash(seedKey);
    const R = () => { seed |= 0; seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
    x.fillStyle = "#0d0f12"; x.fillRect(0, 0, W, H);
    const coast = W * (0.55 + R() * 0.25);
    x.fillStyle = "#0a1520"; x.beginPath(); x.moveTo(coast, 0);
    for (let y = 0; y <= H; y += Math.max(6, H / 24)) x.lineTo(coast + Math.sin(y / (H / 6) + R() * 2) * W * 0.03 + R() * W * 0.012 + y * 0.18, y);
    x.lineTo(W, H); x.lineTo(W, 0); x.fill();
    const ang = R() * 0.5 - 0.25, step = (26 + R() * 18) * W / 900;
    x.save(); x.translate(W / 2, H / 2); x.rotate(ang); x.translate(-W, -H);
    for (let k = 0; k < 2; k++) for (let p = 0; p < W * 2.2; p += step * (0.6 + R() * 0.9)) {
      x.beginPath(); const major = R() < 0.12; x.lineWidth = major ? Math.max(1.2, 2.4 * W / 900) : Math.max(.5, .8 * W / 900);
      x.strokeStyle = major ? c + "70" : "rgba(255,255,255,.07)";
      if (k === 0) { x.moveTo(p, 0); x.lineTo(p + R() * 16 - 8, H * 2); } else { x.moveTo(0, p); x.lineTo(W * 2, p + R() * 16 - 8); }
      x.stroke();
    }
    x.restore();
    const dots = Math.round(W * H / 600);
    for (let k = 0; k < dots; k++) {
      const px = R() * W, py = R() * H; if (px > coast + py * 0.18 + W * 0.02) continue;
      x.fillStyle = R() < 0.18 ? c : R() < 0.5 ? "rgba(255,214,150,.55)" : "rgba(255,255,255,.35)";
      const z = R() < 0.06 ? 2 : 1; x.fillRect(px, py, z, z);
    }
    const g = x.createRadialGradient(W * 0.72, H * 0.35, 4, W * 0.72, H * 0.35, W * 0.55);
    g.addColorStop(0, c + "40"); g.addColorStop(1, "rgba(0,0,0,0)"); x.fillStyle = g; x.fillRect(0, 0, W, H);
  }

  let zoom = 1;
  const tipBox = document.createElement("div");
  tipBox.className = "tipbox";
  tipBox.hidden = true;
  document.body.appendChild(tipBox);
  let tipFor = null;
  function hideTip() { tipFor = null; tipBox.classList.remove("on"); tipBox.hidden = true; }
  function showTip(el) {
    const text = el.dataset.tip;
    if (!text) return;
    tipFor = el;
    tipBox.textContent = text;
    tipBox.hidden = false;
    tipBox.style.transform = `scale(${zoom})`;
    const r = el.getBoundingClientRect(), w = tipBox.offsetWidth * zoom, h = tipBox.offsetHeight * zoom, gap = 8 * zoom;
    const x = Math.max(8, Math.min(innerWidth - w - 8, r.left + r.width / 2 - w / 2));
    const y = r.top - gap - h >= 8 ? r.top - gap - h : Math.min(innerHeight - h - 8, r.bottom + gap);
    tipBox.style.left = `${Math.round(x)}px`;
    tipBox.style.top = `${Math.round(y)}px`;
    tipBox.classList.add("on");
  }
  document.addEventListener("mouseover", e => {
    const t = e.target.closest && e.target.closest(".tip[data-tip]");
    if (t) { if (t !== tipFor) showTip(t); }
    else if (tipFor) hideTip();
  });
  document.addEventListener("scroll", () => { if (tipFor) hideTip(); }, true);
  document.addEventListener("mousedown", () => { if (tipFor) hideTip(); }, true);

  function fit() {
    const W = innerWidth, H = innerHeight;
    zoom = Math.max(0.8, Math.min(H / 1000, W / 1500));
    const s = $("stage");
    s.style.width = `${W / zoom}px`;
    s.style.height = `${H / zoom}px`;
    s.style.transform = zoom === 1 ? "" : `scale(${zoom})`;
  }

  function curServer() {
    const id = curId();
    return id ? srv(id) || null : null;
  }

  function curTitle() {
    const s = curServer();
    return s ? s.t : st.server || st.address || "Serwer";
  }

  function renderTop() {
    document.body.classList.toggle("ingame", st.connected);
    $("app").classList.toggle("solid", !(st.connected && st.tab === "game"));
    $("beta").hidden = !st.custom;
    $("ver").textContent = st.custom ? `CM Turbo ${st.custom}` : st.version;
    paintAcct();
    for (const b of document.querySelectorAll(".tabs [data-tab]")) {
      if (b.dataset.tab === "game") b.hidden = !st.connected;
      if (b.dataset.tab === st.tab) b.setAttribute("aria-current", "page"); else b.removeAttribute("aria-current");
    }
    $("tstat").hidden = !st.connected;
    paintStats();
    tickClock();
    moveTabInd();
  }

  const AV_RE = /^\/avatar\/\d{1,15}\/(?:a_)?[0-9a-f]{32}\.png$/;
  function avatarHtml(u) {
    const src = u.avatar && st.avatars.get(u.avatar);
    return src ? `<span class="sq av"><img src="${esc(src)}" data-av="${esc(u.avatar)}" alt=""></span>` : `<span class="sq av" style="background:${PAL[hash(u.login) % PAL.length]}">${esc(initials(u.name))}</span>`;
  }

  document.addEventListener("error", e => {
    const t = e.target;
    if (!t || t.tagName !== "IMG" || !t.dataset.av || !st.avatars.get(t.dataset.av)) return;
    st.avatars.set(t.dataset.av, "");
    acctSig = "";
    paintAcct();
    if (st.menu) renderSide();
  }, true);

  let acctSig = "";
  function paintAcct() {
    const b = $("acct"), me = st.acct && st.acct.me;
    const html = me ? `${avatarHtml(me)}<b>${esc(me.name)}</b>` : `${ic("user")}Zaloguj się`;
    if (html === acctSig) return;
    acctSig = html;
    b.innerHTML = html;
    b.title = me ? "Konto CM Launchera" : "Zaloguj się przez Discord w CM Launcherze";
    b.classList.toggle("in", !!me);
  }

  function friendPlace(f) {
    if (f.state === "off") return { cls: "", txt: "Niedostępny" };
    if (f.server === "private") return { cls: "g", txt: "Gra na prywatnym serwerze" };
    if (f.server) { const s = srv(f.server); return { cls: "g", txt: `Gra na ${s ? s.t : f.server}`, id: s ? s.id : "" }; }
    return { cls: "", txt: f.state === "away" ? "Zaraz wraca" : "W launcherze" };
  }

  function friendsHtml() {
    const a = st.acct;
    if (!a || !a.me) return `<h4>Znajomi</h4><p class="fnote">Po zalogowaniu przez Discord zobaczysz tu znajomych i serwery, na których grają.</p>`;
    const rank = f => f.state === "off" ? 2 : f.server ? 0 : 1;
    const on = a.friends.filter(f => f.state !== "off").sort((x, y) => rank(x) - rank(y) || x.name.localeCompare(y.name, "pl"));
    const off = a.friends.length - on.length;
    let out = `<h4>Znajomi<span>${on.length ? `${on.length} z ${a.friends.length}` : ""}</span></h4>`;
    for (const f of on.slice(0, 8)) {
      const p = friendPlace(f);
      out += `<button class="srv fr" ${p.id ? `data-open="${esc(p.id)}"` : "disabled"}>${avatarHtml(f)}<span style="min-width:0"><b>${esc(f.name)}</b><small>${p.cls ? `<span class="g">${esc(p.txt)}</span>` : esc(p.txt)}</small></span></button>`;
    }
    if (on.length > 8) out += `<p class="fnote">I jeszcze ${on.length - 8} ${plural(on.length - 8, "dostępny", "dostępnych", "dostępnych")}.</p>`;
    if (!a.friends.length) out += `<p class="fnote">Nie masz jeszcze znajomych. Dodasz ich w CM Launcherze.</p>`;
    else if (!on.length) out += `<p class="fnote">Nikt ze znajomych nie jest teraz dostępny.</p>`;
    else if (off) out += `<p class="fnote">Niedostępni: ${off}.</p>`;
    if (a.requests) out += `<p class="fnote">Zaproszenia do znajomych: ${a.requests}. Odpowiesz na nie w CM Launcherze.</p>`;
    return out;
  }

  const tsv = s => String(s ?? "").replace(/[\t\n\r]/g, " ");
  const pushed = new Set();
  function pushOnce(kind, id, name, conn, ts) {
    const key = `${kind}|${id}|${ts}`;
    if (pushed.has(key) || pushed.size > 400) return;
    pushed.add(key);
    send("acct_push", [kind, id, tsv(name), conn, String(ts)].join("\t"));
  }
  function syncLists(d) {
    const uid = String(d.me.id);
    const aF = d.favs.slice(0, 50), aR = d.recent.slice(0, 12);
    let favs = st.favs;
    const other = st.syncUid && st.syncUid !== uid;
    if (other) {
      favs = aF;
      st.syncUid = uid;
      send("acct_uid", uid);
    } else if (st.syncUid !== uid) {
      favs = [...st.favs];
      for (const f of aF) if (!favs.some(x => x[0] === f[0])) favs.push(f);
      for (const f of st.favs) if (!aF.some(x => x[0] === f[0])) pushOnce("fav", f[0], f[1], "", 0);
      st.syncUid = uid;
      send("acct_uid", uid);
    } else if (Date.now() - st.favAt > 8000) favs = aF;
    const m = new Map();
    for (const r of [...(other ? [] : st.recent), ...aR]) { const o = m.get(r[0]); if (!o || r[2] > o[2]) m.set(r[0], r); }
    const recent = [...m.values()].sort((x, y) => y[2] - x[2]).slice(0, 12);
    for (const r of recent) if (!aR.some(x => x[0] === r[0])) pushOnce("recent", r[0], r[1], r[3], r[2]);
    favs = favs.slice(0, 50);
    const sig = l => l.map(x => x.join("\t")).join("\n");
    if (sig(favs) === sig(st.favs) && sig(recent) === sig(st.recent)) return;
    st.favs = favs;
    st.recent = recent;
    send("lists_set", [...favs.map(f => `F\t${f[0]}\t${tsv(f[1])}`), ...recent.map(r => `R\t${r[0]}\t${tsv(r[1])}\t${r[2]}\t${r[3]}`)].join("\n"));
    rebuildGhosts();
    listSig = "";
  }

  function cleanUser(u) {
    if (!u || typeof u !== "object" || !Number.isSafeInteger(u.id) || u.id <= 0 || typeof u.login !== "string") return null;
    const avatar = typeof u.avatar === "string" && AV_RE.test(u.avatar) ? u.avatar : "";
    return { id: u.id, login: u.login.slice(0, 32), name: String(u.name || u.login).slice(0, 32), avatar };
  }

  function setAccount(d) {
    const me = d && cleanUser(d.me);
    if (!me) { if (st.acct) { st.acct = null; acctSig = ""; paintAcct(); renderSide(); } return; }
    const friends = (Array.isArray(d.friends) ? d.friends : []).slice(0, 300).map(f => { const u = cleanUser(f); return u && { ...u, state: ["on", "away"].includes(f.state) ? f.state : "off", server: f.server === "private" || (typeof f.server === "string" && ID_RE.test(f.server)) ? f.server : "" }; }).filter(Boolean);
    const favs = (Array.isArray(d.favs) ? d.favs : []).filter(f => Array.isArray(f) && typeof f[0] === "string" && ID_RE.test(f[0])).map(f => [f[0], String(f[1] ?? "").slice(0, 80)]);
    const recent = (Array.isArray(d.recent) ? d.recent : []).filter(r => Array.isArray(r) && typeof r[0] === "string" && ID_RE.test(r[0])).map(r => [r[0], String(r[1] ?? "").slice(0, 80), Number.isInteger(r[2]) ? r[2] : 0, typeof r[3] === "string" && ID_RE.test(r[3]) ? r[3] : r[0]]);
    st.acct = { me, friends, requests: Number.isInteger(d.requests) && d.requests > 0 ? Math.min(d.requests, 99) : 0 };
    for (const u of [me, ...friends.filter(f => f.state !== "off").slice(0, 40)]) if (u.avatar && !st.avatars.has(u.avatar)) { st.avatars.set(u.avatar, ""); send("acct_avatar", u.avatar); }
    syncLists({ me, favs, recent });
    paintAcct();
    if (st.menu) rerender();
  }

  function paintStats() {
    const p = $("tPing"), f = $("tFps"), ping = st.ping >= 0 ? String(st.ping) : "-", fps = st.fps >= 0 ? String(st.fps) : "-";
    if (p.textContent !== ping) p.textContent = ping;
    if (f.textContent !== fps) f.textContent = fps;
    const lvl = st.ping > 250 ? "bad" : st.ping > 120 ? "warn" : "";
    if (p.parentNode.dataset.lvl !== lvl) p.parentNode.dataset.lvl = lvl;
  }

  let clockT = 0;
  function tickClock() {
    clearTimeout(clockT);
    if (!st.menu) return;
    const now = new Date(), txt = `${now.getHours()}:${String(now.getMinutes()).padStart(2, "0")}`, c = $("clock");
    if (c.textContent !== txt) c.textContent = txt;
    clockT = setTimeout(tickClock, 60000 - now.getSeconds() * 1000 - now.getMilliseconds() + 50);
  }

  let indAt = "";
  function moveTabInd() {
    const ind = $("tabInd"), b = document.querySelector(`.tabs [data-tab="${st.tab}"]`);
    if (ind) ind.classList.toggle("gone", !b);
    if (!ind || !b || b.hidden || !st.menu) return;
    const at = `${b.offsetLeft}:${b.offsetWidth}`;
    if (at === indAt) return;
    const first = !indAt;
    indAt = at;
    ind.classList.toggle("now", first);
    ind.style.transform = `translateX(${b.offsetLeft}px) scaleX(${b.offsetWidth / 100})`;
  }

  function lstatHtml() {
    const l = st.launcher;
    if (!l) return "";
    return `Z CM Launchera korzysta teraz <b>${l.active}</b> ${plural(l.active, "osoba", "osoby", "osób")}, ${l.playing ? `<b>${l.playing}</b> z nich ${plural(l.playing, "gra", "grają", "gra")} na serwerach.` : "nikt z nich teraz nie gra."}`;
  }

  function cmlServers() {
    const out = [];
    for (const id of st.fork.keys()) { const s = srv(id) || (id === LOCAL ? localServer() : ghost(id, "")); out.push(s); }
    return out.sort((a, b) => (a.pinned ? -1 : 0) - (b.pinned ? -1 : 0) || (isDown(a.id) ? 1 : 0) - (isDown(b.id) ? 1 : 0) || b.pl - a.pl || a.t.localeCompare(b.t, "pl"));
  }
  const favServers = () => st.favs.map(f => srv(f[0])).filter(Boolean).sort((a, b) => rank(a) - rank(b) || b.pl - a.pl || a.t.localeCompare(b.t, "pl"));
  const recentServers = () => [...new Set(st.recent.map(recentId))].map(srv).filter(Boolean);
  const allServers = () => st.servers.filter(s => !s.pinned || st.fork.has(s.id));

  function navCount(sc) {
    if (sc === "add") return 0;
    if (sc === "cml") return st.fork.size;
    if (sc === "fav") return favServers().length;
    if (sc === "recent") return recentServers().length;
    return st.servers.filter(s => !s.pinned).length;
  }

  function renderSide() {
    const cur = sc => st.tab === "srv" && (sc === "home" ? st.view === "home" : st.view === "list" && st.scope === sc) ? 'aria-current="true"' : "";
    const nav = sc => { const n = navCount(sc); return `<button class="nav" data-nav="${sc}" ${cur(sc)}>${ic(SCOPES[sc].ic)}${SCOPES[sc].t === "Ostatnio grane" ? "Ostatnie" : SCOPES[sc].t}<span>${n || ""}</span></button>`; };
    let extra = "";
    if (st.connected) {
      const s = curServer();
      extra = `<h4>Teraz</h4><button class="srv" data-tab="game" ${st.tab === "game" ? 'aria-current="true"' : ""}>${s ? sq(s) : `<span class="sq" style="background:#8a2be2">${ic("play")}</span>`}<span style="min-width:0"><b>${esc(curTitle())}</b><small><span class="g">Grasz tutaj</span></small></span></button>`;
    }
    const html = `<button class="nav" data-nav="home" ${cur("home")}>${ic("home")}Strona główna</button>
      <h4>Serwery</h4>${nav("cml")}${nav("fav")}${nav("recent")}${nav("all")}
      ${extra}
      ${friendsHtml()}
      <div class="sbot">${st.update ? `<p class="upd">${ic("up")}<span>Jest nowa wersja CM Turbo <b>${esc(st.update)}</b>. Zamknij grę, a CM Launcher zainstaluje ją sam.</span></p>` : ""}<p class="lstat" id="lstat">${lstatHtml()}</p>
      <div class="sact">
        <button class="nav" data-act="console" ${st.con.open ? 'aria-pressed="true"' : ""}>${ic("term")}Konsola</button>
        <button class="nav" data-act="settings" ${st.tab === "set" ? 'aria-current="true"' : ""}>${ic("cog")}Ustawienia</button>
        <button class="nav quit" data-ask="quit">${ic("power")}Wyjdź z gry</button>
      </div>
      <p class="fan">Projekt fanowski, który bazuje na oryginalnym Multi Theft Auto (MTA).</p></div>`;
    const side = $("side");
    if (side._h !== html) { side.innerHTML = html; side._h = html; }
  }

  function filtered() {
    const q = st.q.trim().toLowerCase();
    const match = s => !q || s.raw.toLowerCase().includes(q) || s.t.toLowerCase().includes(q) || s.id.includes(q);
    if (st.scope === "fav") return favServers().filter(match);
    if (st.scope === "recent") return recentServers().filter(match);
    const base = st.scope === "cml" ? cmlServers() : allServers();
    const a = base.filter(s => s.pinned || (match(s) && (!st.free || s.pl < s.mx) && (!st.open || !s.pw) && (!st.pol || s.pol)));
    const { k, d } = st.sort;
    a.sort((x, y) => rank(x) - rank(y) || (k === "t" ? d * x.t.localeCompare(y.t, "pl") : d * (x.pl - y.pl) || y.mx - x.mx));
    return a;
  }

  function goBtn(s) {
    if (here(s.id)) return `<button class="go live" data-tab="game" tabindex="-1">${ic("clock")}W grze</button>`;
    const f = forkState(s.id);
    if (st.busy === `c:${s.id}`) return `<button class="go" disabled aria-busy="true" tabindex="-1"><span class="spin"></span>Łączę</button>`;
    return `<button class="go" data-connect="${esc(s.id)}" tabindex="-1">${ic("play")}Graj</button>`;
  }

  const favBtn = s => `<button class="fav" data-fav="${esc(s.id)}" aria-pressed="${isFav(s.id)}" aria-label="${isFav(s.id) ? "Usuń z ulubionych" : "Dodaj do ulubionych"}" title="${isFav(s.id) ? "Usuń z ulubionych" : "Dodaj do ulubionych"}" tabindex="-1">${ic("star")}</button>`;

  function plCell(s) {
    if (s.pinned) return `<div class="pl stale">Na tym komputerze</div>`;
    if (s.ghost) return `<div class="pl stale">Brak na liście</div>`;
    if (isDown(s.id)) return `<div class="pl off">Brak połączenia</div>`;
    const pct = Math.min(100, Math.round(s.pl / Math.max(1, s.mx) * 100));
    return `<div class="pl${fresh(s) ? "" : " stale"}">${s.pl}<span> / ${s.mx}</span></div><div class="bar${s.pl >= s.mx ? " full" : ""}"><i style="width:${Math.max(2, pct)}%"></i></div>`;
  }

  function rowHtml(s) {
    const f = forkState(s.id);
    return `<div class="row${s.pinned ? " pin" : ""}${isDown(s.id) || s.ghost ? " dead" : ""}" role="button" tabindex="0" data-open="${esc(s.id)}" style="--acc:${s.col}">
      <div class="rlogo">${sq(s)}</div>
      <div class="rt"><b>${esc(s.t)}</b><small>${esc(s.sub || s.raw)}</small>
        <div class="flags"><span>${esc(s.id)}</span>${f === "yes" ? `<span class="cm">${ic("plug")}CM Turbo</span>` : ""}${isBot(s.id) ? `<span class="bot">${ic("alert")}Możliwe boty</span>` : ""}${s.pw ? `<span>${ic("lock")}Hasło</span>` : ""}${here(s.id) ? `<span class="live">Grasz tutaj</span>` : ""}</div></div>
      <div>${plCell(s)}</div>
      <div class="ract">${favBtn(s)}${goBtn(s)}</div></div>`;
  }

  function patchRows(list, show, rerender) {
    if (!list) return;
    const rows = list.querySelectorAll(".row[data-open]");
    if (rows.length !== show.length || [...rows].some((r, i) => r.dataset.open !== show[i].id)) { rerender(); return; }
    show.forEach((s, i) => {
      const r = rows[i], html = rowHtml(s);
      if (r._h === html) return;
      const t = document.createElement("template");
      t.innerHTML = html.trim();
      const n = t.content.firstElementChild;
      if (!n || n.children.length !== r.children.length) { if (!r.contains(document.activeElement)) { r.replaceWith(n); n._h = html; } return; }
      for (const a of ["class", "style"]) if (r.getAttribute(a) !== n.getAttribute(a)) r.setAttribute(a, n.getAttribute(a) || "");
      [...n.children].forEach((c, k) => {
        const o = r.children[k];
        if (o.outerHTML === c.outerHTML) return;
        if (o.contains(document.activeElement)) return;
        o.replaceWith(c.cloneNode(true));
      });
      r._h = html;
    });
  }

  function emptyFor(scope) {
    if (scope === "fav") return `<div class="empty"><b>Nie masz jeszcze ulubionych serwerów</b>Kliknij gwiazdkę przy serwerze, żeby go tu dodać.</div>`;
    if (scope === "recent") return `<div class="empty"><b>Tu pojawią się serwery, na których zagrasz</b>CM Turbo zapamięta każdy serwer, na który wejdziesz.</div>`;
    if (scope === "cml") {
      if (st.probing) return `<div class="empty"><b>Sprawdzam serwery z listy</b>Szukam serwerów, które obsługują CM Turbo. To trwa kilka sekund.</div>`;
      return `<div class="empty"><b>Żaden serwer z listy nie obsługuje teraz CM Turbo</b>Na pozostałe serwery wejdziesz zwykłym MTA przez CM Launcher.<br><button class="btn btn-gh" data-reprobe>Sprawdź ponownie</button></div>`;
    }
    return `<div class="empty"><b>Nic nie pasuje</b>Zmień wyszukiwanie albo wyłącz któryś filtr.</div>`;
  }

  let listSig = "";
  const IP4_RE = /^(25[0-5]|2[0-4]\d|1?\d?\d)(\.(25[0-5]|2[0-4]\d|1?\d?\d)){3}$/;
  let addSig = "";
  function renderAdd(fresh) {
    const v = $("vList"), a = st.add, S = SCOPES.add;
    const ipEl = $("addIp"), portEl = $("addPort");
    if (ipEl && portEl && !a.busy) { a.ip = ipEl.value.slice(0, 15); a.port = portEl.value.slice(0, 5); }
    const sig = JSON.stringify([a.res, a.busy, a.id, a.fport, [...st.manual], st.byId.size]);
    if (!fresh && sig === addSig && ipEl && v.contains(ipEl)) return;
    addSig = sig;
    listSig = "";
    const id = `${a.ip}:${a.port}`;
    let res = "";
    if (a.res === "yes") res = `<div class="addres ok">${ic("check")}<div><b>Serwer obsługuje CM Turbo</b>Dodałem go do ulubionych i do listy Serwerów z CM Turbo.</div><button class="btn btn-acc sm" data-connect="${esc(a.id)}">${ic("play")}Graj</button></div>`;
    else if (a.res === "manual") res = `<div class="addres ok">${ic("check")}<div><b>Dodano do ulubionych</b>Serwer jest w ulubionych i w Serwerach z CM Turbo.</div><button class="btn btn-acc sm" data-connect="${esc(a.id)}">${ic("play")}Graj</button></div>`;
    else if (a.res === "err") res = `<div class="addres bad">${ic("lock")}<div><b>Zły adres</b>Wpisz adres IP w postaci 1.2.3.4 i port od 1 do 65412.</div></div>`;
    v.innerHTML = `<div class="tools"><div class="trow"><h3>${S.t}</h3><button class="lnk" data-nav="cml">${ic("back")}Serwery z CM Turbo</button></div><p class="lsub">${S.d}</p></div>
      <form class="addf" id="addForm" autocomplete="off" novalidate>
        <label><span>Adres IP</span><input class="inp" id="addIp" maxlength="15" inputmode="decimal" spellcheck="false" placeholder="127.0.0.1" value="${esc(a.ip)}" ${a.busy ? "disabled" : ""}></label>
        <label><span>Port gry</span><input class="inp port" id="addPort" maxlength="5" inputmode="numeric" spellcheck="false" value="${esc(a.port)}" ${a.busy ? "disabled" : ""}></label>
        <button class="btn btn-acc" type="submit" ${a.busy ? "disabled aria-busy=\"true\"" : ""}>${a.busy ? '<span class="spin"></span>Sprawdzam' : `${ic("plus")}Sprawdź i dodaj`}</button>
      </form>
      ${res}
      <p class="addhint">Wpisz ten sam port, co w zwykłym MTA, na przykład 22003.</p>
      ${st.manual.size ? `<h3 class="addh">Dodane ręcznie</h3><div class="addlist">${[...st.manual].map(([id, fp]) => { const s = srv(id); return `<div class="addrow"><div><b>${esc(s && s.t !== id ? s.t : id)}</b><small>${esc(id)}</small></div><button class="btn btn-acc sm" data-connect="${esc(id)}">${ic("play")}Graj</button><button class="btn btn-gh sm" data-mdel="${esc(id)}">Usuń</button></div>`; }).join("")}</div>` : ""}`;
    if (fresh) enterList();
    if (!a.busy && !a.res) setTimeout(() => { const i = $("addIp"); if (i && document.activeElement !== i) i.focus(); }, 30);
  }

  function addSubmit() {
    const a = st.add;
    if (a.busy) return;
    if (alias.busy) { clearTimeout(addSubmit.t); addSubmit.t = setTimeout(addSubmit, 700); return; }
    a.ip = ($("addIp")?.value || "").trim();
    a.port = ($("addPort")?.value || "").trim();
    const port = Number(a.port);
    if (!IP4_RE.test(a.ip) || !/^\d{1,5}$/.test(a.port) || port < 1 || port > 65412) { a.res = "err"; sfx.play("error"); renderAdd(); return; }
    a.id = `${a.ip}:${port}`;
    a.res = null;
    a.busy = a.id;
    send("probe_one", a.id);
    renderAdd();
  }

  function saveManual(id, fp) {
    st.manual.set(id, fp);
    st.fork.set(id, fp);
    st.noFork.delete(id);
    st.miss.delete(id);
    send("manual_set", `${id}\t${fp}`);
    if (!isFav(id)) { st.favs = [[id, id], ...st.favs].slice(0, 50); st.favAt = Date.now(); send("fav", `${id}\t${id}`); }
    rebuildGhosts();
  }

  function renderList(keepScroll, fresh) {
    if (st.scope === "add") { renderAdd(fresh); return; }
    addSig = "";
    const v = $("vList"), sc = v.scrollTop;
    const a = filtered(), show = a.slice(0, st.shown), sorted = st.scope === "cml" || st.scope === "all";
    const sortB = (k, label) => `<button data-sort="${k}" ${st.sort.k === k ? `aria-sort="${st.sort.d > 0 ? "ascending" : "descending"}"` : ""}>${label}</button>`;
    const others = st.servers.filter(s => !s.pinned);
    let body;
    if (st.loading && !others.length && sorted) body = Array.from({ length: 6 }, () => `<div class="row skel"><div class="rlogo"></div><div><i class="s" style="width:40%"></i><i class="s" style="width:70%;margin-top:8px;height:10px"></i></div><div><i class="s" style="width:60%"></i></div><div></div></div>`).join("");
    else if (!others.length && st.listErr && st.scope === "all") body = `<div class="empty"><b>Nie udało się pobrać listy serwerów</b>Sprawdź połączenie z internetem.<br><button class="btn btn-gh" data-reload>Spróbuj ponownie</button></div>`;
    else if (!show.length) body = st.q.trim() || (sorted && (st.free || st.open || st.pol)) ? emptyFor("") : emptyFor(st.scope);
    else body = show.map(rowHtml).join("");
    const total = a.filter(s => !s.pinned).length;
    const count = total ? `Pokazano ${Math.min(st.shown, total)} z ${total}` : "";
    const note = st.scope === "cml" && st.probing && st.fork.size ? ", sprawdzam kolejne" : st.listErr && others.length ? ", nie udało się odświeżyć" : "";
    const sig = JSON.stringify([others.length, st.scope, st.free, st.open, st.pol, st.q, st.sort, st.shown, st.busy, st.connected, st.address, st.listErr, st.loading, st.probing, st.fork.size, st.noFork.size, st.favs, st.recent.map(r => r[0]), [...st.bots], [...st.down]]);
    if (sig === listSig && v.firstChild) { patchRows($("list"), show, () => { listSig = ""; renderList(true); }); return; }
    listSig = sig;
    const S = SCOPES[st.scope];
    v.innerHTML = `<div class="tools">
        <div class="trow"><h3>${S.t}</h3><span class="count" id="listCount">${count}${note}</span>${st.scope === "cml" ? `<button class="lnk" data-reprobe ${st.probing ? "disabled" : ""}>${ic("refresh")}${st.probing ? "Sprawdzam" : "Sprawdź ponownie"}</button><button class="lnk" data-nav="add">${ic("plus")}Dodaj serwer</button>` : ""}</div>
        <p class="lsub">${S.d}</p>
        <label class="search">${ic("search")}<input id="q" type="search" placeholder="Nazwa, IP albo port" value="${esc(st.q)}" autocomplete="off" spellcheck="false" aria-label="Szukaj serwera"></label>
        ${sorted ? `<button class="tg" data-t="free" aria-pressed="${st.free}"><span class="bx"></span>Wolne miejsca</button>
        <button class="tg" data-t="open" aria-pressed="${st.open}"><span class="bx"></span>Bez hasła</button>
        <button class="tg" data-t="pol" aria-pressed="${st.pol}"><span class="bx"></span>Tylko polskie</button>` : ""}
      </div>
      <div class="lhead"><span></span>${sorted ? `${sortB("t", "Serwer")}${sortB("pl", "Gracze")}` : "<span>Serwer</span><span>Gracze</span>"}<span></span></div>
      <div class="list" id="list">${body}</div>
      ${a.length > st.shown ? `<div class="more"><button class="btn btn-gh" data-more>Pokaż kolejne ${PAGE}</button></div>` : ""}`;
    if (fresh) enterList();
    if (keepScroll) v.scrollTop = sc;
    bindSearch();
  }

  let enterT = 0;
  function enterList() {
    const list = $("list");
    if (!list) return;
    list.querySelectorAll(".row").forEach((r, i) => { if (i < 5) r.style.setProperty("--i", i); });
    list.classList.add("enter");
    clearTimeout(enterT);
    enterT = setTimeout(() => { const l = $("list"); if (l) l.classList.remove("enter"); }, 600);
  }

  function saveFilter() {
    clearTimeout(saveFilter.t);
    saveFilter.t = setTimeout(() => send("list_filter", `${st.free ? "f" : ""}${st.open ? "o" : ""}${st.pol ? "p" : ""}\t${st.keepQ.replace(/[\t\r\n]/g, " ").slice(0, 60)}`), 800);
  }

  function bindSearch() {
    const q = $("q");
    if (!q) return;
    q.addEventListener("input", e => {
      clearTimeout(q._t);
      const val = e.target.value;
      q._t = setTimeout(() => { st.q = val; if (st.scope === "cml" || st.scope === "all") { st.keepQ = val.slice(0, 60); saveFilter(); } st.shown = PAGE; renderList(true); const n = $("q"); if (n) { n.focus(); n.setSelectionRange(val.length, val.length); } }, 150);
    });
  }

  function when(sec) {
    if (!sec) return "";
    const d = new Date(sec * 1000), now = new Date();
    const day = x => new Date(x.getFullYear(), x.getMonth(), x.getDate()).getTime();
    const diff = Math.round((day(now) - day(d)) / 86400000);
    if (diff <= 0) return `dziś o ${hhmm(d)}`;
    if (diff === 1) return `wczoraj o ${hhmm(d)}`;
    if (diff < 7) return `${diff} dni temu`;
    return `${String(d.getDate()).padStart(2, "0")}.${String(d.getMonth() + 1).padStart(2, "0")}`;
  }

  function forkLine(s) {
    const f = forkState(s.id);
    if (f === "yes") return "obsługuje CM Turbo";
    if (f === "no") return "nie obsługuje CM Turbo";
    return "sprawdzam, czy obsługuje CM Turbo";
  }

  function playBtn(s, cls) {
    const f = forkState(s.id);
    if (here(s.id)) return `<button class="play ${cls}" data-tab="game">${ic("play")}Wróć do gry</button>`;
    if (st.busy === `c:${s.id}`) return `<button class="play ${cls}" disabled aria-busy="true"><span class="spin"></span>Łączenie z serwerem</button>`;
    return `<button class="play ${cls}" data-connect="${esc(s.id)}">${ic("play")}${st.connected ? "Przejdź na ten serwer" : "Graj"}</button>`;
  }

  const favWide = s => `<button class="favb" data-fav="${esc(s.id)}" aria-pressed="${isFav(s.id)}">${ic("star")}${isFav(s.id) ? "W ulubionych" : "Dodaj do ulubionych"}</button>`;

  let homeSig = "";
  function renderHome(force) {
    const v = $("vHome");
    const lastR = st.recent[0];
    const last = lastR ? srv(recentId(lastR)) : null;
    const cml = cmlServers(), shownCml = cml.slice(0, 6), favs = favServers().slice(0, 5);
    const sig = JSON.stringify([st.nick, lastR, st.probing, cml.map(s => s.id), favs.map(s => s.id), st.connected, st.address, st.busy, st.listErr, st.loading, st.recent.length, st.fork.size, st.noFork.size, st.favs]);
    if (!force && sig === homeSig && v.firstChild) {
      patchRows($("homeCml"), shownCml, () => renderHome(true));
      patchRows($("homeFav"), favs, () => renderHome(true));
      const ps = $("contSub");
      if (ps && last) { const t = contSub(last); if (ps.textContent !== t) ps.textContent = t; }
      return;
    }
    homeSig = sig;
    const players = cml.filter(s => !s.pinned && !s.ghost).reduce((a, s) => a + s.pl, 0), real = cml.filter(s => !s.pinned).length;
    let sub;
    if (st.probing && !cml.length) sub = "Sprawdzam, które serwery z listy obsługują CM Turbo.";
    else if (real) sub = `CM Turbo działa teraz na ${real} ${real === 1 ? "serwerze" : "serwerach"} z listy, gra na nich ${players} ${plural(players, "osoba", "osoby", "osób")}.`;
    else if (cml.length) sub = "Na liście nie ma jeszcze serwerów z CM Turbo, ale działa twój lokalny serwer testowy.";
    else if (st.loading) sub = "Pobieram listę serwerów.";
    else sub = "Na razie żaden serwer z listy nie obsługuje CM Turbo.";
    const nick = st.nick ? `, <span>${esc(st.nick)}</span>` : "";
    const cmlBody = shownCml.length ? shownCml.map(rowHtml).join("") : st.probing || st.loading ? `<p class="hempty">Sprawdzam serwery z listy, to trwa kilka sekund.</p>` : `<p class="hempty">Żaden serwer z listy nie obsługuje teraz CM Turbo. <button class="lnk in" data-reprobe>Sprawdź ponownie</button></p>`;
    v.innerHTML = `<div class="home">
      <header class="hhead"><h1>${st.recent.length ? "Witaj ponownie" : "Witaj"}${nick}</h1><p>${sub}</p></header>
      ${last ? contHtml(last, lastR[2]) : ""}
      <section class="hsec"><div class="hsec-h"><h3>Serwery z CM Turbo</h3><span class="count">${cml.length ? `${cml.length} ${plural(cml.length, "serwer", "serwery", "serwerów")}` : ""}</span>${cml.length > shownCml.length ? `<button class="lnk" data-nav="cml">Pokaż wszystkie</button>` : `<button class="lnk" data-nav="all">Wszystkie serwery</button>`}</div>
        <div class="list" id="homeCml">${cmlBody}</div></section>
      <section class="hsec"><div class="hsec-h"><h3>Ulubione</h3><span class="count">${st.favs.length || ""}</span>${st.favs.length > favs.length ? `<button class="lnk" data-nav="fav">Pokaż wszystkie</button>` : ""}</div>
        <div class="list" id="homeFav">${favs.length ? favs.map(rowHtml).join("") : `<p class="hempty">Kliknij gwiazdkę przy serwerze, a pojawi się tutaj.</p>`}</div></section>
    </div>`;
    if (last) draw($("contCv"), last.id, last.col);
  }

  function contSub(s) {
    const pl = s.ghost ? "serwera nie ma teraz na liście" : s.pinned ? "serwer na tym komputerze" : isDown(s.id) ? "brak połączenia z serwerem" : `${s.pl} z ${s.mx} graczy`;
    return `${pl[0].toUpperCase()}${pl.slice(1)}, ${forkLine(s)}.`;
  }

  function contHtml(s, t) {
    return `<div class="cont" style="--acc:${s.col}"><canvas id="contCv"></canvas><div class="scrim"></div>
      <div class="cin"><div class="kick">${here(s.id) ? '<span class="g">Grasz tutaj teraz</span>' : `Ostatnio grane, ${esc(when(t))}`}</div>
        <div class="cname">${esc(s.t)}</div><div class="csub" id="contSub">${esc(contSub(s))}</div></div>
      <div class="cact">${playBtn(s, "md")}${favWide(s)}<button class="btn btn-gh" data-open="${esc(s.id)}">Szczegóły</button></div></div>`;
  }

  function statsHtml(s, ids) {
    const dn = isDown(s.id);
    return `<div class="hstats"><div><b id="${ids}Pl">${dn ? "-" : s.pl}</b><span>graczy teraz</span></div><div><b id="${ids}Max">${s.mx}</b><span>miejsc</span></div><div><b id="${ids}Free">${dn ? "-" : Math.max(0, s.mx - s.pl)}</b><span>wolnych</span></div></div>`;
  }

  function copyBtn(id) {
    return `<div class="chip">${esc(id)}<button data-copy="${esc(id)}" aria-label="Kopiuj adres" title="Kopiuj adres">${ic("copy")}</button></div>`;
  }

  function renderGame() {
    const v = $("vGame"), s = curServer();
    v.style.setProperty("--acc", s ? s.col : "#8a2be2");
    const id = curId() || st.address;
    const total = playTime(id, st.address);
    const kick = `Grasz teraz${st.since ? `, na serwerze od ${hhmm(st.since)}` : ""}${total ? `. Twój czas tutaj: ${total}` : ""}`;
    const html = `<div class="hero live"><div class="scrim"></div>
      <div class="hinfo"><div class="kick">${kick}</div>
        <div class="hname">${esc(curTitle())}</div><div class="hsub">${esc(s && s.sub ? s.sub : id)}</div>
        ${s && !s.pinned && !s.ghost ? "\u0001" : ""}</div>
      <div class="hbar"><button class="play" data-act="resume">${ic("play")}Wróć do gry</button>${copyBtn(id)}${s ? favWide(s) : ""}
        <button class="leave" data-ask="disconnect" ${st.busy === "disconnect" ? 'aria-busy="true"' : ""}>${st.busy === "disconnect" ? '<span class="spin"></span>' : ic("unplug")}Rozłącz</button></div></div>`;
    if (v._k === html && v.firstChild) { patchStats(); return; }
    v._k = html;
    v.innerHTML = html.replace("\u0001", () => statsHtml(s, "g"));
  }

  function playTime(id, alt) {
    const sec = (st.time && (st.time.get(id) || (alt ? st.time.get(alt) : 0))) || 0;
    if (sec < 60) return "";
    const h = Math.floor(sec / 3600), m = Math.floor(sec % 3600 / 60);
    return h ? `${h} godz. ${m} min` : `${m} min`;
  }

  function renderSrv() {
    const v = $("vSrv"), s = srv(st.cur) || (st.cur === LOCAL ? localServer() : null);
    const backLabel = st.from === "home" ? "Strona główna" : SCOPES[st.scope].t;
    if (!s) { v.innerHTML = `<div class="empty"><b>Tego serwera nie ma teraz na liście</b>Mógł się wyłączyć albo zmienić adres.<br><button class="btn btn-gh" data-back>Wróć</button></div>`; return; }
    v.style.setProperty("--acc", s.col);
    const f = forkState(s.id);
    let note = "";
    if (!here(s.id) && f === "wait") note = `<div class="hnote">Sprawdzam, czy serwer obsługuje CM Turbo. To trwa kilka sekund.</div>`;
    if (!note && isDown(s.id)) note = `<div class="hnote warn">Serwer nie odpowiada od kilku sprawdzeń. Może się restartować albo mieć awarię.</div>`;
    else if (!note && isBot(s.id)) note = `<div class="hnote warn">Administracja CM Launchera podejrzewa, że część graczy na tym serwerze to boty, więc liczba graczy może być zawyżona.</div>`;
    else if (!note && st.connected && !here(s.id) && f === "yes") note = `<div class="hnote">Przejście na ten serwer rozłączy cię z ${esc(curTitle())}.</div>`;
    const kick = s.pinned ? "Serwer na tym komputerze" : s.ghost ? "Serwera nie ma teraz na liście MTA" : `${isDown(s.id) ? '<span style="color:var(--bad-fg)">Brak połączenia</span>' : fresh(s) ? "Liczba graczy z ostatniego odświeżenia" : "Liczba graczy z listy MTA"}, wersja ${esc(s.ver)}${s.pw ? ", wymaga hasła" : ""}`;
    const html = `<div class="hero"><canvas id="heroCv"></canvas><div class="scrim"></div>
      <button class="back" data-back>${ic("back")}${esc(backLabel)}</button>
      <div class="hinfo"><div class="kick" id="sKick">${kick}${f === "yes" ? `<span class="cmk">${ic("plug")}Obsługuje CM Turbo</span>` : ""}</div>
        <div class="hname">${esc(s.t)}</div><div class="hsub">${esc(s.sub || "")}</div>${s.pinned || s.ghost ? "" : `<div class="hraw">Pełna nazwa z listy: ${esc(s.raw)}</div>\u0001`}${playTime(s.id) ? `<div class="hraw">Twój czas na tym serwerze: ${playTime(s.id)}</div>` : ""}${note}</div>
      <div class="hbar">${playBtn(s, "")}${copyBtn(s.id)}${s.pinned ? "" : favWide(s)}</div></div>`;
    const key = `${s.id}|${s.col}|${html}`;
    if (v._k === key && v.firstChild) { patchStats(); return; }
    v._k = key;
    v.innerHTML = html.replace("\u0001", () => statsHtml(s, "s"));
    draw($("heroCv"), s.id, s.col);
  }

  function patchStats() {
    const set = (id, val) => { const el = $(id); if (el && el.textContent !== String(val)) el.textContent = val; };
    const g = curServer();
    if (g && !g.ghost && st.tab === "game") { const dn = isDown(g.id); set("gPl", dn ? "-" : g.pl); set("gMax", g.mx); set("gFree", dn ? "-" : Math.max(0, g.mx - g.pl)); }
    const s = srv(st.cur);
    if (s && !s.ghost && st.tab === "srv" && st.view === "srv") { const dn = isDown(s.id); set("sPl", dn ? "-" : s.pl); set("sMax", s.mx); set("sFree", dn ? "-" : Math.max(0, s.mx - s.pl)); }
  }

  function showView(tab, view, opts) {
    const changed = tab !== st.tab || view !== st.view || (opts && opts.force);
    st.tab = tab;
    if (view) st.view = view;
    const want = st.tab === "game" ? "vGame" : st.tab === "set" ? "vSet" : st.view === "srv" ? "vSrv" : st.view === "home" ? "vHome" : "vList";
    for (const id of ["vGame", "vHome", "vList", "vSrv", "vSet"]) {
      const el = $(id);
      el.hidden = id !== want;
      if (id === want && changed) {
        el.classList.remove("in");
        void el.offsetWidth;
        el.classList.add("in");
        clearTimeout(el._inT);
        el._inT = setTimeout(() => el.classList.remove("in"), 700);
      }
    }
    renderTop();
    renderSide();
    if (want === "vGame") renderGame();
    else if (want === "vSet") { if (changed) window.cmSettings.mount($("vSet")); }
    else if (want === "vSrv") renderSrv();
    else if (want === "vHome") renderHome(changed);
    else renderList(!changed, changed);
  }

  function rerender() {
    if (!st.menu) return;
    if (st.tab === "srv" && st.view === "list") renderList(true);
    else if (st.tab === "srv" && st.view === "home") renderHome();
    else if (st.tab === "srv" && st.view === "srv") renderSrv();
    else if (st.tab === "game") renderGame();
    renderSide();
  }

  function renderAll(force) {
    if (st.tab === "game" && !st.connected) st.tab = "srv";
    $("app").hidden = !st.menu;
    showView(st.tab, st.view, force ? { force: true } : undefined);
  }

  function openModal(kind) {
    st.modal = kind;
    const m = $("mbox");
    if (kind === "quit") m.innerHTML = `<h3>Zamknąć grę?</h3><p>MTA się wyłączy${st.connected ? ` i wyjdziesz z serwera <b>${esc(curTitle())}</b>` : ""}.</p><div class="mact"><button class="btn btn-gh" data-close>Anuluj</button><button class="btn btn-red" data-confirm="quit">Zamknij grę</button></div>`;
    else m.innerHTML = `<h3>Wyjść z serwera?</h3><p>Rozłączysz się z <b>${esc(curTitle())}</b> i wrócisz do menu. Wejdziesz z powrotem ze strony głównej albo z listy serwerów.</p><div class="mact"><button class="btn btn-gh" data-close>Anuluj</button><button class="btn btn-red" data-confirm="disconnect">Rozłącz</button></div>`;
    $("modal").hidden = false;
  }

  function closeModal() {
    st.modal = "";
    $("modal").hidden = true;
  }

  let toastT = 0;
  function toast(title, text, err) {
    const t = $("toast");
    t.className = `toast${err ? " err" : ""}`;
    t.innerHTML = `<b>${esc(title)}</b><span>${esc(text)}</span>`;
    t.hidden = false;
    if (err) sfx.play("error");
    clearTimeout(toastT);
    toastT = setTimeout(() => { t.hidden = true; }, 5000);
  }

  function copyText(txt, btn) {
    const ta = document.createElement("textarea");
    ta.value = txt; ta.style.position = "fixed"; ta.style.opacity = "0";
    document.body.appendChild(ta); ta.select();
    let ok = false;
    try { ok = document.execCommand("copy"); } catch {}
    ta.remove();
    if (!btn) return;
    btn.classList.toggle("done", ok);
    btn.innerHTML = ic(ok ? "check" : "copy");
    setTimeout(() => { btn.classList.remove("done"); btn.innerHTML = ic("copy"); }, 1300);
  }

  let busyT = 0, busyAt = 0;
  function connect(id) {
    if (!ID_RE.test(id)) { sfx.play("error"); return; }
    const s = srv(id) || (id === LOCAL ? localServer() : null), ip = id.slice(0, id.lastIndexOf(":")), port = Number(id.slice(id.lastIndexOf(":") + 1));
    const fp = st.fork.get(id) || (port > 0 && port < 65535 ? port + 1 : 0);
    if (!fp || st.busy === "disconnect" || (st.busy === `c:${id}` && Date.now() - busyAt < 3000)) { sfx.play("error"); return; }
    const r = st.recent.find(x => x[0] === id);
    st.busy = `c:${id}`;
    busyAt = Date.now();
    rerender();
    send("connect", `${s ? s.ip : ip}:${fp}\t${id}\t${s ? s.t : r ? r[1] : id}`);
    clearTimeout(busyT);
    busyT = setTimeout(() => { if (st.busy === `c:${id}`) { st.busy = ""; listSig = ""; rerender(); } }, 6000);
  }

  function toggleFav(id) {
    const s = srv(id) || (id === LOCAL ? localServer() : null);
    if (!s) return;
    const on = isFav(id);
    st.favs = on ? st.favs.filter(f => f[0] !== id) : [[id, s.t], ...st.favs].slice(0, 50);
    st.favAt = Date.now();
    if (on) st.favLocal.delete(id); else st.favLocal.add(id);
    rebuildGhosts();
    send("fav", `${id}\t${s.t}`);
    listSig = "";
    rerender();
    if (!on && !st.fork.has(id)) probeAll(true);
  }

  let probeT = 0;
  const feedFresh = () => !!st.feedAt && Date.now() - st.feedAt < 900000;
  function applyFeed(map) {
    let changed = false;
    const seen = new Set();
    for (const [id, fp] of Object.entries(map)) {
      if (!ID_RE.test(id) || !Number.isInteger(fp) || fp < 1 || fp > 65535) continue;
      seen.add(id);
      if (st.manual.has(id) || (st.fork.has(id) && Date.now() - (st.ownAt.get(id) || 0) < 600000)) continue;
      st.miss.delete(id);
      if (st.fork.get(id) !== fp) { st.fork.set(id, fp); changed = true; }
      if (st.noFork.delete(id)) changed = true;
    }
    const now = Date.now();
    for (const id of st.byId.keys()) {
      if (id === LOCAL || seen.has(id) || st.manual.has(id) || now - (st.ownAt.get(id) || 0) < 600000) continue;
      if (st.fork.delete(id)) changed = true;
      if (!st.noFork.has(id)) { st.noFork.add(id); changed = true; }
    }
    st.feedIds = seen;
    st.feedAt = Date.now();
    return changed;
  }

  function probeAll(force) {
    if (st.probing) return;
    if (!force && st.probeAt && Date.now() - st.probeAt < 60000) return;
    if (force && st.probeAt && Date.now() - st.probeAt < 16000) return;
    const feed = feedFresh();
    const ids = new Set([LOCAL]);
    if (!feed) for (const s of st.servers) ids.add(s.id);
    for (const f of st.favs) ids.add(f[0]);
    for (const r of st.recent) ids.add(r[0]);
    if (st.view === "srv" && st.cur && ID_RE.test(st.cur)) ids.add(st.cur);
    st.probing = true;
    st.probeAt = Date.now();
    st.probeIds = ids;
    st.probeHit = new Set();
    send("probe", [...ids].join("\n"));
    clearTimeout(probeT);
    probeT = setTimeout(() => window.cmMenu.fork({}, true), 20000);
    listSig = "";
    rerender();
  }

  let liveTimer = 0;
  function liveLoop(on) {
    clearInterval(liveTimer);
    liveTimer = 0;
    if (!on) return;
    if (!st.listAt || Date.now() - st.listAt > PROBE_MS) send("servers"); else { send("live"); probeAll(); }
    liveTimer = setInterval(() => send("live"), LIVE_MS);
  }

  let hoverEl = null;
  document.addEventListener("mouseover", e => {
    const b = e.target.closest(".nav,.tabs button,.btn,.play:not(:disabled),.go:not(:disabled),.leave,.favb,.fav,.snav,.lnk:not(:disabled),.back,.tg,.srv");
    if (b === hoverEl) return;
    hoverEl = b;
    if (b && !b.disabled && !b.hasAttribute("aria-current")) sfx.play("hover");
  });
  document.addEventListener("click", e => {
    const t = e.target;
    if (t.closest("input")) return;
    const b = t.closest("button,[data-open]");
    if (!b || b.disabled) return;
    const d = b.dataset;
    if (d.connect) sfx.play("play");
    else if (d.fav) sfx.play(isFav(d.fav) ? "off" : "on");
    else if (d.nav || d.tab || d.back !== undefined || d.open) sfx.play("nav");
    else if (d.ask || d.act === "console") sfx.play("open");
    else if (d.close !== undefined) sfx.play("close");
    else sfx.play("click");
  }, true);
  document.addEventListener("change", e => {
    const t = e.target;
    if (t.type === "checkbox") sfx.play(t.checked ? "on" : "off");
    else if (t.type === "range") sfx.play("tick");
  }, true);

  document.addEventListener("click", e => {
    const b = e.target.closest("button,[data-open]");
    if (e.target === $("modal")) { closeModal(); sfx.play("close"); return; }
    if (!b || b.disabled) return;
    const d = b.dataset;
    if (d.close !== undefined) { closeModal(); return; }
    if (d.confirm) { b.disabled = true; b.innerHTML = '<span class="spin"></span>' + b.textContent; if (d.confirm === "disconnect") { st.busy = "disconnect"; } send(d.confirm); setTimeout(closeModal, 250); return; }
    if (d.ask) { openModal(d.ask); return; }
    if (d.acct !== undefined) {
      if (st.acct && st.acct.me) { send("acct_refresh"); toast(st.acct.me.name, "Znajomych i konto ustawisz w CM Launcherze."); }
      else { send("acct_login"); toast("Logowanie przez Discord", "Dokończ logowanie w przeglądarce. CM Launcher musi być włączony."); }
      return;
    }
    if (d.act) { if (d.act === "settings") { if (st.tab !== "set") showView("set", st.view); return; } send(d.act); return; }
    if (d.copy) { copyText(d.copy, b); return; }
    if (d.fav) { e.stopPropagation(); toggleFav(d.fav); return; }
    if (d.connect) { connect(d.connect); return; }
    if (d.reprobe !== undefined) { probeAll(true); return; }
    if (d.mdel) { const id = d.mdel; st.manual.delete(id); st.fork.delete(id); send("manual_del", id); listSig = ""; rerender(); return; }
    if (d.tab) { if (d.tab === st.tab && !(d.tab === "srv" && st.view !== "home")) return; showView(d.tab, d.tab === "srv" ? "home" : st.view); return; }
    if (d.nav) {
      if (d.nav === "home") { if (st.tab === "srv" && st.view === "home") return; showView("srv", "home"); return; }
      if (st.tab === "srv" && st.view === "list" && st.scope === d.nav) return;
      st.scope = d.nav; st.shown = PAGE; st.q = d.nav === "cml" || d.nav === "all" ? st.keepQ : ""; showView("srv", "list", { force: true }); return;
    }
    if (d.back !== undefined) { showView("srv", st.from === "home" ? "home" : "list"); return; }
    if (d.t === "free" || d.t === "open" || d.t === "pol") { st[d.t] = !st[d.t]; st.shown = PAGE; saveFilter(); renderList(true); return; }
    if (d.sort) { const k = d.sort; st.sort = { k, d: st.sort.k === k ? -st.sort.d : (k === "t" ? 1 : -1) }; renderList(true); return; }
    if (d.more !== undefined) { st.shown += PAGE; renderList(true); return; }
    if (d.reload !== undefined) { st.loading = true; st.listErr = false; listSig = ""; renderList(true); send("servers"); return; }
    if (d.open) { if (st.tab === "srv" && st.view === "srv" && st.cur === d.open) return; st.from = st.view === "home" ? "home" : "list"; st.cur = d.open; showView("srv", "srv", { force: true }); if (!st.fork.has(d.open)) probeAll(true); }
  });

  document.addEventListener("keydown", e => {
    if (e.key === "Escape" && st.modal) { closeModal(); sfx.play("close"); return; }
    if (e.key === "Enter" && e.target.classList && e.target.classList.contains("row") && e.target.dataset.open) { sfx.play("nav"); st.from = st.view === "home" ? "home" : "list"; st.cur = e.target.dataset.open; showView("srv", "srv", { force: true }); }
  });

  addEventListener("resize", () => { fit(); listSig = ""; homeSig = ""; renderAll(); });

  const CON_MIN = { w: 420, h: 200 };
  const store = { get(k, d) { return d; }, set() {} };
  try { localStorage.removeItem("cm.hist"); localStorage.removeItem("cm.con"); } catch {}
  const cg = { x: 24, y: 64, w: 760, h: 340 };
  const hist = [];
  let histPos = -1, histDraft = "", shownLines = 0, conRaf = 0, noteT = 0, conFresh = false, domQueue = [], conTab = "con", conQuery = "", findT = 0;
  const conList = () => conTab === "chat" ? st.chat : st.lines;
  const conMatch = l => !conQuery || l.toLowerCase().includes(conQuery);
  function conReset() { domQueue = []; shownLines = -1; conFresh = true; cancelAnimationFrame(conRaf); conRaf = requestAnimationFrame(flushLines); }
  function conPush(tab, arr) { if (conTab === tab) for (const t of arr) if (conMatch(t)) domQueue.push(t); if (domQueue.length > 1000) domQueue.splice(0, domQueue.length - 1000); }

  function stageSize() { const s = $("stage"); return { w: parseFloat(s.style.width) || innerWidth, h: parseFloat(s.style.height) || innerHeight }; }

  function placeConsole() {
    const S = stageSize();
    cg.w = Math.round(Math.max(CON_MIN.w, Math.min(cg.w, S.w - 16)));
    cg.h = Math.round(Math.max(CON_MIN.h, Math.min(cg.h, S.h - 16)));
    cg.x = Math.round(Math.max(8 - cg.w + 120, Math.min(cg.x, S.w - 120)));
    cg.y = Math.round(Math.max(0, Math.min(cg.y, S.h - 40)));
    const c = $("con");
    c.style.left = `${cg.x}px`; c.style.top = `${cg.y}px`; c.style.width = `${cg.w}px`; c.style.height = `${cg.h}px`;
  }

  const lineCls = l => /error|failed|nie uda/i.test(l) ? "le" : /warning|ostrze/i.test(l) ? "lw" : /^\[input\]/i.test(l) ? "li" : "";

  function renderConsole() {
    const c = $("con"), was = !c.hidden;
    c.hidden = !st.con.open;
    if (!st.con.open) { hideCtx(); return; }
    if (!was) { placeConsole(); shownLines = -1; conFresh = true; setTimeout(() => { if (st.con.open) $("conInput").focus(); }, 30); }
    cancelAnimationFrame(conRaf);
    conRaf = requestAnimationFrame(flushLines);
  }

  function lineEl(text) {
    const d = document.createElement("div");
    const cls = conTab === "chat" ? "" : lineCls(text);
    if (cls) d.className = cls;
    d.textContent = text;
    return d;
  }

  function conHasSelection() {
    const sel = window.getSelection();
    if (!sel || sel.isCollapsed || !sel.rangeCount) return false;
    return $("conLines").contains(sel.getRangeAt(0).commonAncestorContainer);
  }

  function conMore() {
    const m = $("conMore");
    if (!m) return;
    m.hidden = !domQueue.length;
    if (domQueue.length) m.textContent = `Nowe linie: ${domQueue.length}. Kliknij, aby przewinąć na dół.`;
  }

  function flushLines() {
    const box = $("conLines");
    if (shownLines < 0) {
      box.textContent = "";
      const f = document.createDocumentFragment();
      const list = conList().filter(conMatch).slice(-1000);
      for (const l of list) f.appendChild(lineEl(l));
      if (!list.length) { const d = document.createElement("div"); d.className = "con-empty"; d.textContent = conQuery ? "Nic nie pasuje do wyszukiwania." : conTab === "chat" ? "Tu pojawią się wiadomości z czatu od chwili uruchomienia gry." : ""; f.appendChild(d); }
      box.appendChild(f);
      domQueue = [];
      shownLines = 0;
    }
    const atBottom = box.scrollHeight - box.scrollTop - box.clientHeight < 40;
    if (!conFresh && (!atBottom || conHasSelection())) { conMore(); return; }
    if (domQueue.length) {
      const f = document.createDocumentFragment();
      const empty = box.querySelector(".con-empty");
      if (empty) empty.remove();
      for (const l of domQueue) f.appendChild(lineEl(l));
      box.appendChild(f);
      domQueue = [];
      while (box.childElementCount > 1000) box.firstElementChild.remove();
    }
    box.scrollTop = box.scrollHeight;
    conFresh = false;
    conMore();
  }

  function conNote(text) {
    const n = $("conNote");
    n.textContent = text;
    clearTimeout(noteT);
    noteT = setTimeout(() => { n.textContent = ""; }, 1400);
  }

  function selectedText() {
    const inp = $("conInput");
    if (document.activeElement === inp && inp.selectionStart !== inp.selectionEnd) return inp.value.slice(inp.selectionStart, inp.selectionEnd);
    const sel = getSelection();
    return sel && $("con").contains(sel.anchorNode) ? sel.toString() : "";
  }

  function clip(text) {
    if (!text) return false;
    send("clip", text);
    conNote("Skopiowano");
    return true;
  }

  function selectAll() {
    const inp = $("conInput");
    if (document.activeElement === inp && inp.value) { inp.select(); return; }
    const r = document.createRange();
    r.selectNodeContents($("conLines"));
    const sel = getSelection();
    sel.removeAllRanges();
    sel.addRange(r);
  }

  function runCommand() {
    const inp = $("conInput"), v = inp.value.trim();
    if (!v) return;
    conFresh = true;
    send("cmd", v.slice(0, 255));
    if (hist[hist.length - 1] !== v) { hist.push(v); if (hist.length > 128) hist.shift(); }
    histPos = -1; histDraft = "";
    inp.value = "";
  }

  function histMove(dir) {
    const inp = $("conInput");
    if (!hist.length) return;
    if (histPos === -1) { if (dir > 0) return; histDraft = inp.value; histPos = hist.length; }
    histPos = Math.max(0, Math.min(hist.length, histPos + dir));
    inp.value = histPos === hist.length ? histDraft : hist[histPos];
    if (histPos === hist.length) histPos = -1;
    const n = inp.value.length;
    inp.setSelectionRange(n, n);
  }

  function insertText(t) {
    const inp = $("conInput");
    const clean = String(t).replace(/[\r\n\t]+/g, " ");
    const a = inp.selectionStart ?? inp.value.length, b = inp.selectionEnd ?? inp.value.length;
    inp.value = (inp.value.slice(0, a) + clean + inp.value.slice(b)).slice(0, 255);
    const p = Math.min(inp.value.length, a + clean.length);
    inp.setSelectionRange(p, p);
    inp.focus();
  }

  $("conMore").addEventListener("click", () => { const s = window.getSelection(); if (s) s.removeAllRanges(); conFresh = true; flushLines(); });
  $("conLines").addEventListener("scroll", () => { if (domQueue.length) { cancelAnimationFrame(conRaf); conRaf = requestAnimationFrame(flushLines); } }, { passive: true });
  document.addEventListener("selectionchange", () => { if (domQueue.length && st.con.open && !conHasSelection()) { cancelAnimationFrame(conRaf); conRaf = requestAnimationFrame(flushLines); } });
  $("conInput").addEventListener("keydown", e => {
    if (e.key === "Enter") { e.preventDefault(); runCommand(); return; }
    if (e.key === "ArrowUp") { e.preventDefault(); histMove(-1); return; }
    if (e.key === "ArrowDown") { e.preventDefault(); histMove(1); }
  });

  $("conFind").addEventListener("input", () => {
    clearTimeout(findT);
    findT = setTimeout(() => { const q = $("conFind").value.trim().toLowerCase(); if (q === conQuery) return; conQuery = q; conReset(); }, 120);
  });
  $("conFind").addEventListener("keydown", e => { if (e.key === "Escape" && $("conFind").value) { e.preventDefault(); e.stopPropagation(); $("conFind").value = ""; conQuery = ""; conReset(); } });

  document.addEventListener("keydown", e => {
    if (!st.con.open || !e.ctrlKey || e.altKey) return;
    if (document.activeElement === $("conFind")) { if (e.key.toLowerCase() === "v") { e.preventDefault(); send("paste"); } return; }
    if (e.key.toLowerCase() === "f") { e.preventDefault(); $("conFind").focus(); $("conFind").select(); return; }
    const k = e.key.toLowerCase(), inp = $("conInput"), inInput = document.activeElement === inp;
    if (k === "c") { const t = selectedText(); if (t) { e.preventDefault(); clip(t); } }
    else if (k === "x" && inInput) { const t = selectedText(); if (t) { e.preventDefault(); clip(t); insertText(""); } }
    else if (k === "v") { e.preventDefault(); send("paste"); }
    else if (k === "a" && !inInput && $("con").contains(document.activeElement || document.body)) { e.preventDefault(); selectAll(); }
  });

  let drag = null;
  $("con").addEventListener("mousedown", e => {
    if (e.button !== 0) return;
    const rz = e.target.closest(".rz");
    const head = !rz && e.target.closest("#conHead") && !e.target.closest("button,input");
    if (!rz && !head) return;
    e.preventDefault();
    hideCtx();
    drag = { mode: rz ? rz.dataset.rz : "move", sx: e.clientX, sy: e.clientY, g: { ...cg } };
    $("con").classList.add("drag");
  });
  document.addEventListener("mousemove", e => {
    if (!drag) return;
    const dx = (e.clientX - drag.sx) / zoom, dy = (e.clientY - drag.sy) / zoom, g = drag.g, m = drag.mode;
    if (m === "move") { cg.x = g.x + dx; cg.y = g.y + dy; }
    else {
      if (m.includes("e")) cg.w = g.w + dx;
      if (m.includes("s")) cg.h = g.h + dy;
      if (m.includes("w")) { const w = Math.max(CON_MIN.w, g.w - dx); cg.x = g.x + g.w - w; cg.w = w; }
      if (m.includes("n")) { const h = Math.max(CON_MIN.h, g.h - dy); cg.y = g.y + g.h - h; cg.h = h; }
    }
    placeConsole();
  });
  document.addEventListener("mouseup", () => {
    if (!drag) return;
    drag = null;
    $("con").classList.remove("drag");
    store.set("cm.con", cg);
    flushLines();
  });

  function hideCtx() { $("ctx").hidden = true; }
  $("con").addEventListener("contextmenu", e => {
    e.preventDefault();
    const m = $("ctx"), S = stageSize();
    m.querySelector('[data-ctx="copy"]').disabled = !selectedText();
    m.hidden = false;
    const x = Math.min(e.clientX / zoom, S.w - 210), y = Math.min(e.clientY / zoom, S.h - 120);
    m.style.left = `${x}px`; m.style.top = `${y}px`;
  });
  document.addEventListener("mousedown", e => { if (!e.target.closest("#ctx")) hideCtx(); }, true);
  $("ctx").addEventListener("click", e => {
    const b = e.target.closest("button");
    if (!b || b.disabled) return;
    if (b.dataset.ctx === "copy") clip(selectedText());
    else if (b.dataset.ctx === "paste") send("paste");
    else if (b.dataset.ctx === "all") selectAll();
    hideCtx();
  });
  $("con").addEventListener("click", e => {
    const b = e.target.closest("[data-con]");
    if (b) {
      if (b.dataset.con === "detach") { send("con_detach"); return; }
      if (b.dataset.con === "copyall") { if (clip(conList().filter(conMatch).join("\n"))) conNote(conQuery ? "Skopiowano znalezione" : "Skopiowano wszystko"); }
      else if (b.dataset.con === "clear") { if (conTab === "chat") st.chat = []; else st.lines = []; domQueue = []; shownLines = -1; conFresh = true; flushLines(); }
      return;
    }
    const tb = e.target.closest("[data-con-tab]");
    if (tb) {
      if (tb.dataset.conTab === conTab) return;
      conTab = tb.dataset.conTab;
      for (const x of $("con").querySelectorAll("[data-con-tab]")) x.setAttribute("aria-pressed", String(x === tb));
      conReset();
      return;
    }
    if (e.target.closest(".con-find")) return;
    if (e.target.closest(".con-in") && document.activeElement !== $("conInput")) $("conInput").focus();
  });

  const BTN_PL = { ok: "OK", yes: "Tak", no: "Nie", cancel: "Anuluj" };
  const sysIc = { error: "alert", warning: "alert", question: "info", info: "info" };
  let sysDlg = null, nickPending = false, nickT = 0;

  function niceTitle(t) {
    const s = String(t || "").trim();
    if (!s) return "Komunikat";
    return s === s.toUpperCase() ? s.charAt(0) + s.slice(1).toLocaleLowerCase("pl") : s;
  }

  function showSysDialog(d) {
    sysDlg = d && typeof d === "object" ? d : null;
    const el = $("sysdlg");
    if (!sysDlg) { el.hidden = true; el.innerHTML = ""; return; }
    const btns = Array.isArray(d.buttons) ? d.buttons.filter(b => BTN_PL[b]) : [];
    const busy = d.icon === "info" && !btns.some(b => b !== "cancel");
    const prim = btns.find(b => b === "ok" || b === "yes");
    el.innerHTML = `<div class="sbx ${esc(d.icon || "info")}" role="alertdialog" aria-modal="true">
      <div class="sbx-h">${busy ? '<span class="spin"></span>' : ic(sysIc[d.icon] || "info")}<h3>${esc(niceTitle(d.title))}</h3></div>
      <p>${esc(String(d.text || "")).replace(/\n/g, "<br>")}</p>
      ${btns.length ? `<div class="mact">${btns.map(b => `<button class="btn ${b === prim ? "btn-acc" : "btn-gh"} sm" data-sysb="${b}">${BTN_PL[b]}</button>`).join("")}</div>` : ""}
    </div>`;
    el.hidden = false;
    const f = el.querySelector(".btn-acc") || el.querySelector("[data-sysb]");
    if (f) setTimeout(() => f.focus(), 30);
  }

  function sysButton(b) {
    if (!sysDlg) return;
    $("sysdlg").querySelectorAll("[data-sysb]").forEach(x => { x.disabled = true; });
    send("dlg_btn", b);
  }

  function showNick(d) {
    const el = $("nickdlg");
    clearTimeout(nickT);
    nickPending = false;
    if (!d) { el.hidden = true; el.innerHTML = ""; return; }
    el.innerHTML = `<form class="sbx" id="nickForm" autocomplete="off" novalidate>
      <div class="sbx-h">${ic("user")}<h3>Ustaw swój nick</h3></div>
      <p>Tak będą cię widzieć inni gracze. Od 1 do 22 znaków, bez spacji i polskich liter. Zmienisz go później w ustawieniach.</p>
      <input class="nick-in" id="nickIn" maxlength="22" value="${esc(d.nick || "")}" spellcheck="false" aria-label="Nick">
      <p class="nick-err" id="nickErr" hidden></p>
      <div class="mact"><button class="btn btn-acc sm" type="submit" id="nickOk">Zapisz</button></div>
    </form>`;
    el.hidden = false;
    setTimeout(() => { const i = $("nickIn"); if (i) { i.focus(); i.select(); } }, 30);
  }

  let pwState = null;

  function showPassword(d) {
    const el = $("pwdlg");
    pwState = d && typeof d === "object" && d.host && d.port ? d : null;
    if (!pwState) { el.hidden = true; el.innerHTML = ""; return; }
    const id = `${pwState.host}:${pwState.port}`;
    const srv = st.byId && st.byId.get(id);
    const who = srv && srv.name ? `<b>${esc(srv.name)}</b>` : `Serwer <b>${esc(id)}</b>`;
    el.innerHTML = `<form class="sbx" id="pwForm" autocomplete="off" novalidate>
      <div class="sbx-h">${ic("lock")}<h3>Serwer wymaga hasła</h3></div>
      <p>${who} jest zabezpieczony hasłem. Wpisz je, aby wejść. Gra zapamięta je po udanym połączeniu.</p>
      <input class="nick-in" id="pwIn" type="password" maxlength="64" spellcheck="false" aria-label="Hasło serwera">
      <p class="nick-err" id="pwErr" ${pwState.wrong ? "" : "hidden"}>${pwState.wrong ? "Hasło jest nieprawidłowe. Spróbuj ponownie." : ""}</p>
      <div class="mact"><button class="btn btn-gh sm" type="button" data-pwc>Anuluj</button><button class="btn btn-acc sm" type="submit" id="pwOk">Połącz</button></div>
    </form>`;
    el.hidden = false;
    setTimeout(() => { const i = $("pwIn"); if (i) i.focus(); }, 30);
  }

  function pwSubmit() {
    const v = $("pwIn")?.value || "";
    const err = $("pwErr");
    if (!v.length) { err.textContent = "Wpisz hasło serwera."; err.hidden = false; return; }
    if (v.length > 64 || /[\x00-\x1f\x7f]/.test(v)) { err.textContent = "Hasło może mieć najwyżej 64 znaki, bez znaków sterujących."; err.hidden = false; return; }
    $("pwOk").disabled = true;
    $("pwOk").innerHTML = '<span class="spin"></span>Łączę';
    sfx.play("click");
    send("pw_join", v);
  }

  function nickSubmit() {
    const v = ($("nickIn")?.value || "").trim();
    const err = $("nickErr");
    if (!/^[\x21-\x7E]{1,22}$/.test(v)) { err.textContent = "Nick to od 1 do 22 znaków, bez spacji i polskich liter."; err.hidden = false; return; }
    err.hidden = true;
    nickPending = true;
    $("nickOk").disabled = true;
    $("nickOk").innerHTML = '<span class="spin"></span>Zapisuję';
    send("set", `nick=${v}`);
    clearTimeout(nickT);
    nickT = setTimeout(() => nickResult(false, "Gra nie odpowiedziała. Kliknij Zapisz jeszcze raz."), 4000);
  }

  function nickResult(ok, msg) {
    clearTimeout(nickT);
    nickPending = false;
    const b = $("nickOk"), err = $("nickErr");
    if (b) { b.disabled = false; b.textContent = "Zapisz"; }
    if (ok) { send("nick_done"); return; }
    if (err) { err.textContent = msg || "Nie udało się zapisać nicku."; err.hidden = false; }
  }

  function mbText(n) {
    if (!(n > 0)) return "0 MB";
    return `${(n / 1048576).toFixed(n >= 104857600 ? 0 : 1).replace(".", ",")} MB`;
  }

  let xferHist = [];
  function etaText(sec) {
    if (sec < 60) return `${Math.max(1, Math.ceil(sec / 5) * 5)} s`;
    if (sec < 3600) return `${Math.ceil(sec / 60)} min`;
    return `${Math.floor(sec / 3600)} h ${Math.ceil(sec % 3600 / 60)} min`;
  }
  function showTransfer(d) {
    const el = $("xfer");
    if (!d) { el.hidden = true; xferHist = []; return; }
    const total = Number(d.total) || 0, done = Math.min(Number(d.done) || 0, total || Infinity);
    const pct = total > 0 ? Math.round(done / total * 100) : 0;
    const now = performance.now();
    if (xferHist.length && done < xferHist[xferHist.length - 1][1]) xferHist = [];
    xferHist.push([now, done]);
    while (xferHist.length > 2 && now - xferHist[0][0] > 6000) xferHist.shift();
    const span = now - xferHist[0][0], speed = span >= 1500 ? (done - xferHist[0][1]) / span * 1000 : 0;
    const rate = speed > 0 && total > done ? `, ${speed < 1048576 ? `${Math.max(1, Math.round(speed / 1024))} kB` : mbText(speed)}/s, zostało około ${etaText((total - done) / speed)}` : "";
    el.hidden = false;
    $("xferT").textContent = "Pobieranie zasobów serwera";
    $("xferS").textContent = total > 0 ? `${mbText(done)} z ${mbText(total)}, ${pct}%${rate}` : "Przygotowuję pobieranie";
    $("xferB").style.width = `${pct}%`;
  }

  document.addEventListener("click", e => {
    const b = e.target.closest("[data-sysb]");
    if (b && !b.disabled) sysButton(b.dataset.sysb);
    if (e.target.closest("[data-pwc]") && pwState) { sfx.play("close"); send("pw_cancel"); }
  });
  document.addEventListener("submit", e => {
    if (e.target && e.target.id === "nickForm") { e.preventDefault(); if (!nickPending) nickSubmit(); }
    if (e.target && e.target.id === "pwForm") { e.preventDefault(); if (pwState && !$("pwOk").disabled) pwSubmit(); }
    if (e.target && e.target.id === "addForm") { e.preventDefault(); addSubmit(); }
  });
  document.addEventListener("keydown", e => {
    if (e.key === "Escape" && pwState && !$("pwdlg").hidden) { e.preventDefault(); e.stopImmediatePropagation(); sfx.play("close"); send("pw_cancel"); return; }
    if (!sysDlg || $("sysdlg").hidden) return;
    const btns = Array.isArray(sysDlg.buttons) ? sysDlg.buttons : [];
    if (e.key === "Escape") {
      const c = btns.find(b => b === "cancel" || b === "no") || btns.find(b => b === "ok");
      if (c) { e.preventDefault(); e.stopImmediatePropagation(); sysButton(c); }
    } else if (e.key === "Enter") {
      const p = btns.find(b => b === "ok" || b === "yes");
      if (p) { e.preventDefault(); e.stopImmediatePropagation(); sysButton(p); }
    }
  }, true);

  window.cmMenu = {
    dialog(d) { if (d && typeof d === "object") sfx.play(d.icon === "error" || d.icon === "warning" ? "error" : "open"); showSysDialog(d); },
    transfer(d) { showTransfer(d); },
    nick(d) { if (d) sfx.play("open"); showNick(d); },
    password(d) { if (d) sfx.play(d.wrong ? "error" : "open"); showPassword(d); },
    set(data) {
      if (!data || typeof data !== "object") return;
      const wasMenu = st.menu, wasConn = st.connected, wasAddr = st.address;
      for (const k of ["server", "address", "last", "lastAddress", "version", "error", "nick", "custom", "update", "syncUid"]) if (typeof data[k] === "string") st[k] = data[k].slice(0, 160);
      if (st.update && st.update !== st.updSeen && st.menu) { st.updSeen = st.update; toast("Nowa wersja CM Turbo", `Wersja ${st.update} zainstaluje się po zamknięciu gry.`); }
      if (typeof data.connected === "boolean") st.connected = data.connected;
      if (typeof data.menu === "boolean") st.menu = data.menu;
      if (Number.isInteger(data.sfx)) st.sfx = Math.max(0, Math.min(100, data.sfx));
      if (typeof data.filterFlags === "string" && typeof data.filterQ === "string" && !st.filterIn) {
        st.filterIn = true;
        const fl = data.filterFlags;
        st.free = fl.includes("f"); st.open = fl.includes("o"); st.pol = fl.includes("p");
        st.keepQ = data.filterQ.replace(/[\u0000-\u001f]/g, "").slice(0, 60);
        if (st.scope === "cml" || st.scope === "all") st.q = st.keepQ;
      }
      if (Array.isArray(data.favLocal)) st.favLocal = new Set(data.favLocal.filter(x => typeof x === "string" && ID_RE.test(x)).slice(0, 50));
      if (Array.isArray(data.favs)) st.favs = data.favs.filter(f => Array.isArray(f) && typeof f[0] === "string" && ID_RE.test(f[0])).map(f => [f[0], String(f[1] ?? "").slice(0, 80)]).slice(0, 50);
      if (Array.isArray(data.manual)) {
        st.manual = new Map(data.manual.filter(m => Array.isArray(m) && typeof m[0] === "string" && ID_RE.test(m[0]) && Number.isInteger(m[1]) && m[1] > 0 && m[1] <= 65535).slice(0, 20).map(m => [m[0], m[1]]));
        for (const [id, fp] of st.manual) { st.fork.set(id, fp); st.noFork.delete(id); }
      }
      if (data.time && typeof data.time === "object") st.time = new Map(Object.entries(data.time).filter(([k, v]) => ID_RE.test(k) && Number.isInteger(v) && v > 0).slice(0, 60));
      if (Array.isArray(data.recent)) st.recent = data.recent.filter(r => Array.isArray(r) && typeof r[0] === "string" && ID_RE.test(r[0])).map(r => [r[0], String(r[1] ?? "").slice(0, 80), Number.isInteger(r[2]) ? r[2] : 0, typeof r[3] === "string" && ID_RE.test(r[3]) ? r[3] : r[0]]).slice(0, 12);
      rebuildGhosts();
      if (st.connected && (!wasConn || wasAddr !== st.address)) { st.since = Date.now(); st.tab = "game"; }
      if (!st.connected && wasConn) { st.since = 0; st.tab = "srv"; st.view = "home"; }
      if (st.busy && (st.connected !== wasConn || wasAddr !== st.address)) st.busy = "";
      if (st.error && st.error !== this._err) { this._err = st.error; toast("Coś poszło nie tak", st.error, true); }
      if (!st.menu) closeModal();
      if (st.menu && !wasMenu && st.connected) st.tab = "game";
      if (st.menu !== !!liveTimer) liveLoop(st.menu);
      listSig = "";
      renderAll(st.menu && !wasMenu);
      aliasNext();
    },
    console(data) {
      if (!data || typeof data !== "object") return;
      st.con = { open: !!data.open, input: String(data.input || "").slice(0, 400) };
      const cb = document.querySelector('.sact [data-act="console"]');
      if (cb) { if (st.con.open) cb.setAttribute("aria-pressed", "true"); else cb.removeAttribute("aria-pressed"); }
      renderConsole();
    },
    history(arr) {
      if (!Array.isArray(arr)) return;
      hist.splice(0, hist.length, ...arr.map(v => String(v)).slice(-128));
      if (histPos > hist.length) histPos = hist.length;
    },
    lines(arr) {
      if (!Array.isArray(arr)) return;
      const add = arr.map(l => String(l).slice(0, 400));
      st.lines.push(...add);
      if (st.lines.length > 1000) st.lines.splice(0, st.lines.length - 1000);
      conPush("con", add);
      if (st.con.open && conTab === "con") renderConsole();
    },
    stats(d) {
      if (!d || typeof d !== "object") return;
      st.ping = Number.isInteger(d.ping) ? d.ping : -1;
      st.fps = Number.isInteger(d.fps) ? d.fps : -1;
      if (st.menu) paintStats();
    },
    probeOne(id, port) {
      if (typeof id === "string" && alias.busy && id === alias.busy) {
        const conn = alias.conn;
        alias.busy = "";
        if (Number.isInteger(port) && port === Number(conn.slice(conn.lastIndexOf(":") + 1)) && ID_RE.test(id)) {
          alias.next = [];
          alias.conn = "";
          st.fork.set(id, port);
          st.noFork.delete(id);
          st.miss.delete(id);
          send("recent_fix", `${id}	${conn}`);
          rebuildGhosts();
          listSig = "";
          if (st.menu) rerender();
        }
        setTimeout(aliasNext, 0);
        return;
      }
      const a = st.add;
      if (typeof id !== "string" || id !== a.busy) return;
      a.busy = "";
      if (Number.isInteger(port) && port > 0 && port <= 65535 && ID_RE.test(id)) {
        a.res = "yes";
        st.fork.set(id, port);
        st.noFork.delete(id);
        st.miss.delete(id);
        saveManual(id, port);
        sfx.play("on");
      } else if (port === -1 || !ID_RE.test(id)) {
        a.res = "err";
        sfx.play("error");
      } else {
        a.fport = String(Number(id.slice(id.lastIndexOf(":") + 1)) + 1);
        saveManual(id, Number(a.fport));
        a.res = "manual";
        sfx.play("on");
      }
      listSig = "";
      if (st.menu) rerender();
      setTimeout(aliasNext, 0);
    },
    account(raw) {
      let d = null;
      if (typeof raw === "string" && raw.length <= 300000) { try { d = JSON.parse(raw); } catch { d = null; } }
      setAccount(d && typeof d === "object" ? d : null);
    },
    logos(raw) {
      let d = null;
      if (typeof raw === "string" && raw.length <= 512000) { try { d = JSON.parse(raw); } catch { d = null; } }
      if (!d || !d.logos || typeof d.logos !== "object") return;
      const m = new Map();
      for (const [id, h] of Object.entries(d.logos)) if (ID_RE.test(id) && typeof h === "string" && /^[0-9a-f]{24}$/.test(h)) m.set(id, `/logo/${h}.png`);
      if (m.size === st.logoMap.size && [...m].every(([k, v]) => st.logoMap.get(k) === v)) return;
      st.logoMap = m;
      listSig = "";
      homeSig = "";
      rerender();
    },
    avatar(path, data) {
      if (typeof path === "string" && LOGO_RE.test(path)) {
        if (typeof data !== "string" || !data.startsWith("data:image/png;base64,") || data.length > 300000) return;
        st.logoImg.set(path, data);
        for (const e of document.querySelectorAll(`[data-lg="${path}"]`)) {
          e.removeAttribute("data-lg");
          e.removeAttribute("style");
          e.className = "sq lg";
          e.replaceChildren(Object.assign(document.createElement("img"), { src: data, alt: "" }));
        }
        return;
      }
      if (typeof path !== "string" || !AV_RE.test(path) || typeof data !== "string" || !data.startsWith("data:image/png;base64,") || data.length > 300000) return;
      st.avatars.set(path, data);
      acctSig = "";
      paintAcct();
      if (st.menu) renderSide();
    },
    settings(d) { window.cmSettings.data(d); },
    settingsResult(k, ok, err, d) { if (k === "nick" && nickPending) nickResult(ok, err); if (!ok) sfx.play("error"); window.cmSettings.result(k, ok, err, d); },
    paste(text) {
      if (typeof text !== "string" || !st.con.open) return;
      const f = $("conFind");
      if (document.activeElement === f) {
        const clean = text.replace(/[\r\n\t]+/g, " ");
        const a = f.selectionStart ?? f.value.length, b = f.selectionEnd ?? f.value.length;
        f.value = (f.value.slice(0, a) + clean + f.value.slice(b)).slice(0, 60);
        f.dispatchEvent(new Event("input"));
        return;
      }
      insertText(text);
    },
    chat(arr) {
      if (!Array.isArray(arr)) return;
      const add = arr.map(l => String(l).slice(0, 420));
      st.chat.push(...add);
      if (st.chat.length > 1000) st.chat.splice(0, st.chat.length - 1000);
      conPush("chat", add);
      if (st.con.open && conTab === "chat") renderConsole();
    },
    servers(json) {
      let d;
      try { d = JSON.parse(json); } catch { this.serversError(); return; }
      const old = st.byId;
      const list = (Array.isArray(d.servers) ? d.servers : []).map(makeServer).filter(Boolean);
      for (const s of list) { const o = old.get(s.id); if (o && o.live && Date.now() - o.live < 60000) { s.pl = o.pl; s.mx = o.mx; s.live = o.live; } }
      st.servers = [localServer(), ...list];
      st.byId = new Map(st.servers.map(s => [s.id, s]));
      rebuildGhosts();
      st.listAt = Date.now();
      st.listErr = false;
      st.loading = false;
      listSig = "";
      st.wantProbe = true;
      send("live");
      setTimeout(() => { if (st.wantProbe) { st.wantProbe = false; probeAll(true); } }, 4000);
      if (st.menu) renderAll();
    },
    serversError() {
      st.listErr = true;
      st.loading = false;
      if (!st.servers.length) { st.servers = [localServer()]; st.byId = new Map(st.servers.map(s => [s.id, s])); }
      rebuildGhosts();
      probeAll(true);
      listSig = "";
      rerender();
    },
    fork(found, done) {
      if (!found || typeof found !== "object") return;
      let changed = false;
      for (const [id, fp] of Object.entries(found)) {
        if (!ID_RE.test(id) || !Number.isInteger(fp) || fp < 1 || fp > 65535) continue;
        st.probeHit.add(id);
        st.miss.delete(id);
        st.ownAt.set(id, Date.now());
        if (st.fork.get(id) !== fp) { st.fork.set(id, fp); changed = true; }
        if (st.noFork.delete(id)) changed = true;
      }
      if (done && st.probing) {
        clearTimeout(probeT);
        st.probing = false;
        for (const id of st.probeIds) {
          if (st.probeHit.has(id)) continue;
          const n = (st.miss.get(id) || 0) + 1;
          st.miss.set(id, n);
          if (st.manual.has(id) || (st.fork.has(id) && n < 3) || (feedFresh() && st.feedIds.has(id))) continue;
          if (st.fork.delete(id)) changed = true;
          if (!st.noFork.has(id)) { st.noFork.add(id); changed = true; }
        }
        changed = true;
      }
      if (!changed) return;
      rebuildGhosts();
      listSig = "";
      rerender();
    },
    live(json) {
      let d;
      try { d = JSON.parse(json); } catch { return; }
      const now = Date.now();
      for (const [id, v] of Object.entries(d.live || {})) {
        const s = st.byId.get(id);
        if (!s || !Array.isArray(v) || !Number.isInteger(v[0]) || !Number.isInteger(v[1]) || v[1] < 1) continue;
        s.pl = v[0]; s.mx = v[1]; s.live = now;
      }
      st.bots = new Set(Array.isArray(d.bots) ? d.bots.filter(x => typeof x === "string") : []);
      st.down = new Set(Array.isArray(d.down) ? d.down.filter(x => typeof x === "string") : []);
      if (Number.isInteger(d.active) && Number.isInteger(d.playing)) st.launcher = { active: d.active, playing: d.playing };
      const feedOk = d.forks && typeof d.forks === "object" && !Array.isArray(d.forks) && Object.keys(d.forks).length > 0 && Number.isFinite(d.at) && Number.isFinite(d.forksAt) && d.at - d.forksAt < 900000;
      if (!feedOk) st.feedAt = 0;
      const fed = feedOk ? applyFeed(d.forks) : false;
      if (fed) { rebuildGhosts(); listSig = ""; }
      if (st.wantProbe) { st.wantProbe = false; probeAll(true); }
      if (!st.menu) return;
      const ls = $("lstat");
      if (ls) { const h = lstatHtml(); if (ls.innerHTML !== h) { ls.innerHTML = h; $("side")._h = ""; } }
      if (st.tab === "srv" && st.view === "list") renderList(true);
      else if (st.tab === "srv" && st.view === "home") renderHome();
      patchStats();
    }
  };

  window.cmSettings.init({ send, esc, ic });
  st.servers = [localServer()];
  st.byId = new Map(st.servers.map(s => [s.id, s]));
  fit();
  renderAll();
  renderConsole();
  send("ready");
})();
