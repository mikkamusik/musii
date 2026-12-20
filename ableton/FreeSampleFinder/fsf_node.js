/*
 * Free Sample Finder – Node-for-Max-Teil
 *
 * Sucht freie Samples & Loops ohne Registrierung und ohne API-Schlüssel:
 *   1. Openverse (api.openverse.org) – bündelt Freesound, ccMixter, Jamendo,
 *      Wikimedia u. a., liefert Lizenzangaben pro Datei.
 *   2. Internet Archive (archive.org) – Fallback, wenn Openverse nichts liefert
 *      oder gedrosselt ist.
 *
 * Lädt die gewählte Datei in einen Ordner der User Library herunter, schreibt
 * die Lizenz in LICENSES.txt und meldet den Pfad an den Patch (Vorhören im
 * Device, Einfügen in Live über fsf_live.js).
 *
 * Nur Node-Bordmittel – kein "npm install" nötig.
 */
"use strict";

const fs = require("fs");
const os = require("os");
const path = require("path");
const https = require("https");
const http = require("http");

let maxApi;
try {
  maxApi = require("max-api");
} catch (e) {
  // Außerhalb von Max (Tests): einfache Konsolen-Attrappe
  maxApi = {
    outlet: (...a) => console.log("[outlet]", ...a),
    post: (...a) => console.log("[post]", ...a),
    addHandler: () => {},
    addHandlers: () => {},
  };
}

const USER_AGENT = "FreeSampleFinder-M4L/1.0 (Ableton Max for Live device)";
const PAGE_SIZE = 20;
const AUDIO_EXT = [".wav", ".aif", ".aiff", ".flac", ".mp3", ".ogg"];
const MAX_DOWNLOAD_BYTES = 60 * 1024 * 1024; // 60 MB Schutzgrenze

const LICENSES = ["cc0", "commercial", "all"]; // Index des live.menu
const KINDS = ["all", "loop", "oneshot"];

const state = {
  query: "",
  license: "cc0",
  kind: "all",
  page: 1,
  results: [],
  labels: [],
  selected: -1,
  folder: defaultFolder(),
  source: "openverse",
};

/* ------------------------------------------------------------------ */
/* Hilfsfunktionen                                                     */
/* ------------------------------------------------------------------ */

function defaultFolder() {
  const home = os.homedir();
  const candidates = [
    path.join(home, "Music", "Ableton", "User Library"), // macOS Standard
    path.join(home, "Documents", "Ableton", "User Library"), // Windows Standard
  ];
  for (const c of candidates) {
    if (fs.existsSync(c)) return path.join(c, "Samples", "Free Sample Finder");
  }
  return path.join(home, "Free Sample Finder");
}

function status(msg) {
  maxApi.outlet("status", String(msg).slice(0, 180));
}

function request(url, { json = false, redirects = 5, maxBytes = MAX_DOWNLOAD_BYTES } = {}) {
  return new Promise((resolve, reject) => {
    const lib = url.startsWith("http:") ? http : https;
    const req = lib.get(
      url,
      { headers: { "User-Agent": USER_AGENT, Accept: json ? "application/json" : "*/*" }, timeout: 30000 },
      (res) => {
        if (res.statusCode >= 300 && res.statusCode < 400 && res.headers.location) {
          res.resume();
          if (redirects <= 0) return reject(new Error("Zu viele Weiterleitungen"));
          const next = new URL(res.headers.location, url).toString();
          return resolve(request(next, { json, redirects: redirects - 1, maxBytes }));
        }
        const chunks = [];
        let size = 0;
        res.on("data", (c) => {
          size += c.length;
          if (size > maxBytes) {
            req.destroy(new Error("Datei zu groß (> " + Math.round(maxBytes / 1048576) + " MB)"));
            return;
          }
          chunks.push(c);
        });
        res.on("end", () => {
          const body = Buffer.concat(chunks);
          if (res.statusCode === 429) return reject(new Error("RATE_LIMIT"));
          if (res.statusCode >= 400) return reject(new Error("HTTP " + res.statusCode));
          if (!json) return resolve({ body, headers: res.headers });
          try {
            resolve(JSON.parse(body.toString("utf8")));
          } catch (e) {
            reject(new Error("Ungültige Antwort vom Server"));
          }
        });
        res.on("error", reject);
      }
    );
    req.on("timeout", () => req.destroy(new Error("Zeitüberschreitung")));
    req.on("error", reject);
  });
}

function kindWords(kind) {
  if (kind === "loop") return "loop";
  if (kind === "oneshot") return "one shot";
  return "";
}

function fmtDuration(ms) {
  if (!ms || isNaN(ms)) return "";
  const s = ms / 1000;
  return s < 60 ? s.toFixed(1) + "s" : Math.floor(s / 60) + ":" + String(Math.round(s % 60)).padStart(2, "0");
}

function sanitize(name) {
  return (
    String(name || "sample")
      .normalize("NFKD")
      .replace(/[^\w\- .]+/g, "")
      .replace(/\s+/g, " ")
      .trim()
      .slice(0, 60) || "sample"
  );
}

function extFrom(url, filetype, contentType) {
  const fromUrl = path.extname(new URL(url).pathname).toLowerCase();
  if (AUDIO_EXT.includes(fromUrl)) return fromUrl;
  if (filetype && AUDIO_EXT.includes("." + String(filetype).toLowerCase())) return "." + filetype.toLowerCase();
  const ct = String(contentType || "");
  if (ct.includes("wav")) return ".wav";
  if (ct.includes("flac")) return ".flac";
  if (ct.includes("ogg")) return ".ogg";
  if (ct.includes("aiff")) return ".aif";
  return ".mp3";
}

function licenseLabel(code, version) {
  if (!code) return "?";
  const c = String(code).toLowerCase();
  if (c === "cc0") return "CC0";
  if (c === "pdm") return "Public Domain";
  return "CC " + c.toUpperCase() + (version ? " " + version : "");
}

function licenseFromUrl(u) {
  if (!u) return { code: "", label: "Lizenz unbekannt" };
  const s = String(u).toLowerCase();
  if (s.includes("publicdomain/zero")) return { code: "cc0", label: "CC0" };
  if (s.includes("publicdomain/mark")) return { code: "pdm", label: "Public Domain" };
  const m = s.match(/licenses\/([a-z-]+)\/([\d.]+)/);
  if (m) return { code: m[1], label: "CC " + m[1].toUpperCase() + " " + m[2] };
  return { code: "", label: "siehe Quelle" };
}

/* ------------------------------------------------------------------ */
/* Quellen                                                             */
/* ------------------------------------------------------------------ */

async function searchOpenverse(query, license, kind, page) {
  const q = [query, kindWords(kind)].filter(Boolean).join(" ");
  const params = new URLSearchParams({ q, page: String(page), page_size: String(PAGE_SIZE) });
  if (license === "cc0") params.set("license", "cc0,pdm");
  if (license === "commercial") params.set("license_type", "commercial");
  const data = await request("https://api.openverse.org/v1/audio/?" + params.toString(), { json: true });
  return (data.results || [])
    .filter((r) => r.url)
    .map((r) => ({
      source: "openverse",
      provider: r.provider || r.source || "openverse",
      id: r.id,
      title: String(r.title || "Ohne Titel").replace(/\.(wav|aiff?|flac|mp3|ogg)$/i, "").trim(),
      creator: r.creator || "unbekannt",
      url: r.url,
      filetype: r.filetype,
      duration: r.duration,
      licenseCode: r.license,
      license: licenseLabel(r.license, r.license_version),
      landing: r.foreign_landing_url || "",
      licenseUrl: r.license_url || "",
    }));
}

async function searchArchive(query, license, kind, page) {
  const terms = [query, kindWords(kind)].filter(Boolean).join(" ").replace(/[()"]/g, " ");
  let q =
    "(" + terms + ") AND mediatype:audio AND " +
    '(subject:(sample OR samples OR loop OR loops OR "sample pack" OR "one shot") OR title:(sample OR samples OR loop OR loops))';
  if (license === "cc0") q += " AND licenseurl:*publicdomain*";
  if (license === "commercial") q += " AND licenseurl:* AND NOT licenseurl:*nc*";
  const params = new URLSearchParams({ q, rows: String(PAGE_SIZE), page: String(page), output: "json" });
  for (const f of ["identifier", "title", "creator", "licenseurl"]) params.append("fl[]", f);
  const data = await request("https://archive.org/advancedsearch.php?" + params.toString(), { json: true });
  const docs = (data.response && data.response.docs) || [];
  const items = docs.map((d) => {
    const lic = licenseFromUrl(d.licenseurl);
    return {
      source: "archive",
      provider: "archive.org",
      id: d.identifier,
      title: Array.isArray(d.title) ? d.title[0] : d.title || d.identifier,
      creator: Array.isArray(d.creator) ? d.creator[0] : d.creator || "unbekannt",
      url: "", // wird beim Auswählen über die Metadaten aufgelöst
      licenseCode: lic.code,
      license: lic.label,
      landing: "https://archive.org/details/" + d.identifier,
      licenseUrl: d.licenseurl || "",
    };
  });
  // Sample-Packs in einzelne Dateien auffächern (max. PAGE_SIZE Treffer)
  const expanded = await Promise.all(items.slice(0, 8).map((it) => expandArchiveItem(it, 6).catch(() => [])));
  return expanded.flat().slice(0, PAGE_SIZE);
}

async function archiveAudioFiles(id) {
  const meta = await request("https://archive.org/metadata/" + encodeURIComponent(id), { json: true });
  return (meta.files || []).filter(
    (f) => AUDIO_EXT.includes(path.extname(f.name || "").toLowerCase()) && Number(f.size || 0) <= MAX_DOWNLOAD_BYTES
  );
}

function archiveFileUrl(id, name) {
  return "https://archive.org/download/" + encodeURIComponent(id) + "/" + name.split("/").map(encodeURIComponent).join("/");
}

/** Ein Archiv-Eintrag (oft ein ganzes Pack) → einzelne Dateien, verlustfreie Formate bevorzugt. */
async function expandArchiveItem(item, limit) {
  const files = await archiveAudioFiles(item.id);
  const byStem = new Map();
  const fmtRank = (n) => ({ ".wav": 0, ".aif": 0, ".aiff": 0, ".flac": 1, ".mp3": 2, ".ogg": 3 })[path.extname(n).toLowerCase()];
  for (const f of files) {
    const stem = f.name.replace(/\.[^.]+$/, "");
    const prev = byStem.get(stem);
    if (!prev || fmtRank(f.name) < fmtRank(prev.name)) byStem.set(stem, f);
  }
  return [...byStem.values()].slice(0, limit).map((f) => ({
    ...item,
    id: item.id + "/" + f.name,
    title: path.basename(f.name, path.extname(f.name)) + " – " + item.title,
    url: archiveFileUrl(item.id, f.name),
    filetype: path.extname(f.name).slice(1),
    duration: f.length ? Math.round(parseFloat(f.length) * 1000) || undefined : undefined,
  }));
}

/** Falls ein Treffer noch keine Datei-URL hat: erste passende Datei nehmen. */
async function resolveArchiveFile(item) {
  if (item.url) return item;
  const [first] = await expandArchiveItem(item, 1);
  if (!first) throw new Error("Keine Audiodatei in diesem Archiv-Eintrag");
  return Object.assign(item, first);
}

/* ------------------------------------------------------------------ */
/* Aktionen                                                            */
/* ------------------------------------------------------------------ */

function showResults() {
  maxApi.outlet("res", "clear");
  state.labels = [];
  state.results.forEach((r, i) => {
    const parts = [
      String(i + 1).padStart(2, "0"),
      r.title.slice(0, 42),
      r.duration ? "(" + fmtDuration(r.duration) + ")" : "",
      "·",
      r.license,
      "·",
      r.provider,
    ].filter(Boolean);
    state.labels.push(parts.join(" "));
    maxApi.outlet("res", "append", parts.join(" "));
  });
}

async function runSearch() {
  if (!state.query) return status("Suchbegriff eingeben, z. B. „techno kick 130“ oder „rumble loop“");
  status("Suche „" + state.query + "“ … (Seite " + state.page + ")");
  state.selected = -1;
  let results = [];
  let note = "";
  try {
    results = await searchOpenverse(state.query, state.license, state.kind, state.page);
    state.source = "openverse";
  } catch (e) {
    note = e.message === "RATE_LIMIT" ? "Openverse gedrosselt – " : "Openverse nicht erreichbar – ";
  }
  if (!results.length) {
    try {
      results = await searchArchive(state.query, state.license, state.kind, state.page);
      state.source = "archive";
      if (results.length) note += "Treffer von archive.org";
    } catch (e) {
      note += "archive.org Fehler: " + e.message;
    }
  }
  state.results = results;
  showResults();
  if (!results.length) status(note + (note ? " · " : "") + "Keine Treffer. Andere Wörter oder Lizenz „Alle“ probieren.");
  else status(note ? note : results.length + " Treffer (Seite " + state.page + ") – anklicken zum Vorhören");
}

async function download(item) {
  await resolveArchiveFile(item);
  fs.mkdirSync(state.folder, { recursive: true });
  const tag = require("crypto").createHash("md5").update(String(item.id)).digest("hex").slice(0, 6);
  const base = sanitize(item.title) + " [" + tag + "]";
  const existing = fs.readdirSync(state.folder).find((f) => f.startsWith(base) && AUDIO_EXT.includes(path.extname(f).toLowerCase()));
  if (existing) return path.join(state.folder, existing);
  status("Lade „" + item.title.slice(0, 50) + "“ …");
  const { body, headers } = await request(item.url);
  if (!body.length) throw new Error("Leere Datei");
  const file = path.join(state.folder, base + extFrom(item.url, item.filetype, headers["content-type"]));
  fs.writeFileSync(file, body);
  return file;
}

function writeLicense(item, file) {
  const line = [
    new Date().toISOString().slice(0, 10),
    path.basename(file),
    "„" + item.title + "“ von " + item.creator,
    item.license,
    item.licenseUrl,
    item.landing,
  ]
    .filter(Boolean)
    .join(" | ");
  const licFile = path.join(state.folder, "LICENSES.txt");
  const current = fs.existsSync(licFile) ? fs.readFileSync(licFile, "utf8") : "";
  if (!current.includes(path.basename(file))) fs.appendFileSync(licFile, line + "\n");
}

async function select(index) {
  const i = Number(index);
  const item = state.results[i];
  if (!item) return;
  state.selected = i;
  try {
    const file = await download(item);
    maxApi.outlet("loaded", file);
    const warn = /nc/.test(String(item.licenseCode)) ? " · ACHTUNG: nicht kommerziell!" : /by/.test(String(item.licenseCode)) ? " · Credit nötig (LICENSES.txt)" : "";
    status("▶ " + item.title.slice(0, 50) + " · " + item.license + warn);
  } catch (e) {
    status("Download fehlgeschlagen: " + e.message);
  }
}

async function insert() {
  const item = state.results[state.selected];
  if (!item) return status("Erst ein Ergebnis in der Liste anklicken");
  try {
    const file = await download(item);
    writeLicense(item, file);
    maxApi.outlet("insert", file);
  } catch (e) {
    status("Einfügen fehlgeschlagen: " + e.message);
  }
}

/* ------------------------------------------------------------------ */
/* Max-Handler                                                         */
/* ------------------------------------------------------------------ */

/* Zweiter Eingabeweg: Tastendrücke des Suchfelds (ASCII) mitschreiben.
 * Falls die Textausgabe des Felds nicht ankommt, sucht Enter/„Suchen“
 * trotzdem mit dem getippten Text. */
let keyBuf = "";
let lastSearch = 0;
function searchFromKeys() {
  setTimeout(() => {
    if (Date.now() - lastSearch < 600) return; // reguläre Suche kam an
    if (!keyBuf.trim()) return status("Suchfeld ist leer – Begriff eintippen");
    maxApi.post("FSF: Suche über Tastenpuffer: " + keyBuf);
    state.query = keyBuf.trim();
    state.page = 1;
    runSearch();
  }, 400);
}

maxApi.addHandlers({
  key: (code) => {
    const c = Number(code);
    if (c === 13 || c === 10 || c === 3) return searchFromKeys();
    if (c === 8 || c === 127) keyBuf = keyBuf.slice(0, -1);
    else if (c >= 32) keyBuf += String.fromCharCode(c);
  },
  go: () => searchFromKeys(),
  search: (...words) => {
    lastSearch = Date.now();
    if (words[0] === "text") words.shift(); // textedit setzt "text" davor
    maxApi.post("FSF: search " + words.join(" "));
    state.query = words.join(" ").trim();
    keyBuf = state.query;
    state.page = 1;
    return runSearch();
  },
  license: (i) => {
    state.license = LICENSES[Number(i)] || "cc0";
    if (state.query) {
      state.page = 1;
      return runSearch();
    }
  },
  kind: (i) => {
    state.kind = KINDS[Number(i)] || "all";
    if (state.query) {
      state.page = 1;
      return runSearch();
    }
  },
  next: () => {
    if (!state.query) return;
    state.page += 1;
    return runSearch();
  },
  prev: () => {
    if (!state.query || state.page <= 1) return;
    state.page -= 1;
    return runSearch();
  },
  select: (...args) => {
    // chooser liefert je nach Version "Index Text …" oder nur den Text
    const label = args.join(" ");
    const i = state.labels.indexOf(label);
    if (i >= 0) return select(i);
    if (args.length && !isNaN(Number(args[0]))) return select(Number(args[0])); // 0-basierter Index
    const nr = parseInt(label, 10); // Zeilen beginnen mit "01 …"
    if (!isNaN(nr)) return select(nr - 1);
  },
  insert: () => insert(),
  folder: (...p) => {
    state.folder = p.join(" ");
    status("Zielordner: " + state.folder);
  },
  reveal: () => status("Samples liegen in: " + state.folder),
});

maxApi.outlet("ready");
status("Bereit · Begriff eingeben + Enter · Ordner: " + state.folder);

module.exports = { searchOpenverse, searchArchive, resolveArchiveFile, licenseFromUrl, extFrom, sanitize, state, download };
