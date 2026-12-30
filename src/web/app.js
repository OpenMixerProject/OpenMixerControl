"use strict";
// Protocol: see web-server.h

// MP_IDs, checked by static_assert in web-server.cpp. All other parameters are defined by the server (see "defs")
const CARD_TYPE = 8,
  SELECTED = 24,
  SOLO_ACTIVE = 42,
  CLEAR_SOLO = 43,
  NAME = 72,
  COLOR = 74,
  INVERTED = 75,
  VOLUME = 78,
  MUTE = 80,
  SOLO = 81;

const BUS = 48,
  MATRIX = 64,
  SUB = 71,
  DCA = 72,
  MAIN = 80;
const range = (first, count) => Array.from({ length: count }, (_, i) => first + i);
const COLORS = ["#3b4148", "#e8463c", "#3fbf62", "#f2d23c", "#4b7bf0", "#e766c4", "#3cc9d6", "#f2f4f6"];

const $ = id => document.getElementById(id);
const create = (tag, className = "", content = "") => {
  const element = document.createElement(tag);
  element.className = className;
  element.textContent = content;
  return element;
};
const setText = (element, content) => {
  if (element.textContent !== content) element.textContent = content;
};
// Browsers suppress the "click" of a tap shortly after a swipe. This does not happen if the swipe is not a gesture for them
const ownGestures = element => element.addEventListener("touchstart", event => event.preventDefault(), { passive: false });
const clamp = (value, min, max) => Math.min(max, Math.max(min, value));

const values = {}; // values[id][index] = text, as received
const get = (id, index = 0) => values[id]?.[index] ?? "";
const num = (id, index = 0) => +get(id, index) || 0;
const isOn = (id, index = 0) => num(id, index) !== 0;
const setValue = (id, index, value) => {
  (values[id] ??= [])[index] = String(value);
};

let defs = {}; // defs[name] = { id, kind, min, max, standard, decimals, log, title, options }
let functions = null; // of the current channel: { index, bands, lowcut, gate, dyn, sends }
let samplerate = 48000;
let xlrInputs = 32,
  xlrOutputs = 16; // available connectors
let role = 0; // 0 = no login, 1 = view only, 2 = full access

// ---------------------------------------------------------------- settings of this device

const load = (key, fallback) => {
  try {
    return localStorage.getItem(key) ?? fallback;
  } catch {
    return fallback;
  }
};
const store = (key, value) => {
  try {
    localStorage.setItem(key, value);
  } catch {}
};

let size = +load("size", innerWidth >= 1000 ? 16 : 8) === 16 ? 16 : 8;
let first = +load("first", 0);
let channel = clamp(+load("channel", 0) || 0, 0, MAIN);
let view = load("view", "mixer");
if (!["mixer", "channel", "meters", "routing", "effects", "recorder", "screen"].includes(view)) view = "mixer";
let tab = load("tab", "EQ");
let meterTab = load("metertab", "Levels") === "RTA" ? "RTA" : "Levels";
let target = 0; // sends on fader: bus or matrix, 0 = off
let fine = false;

// ---------------------------------------------------------------- connection

let socket = null,
  lastMessage = 0,
  retry = 0,
  version = "";
const text = new TextDecoder();

function connect() {
  clearTimeout(retry);
  const s = (socket = new WebSocket((location.protocol === "https:" ? "wss://" : "ws://") + location.host + "/ws"));
  s.binaryType = "arraybuffer";
  lastMessage = Date.now();
  s.onopen = () => {
    if (s !== socket) return;
    if (load("pin", "")) send(`p ${load("pin", "")}`);
    subscribe();
  };
  s.onmessage = event => {
    if (s === socket) receive(new Uint8Array(event.data));
  };
  s.onclose = () => {
    if (s === socket) offline("Connection lost, reconnecting …", 1000);
  };
}

function offline(message, delay) {
  const old = socket;
  socket = null;
  if (old) old.close();
  pending.clear();
  touched.clear();
  for (const strip of [...strips, ...sendStrips]) strip.release();
  for (const button of document.querySelectorAll(".pressed")) button.classList.remove("pressed");
  $("offlinetext").textContent = message;
  $("offline").hidden = false;
  clearTimeout(retry);
  retry = setTimeout(connect, delay);
}

function send(line) {
  if (socket?.readyState === WebSocket.OPEN) socket.send(line);
}

// only request what is visible
function subscribe() {
  const visible = !document.hidden;
  const sendNumber = target >= MATRIX ? target - MATRIX : target - BUS;
  send(
    [
      `m ${visible && (["mixer", "channel", "routing"].includes(view) || (view === "meters" && meterTab === "Levels")) ? 1 : 0}`,
      `v ${visible && view === "screen" ? 1 : 0}`,
      `c ${view === "channel" ? channel : -1}`,
      `b ${view === "mixer" && target ? sendNumber : -1}`,
      `g ${view === "effects" ? 3 : view === "routing" ? 1 : view === "recorder" ? 8 : visible && rtaVisible() ? 4 : 0}`,
    ].join("\n"),
  );
}

// OMC sends something every second
setInterval(() => {
  if (socket && Date.now() - lastMessage > 4000) offline("Connection lost, reconnecting …", 200);
}, 1000);

function receive(data) {
  lastMessage = Date.now();
  const content = () => text.decode(data.subarray(1));
  switch (String.fromCharCode(data[0])) {
    case "P": {
      const changed = [];
      for (const line of content().split("\n")) {
        const match = /^(\d+) (\d+) (.*)$/.exec(line);
        if (!match) continue;
        const key = `${match[1]} ${match[2]}`;
        if (touched.has(key)) {
          touched.get(key).late = match[3];
          continue;
        }
        setValue(match[1], match[2], match[3]);
        changed.push([+match[1], +match[2]]);
      }
      $("offline").hidden = true;
      for (const [id, index] of changed) update(id, index);
      break;
    }
    case "I": {
      const [display, width, height, rate, inputs, outputs, omc] = content().split(" ");
      if (version && version !== omc) {
        location.reload();
        return;
      } // OMC has been updated
      version = omc;
      samplerate = +rate || 48000;
      xlrInputs = +inputs;
      xlrOutputs = +outputs;
      document.title = "OpenMixerControl " + version;
      document.querySelector("[data-view=screen]").hidden = display !== "1";
      if (display !== "1" && view === "screen") show("mixer");
      canvas.width = +width;
      canvas.height = +height;
      break;
    }
    case "D":
      defs = {};
      for (const line of content().split("\n")) {
        const [name, id, kind, min, max, standard, decimals, log, title, ...options] = line.split("\t");
        if (id)
          defs[name] = { id: +id, kind, min: +min, max: +max, standard: +standard, decimals: +decimals, log: log === "1", title, options };
      }
      showBank();
      if (view === "channel") showEditor();
      if (view === "routing") showRouting();
      if (view === "effects") showEffects();
      if (view === "recorder") showRecorder();
      if (view === "meters") showMeterTab();
      break;
    case "C": {
      const [index, bands, lowcut, gate, dyn, sends] = content().split(" ").map(Number);
      functions = { index, bands, lowcut, gate, dyn, sends };
      if (view === "channel") showEditor();
      break;
    }
    case "R": {
      const [newRole, hasPin] = content().split(" ");
      role = +newRole;
      $("viewonly").hidden = role !== 1;
      $("lock").hidden = hasPin !== "1";
      $("login").hidden = true;
      break;
    }
    case "A":
      $("offline").hidden = true;
      if (!load("pin", "")) login("");
      break;
    case "W": {
      const wait = +content();
      if (!wait) store("pin", "");
      $("offline").hidden = true;
      login(wait ? `Too many wrong attempts, wait ${wait} seconds` : "Wrong PIN");
      break;
    }
    case "M":
      showMeters(data);
      break;
    case "T":
      showSpectrum(data);
      break;
    case "S":
      drawScreen(data);
      send("a");
      break;
    case "N":
      toast(`"${content()}" has no function in OpenMixerControl yet`);
      break;
    case "F":
      offline("All connections are in use. Trying again …", 5000);
      break;
  }
}

function login(message) {
  role = 0;
  $("login").hidden = false;
  $("loginerror").textContent = message;
  $("pin").focus();
}
$("login").onsubmit = event => {
  event.preventDefault();
  const pin = $("pin").value.trim();
  if (!/^\d{4,12}$/.test(pin)) {
    $("loginerror").textContent = "4 to 12 digits";
    return;
  }
  store("pin", pin);
  $("pin").value = "";
  send(`p ${pin}`);
  subscribe();
};
$("lock").onclick = () => {
  store("pin", "");
  offline("Locked", 100);
};

// ---------------------------------------------------------------- changes by the user

// Values from the mixer must not overwrite a control as long as somebody touches it. The latest one is kept
// and shown shortly after the release, because the answers to the own changes may still be on their way.
const touched = new Map(); // "id index" -> { until, late }
const hold = (id, index) => {
  if (role === 2) touched.set(`${id} ${index}`, { ...touched.get(`${id} ${index}`), until: Infinity });
};
const unhold = (id, index) => {
  const entry = touched.get(`${id} ${index}`);
  if (entry) entry.until = Date.now() + 500;
};
setInterval(() => {
  for (const [key, entry] of touched) {
    if (Date.now() < entry.until) continue;
    touched.delete(key);
    const [id, index] = key.split(" ").map(Number);
    if (entry.late !== undefined) setValue(id, index, entry.late);
    update(id, index);
  }
}, 100);

// changes are collected, so a fast finger does not flood the mixer
const pending = new Map();
setInterval(() => {
  if (!pending.size) return;
  send([...pending].map(([key, value]) => `s ${key} ${value}`).join("\n"));
  pending.clear();
}, 40);

function edit(id, index, value) {
  if (role !== 2) return;
  const key = `${id} ${index}`;
  const changed = +(+value).toFixed(2);
  if (touched.get(key)?.until !== Infinity) touched.set(key, { ...touched.get(key), until: Date.now() + 500 });
  pending.set(key, changed);
  setValue(id, index, changed);
  update(id, index);
}

// the wanted state is sent instead of "toggle", so two devices never work against each other
const toggle = (id, index) => edit(id, index, isOn(id, index) ? 0 : 1);

function reset(id, index) {
  if (role !== 2) return;
  pending.delete(`${id} ${index}`);
  touched.delete(`${id} ${index}`);
  send(`r ${id} ${index}`);
}

const command = line => {
  if (role === 2) send(line);
};

// ---------------------------------------------------------------- scales and texts

// same as Helper::Fadervalue2dBfs()
function toDb(position) {
  if (position <= 0) return -100;
  if (position >= 0.5) return position * 40 - 30;
  return position > 0.25 ? position * 80 - 50 : position * 160 - 70;
}
function toPosition(db) {
  const position = db >= -10 ? (db + 30) / 40 : db >= -30 ? (db + 50) / 80 : (db + 70) / 160;
  return clamp(position, 0, 1);
}
const signed = (value, decimals) => (value > 0 ? "+" : value < 0 ? "−" : "") + Math.abs(value).toFixed(decimals);
const formatDb = db => (db <= -70 ? "−∞" : signed(db, 1));

function format(def, value) {
  switch (def.kind) {
    case "dB":
      return (def.min <= -100 ? formatDb(value) : def.min < 0 ? signed(value, 1) : value.toFixed(1)) + " dB";
    case "Hz":
      return value >= 1000 ? (value / 1000).toFixed(2) + " kHz" : value.toFixed(def.decimals ? 2 : 0) + " Hz";
    case "ms":
      return value.toFixed(value < 10 ? 1 : 0) + " ms";
    case "s":
      return value.toFixed(value < 10 ? 1 : 0) + " s";
    case "%":
      return (value * 100).toFixed(0) + " %";
    case "pan":
      return value < 0 ? "L " + -value : value > 0 ? "R " + value : "Center";
    case "slope":
      return value + " dB/oct";
    case "°LR":
      return (value % 180 ? (value < 0 ? "L " : "R ") : "") + Math.abs(value).toFixed(0) + "°";
    case "°":
      return signed(value, 0) + "°";
    case "°/s":
      return signed(value, 0) + " °/s";
    case "m":
      return value.toFixed(value < 10 ? 2 : 1) + " m";
    case "list":
      return def.options[value] ?? "";
  }
  return def.log ? value.toFixed(1) + " : 1" : value.toFixed(def.decimals);
}

// position 0..1 of a knob
function knobToValue(def, position) {
  if (def.min <= -100 && def.kind === "dB") return toDb(position);
  if (def.log) return def.min * (def.max / def.min) ** position;
  if (def.kind === "ms" || def.kind === "s") return def.min + (def.max - def.min) * position ** 3;
  return def.min + (def.max - def.min) * position;
}
function valueToKnob(def, value) {
  if (def.min <= -100 && def.kind === "dB") return toPosition(value);
  if (def.log) return clamp(Math.log(value / def.min) / Math.log(def.max / def.min), 0, 1);
  const position = clamp((value - def.min) / (def.max - def.min), 0, 1);
  return def.kind === "ms" || def.kind === "s" ? Math.cbrt(position) : position;
}
function roundValue(def, value) {
  if (def.kind === "pan" || def.kind.startsWith("°") || (def.kind === "" && !def.decimals)) return Math.round(value);
  if (def.kind === "%") return Math.round(value * 100) / 100;
  if (def.kind === "Hz" && !def.decimals) return value >= 1000 ? Math.round(value / 10) * 10 : Math.round(value);
  const steps = 10 ** Math.max(1, def.decimals);
  return Math.round(value * steps) / steps;
}

// ---------------------------------------------------------------- strips with fader

let strips = [],
  sendStrips = [];
const CAP = 24; // half height of the fader cap

function drawName(element, source) {
  const color = num(COLOR, source);
  element.textContent = get(NAME, source);
  element.classList.toggle("long", get(NAME, source).length > 6);
  element.classList.toggle("inverted", isOn(INVERTED, source));
  element.style.setProperty("--c", COLORS[color] ?? COLORS[0]);
  element.style.setProperty("--t", [0, 1, 4].includes(color) ? "#fff" : "#111");
}

class Strip {
  // source: channel of the name, color and meter. index: channel of the fader
  constructor(parent, { source, index = source, level = VOLUME, buttons = true, tap = null, onName = null }) {
    Object.assign(this, { source, index, level, tap, pointer: null, position: 0, levels: [] });
    const element = (this.element = create("div", "strip"));
    element.innerHTML = `<button class="name"></button>
      ${buttons ? `<button class="solo">Solo</button><div class="leds"><span class="gate">G</span><span class="comp">C</span></div>` : ""}
      <div class="track">${buttons ? '<div class="meter"><i></i></div>'.repeat(source === MAIN ? 2 : 1) : ""}<div class="slot"><div class="cap"></div></div></div>
      <div class="value"></div>${buttons ? '<button class="mute">Mute</button>' : ""}`;
    for (const name of ["name", "solo", "gate", "comp", "track", "slot", "cap", "value", "mute"])
      this[name] = element.querySelector("." + name);
    this.bars = [...element.querySelectorAll(".meter i")];

    for (const db of [10, 5, 0, -5, -10, -20, -30, -50]) {
      const mark = create("u", db === 0 ? "zero" : "");
      mark.style.top = this.top(toPosition(db));
      this.slot.prepend(mark);
    }

    this.name.onclick = onName;
    if (buttons) {
      this.solo.onpointerdown = () => toggle(SOLO, source);
      this.mute.onpointerdown = () => toggle(MUTE, source);
    }
    if (tap) {
      this.select = new Select(tap, index);
      element.append(this.select.element);
    }

    ownGestures(this.track);
    this.track.onpointerdown = event => {
      if (this.pointer !== null || role !== 2) return;
      this.pointer = event.pointerId;
      this.track.setPointerCapture(event.pointerId);
      this.lastY = event.clientY;
      this.range = this.slot.clientHeight - 2 * CAP;
      hold(level, index);
      element.classList.add("held");
    };
    // relative: the fader never jumps to the finger
    this.track.onpointermove = event => {
      if (event.pointerId !== this.pointer) return;
      const distance = (this.lastY - event.clientY) / this.range / (fine ? 5 : 1);
      this.lastY = event.clientY;
      if (!distance) return;
      this.position = clamp(this.position + distance, 0, 1);
      edit(level, index, toDb(this.position));
    };
    this.track.onpointerup = this.track.onpointercancel = event => {
      if (event.pointerId === this.pointer) this.release();
    };

    parent.append(element);
    for (const id of [NAME, MUTE, SOLO]) this.update(id, source);
    this.update(level, index);
  }

  top(position) {
    return `calc(${CAP}px + (100% - ${2 * CAP}px) * ${1 - position})`;
  }

  release() {
    if (this.pointer === null) return;
    this.pointer = null;
    this.element.classList.remove("held");
    unhold(this.level, this.index);
  }

  update(id, index) {
    if (id === this.level && index === this.index) {
      const db = num(id, index);
      if (this.pointer === null) this.position = toPosition(db);
      this.cap.style.top = this.top(this.position);
      this.value.textContent = formatDb(db);
    }
    if (this.tap && id === defs[this.tap].id && index === this.index) this.select.update();
    if (index !== this.source) return;
    if (id === NAME || id === COLOR || id === INVERTED) drawName(this.name, index);
    if (id === MUTE) this.mute?.classList.toggle("on", isOn(MUTE, index));
    if (id === SOLO) this.solo?.classList.toggle("on", isOn(SOLO, index));
  }

  // level: 120 = 0dBFS, the meter shows -60dB to 0dB
  setMeter(levels, gate, comp) {
    levels.forEach((level, i) => {
      if (this.levels[i] === level) return;
      this.levels[i] = level;
      this.bars[i].style.transform = `scaleY(${1 - clamp((level - 60) / 60, 0, 1)})`;
    });
    this.gate.classList.toggle("on", gate > 0);
    this.comp.classList.toggle("on", comp > 0);
  }
}

const meter = { level: 0, gate: 0, dyn: 0 }; // of the current channel

function showMeters(data) {
  if (view === "routing") {
    showSignals(data);
    return;
  }
  if (view === "meters") {
    showBridge(data);
    return;
  }
  const levels = source => (source === MAIN ? [data[1], data[2]] : [source === SUB ? data[3] : data[4 + source * 3]]);
  for (const strip of view === "channel" ? channelStrip : strips) {
    const i = 4 + strip.source * 3;
    strip.setMeter(levels(strip.source), data[i + 1], data[i + 2]);
  }
  meter.level = Math.max(...levels(channel)) - 120;
  meter.gate = data[5 + channel * 3] / 2;
  meter.dyn = data[6 + channel * 3] / 2;
  if (view === "channel" && (tab === "Gate" || tab === "Dynamics")) drawGraph();
}

// ---------------------------------------------------------------- mixer

function pages() {
  const banks = !target
    ? [
        ["CH", range(0, 32)],
        ["AUX", range(32, 8)],
        ["FX Ret", range(40, 8)],
        ["BUS", range(BUS, 16)],
        ["Matrix", [...range(MATRIX, 6), SUB]],
        ["DCA", range(DCA, 8)],
      ]
    : target < MATRIX
      ? [
          ["CH", range(0, 32)],
          ["AUX", range(32, 8)],
          ["FX Ret", range(40, 8)],
        ]
      : [
          ["BUS", range(BUS, 16)],
          ["Main", [MAIN, SUB]],
        ];
  const result = [];
  for (const [name, channels] of banks) {
    for (let i = 0; i < channels.length; i += size) {
      const part = channels.slice(i, i + size);
      result.push({ channels: part, label: channels.length > 8 ? `${name} ${i + 1}–${i + part.length}` : name });
    }
  }
  return result;
}

function showBank() {
  const list = pages();
  const page = list.find(p => p.channels.includes(first)) ?? list[0];
  $("banks").replaceChildren(
    ...list.map(p => {
      const button = create("button", p === page ? "on" : "", p.label);
      button.onclick = () => {
        first = p.channels[0];
        store("first", first);
        showBank();
      };
      return button;
    }),
  );

  for (const strip of strips) strip.release();
  $("strips").replaceChildren();
  $("master").replaceChildren();
  const level = target ? defs["send" + (target - (target >= MATRIX ? MATRIX : BUS) + 1)]?.id : VOLUME;
  strips = page.channels.map(source => new Strip($("strips"), { source, level, onName: () => openChannel(source) }));
  const master = target || MAIN;
  strips.push(new Strip($("master"), { source: master, onName: () => openChannel(master) }));
  $("mixer").classList.toggle("sends", target > 0);
  $("size").textContent = `${size} Faders`;
  drawTarget();
}

function drawTarget() {
  $("sends").classList.toggle("on", target > 0);
  $("sends").textContent = target ? `Sends to ${get(NAME, target)}` : "Sends";
}

function setTarget(value) {
  target = value;
  showBank();
  subscribe();
}

// items: { label, source: channel for name and color, on, disabled, action }
function pick(title, items) {
  $("pickertitle").textContent = title;
  $("targets").replaceChildren(
    ...items.map(item => {
      const button = create("button", item.source === undefined ? "" : "name", item.label);
      if (item.source !== undefined) drawName(button, item.source);
      button.classList.toggle("on", !!item.on);
      button.disabled = !!item.disabled;
      button.onclick = () => {
        $("picker").hidden = true;
        item.action();
      };
      return button;
    }),
  );
  $("picker").classList.toggle("many", items.length > 40);
  $("picker").hidden = false;
}
$("sends").onclick = () => {
  if (target) {
    setTarget(0);
    return;
  }
  pick(
    "Faders control the sends to",
    [...range(BUS, 16), ...range(MATRIX, 6)].map(bus => ({ source: bus, action: () => setTarget(bus) })),
  );
};
$("picker").onclick = event => {
  if (event.target === $("picker")) $("picker").hidden = true;
};

// ---------------------------------------------------------------- controls of the current view

let controls = []; // { id, index, update() }

// a row with controls or other elements
function addRow(parent, ...items) {
  const element = create("div", "row");
  for (const item of items) {
    if (item.update) {
      controls.push(item);
      item.update();
    }
    element.append(item.element ?? item);
  }
  parent.append(element);
  return element;
}

class Switch {
  constructor(name, label = defs[name].title, question = "", index = channel) {
    this.id = defs[name].id;
    this.index = index;
    this.element = create("button", "switch", label);
    this.element.onclick = () => {
      if (question && !isOn(this.id, index) && role === 2) ask(question, () => toggle(this.id, index));
      else toggle(this.id, index);
    };
  }
  update() {
    this.element.classList.toggle("on", isOn(this.id, this.index));
  }
}

// index can be a list: all of them get the value, the first one is shown
class Select {
  constructor(name, indexes = channel, label = "") {
    const all = [indexes].flat(),
      index = all[0];
    const def = defs[name];
    this.id = def.id;
    this.index = index;
    this.element = create("label", "select", label);
    this.select = document.createElement("select");
    const options =
      def.kind === "slope" ? [6, 12, 18, 24].map(value => [value, format(def, value)]) : def.options.map((option, i) => [i, option]);
    for (const [value, title] of options) this.select.add(new Option(title, value));
    this.select.onchange = () => {
      for (const i of all) edit(this.id, i, +this.select.value);
      this.update();
    };
    this.element.append(this.select);
    this.update();
  }
  update() {
    this.select.value = num(this.id, this.index);
  }
}

// drag up or right = more, double tap = default. index can be a list, see Select
class Knob {
  constructor(name, label = defs[name].title, indexes = channel) {
    const all = [indexes].flat();
    const def = (this.def = defs[name]);
    this.id = def.id;
    this.index = all[0];
    this.position = 0;
    const element = (this.element = create("div", "knob"));
    this.dial = create("div", "dial");
    this.dial.append(create("i"));
    this.value = create("b");
    element.append(create("span", "", label), this.dial, this.value);

    let last = 0,
      moved = false,
      lastTap = 0;
    this.pointer = null;
    const at = event => event.clientX - event.clientY;
    ownGestures(element);
    element.onpointerdown = event => {
      if (this.pointer !== null || role !== 2) return;
      this.pointer = event.pointerId;
      element.setPointerCapture(event.pointerId);
      element.classList.add("held");
      for (const i of all) hold(this.id, i);
      last = at(event);
      moved = false;
    };
    element.onpointermove = event => {
      if (event.pointerId !== this.pointer) return;
      const distance = at(event) - last;
      if (!moved && Math.abs(distance) < 4) return;
      moved = true;
      last = at(event);
      this.position = clamp(this.position + distance / 220 / (fine ? 5 : 1), 0, 1);
      for (const i of all) edit(this.id, i, roundValue(def, knobToValue(def, this.position)));
    };
    element.onpointerup = element.onpointercancel = event => {
      if (event.pointerId !== this.pointer) return;
      this.pointer = null;
      element.classList.remove("held");
      for (const i of all) unhold(this.id, i);
      if (moved) return;
      if (event.timeStamp - lastTap < 350) for (const i of all) reset(this.id, i);
      lastTap = event.timeStamp;
    };
  }
  update() {
    const value = num(this.id, this.index);
    if (this.pointer === null) this.position = valueToKnob(this.def, value);
    this.dial.style.setProperty("--p", valueToKnob(this.def, value));
    this.value.textContent = format(this.def, value);
  }
}

// ---------------------------------------------------------------- channel

let channelStrip = []; // the strip on the left side
let band = 1; // selected EQ-band, 0 = lowcut
const TABS = { Config: "", Gate: "gate", Dynamics: "dyn", EQ: "eq", Sends: "" };

const hasTab = name =>
  functions &&
  (name === "EQ"
    ? functions.bands > 0
    : name === "Gate"
      ? functions.gate
      : name === "Dynamics"
        ? functions.dyn
        : name === "Sends"
          ? functions.sends > 0
          : true);
const param = (name, index = channel) => num(defs[name]?.id, index);
const change = (name, value) => edit(defs[name].id, channel, roundValue(defs[name], clamp(value, defs[name].min, defs[name].max)));

function openChannel(index) {
  channel = index;
  store("channel", channel);
  if (view !== "channel") show("channel");
  else {
    showEditor();
    subscribe();
  }
}

function showEditor() {
  for (const strip of [...channelStrip, ...sendStrips]) strip.release();
  controls = [];
  sendStrips = [];
  $("channelstrip").replaceChildren();
  channelStrip = [new Strip($("channelstrip"), { source: channel })];
  $("sendlist").replaceChildren();
  $("controls").replaceChildren();

  // the server sends the functions of the channel first
  const ready = functions?.index === channel && defs.eq;
  const active = ready && hasTab(tab) ? tab : "Config";
  $("subtabs").replaceChildren(
    ...Object.keys(TABS).map(name => {
      const button = create("button", ready && name === active ? "on" : "", name);
      button.disabled = !ready || !hasTab(name);
      if (TABS[name]) button.append(create("i", "dot"));
      button.dataset.tab = name;
      button.onclick = () => {
        tab = name;
        store("tab", tab);
        showEditor();
        subscribe();
      };
      return button;
    }),
  );
  drawDots();

  if (ready) followAnalyzer(active === "EQ");

  $("graph").hidden = !ready || !["EQ", "Gate", "Dynamics"].includes(active);
  $("sendlist").hidden = active !== "Sends" || !ready;
  if (!ready) return;

  const row = (...items) => addRow($("controls"), ...items);

  switch (active) {
    case "EQ": {
      band = Math.min(band, functions.bands);
      if (!band && !functions.lowcut) band = 1;
      const bands = range(functions.lowcut ? 0 : 1, functions.bands + (functions.lowcut ? 1 : 0)).map(i => {
        const button = create("button", i === band ? "on" : "", i ? String(i) : "Low Cut");
        button.onclick = () => {
          band = i;
          showEditor();
        };
        return button;
      });
      const analyzer = create("button", "switch" + (rtaEq ? " on" : ""), "RTA");
      analyzer.title = "Spectrum of this channel. The analyzer of the mixer is switched to this channel as long as it is shown";
      analyzer.onclick = () => {
        rtaEq = !rtaEq;
        showEditor();
        subscribe();
      };
      row(new Switch("eq", "EQ On"), ...bands, analyzer, ...(rtaEq ? [new Select("route.out.tap", RTA_OUTPUT)] : []));
      if (band)
        row(
          new Knob(`eq${band}.freq`, "Frequency"),
          new Knob(`eq${band}.gain`, "Gain"),
          new Knob(`eq${band}.q`, "Q"),
          new Select(`eq${band}.type`, channel, "Type"),
        );
      else row(new Switch("lowcut", "Low Cut On"), new Knob("lowcut.freq", "Frequency"), new Select("lowcut.slope", channel, "Slope"));
      break;
    }
    case "Gate":
      row(new Switch("gate", "Gate"), new Select("gate.mode", channel, "Mode"), new Select("gate.key", channel, "Key Source"));
      row(...["threshold", "range", "attack", "hold", "release"].map(name => new Knob("gate." + name)));
      break;
    case "Dynamics":
      row(new Switch("dyn", "Dynamics"), new Select("dyn.mode", channel, "Mode"));
      row(...["threshold", "ratio", "makeup", "knee", "attack", "hold", "release", "mix"].map(name => new Knob("dyn." + name)));
      break;
    case "Sends": {
      const base = functions.sends > 6 ? BUS : MATRIX;
      sendStrips = range(0, functions.sends).map(
        i =>
          new Strip($("sendlist"), {
            source: base + i,
            index: channel,
            level: defs[`send${i + 1}`].id,
            buttons: false,
            tap: `send${i + 1}.tap`,
            onName: () => openChannel(base + i),
          }),
      );
      break;
    }
    case "Config": {
      const rename = create("button", "", "Rename");
      rename.onclick = () => askName();
      const swatches = COLORS.map((color, i) => {
        const button = create("button", "swatch");
        button.style.background = color;
        button.onclick = () => edit(COLOR, channel, i);
        return button;
      });
      row(rename, ...swatches, new Switch("inverted", "Inverted"));
      if (functions.lowcut)
        row(
          new Knob("gain"),
          new Switch("phantom", "48 V", "Switch on phantom power (48 V)?"),
          new Switch("phase", "Phase ø"),
          new Select("insert", channel, "Insert"),
        );
      else if (channel < DCA || channel === MAIN) row(new Select("insert", channel, "Insert"));
      if (channel < MATRIX)
        row(new Knob("pan"), new Switch("lr", "Main L/R"), new Knob("sub.level", "M/C Level"), new Switch("sub", "M/C"));
      else if (channel < SUB - 1) row(new Knob("pan"), new Switch("link", "Stereo Link"));
      if (channel < DCA || channel === MAIN) {
        row(create("span", "title", "Mute Groups"), ...range(1, 6).map(i => new Switch(`mutegroup${i}`, String(i))));
        row(create("span", "title", "DCA"), ...range(1, 8).map(i => new Switch(`dca${i}`, String(i))));
      }
      break;
    }
  }
  drawGraph();
}

function drawDots() {
  for (const button of $("subtabs").children) {
    button.querySelector(".dot")?.classList.toggle("on", param(TABS[button.dataset.tab]) !== 0);
  }
}

const step = amount => openChannel((channel + amount + MAIN + 1) % (MAIN + 1));
$("before").onclick = () => step(-1);
$("after").onclick = () => step(1);

function update(id, index) {
  if (id === SOLO_ACTIVE) $("clearsolo").classList.toggle("on", isOn(SOLO_ACTIVE));
  if (id === SELECTED || id === NAME) showSelected();
  if (id === CARD_TYPE) showCardType();
  if (id === NAME && index === target) drawTarget();
  for (const strip of view === "channel" ? [...channelStrip, ...sendStrips] : strips) strip.update(id, index);
  if (view === "meters" && [NAME, COLOR, INVERTED, MUTE].includes(id)) bridgeLayer = null;
  for (const control of controls) if (control.id === id && control.index === index) control.update();
  if (view === "routing") drawRouting();
  if (view === "recorder") drawRecorder();
  if (index === RTA_OUTPUT) updateAnalyzer(id);
  if (view === "effects") {
    if (id === defs.dsp2?.id || (!isBinaural() && id === defs.fx?.id && index === slot)) showEffects();
    else drawEffects();
  }
  if (view !== "channel" || index !== channel) return;
  drawDots();
  drawGraph();
}

$("size").onclick = () => {
  size = size === 16 ? 8 : 16;
  store("size", size);
  showBank();
};
$("fine").onclick = () => {
  fine = !fine;
  $("fine").classList.toggle("on", fine);
};
$("clearsolo").onclick = () => command(`t ${CLEAR_SOLO} 0`);
$("fullscreen").hidden = !document.documentElement.requestFullscreen;
$("fullscreen").onclick = () => (document.fullscreenElement ? document.exitFullscreen() : document.documentElement.requestFullscreen());

// ---------------------------------------------------------------- graphs

const graph = $("graph"),
  pen = graph.getContext("2d");
let graphRequested = false;
let area = { x: 0, y: 0, w: 1, h: 1 }; // of the diagram within the canvas

function drawGraph() {
  if (graphRequested || view !== "channel") return;
  graphRequested = true;
  requestAnimationFrame(() => {
    graphRequested = false;
    if (graph.hidden || !functions || functions.index !== channel) return;
    const scale = devicePixelRatio || 1,
      w = graph.clientWidth,
      h = graph.clientHeight;
    if (graph.width !== Math.round(w * scale)) graph.width = Math.round(w * scale);
    if (graph.height !== Math.round(h * scale)) graph.height = Math.round(h * scale);
    pen.setTransform(scale, 0, 0, scale, 0, 0);
    pen.clearRect(0, 0, w, h);
    pen.font = "11px system-ui, sans-serif";
    if (tab === "EQ") drawEq(w, h);
    else drawDynamics(w, h);
  });
}
new ResizeObserver(drawGraph).observe(graph);

function line(points, color, width, dash = []) {
  pen.beginPath();
  points.forEach(([x, y], i) => (i ? pen.lineTo(x, y) : pen.moveTo(x, y)));
  pen.strokeStyle = color;
  pen.lineWidth = width;
  pen.setLineDash(dash);
  pen.stroke();
  pen.setLineDash([]);
}

function label(content, x, y, align = "left", color = "#97a1ac") {
  pen.fillStyle = color;
  pen.textAlign = align;
  pen.fillText(content, x, y);
}

// Coefficients [a0, a1, a2, b1, b2] of a filter, same as FxMath::RecalcFilterCoefficients_PEQ()
function biquad(type, frequency, gain, q) {
  const V = 10 ** (Math.abs(gain) / 20),
    K = Math.tan((Math.PI * frequency) / samplerate),
    K2 = K * K;
  const R = Math.SQRT2 * K,
    RV = Math.sqrt(2 * V) * K,
    kq = K / q;
  const norm = (n, list) => list.map(value => value / n);
  const plain = 1 + kq + K2,
    poles = [2 * (K2 - 1), 1 - kq + K2];
  switch (type) {
    case 0:
      return norm(plain, [1 - kq + K2, 2 * (K2 - 1), plain, 2 * (K2 - 1), 1 - kq + K2]);
    case 1: {
      const strong = [1 + V * kq + K2, 2 * (K2 - 1), 1 - V * kq + K2],
        weak = [plain, ...poles];
      const [zero, pole] = gain >= 0 ? [strong, weak] : [weak, strong];
      return norm(pole[0], [...zero, pole[1], pole[2]]);
    }
    case 2: {
      const strong = [1 + RV + V * K2, 2 * (V * K2 - 1), 1 - RV + V * K2],
        weak = [1 + R + K2, 2 * (K2 - 1), 1 - R + K2];
      const [zero, pole] = gain >= 0 ? [strong, weak] : [weak, strong];
      return norm(pole[0], [...zero, pole[1], pole[2]]);
    }
    case 3: {
      const strong = [V + RV + K2, 2 * (K2 - V), V - RV + K2],
        weak = [1 + R + K2, 2 * (K2 - 1), 1 - R + K2];
      const [zero, pole] = gain >= 0 ? [strong, weak] : [weak, strong];
      return norm(pole[0], [...zero, pole[1], pole[2]]);
    }
    case 4:
      return norm(plain, [kq, 0, -kq, ...poles]);
    case 5:
      return norm(plain, [1 + K2, 2 * (K2 - 1), 1 + K2, ...poles]);
    case 6:
      return norm(plain, [K2, 2 * K2, K2, ...poles]);
    default:
      return norm(plain, [1, -2, 1, ...poles]);
  }
}

// same as FxMath::CalcChannelLowcut()
function lowcut(frequency, slope) {
  const K = Math.tan((Math.PI * frequency) / samplerate);
  switch (Math.floor(slope / 6)) {
    case 1: {
      const c = 1 / (1 + (2 * Math.PI * frequency) / samplerate);
      return [[c, -c, 0, -c, 0]];
    }
    case 2:
      return [biquad(7, frequency, 0, Math.SQRT1_2)];
    case 3:
      return [[1 / (1 + K), -1 / (1 + K), 0, (K - 1) / (K + 1), 0], biquad(7, frequency, 0, 1)];
    default:
      return [biquad(7, frequency, 0, 0.5411961), biquad(7, frequency, 0, 1.30656296)];
  }
}

function response(filters, frequency) {
  const phi = Math.sin((Math.PI * frequency) / samplerate) ** 2;
  const part = (a, b, c) => (a + b + c) ** 2 - 4 * phi * (a * b + 4 * a * c + b * c - 4 * a * c * phi);
  let magnitude = 1;
  for (const [a0, a1, a2, b1, b2] of filters) magnitude *= part(a0, a1, a2) / part(1, b1, b2);
  return 10 * Math.log10(Math.max(magnitude, 1e-10));
}

const EQ_RANGE = 18;
const eqX = frequency => area.x + (area.w * Math.log10(frequency / 20)) / 3;
const eqY = db => area.y + area.h * (0.5 - db / EQ_RANGE / 2);
const hasGain = i => [1, 2, 3].includes(param(`eq${i}.type`));
const handle = i => (i ? [eqX(param(`eq${i}.freq`)), eqY(hasGain(i) ? param(`eq${i}.gain`) : 0)] : [eqX(param("lowcut.freq")), eqY(-12)]);

function eqFilters(all) {
  const filters = [];
  if (functions.lowcut && (all || param("lowcut"))) filters.push(...lowcut(Math.max(20, param("lowcut.freq")), param("lowcut.slope")));
  if (all || param("eq"))
    for (let i = 1; i <= functions.bands; i++)
      filters.push(biquad(param(`eq${i}.type`), param(`eq${i}.freq`), param(`eq${i}.gain`), param(`eq${i}.q`)));
  return filters;
}

function drawEq(w, h) {
  area = { x: 34, y: 8, w: w - 46, h: h - 28 };
  for (const f of [20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000]) {
    line(
      [
        [eqX(f), area.y],
        [eqX(f), area.y + area.h],
      ],
      "#2d343c",
      1,
    );
    label(f >= 1000 ? f / 1000 + "k" : f, eqX(f), h - 5, "center");
  }
  for (const db of [-15, -10, -5, 0, 5, 10, 15]) {
    line(
      [
        [area.x, eqY(db)],
        [area.x + area.w, eqY(db)],
      ],
      db ? "#2d343c" : "#5b646e",
      1,
    );
    label(signed(db, 0), area.x - 5, eqY(db) + 4, "right");
  }

  const curve = filters => {
    const points = [];
    for (let x = 0; x <= area.w; x += 2)
      points.push([area.x + x, clamp(eqY(response(filters, 20 * 1000 ** (x / area.w))), area.y - 5, area.y + area.h + 5)]);
    return points;
  };
  pen.save();
  pen.beginPath();
  pen.rect(area.x, area.y, area.w, area.h);
  pen.clip();
  if (rtaEq) drawEqSpectrum();
  line(curve(eqFilters(true)), "#6b7580", 1.5, [5, 5]); // with all filters switched on
  line(curve(eqFilters(false)), "#f0a020", 3);
  pen.restore();

  for (let i = functions.lowcut ? 0 : 1; i <= functions.bands; i++) {
    const [x, y] = handle(i);
    pen.beginPath();
    pen.arc(x, y, i === band ? 17 : 13, 0, 7);
    pen.fillStyle = param(i ? "eq" : "lowcut") ? (i === band ? "#f0a020" : "#8a6420") : i === band ? "#97a1ac" : "#4a535d";
    pen.fill();
    pen.strokeStyle = "#fff";
    pen.lineWidth = i === band ? 2 : 1;
    pen.stroke();
    label(i || "LC", x, y + 4, "center", "#111");
  }
}

// Reduction in dB, same calculation as in PageDynamicsBase::DrawCurve()
function dynamicsCurve() {
  if (tab === "Gate") {
    const mode = param("gate.mode");
    return {
      threshold: param("gate.threshold"),
      direction: mode === 4 ? 1 : -1,
      slope: [100, 1, 2, 3, 100][mode],
      knee: 0,
      limit: param("gate.range"),
      wet: 1,
      dry: 0,
    };
  }
  const ratio = Math.max(1, param("dyn.ratio")),
    mix = param("dyn.mix"),
    expander = param("dyn.mode") === 1;
  return {
    threshold: param("dyn.threshold"),
    direction: expander ? -1 : 1,
    slope: expander ? ratio - 1 : 1 - 1 / ratio,
    knee: param("dyn.knee") * 4,
    limit: 120,
    wet: mix * 10 ** (param("dyn.makeup") / 20),
    dry: 1 - mix,
  };
}
function dynamicsOutput(curve, input) {
  let over = curve.direction * (input - curve.threshold);
  if (over <= -curve.knee / 2) over = 0;
  else if (over < curve.knee / 2) over = (over + curve.knee / 2) ** 2 / (2 * curve.knee);
  const gain = curve.dry + curve.wet * 10 ** (Math.min(over * curve.slope, curve.limit) / -20);
  return input + 20 * Math.log10(Math.max(gain, 1e-6));
}

function drawDynamics(w, h) {
  const min = tab === "Gate" ? -80 : -60,
    on = param(TABS[tab]);
  area = { x: 34, y: 8, w: w - 116, h: h - 28 };
  const X = db => area.x + area.w * (1 - db / min),
    Y = db => area.y + (area.h * db) / min;
  for (let db = min; db <= 0; db += 10) {
    line(
      [
        [X(db), area.y],
        [X(db), area.y + area.h],
      ],
      "#2d343c",
      1,
    );
    line(
      [
        [area.x, Y(db)],
        [area.x + area.w, Y(db)],
      ],
      "#2d343c",
      1,
    );
    label(signed(db, 0), X(db), h - 5, "center");
    label(signed(db, 0), area.x - 5, Y(db) + 4, "right");
  }
  line(
    [
      [X(min), Y(min)],
      [X(0), Y(0)],
    ],
    "#4a535d",
    1,
    [4, 4],
  );

  const curve = dynamicsCurve();
  line(
    [
      [X(curve.threshold), area.y],
      [X(curve.threshold), area.y + area.h],
    ],
    "#e9edf1",
    1,
    [6, 4],
  );
  const points = [];
  for (let x = 0; x <= area.w; x += 2) points.push([area.x + x, Y(dynamicsOutput(curve, min * (1 - x / area.w)))]);
  pen.save();
  pen.beginPath();
  pen.rect(area.x, area.y, area.w, area.h);
  pen.clip();
  line(points, on ? "#f0a020" : "#6b7580", 3);
  // current level. The gate can listen to another channel, so the measured reduction is shown and not the curve
  if (meter.level > min) {
    const reduction = tab === "Gate" ? meter.gate : meter.dyn;
    const y = on ? Y(tab === "Gate" ? meter.level - reduction : dynamicsOutput(curve, meter.level)) : Y(meter.level);
    pen.beginPath();
    pen.arc(X(meter.level), clamp(y, area.y, area.y + area.h), 8, 0, 7);
    pen.fillStyle = "#38b45a";
    pen.fill();
  }
  pen.restore();

  // gain reduction 0..30dB
  const reduction = tab === "Gate" ? meter.gate : meter.dyn,
    x = w - 34;
  pen.fillStyle = "#0c0e10";
  pen.fillRect(x, area.y, 24, area.h);
  pen.fillStyle = tab === "Gate" ? "#2f9e52" : "#f0a020";
  pen.fillRect(x, area.y, 24, area.h * Math.min(1, reduction / 30));
  for (const db of [0, 10, 20, 30]) label(db, x - 5, area.y + (area.h * db) / 30 + (db ? 0 : 10), "right");
  label("GR " + reduction.toFixed(1), w - 6, h - 5, "right", "#e9edf1");
}

// EQ: drag a band, two fingers change the Q. Gate and dynamics: drag = threshold
const fingers = new Map();
let drag = null;

const distance = () => {
  const [a, b] = [...fingers.values()];
  return Math.max(30, Math.hypot(a.x - b.x, a.y - b.y));
};
const dragNames = () =>
  tab !== "EQ" ? [TABS[tab] + ".threshold"] : band ? [`eq${band}.freq`, `eq${band}.gain`, `eq${band}.q`] : ["lowcut.freq"];

ownGestures(graph);
graph.onpointerdown = event => {
  if (role !== 2 || fingers.size > 1) return;
  const box = graph.getBoundingClientRect(),
    x = event.clientX - box.left,
    y = event.clientY - box.top;
  if (tab === "EQ" && !fingers.size) {
    let best = 48,
      nearest = -1;
    for (let i = functions.lowcut ? 0 : 1; i <= functions.bands; i++) {
      const [hx, hy] = handle(i),
        away = Math.hypot(hx - x, hy - y) - (i === band ? 6 : 0);
      if (away < best) {
        best = away;
        nearest = i;
      }
    }
    if (nearest < 0) return;
    if (nearest !== band) {
      band = nearest;
      showEditor();
    }
  }
  graph.setPointerCapture(event.pointerId);
  fingers.set(event.pointerId, { x, y });
  for (const name of dragNames()) hold(defs[name].id, channel);
  if (fingers.size === 1) {
    drag = {
      names: dragNames(),
      x: tab === "EQ" ? handle(band)[0] : 0,
      y: tab === "EQ" ? handle(band)[1] : 0,
      threshold: tab === "EQ" ? 0 : param(dragNames()[0]),
    };
  } else if (band) {
    drag.distance = distance();
    drag.q = param(`eq${band}.q`);
  }
};
graph.onpointermove = event => {
  const finger = fingers.get(event.pointerId);
  if (!finger || !drag) return;
  const box = graph.getBoundingClientRect(),
    x = event.clientX - box.left,
    y = event.clientY - box.top;
  const slow = fine ? 5 : 1,
    dx = (x - finger.x) / slow,
    dy = (y - finger.y) / slow;
  Object.assign(finger, { x, y });

  if (tab !== "EQ") {
    drag.threshold = clamp(drag.threshold + (dx / area.w) * (tab === "Gate" ? 80 : 60), defs[drag.names[0]].min, 0);
    change(drag.names[0], drag.threshold);
  } else if (fingers.size > 1) {
    if (band && drag.q) change(`eq${band}.q`, (drag.q * drag.distance) / distance()); // fingers apart = wider
  } else {
    drag.x = clamp(drag.x + dx, area.x, area.x + area.w);
    drag.y += dy;
    change(band ? `eq${band}.freq` : "lowcut.freq", 20 * 1000 ** ((drag.x - area.x) / area.w));
    if (band && hasGain(band)) {
      drag.y = clamp(drag.y, eqY(15), eqY(-15));
      change(`eq${band}.gain`, (0.5 - (drag.y - area.y) / area.h) * 2 * EQ_RANGE);
    }
  }
};
graph.onpointerup = graph.onpointercancel = event => {
  if (!fingers.delete(event.pointerId) || fingers.size) return;
  for (const name of drag.names) unhold(defs[name].id, channel);
  drag = null;
};

// ---------------------------------------------------------------- display

const canvas = $("canvas"),
  context = canvas.getContext("2d", { alpha: false });
const TILE_WIDTH = 32,
  TILE_HEIGHT = 16;

// counterpart of WebScreen::EncodeBlock()
function drawScreen(data) {
  for (let pos = 1; pos < data.length;) {
    const x = data[pos] * TILE_WIDTH,
      y = data[pos + 1] * TILE_HEIGHT;
    const w = Math.min(data[pos + 2] * TILE_WIDTH, canvas.width - x),
      h = Math.min(TILE_HEIGHT, canvas.height - y);
    pos += 3;

    const image = context.createImageData(w, h);
    const pixels = new Uint32Array(image.data.buffer);
    const colors = new Uint32Array(64).fill(0xff000000);
    let previous = 0xff000000;
    for (let i = 0; i < pixels.length;) {
      const code = data[pos++];
      let n = code & 63;
      switch (code >> 6) {
        case 0:
          for (; n >= 0; n--, pos += 2) {
            const c = data[pos] | (data[pos + 1] << 8);
            const r = c >> 11,
              g = (c >> 5) & 63,
              b = c & 31;
            previous = (0xff000000 | (((b << 3) | (b >> 2)) << 16) | (((g << 2) | (g >> 4)) << 8) | (r << 3) | (r >> 2)) >>> 0;
            colors[(c ^ (c >> 5) ^ (c >> 11)) & 63] = previous;
            pixels[i++] = previous;
          }
          break;
        case 1:
          if (n === 63) n += data[pos++];
          pixels.fill(previous, i, i + n + 1);
          i += n + 1;
          break;
        case 2:
          if (n === 63) n += data[pos++];
          for (; n >= 0; n--, i++) pixels[i] = pixels[i - w];
          previous = pixels[i - 1];
          break;
        case 3:
          pixels[i++] = previous = colors[n];
          break;
      }
    }
    context.putImageData(image, x, y);
  }
}

for (const button of document.querySelectorAll("[data-key]")) {
  const release = () => {
    if (!button.classList.contains("pressed")) return;
    button.classList.remove("pressed");
    command(`k ${button.dataset.key} 0`);
  };
  button.onpointerdown = event => {
    button.setPointerCapture(event.pointerId);
    button.classList.add("pressed");
    command(`k ${button.dataset.key} 1`);
  };
  button.onpointerup = button.onpointercancel = release;
}

// drag up or right = turn clockwise, tap = press
for (let number = 1; number <= 6; number++) {
  const knob = document.createElement("div"),
    mark = document.createElement("i");
  knob.className = "encoder";
  knob.append(mark);
  $("encoders").append(knob);
  let pointer = null,
    last = 0,
    moved = false,
    angle = 0;
  const position = event => event.clientX - event.clientY;
  const turn = steps => {
    angle += steps * 15;
    mark.style.transform = `rotate(${angle}deg)`;
    command(`e ${number} ${steps}`);
  };
  knob.onpointerdown = event => {
    if (pointer !== null) return;
    pointer = event.pointerId;
    knob.setPointerCapture(pointer);
    knob.classList.add("held");
    last = position(event);
    moved = false;
  };
  knob.onpointermove = event => {
    if (event.pointerId !== pointer) return;
    const steps = Math.trunc((position(event) - last) / 10);
    if (!steps) return;
    last += steps * 10;
    moved = true;
    turn(steps);
  };
  knob.onpointerup = knob.onpointercancel = event => {
    if (event.pointerId !== pointer) return;
    pointer = null;
    knob.classList.remove("held");
    if (!moved && event.type === "pointerup") command(`k enc${number} 1\nk enc${number} 0`);
  };
  knob.addEventListener(
    "wheel",
    event => {
      event.preventDefault();
      turn(event.deltaY < 0 ? 1 : -1);
    },
    { passive: false },
  );
}

function showSelected() {
  const label = document.createElement("small");
  label.textContent = "Channel";
  $("selected").replaceChildren(label, get(NAME, num(SELECTED)));
}
const select = step => command(`s ${SELECTED} 0 ${(num(SELECTED) + step + MAIN + 1) % (MAIN + 1)}`);
$("prev").onclick = () => select(-1);
$("next").onclick = () => select(1);

// ---------------------------------------------------------------- meterbridge

const EXTRA_METERS = 4 + (MAIN + 1) * 3; // position of the levels without a channel, see WebServer::BuildMeters()

// level: position within the message, source: channel for name, color and reduction
const METERS = [
  ["Channels", range(0, 32)],
  ["AUX", range(32, 8)],
  ["FX Return", range(40, 8)],
  ["Bus", range(BUS, 16)],
  ["Matrix", range(MATRIX, 6)],
  ["Sub", [SUB]],
]
  .flatMap(([group, sources]) => sources.map(source => ({ group, source, level: 4 + source * 3 })))
  .concat(
    ["L", "R"].map((label, i) => ({ group: "Main", source: MAIN, level: 1 + i, label })),
    ["Mon L", "Mon R", "Talk"].map((label, i) => ({ group: "Monitor", level: EXTRA_METERS + 16 + i, label })),
    range(0, 8).map(i => ({ group: "FX Insert", level: EXTRA_METERS + i, label: `${5 + (i >> 1)} ${i % 2 ? "R" : "L"}` })),
    ["Linux L", "Linux R", "Surr C", "Surr BL", "Surr BR", "Surr LFE", "Osc 1", "Osc 2"].map((label, i) => ({
      group: "DSP2",
      level: EXTRA_METERS + 8 + i,
      label,
    })),
  )
  .map(entry => ({
    ...entry,
    peak: 0,
    peakUntil: 0,
    clip: false,
    gate: entry.source < 32,
    dyn: entry.source < 32 || (entry.source >= BUS && entry.source < MATRIX + 6) || entry.source === SUB || entry.source === MAIN,
  }));

const bridge = $("bridge"),
  ink = bridge.getContext("2d");
let bridgeLayer = null; // everything that does not move
let bridgeRequested = false,
  bridgeData = null;

// 32 or 16 meters per row. A group that fits into one row is not divided
function layoutBridge(w, h) {
  const columns = w < 900 ? 16 : 32;
  let row = 0,
    column = 0;
  METERS.forEach((entry, i) => {
    const starts = entry.group !== METERS[i - 1]?.group;
    const count = starts ? METERS.filter(other => other.group === entry.group).length : 1;
    if (column === columns || (starts && count <= columns && column + count > columns)) {
      row++;
      column = 0;
    }
    Object.assign(entry, { row, column: column++, starts: starts || column === 1 });
  });
  const width = w / columns,
    height = h / (row + 1);
  for (const entry of METERS)
    Object.assign(entry, {
      x: entry.column * width,
      y: entry.row * height,
      w: width,
      h: height,
      top: entry.row * height + 18,
      bottom: (entry.row + 1) * height - 50,
    });
}

function drawBridgeLayer(w, h, scale) {
  layoutBridge(w, h);
  bridgeLayer = document.createElement("canvas");
  bridgeLayer.width = bridge.width;
  bridgeLayer.height = bridge.height;
  const layer = bridgeLayer.getContext("2d");
  layer.setTransform(scale, 0, 0, scale, 0, 0);
  layer.fillStyle = "#15181c";
  layer.fillRect(0, 0, w, h);
  for (const { x, y, w: width, h: height, top, bottom, group, starts, source, label: name } of METERS) {
    layer.fillStyle = "#1f242a";
    layer.fillRect(x + 1, y + 15, width - 2, height - 19);
    if (starts) {
      layer.textAlign = "left";
      layer.font = "600 11px system-ui, sans-serif";
      layer.fillStyle = "#97a1ac";
      layer.fillText(group, x + 2, y + 11);
    }
    layer.fillStyle = "#3a424c";
    for (let db = -50; db < 0; db += 10) layer.fillRect(x + 2, Math.round(top + ((bottom - top) * -db) / 60), width - 4, 1);

    // name of the channel in its color, divided into two lines if necessary
    const color = source === undefined ? 0 : num(COLOR, source),
      inverted = source !== undefined && isOn(INVERTED, source),
      muted = source !== undefined && isOn(MUTE, source);
    const chip = bottom + 15;
    layer.fillStyle = inverted ? "#000" : (COLORS[color] ?? COLORS[0]);
    layer.fillRect(x + 2, chip, width - 4, 27);
    if (muted) {
      layer.fillStyle = "#e0342b";
      layer.fillRect(x + 2, chip + 27, width - 4, 3);
    }
    layer.fillStyle = inverted ? COLORS[color] : [0, 1, 4].includes(color) ? "#fff" : "#111";
    layer.font = "600 10px system-ui, sans-serif";
    layer.textAlign = "center";
    const text = name ?? get(NAME, source),
      space = width - 6;
    let split = text.length;
    if (layer.measureText(text).width > space) {
      const gap = text.search(/[ -]|\d+$/);
      split = gap > 0 && layer.measureText(text.slice(0, gap)).width <= space * 1.3 ? gap : Math.ceil(text.length / 2);
    }
    const lines = [text.slice(0, split), text.slice(split).trim()].filter(Boolean);
    lines.forEach((part, i) => layer.fillText(part, x + width / 2, chip + (lines.length > 1 ? 11 + i * 11 : 17), space));
  }
}

function showBridge(data) {
  bridgeData = data;
  const now = performance.now();
  for (const entry of METERS) {
    const level = data[entry.level];
    if (level >= 126) entry.clip = true;
    if (level >= entry.peak) {
      entry.peak = level;
      entry.peakUntil = now + 1500;
    } else if (now > entry.peakUntil) entry.peak = Math.max(level, entry.peak - 1.5); // 30dB per second
  }
  if (bridgeRequested) return;
  bridgeRequested = true;
  requestAnimationFrame(drawBridge);
}

function drawBridge() {
  bridgeRequested = false;
  const scale = devicePixelRatio || 1,
    w = bridge.clientWidth,
    h = bridge.clientHeight,
    data = bridgeData;
  if (view !== "meters" || !w || !data) return;
  if (!bridgeLayer || bridge.width !== Math.round(w * scale) || bridge.height !== Math.round(h * scale)) {
    bridge.width = Math.round(w * scale);
    bridge.height = Math.round(h * scale);
    drawBridgeLayer(w, h, scale);
  }
  ink.setTransform(1, 0, 0, 1, 0, 0);
  ink.drawImage(bridgeLayer, 0, 0);
  ink.setTransform(scale, 0, 0, scale, 0, 0);
  ink.font = "10px system-ui, sans-serif";
  ink.textAlign = "center";

  for (const entry of METERS) {
    const { x, w: width, top, bottom, source, gate, dyn, peak, clip } = entry;
    const size = bottom - top,
      Y = db => top + size * clamp(-db / 60, 0, 1),
      db = data[entry.level] - 120;
    const bars = (gate ? 1 : 0) + (dyn ? 1 : 0),
      barWidth = Math.max(3, Math.floor(width * 0.13)),
      left = x + 4,
      right = x + width - 4 - bars * (barWidth + 1);

    ink.fillStyle = "#0c0e10";
    ink.fillRect(left, top, right - left, size);
    for (const [from, to, color] of [
      [-60, -15, "#38b45a"],
      [-15, -3, "#f3d13b"],
      [-3, 0, "#e0342b"],
    ]) {
      if (db <= from) break;
      ink.fillStyle = color;
      ink.fillRect(left, Y(Math.min(db, to)), right - left, Y(from) - Y(Math.min(db, to)));
    }
    if (peak > 60) {
      ink.fillStyle = peak >= 117 ? "#ff6a60" : "#fff";
      ink.fillRect(left, Math.min(bottom - 2, Y(peak - 120)), right - left, 2);
    }

    // gain reduction from the top, 0..30dB
    [
      [gate, 1, "#5fb8ff"],
      [dyn, 2, "#f0a020"],
    ]
      .filter(bar => bar[0])
      .forEach(([, offset, color], i) => {
        const reduction = data[4 + source * 3 + offset] / 2;
        ink.fillStyle = "#0c0e10";
        ink.fillRect(right + 1 + i * (barWidth + 1), top, barWidth, size);
        ink.fillStyle = color;
        ink.fillRect(right + 1 + i * (barWidth + 1), top, barWidth, size * Math.min(1, reduction / 30));
      });

    // highest level or clip
    if (clip) {
      ink.fillStyle = "#e0342b";
      ink.fillRect(x + 2, bottom + 2, width - 4, 12);
    }
    ink.fillStyle = clip ? "#fff" : "#97a1ac";
    ink.fillText(clip ? "CLIP" : peak <= 0 ? "−∞" : signed(Math.round(peak - 120), 0), x + width / 2, bottom + 12);
  }
}
new ResizeObserver(() => {
  bridgeLayer = null;
  if (bridgeData) drawBridge();
}).observe(bridge);

$("clearpeaks").onclick = () => {
  for (const entry of METERS) Object.assign(entry, { peak: 0, clip: false });
  rtaPeaks.fill(0);
  drawSpectrum();
};
bridge.onclick = event => {
  const box = bridge.getBoundingClientRect(),
    x = event.clientX - box.left,
    y = event.clientY - box.top;
  const entry = METERS.find(meter => x >= meter.x && x < meter.x + meter.w && y >= meter.y && y < meter.y + meter.h);
  if (entry?.source !== undefined) openChannel(entry.source);
};

// ---------------------------------------------------------------- analyzer (RTA)

// There is only one analyzer. It is connected to the last output of DSP1, so its source is a part of the routing
const RTA_OUTPUT = 63,
  RTA_BANDS = 64,
  RTA_MIN = -90;
// center of a band, see rtaProcess() of DSP2: FFT with 512 points
const rtaFrequency = i => ((samplerate / 512) * 255 * (Math.exp(0.07 * i) - 1)) / 81.2694638;
const rtaLevels = new Array(RTA_BANDS).fill(0),
  rtaPeaks = new Array(RTA_BANDS).fill(0),
  rtaUntil = new Array(RTA_BANDS).fill(0); // 0.5dB per step, 240 = 0dBFS
let rtaEq = false; // spectrum behind the EQ-curve
let rtaTake = false; // connect the analyzer to the current channel as soon as its source is known
let rtaBefore = null; // [source, tappoint] before the EQ has used the analyzer
let rtaOwn = 0; // source set by the EQ
let rtaLastSource = 0,
  rtaTime = 0;
let rtaHold = false,
  rtaFreeze = false,
  rtaCursor = null;

const rtaVisible = () => (view === "meters" ? meterTab === "RTA" : view === "channel" && rtaEq && tab === "EQ");
const rtaSource = () => route("route.out", RTA_OUTPUT);
const sourceOf = index => (index < 64 ? index + 1 : index === SUB ? 75 : index === MAIN ? 73 : index - MATRIX + 76); // channel -> DSP-source
const analyzes = index => rtaSource() === sourceOf(index) || (index === MAIN && rtaSource() === 74);

function analyzerName(value) {
  if (value === 73 || value === 74) return value === 73 ? "Main L" : "Main R";
  if (value >= 1 && value <= 40 && route("route.out.tap", RTA_OUTPUT)) return get(NAME, value - 1); // the first tappoint is the input of the DSP
  return sourceChannel(value) >= 0 ? get(NAME, sourceChannel(value)) : sourceName("DSP Output", value);
}

function setAnalyzer(source, tap) {
  edit(defs["route.out"].id, RTA_OUTPUT, source);
  edit(defs["route.out.tap"].id, RTA_OUTPUT, tap);
}

// The EQ borrows the analyzer. It is only connected when a channel is opened, so two devices never fight for it
function followAnalyzer(isEq) {
  if (isEq && rtaEq) {
    rtaTake = true;
    takeAnalyzer();
  } else releaseAnalyzer();
}
function takeAnalyzer() {
  // OMC sends source and tappoint as soon as they are needed
  if (!rtaTake || role !== 2 || !get(defs["route.out"].id, RTA_OUTPUT) || !get(defs["route.out.tap"].id, RTA_OUTPUT)) return;
  rtaTake = false;
  if (analyzes(channel)) return;
  const tap = rtaBefore && rtaSource() === rtaOwn ? route("route.out.tap", RTA_OUTPUT) : 2; // post EQ
  rtaBefore ??= [rtaSource(), route("route.out.tap", RTA_OUTPUT)];
  rtaOwn = sourceOf(channel);
  setAnalyzer(rtaOwn, tap);
}
function releaseAnalyzer() {
  rtaTake = false;
  if (!rtaBefore) return;
  const before = rtaBefore;
  rtaBefore = null;
  if (rtaSource() === rtaOwn) setAnalyzer(...before); // otherwise somebody else uses it
}

// source or tappoint has changed
function updateAnalyzer(id) {
  if (id !== defs["route.out"]?.id && id !== defs["route.out.tap"]?.id) return;
  if (rtaSource() !== rtaLastSource) {
    rtaLastSource = rtaSource();
    rtaPeaks.fill(0);
  }
  if (view === "meters") drawSpectrum();
  if (view === "channel") {
    takeAnalyzer();
    drawGraph();
  }
}

function showMeterTab() {
  controls = [];
  rtaFreeze = false;
  rtaCursor = null;
  $("subtabs").replaceChildren(
    ...["Levels", "RTA"].map(name => {
      const button = create("button", name === meterTab ? "on" : "", name);
      button.onclick = () => {
        meterTab = name;
        store("metertab", name);
        showMeterTab();
        subscribe();
      };
      return button;
    }),
  );
  $("bridge").hidden = meterTab !== "Levels";
  $("spectrum").hidden = $("rtabar").hidden = meterTab !== "RTA";
  $("rtatap").replaceChildren();
  if (meterTab !== "RTA" || !defs["route.out"]) return;
  const tap = new Select("route.out.tap", RTA_OUTPUT, "Tap");
  controls.push(tap);
  $("rtatap").append(tap.element);
  drawSpectrum();
}

function showSpectrum(data) {
  if (!rtaVisible() || (view === "meters" && rtaFreeze)) return;
  const now = (rtaTime = performance.now());
  for (let i = 0; i < RTA_BANDS; i++) {
    const level = (rtaLevels[i] = data[i + 1]);
    if (level >= rtaPeaks[i]) {
      rtaPeaks[i] = level;
      rtaUntil[i] = now + 1500;
    } else if (!rtaHold && now > rtaUntil[i]) rtaPeaks[i] = Math.max(level, rtaPeaks[i] - 2); // 20dB per second
  }
  if (view === "meters") drawSpectrum();
  else drawGraph();
}

function drawEqSpectrum() {
  if (!analyzes(channel)) {
    if (!rtaTake && rtaSource()) label(`The analyzer shows ${analyzerName(rtaSource())}`, area.x + area.w - 8, area.y + 14, "right");
    return;
  }
  if (performance.now() - rtaTime > 1000) return;
  const Y = level => area.y + area.h * clamp((level / 2 - 120) / RTA_MIN, 0, 1);
  pen.beginPath();
  pen.moveTo(area.x, area.y + area.h);
  pen.lineTo(area.x, Y(rtaLevels[1]));
  for (let i = 1; i < RTA_BANDS; i++) pen.lineTo(eqX(rtaFrequency(i)), Y(rtaLevels[i]));
  pen.lineTo(eqX(rtaFrequency(RTA_BANDS - 1)), area.y + area.h);
  pen.fillStyle = "rgba(75, 160, 200, .32)";
  pen.fill();
  label(`RTA ${analyzerName(rtaSource())}, top = 0 dBFS, bottom = −90 dBFS`, area.x + area.w - 8, area.y + 14, "right");
}

const spectrum = $("spectrum"),
  brush = spectrum.getContext("2d");
let spectrumRequested = false;
const spectrumArea = { x: 40, y: 10, w: 1, h: 1 };

function drawSpectrum() {
  if (spectrumRequested || view !== "meters" || meterTab !== "RTA") return;
  spectrumRequested = true;
  requestAnimationFrame(() => {
    spectrumRequested = false;
    const scale = devicePixelRatio || 1,
      w = spectrum.clientWidth,
      h = spectrum.clientHeight;
    if (!w || !h) return;
    if (spectrum.width !== Math.round(w * scale)) spectrum.width = Math.round(w * scale);
    if (spectrum.height !== Math.round(h * scale)) spectrum.height = Math.round(h * scale);
    const { x: left, y: top } = spectrumArea,
      width = (spectrumArea.w = w - left - 12),
      height = (spectrumArea.h = h - top - 24),
      bottom = top + height;
    const X = f => left + width * clamp(Math.log10(f / 20) / 3, 0, 1),
      Y = db => top + height * clamp(db / RTA_MIN, 0, 1);
    brush.setTransform(scale, 0, 0, scale, 0, 0);
    brush.clearRect(0, 0, w, h);
    brush.font = "11px system-ui, sans-serif";
    const rect = (x, y, width, height, color) => {
      brush.fillStyle = color;
      brush.fillRect(x, y, width, height);
    };

    brush.textAlign = "right";
    for (let db = 0; db >= RTA_MIN; db -= 10) {
      rect(left, Math.round(Y(db)), width, 1, "#2d343c");
      brush.fillStyle = "#97a1ac";
      brush.fillText(signed(db, 0), left - 6, Y(db) + 4);
    }
    brush.textAlign = "center";
    for (const f of [20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000]) {
      rect(Math.round(X(f)), top, 1, height, "#2d343c");
      brush.fillStyle = "#97a1ac";
      brush.fillText(f >= 1000 ? f / 1000 + "k" : f, X(f), h - 7);
    }

    // the first band is DC. The borders are in the middle between two bands
    let strongest = 1;
    const gradient = brush.createLinearGradient(0, top, 0, bottom);
    for (const [position, color] of [
      [0, "#e0342b"],
      [0.07, "#f3d13b"],
      [0.25, "#38b45a"],
      [1, "#20663a"],
    ])
      gradient.addColorStop(position, color);
    for (let i = 1; i < RTA_BANDS; i++) {
      const from = X(i > 1 ? Math.sqrt(rtaFrequency(i - 1) * rtaFrequency(i)) : 20),
        to = X(Math.sqrt(rtaFrequency(i) * rtaFrequency(i + 1)));
      if (to - from < 1) continue; // above 20 kHz
      const y = Y(rtaLevels[i] / 2 - 120),
        peak = Y(rtaPeaks[i] / 2 - 120);
      rect(from, y, to - from - 1, bottom - y, gradient);
      if (peak < bottom - 1) rect(from, peak, to - from - 1, 2, "#fff");
      if (rtaLevels[i] > rtaLevels[strongest]) strongest = i;
    }

    const text = i => `≈ ${format({ kind: "Hz" }, rtaFrequency(i))}   ${rtaLevels[i] ? signed(rtaLevels[i] / 2 - 120, 1) : "−∞"} dBFS`;
    if (rtaCursor !== null) {
      const f = 20 * 1000 ** clamp((rtaCursor - left) / width, 0, 1);
      let i = 1;
      while (i < RTA_BANDS - 1 && Math.sqrt(rtaFrequency(i) * rtaFrequency(i + 1)) < f) i++;
      rect(Math.round(X(f)), top, 1, height, "#f0a020");
      setText($("rtavalue"), `${text(i)}   (peak ${rtaPeaks[i] ? signed(rtaPeaks[i] / 2 - 120, 1) : "−∞"})`);
      setText($("rtahint"), "At the finger");
    } else {
      setText($("rtavalue"), rtaLevels[strongest] > 60 ? text(strongest) : "No signal");
      setText($("rtahint"), "Strongest frequency");
    }
    setText($("rtasource"), "Source: " + analyzerName(rtaSource()));
    $("rtahold").classList.toggle("on", rtaHold);
    $("rtafreeze").classList.toggle("on", rtaFreeze);
  });
}
new ResizeObserver(drawSpectrum).observe(spectrum);

$("rtahold").onclick = () => {
  rtaHold = !rtaHold;
  drawSpectrum();
};
$("rtafreeze").onclick = () => {
  rtaFreeze = !rtaFreeze;
  drawSpectrum();
};
$("rtasource").onclick = () => {
  const tap = route("route.out.tap", RTA_OUTPUT),
    hasTaps = value => value < 82;
  // monitor and talkback only exist behind the fader
  const item = (value, entry) => ({
    ...entry,
    on: rtaSource() === value,
    action: () => setAnalyzer(value, hasTaps(value) && tap && hasTaps(rtaSource()) ? tap : 4),
  });
  pick("Source of the analyzer", [
    item(73, { label: "Main L" }),
    item(74, { label: "Main R" }),
    item(75, { source: SUB }),
    item(90, { label: "Monitor L" }),
    item(91, { label: "Monitor R" }),
    item(92, { label: "Talkback" }),
    ...[...range(0, 64), ...range(MATRIX, 6)].map(index => item(sourceOf(index), { source: index })),
  ]);
};
ownGestures(spectrum);
spectrum.onpointerdown = spectrum.onpointermove = event => {
  if (event.type === "pointermove" && rtaCursor === null) return;
  rtaCursor = event.clientX - spectrum.getBoundingClientRect().left;
  drawSpectrum();
};
spectrum.onpointerup =
  spectrum.onpointercancel =
  spectrum.onpointerleave =
    () => {
      rtaCursor = null;
      drawSpectrum();
    };

// ---------------------------------------------------------------- routing

// Three stages one after the other: FPGA -> DSP input -> channels -> DSP output -> FPGA. Every destination has exactly
// one source. Destinations are indexes, sources are values (0 = off) of the parameters, see FPGA_xxx and DSP_BUF_IDX_xxx
const STAGES = {
  FPGA: {
    route: "route.fpga",
    sources: () => [
      ["XLR", range(1, xlrInputs)],
      ["Card", range(33, 32)],
      ["AUX / TB", range(65, 8)],
      ["DSP Out", range(73, 40)],
      ["AES50 A", range(113, 48)],
      ["AES50 B", range(161, 48)],
    ],
    targets: () => [
      ["DSP In", range(72, 40)],
      ["XLR", range(0, xlrOutputs)],
      ["AUX", range(64, 8)],
      ["Ultranet", range(16, 16)],
      ["Card", range(32, 32)],
      ["AES50 A", range(112, 48)],
      ["AES50 B", range(160, 48)],
    ],
  },
  "DSP Input": {
    route: "route.in",
    sources: () => DSP_SOURCES,
    targets: () => [
      ["Channels", range(0, 32)],
      ["AUX", range(32, 8)],
    ],
  },
  "DSP Output": {
    route: "route.out",
    sources: () => DSP_SOURCES,
    targets: () => [
      ["DSP Out", range(0, 40)],
      ["FX Send", range(40, 16)],
      ["DSP2", range(56, 8)],
    ],
  },
};
const DSP_SOURCES = [
  ["DSP In", range(1, 40)],
  ["Bus", range(49, 16)],
  ["Main / Matrix", range(73, 9)],
  ["FX", [...range(41, 8), ...range(65, 8)]],
  ["Other", range(82, 11)],
];

let stage = load("stage", "FPGA");
if (!STAGES[stage]) stage = "FPGA";
const selection = {}; // per stage: { target, source: names of the groups, first: position within the group, count }
let sameSource = false; // several destinations get the same source instead of the following ones
let autoNext = false;
const undoList = []; // changes of this device, [id, index, old value]
let sourceTiles = [],
  targetTiles = []; // { value or index, element, ... }

const route = (name, index) => num(defs[name]?.id, index);
const numbered = (name, first, index) => `${name} ${index - first + 1}`;
const sides = (number, index) => `FX ${number} ${index % 2 ? "R" : "L"}`;

function sourceName(where, value) {
  if (where !== "FPGA" && value >= 41 && value <= 48) return sides(((value - 41) >> 1) + 1, value - 41);
  if (where !== "FPGA" && value >= 65 && value <= 72) return sides(((value - 65) >> 1) + 5, value - 65);
  return (defs[STAGES[where].route]?.options[value] ?? "").replace(/^(FPGA|DSP2) -> /, "").replace(/^OFF$/, "Off");
}

function targetName(where, index) {
  if (where === "DSP Input") return index < 32 ? `CH ${index + 1}` : `AUX ${index - 31}`;
  if (where === "DSP Output") {
    if (index < 32) return numbered("DSP Out", 0, index);
    if (index < 40) return numbered("DSP Aux", 32, index);
    if (index < 56) return sides(((index - 40) >> 1) + 1, index);
    return ["Linux L", "Linux R", "AES/EBU L", "AES/EBU R", "Unused 5", "Unused 6", "Unused 7", "RTA"][index - 56];
  }
  if (index < 16) return numbered("XLR Out", 0, index);
  if (index < 32) return numbered("Ultranet", 16, index);
  if (index < 64) return numbered("Card Out", 32, index);
  if (index < 70) return numbered("AUX Out", 64, index);
  if (index < 72) return index === 70 ? "C-Room L" : "C-Room R";
  if (index < 112) return numbered("DSP In", 72, index);
  return index < 160 ? numbered("A Out", 112, index) : numbered("B Out", 160, index);
}

const channelsOf = source => range(0, 40).filter(index => route("route.in", index) === source); // DSP-source -> channels
const sourceChannel = value =>
  value >= 41 && value <= 64 ? value - 1 : value === 75 ? SUB : value >= 76 && value <= 81 ? value - 76 + MATRIX : -1;

// where does the signal come from? Limited, as the user is able to connect a loop
function pathTo(where, value, depth = 0) {
  const name = sourceName(where, value),
    channelName = where !== "FPGA" && sourceChannel(value) >= 0 ? get(NAME, sourceChannel(value)) : "";
  if (depth < 4 && where === "FPGA" && value >= 73 && value <= 112)
    return [...pathTo("DSP Output", route("route.out", value - 73), depth + 1), name];
  if (depth < 4 && where !== "FPGA" && value >= 1 && value <= 40)
    return [...pathTo("FPGA", route("route.fpga", value + 71), depth + 1), name];
  return [channelName && channelName !== name ? `${name} "${channelName}"` : name];
}

const groupOf = (groups, name) => groups.find(group => group[0] === name) ?? groups[0];
const selectedIndexes = () => {
  const { target, first, count } = selection[stage];
  return groupOf(STAGES[stage].targets(), target)[1].slice(first, first + count);
};

function openRouting(name, index) {
  stage = name;
  const [group, list] = STAGES[stage].targets().find(entry => entry[1].includes(index));
  selection[stage] = { target: group, first: list.indexOf(index), count: 1 };
  show("routing");
}

// shows the group with the current source of the selected destination. Only at the beginning: when several destinations
// are connected one after the other, the group must not change by itself
function followSource() {
  const current = route(STAGES[stage].route, selectedIndexes()[0]);
  const group = STAGES[stage].sources().find(entry => entry[1].includes(current));
  if (group) selection[stage].source = group[0];
}

function showRouting() {
  controls = [];
  const ready = !!defs["route.fpga"];
  $("subtabs").replaceChildren(
    ...Object.keys(STAGES).map(name => {
      const button = create("button", name === stage ? "on" : "", name);
      button.onclick = () => {
        stage = name;
        store("stage", stage);
        showRouting();
      };
      return button;
    }),
  );
  if (!ready) return;
  if (!selection[stage]) selection[stage] = { target: STAGES[stage].targets()[0][0], first: 0, count: 1 };
  if (!selection[stage].source) followSource();
  const chosen = selection[stage];

  const fill = (side, kind, onGroup) => {
    const groups = STAGES[stage][side + "s"]();
    const [current, list] = groupOf(groups, chosen[side]);
    $(side + "groups").replaceChildren(
      ...groups
        .filter(group => group[1].length)
        .map(([name]) => {
          const button = create("button", name === current ? "on" : "", name);
          if (side === "source") button.append(create("i", "dot")); // contains a current source
          button.onclick = () => onGroup(name);
          return button;
        }),
    );
    const tiles = list.map(key => {
      const element = create("button", "tile " + kind);
      element.innerHTML = "<span></span><b></b><small></small><i></i>";
      const [top, middle, bottom, led] = element.children;
      return { key, element, top, middle, bottom, led, signal: null };
    });
    $(side + "tiles").replaceChildren(...tiles.map(tile => tile.element));
    return tiles;
  };
  sourceTiles = fill("source", "source", name => {
    chosen.source = name;
    showRouting();
  });
  targetTiles = fill("target", "target", name => {
    Object.assign(chosen, { target: name, first: 0, count: 1 });
    showRouting();
  });
  showSelection();
}

// settings of the selected destinations
function showSelection() {
  const indexes = selectedIndexes(),
    name = STAGES[stage].route;
  controls = [];
  $("routecontrols").replaceChildren();
  if (stage !== "FPGA") {
    const delayed = stage === "DSP Input" ? indexes : indexes.filter(index => index < 40);
    const items = [new Select(name + ".tap", indexes, "Tap")];
    if (delayed.length) items.push(new Knob(name + ".delay", "Delay", delayed));
    addRow($("routecontrols"), ...items);
  }
  drawRouting();
}

function assign(value) {
  if (role !== 2) return;
  const chosen = selection[stage],
    id = defs[STAGES[stage].route].id,
    indexes = selectedIndexes();
  const sources = groupOf(STAGES[stage].sources(), chosen.source)[1],
    start = sources.indexOf(value);
  const changes = [];
  indexes.forEach((index, i) => {
    const source = sameSource || !value ? value : sources[start + i];
    if (source === undefined || num(id, index) === source) return; // more destinations than sources
    changes.push([id, index, num(id, index)]);
    edit(id, index, source);
  });
  if (changes.length) undoList.push(changes);
  if (undoList.length > 50) undoList.shift();

  const size = groupOf(STAGES[stage].targets(), chosen.target)[1].length;
  if (autoNext && chosen.first + chosen.count < size) {
    chosen.first += chosen.count;
    chosen.count = Math.min(chosen.count, size - chosen.first);
    showSelection();
  }
  drawRouting();
}

let routingRequested = false;
function drawRouting() {
  if (routingRequested) return;
  routingRequested = true;
  requestAnimationFrame(() => {
    routingRequested = false;
    if (view !== "routing" || !defs["route.fpga"] || !selection[stage]) return;
    const { route: name } = STAGES[stage],
      indexes = selectedIndexes();

    // where is every source used?
    const used = new Map();
    for (const [where, count] of stage === "FPGA"
      ? [["FPGA", 208]]
      : [
          ["DSP Input", 40],
          ["DSP Output", 64],
        ]) {
      for (let index = 0; index < count; index++) {
        const source = route(STAGES[where].route, index);
        if (!used.has(source)) used.set(source, []);
        used.get(source).push(targetName(where, index));
      }
    }

    const currentSources = new Set(indexes.map(index => route(name, index)));
    for (const tile of sourceTiles) {
      const path = pathTo(stage, tile.key),
        list = used.get(tile.key) ?? [];
      setText(
        tile.top,
        path.length > 1 ? path[0] : stage !== "FPGA" && sourceChannel(tile.key) >= 0 ? get(NAME, sourceChannel(tile.key)) : "",
      );
      setText(tile.middle, sourceName(stage, tile.key));
      setText(tile.bottom, list.length ? "▸ " + list.join(", ") : "");
      tile.element.classList.toggle("on", currentSources.has(tile.key));
      tile.element.classList.toggle("used", list.length > 0);
    }
    const groups = STAGES[stage].sources().filter(group => group[1].length);
    [...$("sourcegroups").children].forEach((button, i) =>
      button.lastChild.classList.toggle(
        "on",
        groups[i][1].some(source => currentSources.has(source)),
      ),
    );
    for (const tile of targetTiles) {
      const source = route(name, tile.key),
        path = pathTo(stage, source);
      const channels = stage === "FPGA" && tile.key >= 72 && tile.key < 112 ? channelsOf(tile.key - 71) : [];
      setText(tile.top, targetName(stage, tile.key));
      setText(tile.middle, sourceName(stage, source));
      setText(
        tile.bottom,
        stage === "DSP Input"
          ? get(NAME, tile.key)
          : channels.length
            ? "▸ " + channels.map(index => get(NAME, index)).join(", ")
            : path.length > 1
              ? "◂ " + path[0]
              : "",
      );
      tile.element.classList.toggle("used", source !== 0);
      tile.element.classList.toggle("on", indexes.includes(tile.key));
    }

    const channels =
      stage === "FPGA" && indexes[0] >= 72 && indexes[0] < 112
        ? channelsOf(indexes[0] - 71)
            .map(index => `${targetName("DSP Input", index)} "${get(NAME, index)}"`)
            .join(", ")
        : "";
    const end = targetName(stage, indexes[0]) + (stage === "DSP Input" ? ` "${get(NAME, indexes[0])}"` : "");
    setText($("path"), [...pathTo(stage, route(name, indexes[0])), end, ...(channels ? [channels] : [])].join("  ▸  "));
    setText(
      $("chosen"),
      indexes.length > 1
        ? `${indexes.length} destinations: ${targetName(stage, indexes[0])} … ${targetName(stage, indexes.at(-1))}`
        : targetName(stage, indexes[0]),
    );
    $("routeoff").classList.toggle("on", currentSources.has(0));
    $("samesource").classList.toggle("on", sameSource);
    $("autonext").classList.toggle("on", autoNext);
    $("undo").disabled = !undoList.length;
  });
}

// Level of a source in dBFS + 120. There are only meters for the channels, so for some sources it is unknown
function signalOf(data, where, value) {
  if (where === "FPGA") {
    if (value >= 73 && value <= 112) return signalOf(data, "DSP Output", route("route.out", value - 73));
    for (let input = 1; value && input <= 40; input++) {
      if (route("route.fpga", input + 71) !== value) continue;
      const level = signalOf(data, "DSP Input", input);
      if (level >= 0) return level;
    }
    return -1;
  }
  if (value === 73 || value === 74) return data[value - 72];
  if (value === 75) return data[3];
  if (value >= 65 && value <= 72) return data[EXTRA_METERS + value - 65];
  if (value >= 82 && value <= 92) return data[EXTRA_METERS + 8 + value - 82];
  const index = sourceChannel(value) >= 0 ? sourceChannel(value) : value >= 1 && value <= 40 ? (channelsOf(value)[0] ?? -1) : -1;
  return index < 0 ? -1 : data[4 + index * 3];
}

function showSignals(data) {
  if (!defs["route.fpga"]) return;
  const { route: name } = STAGES[stage];
  for (const tile of [...sourceTiles, ...targetTiles]) {
    const level = signalOf(data, stage, targetTiles.includes(tile) ? route(name, tile.key) : tile.key);
    const signal = level < 0 ? "" : level >= 126 ? "clip" : level > 60 ? "signal" : "silent";
    if (tile.signal !== signal) tile.led.className = tile.signal = signal;
  }
}

const tileAt = (tiles, event) => {
  const element = document.elementFromPoint(event.clientX, event.clientY)?.closest(".tile");
  return element ? tiles.findIndex(tile => tile.element === element) : -1;
};
const targetAt = event => tileAt(targetTiles, event);

ownGestures($("sourcetiles"));
let sourceStart = null;
$("sourcetiles").onpointerdown = event => {
  sourceStart = { pointer: event.pointerId, position: tileAt(sourceTiles, event) };
};
$("sourcetiles").onpointercancel = () => {
  sourceStart = null;
};
$("sourcetiles").onpointerup = event => {
  const position = tileAt(sourceTiles, event);
  if (sourceStart?.pointer === event.pointerId && sourceStart.position === position && position >= 0) assign(sourceTiles[position].key);
  sourceStart = null;
};

// swipe across several destinations to select a block
let blockStart = null;
ownGestures($("targettiles"));
$("targettiles").onpointerdown = event => {
  const position = targetAt(event);
  if (position < 0 || blockStart) return;
  blockStart = { pointer: event.pointerId, position };
  $("targettiles").setPointerCapture(event.pointerId);
  Object.assign(selection[stage], { first: position, count: 1 });
  drawRouting();
};
$("targettiles").onpointermove = event => {
  if (event.pointerId !== blockStart?.pointer) return;
  const position = targetAt(event);
  if (position < 0) return;
  Object.assign(selection[stage], { first: Math.min(position, blockStart.position), count: Math.abs(position - blockStart.position) + 1 });
  drawRouting();
};
$("targettiles").onpointerup = $("targettiles").onpointercancel = event => {
  if (event.pointerId !== blockStart?.pointer) return;
  blockStart = null;
  showSelection(); // keep the tiles: removing the touched element would suppress the next tap
};

$("routeoff").onclick = () => assign(0);
$("samesource").onclick = () => {
  sameSource = !sameSource;
  drawRouting();
};
$("autonext").onclick = () => {
  autoNext = !autoNext;
  drawRouting();
};
$("undo").onclick = () => {
  if (role !== 2) return;
  for (const [id, index, value] of undoList.pop() ?? []) edit(id, index, value);
  drawRouting();
};

// ---------------------------------------------------------------- effects

const SINGLE_EFFECTS = [1, 8, 9]; // reverb, defeedback and upmixer: only one instance is possible, see audioFxChangeSlot() of DSP2
const ROOMCAL = 11;
const TRUEEQ = 12; // has no parameters and cannot be selected
let slot = clamp(+load("slot", 0) || 0, 0, 7);
let fxSide = "L"; // multiband compressor

const fxType = index => num(defs.fx?.id, index);
const fxName = index => (fxType(index) ? defs.fx.options[fxType(index)] : "Empty");
const fxOutput = index => (index < 4 ? 41 + index * 2 : 65 + (index - 4) * 2); // DSP-source of the left channel

function showEffects() {
  controls = [];
  $("fxcontrols").replaceChildren();
  $("space").hidden = !isBinaural();
  $("slots").hidden = $("fx").hidden = isBinaural();
  if (!defs.fx) return;
  if (isBinaural()) {
    showSpace();
    return;
  }

  $("slots").replaceChildren(
    ...range(0, 8).map(index => {
      const button = create("button", "tile used" + (index === slot ? " on" : ""));
      button.append(create("span", "", `FX ${index + 1}`), create("b"), create("small"));
      button.onclick = () => {
        slot = index;
        store("slot", slot);
        showEffects();
      };
      return button;
    }),
  );

  const type = fxType(slot);
  const parameters = Object.keys(defs).filter(name => name.startsWith(`fx${type}.`));
  const groups = new Map(); // "[1L] Threshold" -> group "1L", "Delay A" -> group "A"
  for (const name of parameters) {
    const title = defs[name].title.replace(/^Rev /, "");
    const band = /^\[(\w+)\] (.*)$/.exec(title),
      pair = /^(.*) ([AB])$/.exec(title);
    const [group, label] = band ? [band[1], band[2]] : pair ? [pair[2], pair[1]] : ["", title];
    if (!groups.has(group)) groups.set(group, []);
    groups.get(group).push([name, label]);
  }

  const twoSides = [...groups.keys()].some(group => /^\d[LR]$/.test(group));
  if (twoSides) {
    addRow(
      $("fxcontrols"),
      ...[
        ["L", "Left"],
        ["R", "Right"],
      ].map(([side, title]) => {
        const button = create("button", side === fxSide ? "on" : "", title);
        button.onclick = () => {
          fxSide = side;
          showEffects();
        };
        return button;
      }),
    );
  }
  for (const [group, list] of groups) {
    if (twoSides && !group.endsWith(fxSide)) continue;
    const items = list.map(([name, label]) => {
      const { kind } = defs[name];
      if (kind === "list") return new Select(name, slot, label);
      if (kind !== "switch") return new Knob(name, label, slot);
      return new Switch(
        name,
        label,
        type === ROOMCAL && label === "Calibrate" ? "Start the room calibration? It plays a loud noise!" : "",
        slot,
      );
    });
    if (group) items.unshift(create("span", "title", /^\d/.test(group) ? `Band ${group[0]}` : group));
    addRow($("fxcontrols"), ...items);
  }
  if (!type) $("fxcontrols").append(create("p", "", "No effect installed"));
  drawEffects();
}

// ---- binaural mixer: replaces the effects if this program is running on DSP2

const SOURCES = 16;
const MAIN_L = 73; // DSP-source DSP_BUF_IDX_MAINLEFT
const isBinaural = () => num(defs.dsp2?.id) === 2;
let source = clamp(+load("source", 0) || 0, 0, SOURCES - 1);
let dragging = false;

// logarithmic scale, same as in page-binaural.h. 1 = border of the map
const MAP_SIZE = 0.87;
const distanceToRadius = distance => valueToKnob(defs["3d.distance"], distance) * MAP_SIZE;
const sourceInput = index => pathTo("DSP Output", route("route.out", 40 + index)).at(-1);

function selectSource(index) {
  source = index;
  store("source", source);
  showSpace();
}

function dragSource(element, index) {
  const azimuth = defs["3d.azimuth"],
    distance = defs["3d.distance"];
  let pointer = null,
    x = 0,
    y = 0,
    moved = false;
  ownGestures(element);
  element.onpointerdown = event => {
    if (pointer !== null || dragging) return;
    pointer = event.pointerId;
    dragging = true;
    element.setPointerCapture(pointer);
    [x, y, moved] = [event.clientX, event.clientY, false];
    for (const def of [azimuth, distance]) hold(def.id, index);
  };
  element.onpointermove = event => {
    if (event.pointerId !== pointer || role !== 2) return;
    if (!moved && Math.hypot(event.clientX - x, event.clientY - y) < 4) return;
    moved = true;
    const map = $("stage").getBoundingClientRect();
    const right = (event.clientX - map.left) / map.width - 0.5,
      front = 0.5 - (event.clientY - map.top) / map.height;
    const radius = (Math.hypot(right, front) * 2) / MAP_SIZE;
    if (radius > 0.02) edit(azimuth.id, index, Math.round((Math.atan2(right, front) * 180) / Math.PI));
    edit(distance.id, index, roundValue({ ...distance, decimals: 2 }, knobToValue(distance, clamp(radius, 0, 1))));
  };
  element.onpointerup = element.onpointercancel = event => {
    if (event.pointerId !== pointer) return;
    pointer = null;
    dragging = false;
    for (const def of [azimuth, distance]) unhold(def.id, index);
    selectSource(index);
  };
}

function showSpace() {
  if (!defs["3d.on"] || dragging) return;
  controls = [];
  const rings = [defs["3d.distance"].max, 5, 1].map(distance => {
    const ring = create("div", "ring", `${distance} m`);
    ring.style.width = ring.style.height = `${distanceToRadius(distance) * 100}%`;
    return ring;
  });
  const sources = range(0, SOURCES).map(index => {
    const element = create("button", "source", index + 1);
    element.append(create("small"));
    dragSource(element, index);
    return element;
  });
  $("stage").replaceChildren(...rings, create("div", "head"), ...sources);

  const list = $("spacecontrols");
  list.replaceChildren();
  const input = create("button", "");
  input.id = "spaceinput";
  input.onclick = () => openRouting("DSP Output", 40 + source);
  const circle = create("button", "", "Circle");
  circle.title = "Arrange all sources around the listener";
  circle.onclick = () => {
    if (role !== 2) return;
    ask("Arrange all sources around the listener?", () => {
      for (let index = 0; index < SOURCES; index++) {
        const angle = (index * 360) / SOURCES;
        edit(defs["3d.azimuth"].id, index, angle > 180 ? angle - 360 : angle);
        edit(defs["3d.elevation"].id, index, 0);
      }
    });
  };
  addRow(list, create("span", "title", `Source ${source + 1}`), new Switch("3d.on", "On", "", source), input, circle);
  addRow(list, ...["volume", "azimuth", "elevation", "distance"].map(name => new Knob(`3d.${name}`, undefined, source)));
  addRow(list, ...["rotation", "vertical"].map(name => new Knob(`3d.${name}`, undefined, source)));
  addRow(list, create("span", "title", "Room"), ...["reverb", "time", "master"].map(name => new Knob(`3d.${name}`, undefined, 0)));
  addRow(list, create("span", "title", "Head"), ...["yaw", "pitch", "roll"].map(name => new Knob(`3d.${name}`, undefined, 0)));
  drawSpace();
}

function drawSpace() {
  const value = (name, index = 0) => num(defs[`3d.${name}`].id, index);
  $("stage").querySelector(".head").style.transform = `rotate(${value("yaw")}deg)`;
  [...$("stage").querySelectorAll(".source")].forEach((element, index) => {
    const angle = (value("azimuth", index) * Math.PI) / 180,
      radius = distanceToRadius(value("distance", index)) * 50;
    element.style.left = `${50 + radius * Math.sin(angle)}%`;
    element.style.top = `${50 - radius * Math.cos(angle)}%`;
    element.classList.toggle("used", value("on", index) !== 0);
    element.classList.toggle("on", index === source);
    const elevation = value("elevation", index);
    setText(
      element.lastChild,
      (elevation ? format(defs["3d.elevation"], elevation) : "") + (value("rotation", index) || value("vertical", index) ? " ↻" : ""),
    );
  });
  // the binaural mix returns to the main bus by default, so this would be a loop
  const feedback = [MAIN_L, MAIN_L + 1].includes(route("route.out", 40 + source));
  $("spaceinput").textContent = `Input: ${sourceInput(source)}${feedback ? " (feedback!)" : ""}`;
  $("spaceinput").classList.toggle("warning", feedback);
}

let effectsRequested = false;
function drawEffects() {
  if (effectsRequested) return;
  effectsRequested = true;
  requestAnimationFrame(() => {
    effectsRequested = false;
    if (view !== "effects" || !defs.fx) return;
    if (isBinaural()) {
      if ($("stage").children.length) drawSpace();
      return;
    }
    if (!$("slots").children.length) return;
    const input = (index, side) => pathTo("DSP Output", route("route.out", 40 + index * 2 + side)).at(-1);
    const both = index => (input(index, 0) === input(index, 1) ? input(index, 0) : `${input(index, 0)} / ${input(index, 1)}`);
    [...$("slots").children].forEach((button, index) => {
      button.children[1].textContent = fxName(index);
      button.children[2].textContent = both(index);
      button.classList.toggle("used", fxType(index) !== 0);
    });
    $("fxtype").textContent = `FX ${slot + 1}: ${fxName(slot)}`;
    $("fxinput").textContent = "Input: " + both(slot);

    const output = fxOutput(slot),
      names = range(0, MAIN + 1)
        .filter(index => [output, output + 1].includes(num(defs.insert.id, index)))
        .map(index => `Insert ${get(NAME, index)}`);
    if (slot < 4) names.unshift(`${get(NAME, output - 1)}, ${get(NAME, output)}`);
    for (const [where, count] of [
      ["DSP Input", 40],
      ["DSP Output", 64],
    ]) {
      for (let index = 0; index < count; index++)
        if ([output, output + 1].includes(route(STAGES[where].route, index))) names.push(targetName(where, index));
    }
    $("fxoutput").textContent = "Output: " + (names.slice(0, 4).join(", ") + (names.length > 4 ? " …" : "") || "not connected");
  });
}

$("fxtype").onclick = () => {
  if (role !== 2) return;
  const index = slot;
  pick(
    `Effect of FX ${index + 1}`,
    defs.fx.options.map((name, type) => {
      const other = SINGLE_EFFECTS.includes(type) ? range(0, 8).find(i => i !== index && fxType(i) === type) : undefined;
      return {
        label: other === undefined ? name : `${name} (FX ${other + 1})`,
        on: fxType(index) === type,
        disabled: other !== undefined || type === TRUEEQ,
        action: () => edit(defs.fx.id, index, type),
      };
    }),
  );
};
$("fxinput").onclick = () => openRouting("DSP Output", 40 + slot * 2);
$("fxoutput").onclick = () => {
  const output = fxOutput(slot);
  const insert = range(0, MAIN + 1).find(index => [output, output + 1].includes(num(defs.insert.id, index)));
  if (slot < 4) openChannel(output - 1);
  else if (insert !== undefined) {
    tab = "Config";
    openChannel(insert);
  } else toast("Select this effect as insert in the settings of a channel");
};

// ---------------------------------------------------------------- recorder (X-LIVE) and expansion card, see class Card

const XUSB = 2,
  XLIVE = 3; // CARD
const STOP = 0,
  PLAY = 1,
  PAUSE = 2,
  RECORD = 3; // CARD_TRANSPORT_STATE
const DO = { playPause: 1, stop: 2, record: 3, markerAdd: 4, markerPrevious: 5, markerNext: 6, remove: 7, format: 8, reload: 9 }; // CARD_COMMAND_ID
const SD_STATES = { 0: "Ready", 1: "No SD card", 3: "Write protected", 4: "Wrong format, has to be formatted" };
const RECORD_TRACKS = [32, 16, 8, 32, 8, 2]; // per channel mode, see Card::XLIVE_RecordNewSession()

const card = (name, index = 0) => num(defs["card." + name]?.id, index);
const cardText = (name, index = 0) => get(defs["card." + name]?.id, index);
const order = number => command(`s ${defs["card.command"].id} 0 ${number}`);
const clock = seconds =>
  [seconds / 3600, (seconds / 60) % 60, seconds % 60].map(part => String(Math.floor(part)).padStart(2, "0")).join(":");
let seekTo = null; // seconds, as long as the bar is touched

// there is only something to show with an X-LIVE or X-USB
function showCardType() {
  const available = [XUSB, XLIVE].includes(num(CARD_TYPE));
  document.querySelector("[data-view=recorder]").hidden = !available;
  if (view === "recorder") available ? showRecorder() : show("mixer");
}

function showRecorder() {
  controls = [];
  $("cardsettings").replaceChildren();
  $("slotsd").replaceChildren();
  if (!defs["card.command"]) return;

  const isRecorder = num(CARD_TYPE) === XLIVE;
  for (const id of ["sessions", "transport", "slotsd", "cardtools"]) $(id).hidden = !isRecorder;

  if (isRecorder) {
    $("slotsd").append(
      ...range(0, 2).map(index => {
        const button = create("button", "sdcard");
        button.append(create("b", "", `SD Card ${index + 1}`), create("span"), create("small"), create("div", "space"));
        button.lastChild.append(create("i"));
        button.onclick = () => edit(defs["card.slot"].id, 0, index);
        return button;
      }),
    );
  }

  const sources = ["USB", "SD Card"].map((title, value) => {
    const button = create("button", "source", title);
    button.onclick = () => edit(defs["card.source"].id, 0, value);
    return button;
  });
  addRow(
    $("cardsettings"),
    ...(isRecorder ? [create("span", "title", "Card Inputs"), ...sources] : [create("span", "title", "X-USB")]),
    new Select("card.channels", 0, "Channels In/Out"),
  );
  drawRecorder();
}

let recorderRequested = false;
function drawRecorder() {
  if (recorderRequested) return;
  recorderRequested = true;
  requestAnimationFrame(() => {
    recorderRequested = false;
    if (view !== "recorder" || !defs["card.command"] || num(CARD_TYPE) !== XLIVE) return;

    const state = card("transport"),
      length = card("length"),
      count = card("sessions"),
      selected = card("session"),
      slot = card("slot");
    const position = seekTo ?? card("position");

    // sessions
    const list = $("sessionlist");
    while (list.children.length > count) list.lastChild.remove();
    while (list.children.length < count) {
      const index = list.children.length;
      const button = create("button");
      button.onclick = () => {
        if ([STOP, PAUSE].includes(card("transport"))) edit(defs["card.session"].id, 0, index);
        else toast("Stop the recorder first");
      };
      list.append(button);
    }
    [...list.children].forEach((button, index) => {
      setText(button, cardText("name", index));
      const on = index === selected && state !== RECORD;
      if (on && !button.classList.contains("on")) button.scrollIntoView({ block: "nearest" });
      button.classList.toggle("on", on);
    });
    setText(
      $("sessiontitle"),
      count
        ? `${count} ${count === 1 ? "Session" : "Sessions"} on SD Card ${slot + 1}`
        : [0, 3].includes(card("state", slot))
          ? "No sessions on this SD card"
          : (SD_STATES[card("state", slot)] ?? "SD card has an error"),
    );

    // transport
    setText($("recstate"), ["Stop", "Play", "Pause", "Recording"][state]);
    $("recstate").className = ["", "play", "pause", "record"][state];
    setText($("recmessage"), cardText("message"));
    setText($("rectime"), clock(position));
    const tracks = card("tracks"),
      markers = card("markers"),
      markerText = `${markers} ${markers === 1 ? "marker" : "markers"}`;
    setText(
      $("recinfo"),
      state === RECORD
        ? `${RECORD_TRACKS[card("channels")]} channels, ${markerText}`
        : length
          ? `of ${clock(length)}, ${tracks} channels, ${markerText}`
          : "",
    );
    $("recbar").firstElementChild.style.width = `${length ? clamp(position / length, 0, 1) * 100 : 0}%`;
    setText($("recplay"), state === PLAY ? "Pause" : "Play");
    $("recplay").classList.toggle("on", state === PLAY);
    $("recrecord").classList.toggle("on", state === RECORD);
    $("recplay").disabled = state === RECORD || !count;
    $("recrecord").disabled = state === PLAY || state === RECORD || card("state", slot) !== 0;
    $("recstop").disabled = state === STOP && !card("position");
    $("markerprev").disabled = $("markernext").disabled = state === RECORD || !length;
    $("markeradd").disabled = state !== RECORD && !length;
    $("sessiondelete").disabled = state !== STOP || !count;
    $("cardreload").disabled = state !== STOP;
    $("cardformat").disabled = state !== STOP || ![0, 4].includes(card("state", slot));

    // SD-cards and source
    [...$("slotsd").children].forEach((button, index) => {
      const sd = card("state", index),
        total = card("total", index),
        free = card("free", index),
        readable = sd === 0 || sd === 3;
      const minutes = Math.floor((free * 1e6) / (RECORD_TRACKS[card("channels")] * 4 * samplerate) / 60);
      button.classList.toggle("on", index === slot);
      button.disabled = index !== slot && (state === PLAY || state === RECORD);
      setText(
        button.children[1],
        readable ? `${(free / 1000).toFixed(1)}${total ? ` of ${(total / 1000).toFixed(1)}` : ""} GB free` : (SD_STATES[sd] ?? "Error"),
      );
      let info = "";
      if (sd === 0) info = `${Math.floor(minutes / 60)} h ${minutes % 60} min to record`;
      if (sd === 3) info = SD_STATES[sd];
      setText(button.children[2], info);
      button.children[3].firstElementChild.style.width = `${readable && total ? clamp(1 - free / total, 0, 1) * 100 : 0}%`;
    });
    [...document.querySelectorAll(".source")].forEach((button, value) => {
      button.classList.toggle("on", card("source") === value);
      button.disabled = state === RECORD;
    });
    $("cardsettings").querySelector("select").disabled = state === RECORD;
  });
}

$("recplay").onclick = () => order(DO.playPause);
$("recstop").onclick = () => {
  if (role !== 2) return;
  if (card("transport") === RECORD)
    ask("Stop the recording?", () => {
      if (card("transport") === RECORD) order(DO.stop);
    });
  else order(DO.stop);
};
$("recrecord").onclick = () => order(DO.record);
$("markerprev").onclick = () => order(DO.markerPrevious);
$("markernext").onclick = () => order(DO.markerNext);
$("markeradd").onclick = () => order(DO.markerAdd);
$("cardreload").onclick = () => order(DO.reload);

// somebody else could have selected something different while the question was shown
$("sessiondelete").onclick = () => {
  if (role !== 2) return;
  const slot = card("slot"),
    name = cardText("name", card("session"));
  ask(`Delete the session ${name} on SD card ${slot + 1}?`, () => {
    if (slot === card("slot") && name === cardText("name", card("session"))) order(DO.remove);
    else toast("Nothing deleted, the selection has changed");
  });
};
$("cardformat").onclick = () => {
  if (role !== 2) return;
  const slot = card("slot");
  ask(`Format SD card ${slot + 1}? All recordings on this SD card will be lost!`, () => {
    if (slot === card("slot")) order(DO.format);
    else toast("Nothing formatted, the selection has changed");
  });
};

{
  const bar = $("recbar");
  const move = event => {
    const { left, width } = bar.getBoundingClientRect();
    seekTo = Math.round(clamp((event.clientX - left) / width, 0, 1) * card("length"));
    drawRecorder();
  };
  let pointer = null;
  ownGestures(bar);
  bar.onpointerdown = event => {
    if (pointer !== null || role !== 2 || !card("length") || card("transport") === RECORD) return;
    pointer = event.pointerId;
    bar.setPointerCapture(pointer);
    move(event);
  };
  bar.onpointermove = event => {
    if (event.pointerId === pointer) move(event);
  };
  // the position is set when the finger is lifted
  bar.onpointerup = bar.onpointercancel = event => {
    if (event.pointerId !== pointer) return;
    pointer = null;
    if (event.type === "pointerup" && card("transport") !== RECORD) {
      command(`s ${defs["card.seek"].id} 0 ${seekTo}`);
      setValue(defs["card.position"].id, 0, seekTo);
    }
    seekTo = null;
    drawRecorder();
  };
}

// ---------------------------------------------------------------- questions

let answer = null;
function ask(question, onYes, input = null) {
  $("question").textContent = question;
  $("answer").hidden = input === null;
  $("answer").value = input ?? "";
  $("ask").hidden = false;
  if (input !== null) $("answer").select();
  answer = onYes;
}
$("ask").onsubmit = event => {
  event.preventDefault();
  $("ask").hidden = true;
  answer?.($("answer").value);
};
$("no").onclick = () => ($("ask").hidden = true);

function askName() {
  if (role !== 2) return;
  const index = channel;
  ask(
    "Name (8 characters)",
    name => {
      const plain = name.replace(/[äöüÄÖÜß]/g, c => ({ ä: "ae", ö: "oe", ü: "ue", Ä: "Ae", Ö: "Oe", Ü: "Ue", ß: "ss" })[c]).trim();
      if (plain) command(`n ${index} ${plain}`);
    },
    get(NAME, index),
  );
}

// ---------------------------------------------------------------- general

function show(name) {
  if (name !== "channel") releaseAnalyzer();
  view = name;
  controls = [];
  store("view", view);
  for (const button of $("tabs").children) button.classList.toggle("on", button.dataset.view === view);
  for (const id of ["mixer", "channel", "meters", "routing", "effects", "recorder", "screen"]) $(id).hidden = view !== id;
  for (const id of ["banks", "sends", "size"]) $(id).hidden = view !== "mixer";
  $("subtabs").hidden = !["channel", "meters", "routing"].includes(view);
  $("fine").hidden = ["screen", "meters", "recorder"].includes(view);
  $("clearpeaks").hidden = view !== "meters";
  if (view === "channel") showEditor();
  if (view === "routing") showRouting();
  if (view === "effects") showEffects();
  if (view === "recorder") showRecorder();
  if (view === "meters") showMeterTab();
  if (view === "mixer") showBank();
  subscribe();
}
for (const button of $("tabs").children) button.onclick = () => show(button.dataset.view);

let toastTimer = 0;
function toast(message) {
  $("toast").textContent = message;
  $("toast").hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => ($("toast").hidden = true), 2500);
}

document.addEventListener("visibilitychange", subscribe);
document.addEventListener("contextmenu", event => event.preventDefault());
document.addEventListener("gesturestart", event => event.preventDefault());

show(view);
connect();
