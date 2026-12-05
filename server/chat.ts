import type { Response } from 'express';
import { availableModels, connectionFor, isFree, pickLlm } from './catalog.js';
import { getAsset, mediaInput, type MediaInput } from './files.js';
import { createJob, getJob, waitForJob } from './jobs.js';
import { CAMERA, EFFECTS, STYLES } from './presets.js';
import { ADAPTERS } from './providers/index.js';
import type { ChatReq, ChatTurn, DeltaFn } from './providers/types.js';
import { db, decrypt, save } from './store.js';
import type { AssetKind, Chat, ChatAction, ChatMessage, GenRequest, ModelDef, Task } from './types.js';
import { errMsg, ProviderError, uid } from './util.js';

/**
 * KI-Chat: Gespräch mit jeder verbundenen Sprach-KI (live gestreamt, mit Bildanalyse).
 * Der Assistent kann Medien erzeugen, indem er ```musii```-Blöcke mit Aufträgen schreibt.
 */

const GEN_TASKS: Task[] = ['text-to-image', 'image-edit', 'text-to-video', 'image-to-video', 'lipsync', 'upscale-image', 'upscale-video', 'remove-bg', 'tts', 'sfx', 'music'];
const ASPECTS = ['16:9', '9:16', '1:1', '4:3', '3:4', '21:9'];
const TASK_DE: Record<string, string> = {
  'text-to-image': 'Bild',
  'image-edit': 'Bildbearbeitung',
  'text-to-video': 'Video',
  'image-to-video': 'Video aus Bild',
  lipsync: 'Sprechender Avatar',
  'upscale-image': 'Bild-Upscale',
  'upscale-video': 'Video-Upscale',
  'remove-bg': 'Freistellen',
  tts: 'Sprachausgabe',
  sfx: 'Soundeffekt',
  music: 'Musik',
};

export function newChat(modelId = 'auto'): Chat {
  const chat: Chat = { id: uid('ch_'), title: 'Neuer Chat', modelId, autoRun: true, messages: [], createdAt: Date.now(), updatedAt: Date.now() };
  db.chats.push(chat);
  save();
  return chat;
}

export function getChat(id: string): Chat {
  const c = db.chats.find((x) => x.id === id);
  if (!c) throw new ProviderError('Chat nicht gefunden', 404, false);
  return c;
}

// ---------------- Systemanweisung ----------------
export function buildSystem(chat: Chat, attached: string[]): string {
  const avail = new Map<string, number>();
  for (const m of availableModels()) if (m.task !== 'llm' && (db.settings.routing !== 'free' || isFree(m))) avail.set(m.task, (avail.get(m.task) || 0) + 1);
  const tasks = GEN_TASKS.map((t) => `${t} (${TASK_DE[t]}${avail.get(t) ? '' : ' – derzeit kein Modell verbunden'})`).join(', ');
  const lastOutputs = recentOutputs(chat)
    .slice(0, 6)
    .map((a) => `${a.id} (${a.kind}${a.prompt ? `: ${a.prompt.slice(0, 60)}` : ''})`)
    .join('; ');
  return `Du bist „MUSII“, der kreative KI-Assistent in MUSII Studio – einem Studio für KI-Bilder, -Videos, Stimmen und Musik.
Antworte in der Sprache des Nutzers (meist Deutsch): freundlich, konkret, gut strukturiert und ohne Floskeln. Du hilfst bei Ideen, Konzepten, Drehbüchern, Storyboards, Prompts, Social-Media-Texten, Bildanalyse und der Bedienung der App.

## Medien erzeugen
Wenn der Nutzer etwas erstellen, bearbeiten, animieren, vertonen oder komponieren lassen möchte, erkläre in einem Satz, was du machst, und füge pro Auftrag genau einen Block an:
\`\`\`musii
{"task":"text-to-image","prompt":"cinematic photo of …","aspectRatio":"16:9","count":1}
\`\`\`
Felder: task (Pflicht), prompt, negativePrompt, aspectRatio (${ASPECTS.join('|')}), duration (Sekunden), count (1–4), style, camera (Liste mit bis zu 3 IDs), effect, voice, image / endImage / video / audio (Referenz: "@attached" = vom Nutzer angehängtes Bild, "@last" = letztes passendes Ergebnis dieses Chats, oder eine Datei-ID).
Aufgaben: ${tasks}.
Kamera-IDs: ${CAMERA.map((c) => c.id).join(', ')}.
Effekt-IDs: ${EFFECTS.map((e) => e.id).join(', ')}.
Stil-IDs: ${STYLES.map((s) => s.id).join(', ')}.
Regeln:
- Bild- und Video-Prompts auf Englisch, präzise und filmisch (Motiv, Handlung, Umgebung, Licht, Objektiv, Stimmung). Sprechtext (tts) bleibt in der Originalsprache.
- Mehrschritt-Abläufe (z. B. erst Bild, dann Video daraus) als mehrere Blöcke; spätere Blöcke nutzen "@last".
- Bearbeiten/Animieren eines angehängten Bildes: "image":"@attached".
- Nur Blöcke schreiben, wenn der Nutzer etwas erzeugt haben möchte. Bei Fragen, Ideen oder Texten keine Blöcke.
- Keine Preise erfinden. Die App wählt automatisch das beste verbundene Modell${db.settings.routing === 'free' ? ' (Gratis-Modus: nur kostenlose Modelle)' : ''}.
${attached.length ? `\nAngehängt an die aktuelle Nachricht: ${attached.join(', ')}` : ''}${lastOutputs ? `\nLetzte Ergebnisse in diesem Chat: ${lastOutputs}` : ''}`;
}

// ---------------- Aufträge erkennen ----------------
export function parseActions(text: string): { clean: string; actions: ChatAction[] } {
  const actions: ChatAction[] = [];
  const clean = text.replace(/```musii\s*([\s\S]*?)```/g, (_m, body: string) => {
    let parsed: unknown;
    try {
      parsed = JSON.parse(body.trim());
    } catch {
      return '';
    }
    for (const raw of Array.isArray(parsed) ? parsed : [parsed]) {
      const a = sanitizeAction(raw);
      if (a) actions.push(a);
    }
    return '';
  });
  return { clean: clean.replace(/\n{3,}/g, '\n\n').trim(), actions };
}

function ref(v: unknown): string | undefined {
  if (typeof v !== 'string' || !v.trim()) return undefined;
  const s = v.trim();
  if (s === '@attached' || s === '@last' || /^a_[0-9a-f]{16}$/.test(s)) return s;
  return undefined;
}

export function sanitizeAction(raw: any): ChatAction | null {
  if (!raw || typeof raw !== 'object') return null;
  const task = raw.task as Task;
  if (!GEN_TASKS.includes(task)) return null;
  const req: GenRequest = { task, modelId: 'auto' };
  if (typeof raw.prompt === 'string') req.prompt = raw.prompt.slice(0, 4000);
  if (typeof raw.negativePrompt === 'string') req.negativePrompt = raw.negativePrompt.slice(0, 1000);
  if (ASPECTS.includes(raw.aspectRatio)) req.aspectRatio = raw.aspectRatio;
  if (Number.isFinite(Number(raw.duration))) req.duration = Math.max(1, Math.min(300, Number(raw.duration)));
  if (Number.isFinite(Number(raw.count))) req.count = Math.max(1, Math.min(4, Math.round(Number(raw.count))));
  if (Array.isArray(raw.camera)) req.camera = raw.camera.filter((c: unknown) => CAMERA.some((x) => x.id === c)).slice(0, 3);
  if (EFFECTS.some((e) => e.id === raw.effect)) req.effect = raw.effect;
  if (STYLES.some((s) => s.id === raw.style)) req.style = raw.style;
  if (typeof raw.voice === 'string') req.voice = raw.voice.slice(0, 80);
  for (const f of ['image', 'endImage', 'video', 'audio'] as const) {
    const r = ref(raw[f]);
    if (r) (req as any)[f] = r;
  }
  // Bild-zu-Video ohne Bild -> Text-zu-Video
  if (task === 'image-to-video' && !req.image) req.task = 'text-to-video';
  const bits = [TASK_DE[req.task]];
  if (req.aspectRatio) bits.push(req.aspectRatio);
  if (req.duration && /video|music|sfx/.test(req.task)) bits.push(`${req.duration}s`);
  if (req.count && req.count > 1) bits.push(`${req.count}×`);
  if (req.camera?.length) bits.push(req.camera.map((c) => CAMERA.find((x) => x.id === c)?.name).join(' + '));
  return { label: bits.join(' · '), request: req };
}

// ---------------- Referenzen auflösen ----------------
function recentOutputs(chat: Chat) {
  const out: { id: string; kind: AssetKind; prompt?: string }[] = [];
  for (const m of [...chat.messages].reverse()) {
    for (const a of [...(m.actions || [])].reverse()) {
      const job = a.jobId ? getJob(a.jobId) : undefined;
      for (const id of [...(job?.outputs || [])].reverse()) {
        const asset = getAsset(id);
        if (asset) out.push({ id, kind: asset.kind, prompt: asset.prompt });
      }
    }
    if (m.role === 'user') for (const id of m.images || []) {
      const asset = getAsset(id);
      if (asset) out.push({ id, kind: asset.kind });
    }
  }
  return out;
}

function resolveRefs(chat: Chat, msg: ChatMessage, req: GenRequest): GenRequest {
  const r = { ...req };
  const userMsg = [...chat.messages.slice(0, chat.messages.indexOf(msg))].reverse().find((m) => m.role === 'user');
  const attached = userMsg?.images || [];
  const kinds: Record<string, AssetKind> = { image: 'image', endImage: 'image', video: 'video', audio: 'audio' };
  for (const f of ['image', 'endImage', 'video', 'audio'] as const) {
    const v = r[f];
    if (!v) continue;
    if (v === '@attached') {
      const id = attached.find((a) => getAsset(a)?.kind === kinds[f]);
      if (!id) throw new ProviderError(`Für „${f}“ wurde keine passende Datei angehängt`, 400, false);
      r[f] = id;
    } else if (v === '@last') {
      const found = recentOutputs(chat).find((a) => a.kind === kinds[f]);
      if (!found) throw new ProviderError(`Es gibt in diesem Chat noch kein Ergebnis vom Typ ${kinds[f]}`, 400, false);
      r[f] = found.id;
    } else if (!getAsset(v)) {
      throw new ProviderError(`Datei ${v} nicht gefunden`, 400, false);
    }
  }
  return r;
}

/** Führt Aufträge einer Nachricht nacheinander aus (spätere Schritte warten auf „@last“) */
export async function runActions(chat: Chat, msg: ChatMessage, indices?: number[]) {
  const list = (indices ?? (msg.actions || []).map((_, i) => i)).filter((i) => msg.actions?.[i] && !msg.actions[i].jobId);
  let prevJob: string | undefined;
  for (const i of list) {
    const action = msg.actions![i];
    try {
      const needsPrev = Object.values(action.request).includes('@last');
      if (needsPrev && prevJob) {
        const done = await waitForJob(prevJob);
        if (done.status !== 'succeeded') throw new ProviderError('Der vorherige Schritt ist fehlgeschlagen', 400, false);
      }
      const resolved = resolveRefs(chat, msg, action.request);
      const job = createJob({ ...resolved, groupId: `chat:${chat.id}` }, { groupId: `chat:${chat.id}` });
      action.jobId = job.id;
      action.error = undefined;
      prevJob = job.id;
    } catch (e) {
      action.error = errMsg(e);
    }
    chat.updatedAt = Date.now();
    save();
  }
}

// ---------------- Gespräch ----------------
function toTurns(chat: Chat, upto: number): ChatTurn[] {
  const msgs = chat.messages.slice(Math.max(0, upto - 30), upto);
  return msgs.map((m, idx) => {
    let text = m.content;
    if (m.role === 'assistant' && m.actions?.length) {
      text += `\n\n[Ausgelöste Aufträge: ${m.actions.map((a) => `${a.label}${a.jobId ? ` (Job ${getJob(a.jobId)?.status || '?'})` : ''}`).join('; ')}]`;
    }
    // Bilder nur aus den letzten beiden Nutzer-Nachrichten mitschicken (spart Daten)
    const recentUser = msgs.length - idx <= 3;
    const images = m.role === 'user' && recentUser ? (m.images || []).map((id) => mediaInput(id)).filter((x): x is MediaInput => !!x && x.kind === 'image') : undefined;
    return { role: m.role, text: text || (images?.length ? 'Siehe Bild.' : ''), images };
  });
}

function flatten(req: ChatReq): string {
  const lines = req.turns.slice(-12).map((t) => `${t.role === 'user' ? 'Nutzer' : 'Assistent'}: ${t.text}`);
  return `${lines.join('\n\n')}\n\nAssistent:`.slice(-6000);
}

async function chatWith(model: ModelDef, req: ChatReq, onDelta: DeltaFn, signal: AbortSignal): Promise<string> {
  const conn = connectionFor(model);
  if (!conn) throw new ProviderError('Keine Verbindung', 400, false);
  const ad = ADAPTERS[conn.type];
  const key = decrypt(conn.apiKey);
  if (ad.chat) return ad.chat(conn, key, model, req, onDelta, signal);
  if (!ad.llm) throw new ProviderError('Anbieter unterstützt keinen Chat', 400, false);
  const text = await ad.llm(conn, key, model, { system: req.system, prompt: flatten(req), maxTokens: req.maxTokens }, signal);
  onDelta(text);
  return text;
}

function sse(res: Response, event: string, data: unknown) {
  res.write(`event: ${event}\ndata: ${JSON.stringify(data)}\n\n`);
}

/** Beantwortet eine Nutzer-Nachricht und streamt die Antwort als Server-Sent Events */
export async function streamReply(chat: Chat, input: { content: string; images?: string[]; modelId?: string }, res: Response) {
  const images = (input.images || []).filter((id) => getAsset(id)).slice(0, 6);
  const userMsg: ChatMessage = { id: uid('m_'), role: 'user', content: String(input.content || '').slice(0, 20_000), images, createdAt: Date.now() };
  chat.messages.push(userMsg);
  if (chat.title === 'Neuer Chat' && userMsg.content) chat.title = userMsg.content.replace(/\s+/g, ' ').slice(0, 60);
  if (input.modelId) chat.modelId = input.modelId;
  chat.updatedAt = Date.now();
  save();

  res.writeHead(200, { 'Content-Type': 'text/event-stream', 'Cache-Control': 'no-cache, no-transform', Connection: 'keep-alive', 'X-Accel-Buffering': 'no' });
  const ctrl = new AbortController();
  res.on('close', () => {
    if (!res.writableEnded) ctrl.abort();
  });

  const hasImages = images.some((id) => getAsset(id)?.kind === 'image');
  let cands = pickLlm(chat.modelId || 'auto', hasImages);
  let dropImages = false;
  if (!cands.length && hasImages) {
    cands = pickLlm(chat.modelId || 'auto', false);
    dropImages = true;
  }
  const req: ChatReq = { system: buildSystem(chat, images), turns: toTurns(chat, chat.messages.length), maxTokens: 8000 };
  if (dropImages) req.turns = req.turns.map((t) => ({ ...t, images: undefined, text: t.text + (t.images?.length ? '\n[Bild angehängt – das verbundene Sprachmodell kann keine Bilder sehen]' : '') }));

  const assistant: ChatMessage = { id: uid('m_'), role: 'assistant', content: '', createdAt: Date.now() };
  sse(res, 'start', { userMessage: userMsg, assistantId: assistant.id, title: chat.title });

  let full = '';
  const errors: string[] = [];
  if (!cands.length) errors.push('Kein Sprachmodell verbunden – unter „Gratis-KI“ z. B. Pollinations oder Gemini aktivieren.');
  for (const model of cands) {
    if (ctrl.signal.aborted) break;
    let emitted = false;
    try {
      sse(res, 'model', { modelId: model.id, label: model.label });
      full = await chatWith(
        model,
        req,
        (d) => {
          emitted = true;
          full += d;
          sse(res, 'delta', { text: d });
        },
        ctrl.signal,
      );
      assistant.modelId = model.id;
      break;
    } catch (e) {
      errors.push(`${model.label}: ${errMsg(e)}`);
      if (emitted || ctrl.signal.aborted) {
        assistant.modelId = model.id;
        break; // Teilantwort behalten
      }
    }
  }

  const { clean, actions } = parseActions(full);
  assistant.content = clean;
  assistant.actions = actions.length ? actions : undefined;
  if (!full) assistant.error = errors.join(' · ') || 'Keine Antwort erhalten';
  else if (ctrl.signal.aborted) assistant.content += '\n\n_(abgebrochen)_';
  chat.messages.push(assistant);
  chat.updatedAt = Date.now();
  save();

  if (actions.length && chat.autoRun && !ctrl.signal.aborted) {
    // Erste Aufträge sofort starten, abhängige im Hintergrund
    const first = runActions(chat, assistant);
    await Promise.race([first, new Promise((r) => setTimeout(r, 1500))]);
  }
  if (!res.writableEnded) {
    sse(res, 'done', { message: assistant, chatId: chat.id, title: chat.title });
    res.end();
  }
}
