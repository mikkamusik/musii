import { test } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';

process.env.MUSII_DATA_DIR = fs.mkdtempSync(path.join(os.tmpdir(), 'musii-chat-test-'));

const { parseActions, sanitizeAction, buildSystem, newChat } = await import('../server/chat.js');
const { demoAdapter } = await import('../server/providers/demo.js');
const { normalizeTurns } = await import('../server/providers/openai.js');

test('Aufträge werden aus der Antwort gelöst und bereinigt', () => {
  const text = `Klar, ich mache dir zwei Varianten.

\`\`\`musii
{"task":"text-to-image","prompt":"neon city at night","aspectRatio":"9:16","count":9,"camera":["dolly-in"],"style":"cyberpunk"}
\`\`\`

Danach animiere ich es:
\`\`\`musii
{"task":"image-to-video","prompt":"rain starts","image":"@last","camera":["crash-zoom","erfunden","orbit-360","fpv-dive"],"duration":5}
\`\`\``;
  const { clean, actions } = parseActions(text);
  assert.ok(!clean.includes('musii'), 'Blöcke sind aus dem Text entfernt');
  assert.match(clean, /zwei Varianten/);
  assert.equal(actions.length, 2);
  assert.equal(actions[0].request.count, 4, 'Anzahl begrenzt');
  assert.equal(actions[0].request.aspectRatio, '9:16');
  assert.equal(actions[0].request.style, 'cyberpunk');
  assert.deepEqual(actions[1].request.camera, ['crash-zoom', 'orbit-360', 'fpv-dive'], 'unbekannte Kamera-IDs gefiltert, max. 3');
  assert.equal(actions[1].request.image, '@last');
  assert.match(actions[1].label, /Video aus Bild/);
});

test('Ungültige oder gefährliche Aufträge werden verworfen', () => {
  assert.equal(sanitizeAction({ task: 'llm', prompt: 'x' }), null);
  assert.equal(sanitizeAction({ task: 'rm -rf' }), null);
  const a = sanitizeAction({ task: 'image-edit', prompt: 'x', image: '../../etc/passwd', modelId: 'paid:expensive' })!;
  assert.equal(a.request.image, undefined, 'nur @attached, @last oder Datei-IDs');
  assert.equal(a.request.modelId, 'auto', 'Modell wählt immer der Smart-Router');
  const v = sanitizeAction({ task: 'image-to-video', prompt: 'x' })!;
  assert.equal(v.request.task, 'text-to-video', 'ohne Bild -> Text zu Video');
  const { actions } = parseActions('```musii\n{kaputt\n```');
  assert.equal(actions.length, 0);
});

test('Systemanweisung kennt Kamera-IDs, Aufgaben und Anhänge', () => {
  const chat = newChat();
  const sys = buildSystem(chat, ['a_0123456789abcdef']);
  assert.match(sys, /```musii/);
  assert.match(sys, /dolly-in/);
  assert.match(sys, /image-to-video/);
  assert.match(sys, /a_0123456789abcdef/);
});

test('Verlauf wird für alle Anbieter normalisiert', () => {
  const t = normalizeTurns([
    { role: 'assistant', text: 'Hallo!' },
    { role: 'user', text: 'A' },
    { role: 'user', text: 'B' },
    { role: 'assistant', text: '' },
    { role: 'assistant', text: 'C' },
  ]);
  assert.deepEqual(
    t.map((x) => [x.role, x.text]),
    [
      ['user', 'A\n\nB'],
      ['assistant', 'C'],
    ],
  );
});

test('Offline-Demo-Chat streamt und erzeugt einen Bildauftrag', async () => {
  let streamed = '';
  const out = await demoAdapter.chat!(
    { id: 'demo', type: 'demo', name: 'Demo', enabled: true, createdAt: 0 },
    '',
    { id: 'd', provider: 'demo', task: 'llm', label: 'Demo', model: 'demo-llm', quality: 1, speed: 5, cost: 0 },
    { system: 'x', turns: [{ role: 'user', text: 'Erstelle ein Bild von einem Fuchs' }] },
    (d) => (streamed += d),
  );
  assert.equal(out, streamed);
  const { actions } = parseActions(out);
  assert.equal(actions[0]?.request.task, 'text-to-image');
});
