import { useEffect, useRef, useState } from 'react';
import { api, streamChat } from '../api';
import { LibraryPicker, useUploader } from '../components/AssetInput';
import { Markdown } from '../components/Markdown';
import { ModelPicker } from '../components/ModelPicker';
import { JobCard, Lightbox } from '../components/Results';
import { Icon, Switch, Thumb } from '../components/ui';
import { useStore } from '../store';
import type { Asset, Chat as ChatT, ChatMessage, ChatSummary } from '../types';

const SUGGESTIONS = [
  'Gib mir 5 Ideen für ein virales 15-Sekunden-Reel über meinen Song',
  'Erstelle ein Albumcover: Neon-Großstadt bei Nacht, Retro-Synthwave',
  'Schreib ein Storyboard mit 4 Szenen für ein Musikvideo und erzeuge Szene 1',
  'Mach ein kurzes Video: Drohnenflug über ein Bergdorf bei Sonnenaufgang',
  'Komponiere einen ruhigen Lo-Fi-Beat für 30 Sekunden',
  'Welche kostenlosen Modelle kann ich gerade nutzen?',
];

export function Chat() {
  const { toast, modelById, assetById, takeHandoff, reloadAssets } = useStore();
  const [list, setList] = useState<ChatSummary[]>([]);
  const [chat, setChat] = useState<ChatT | null>(null);
  const [input, setInput] = useState('');
  const [attached, setAttached] = useState<string[]>([]);
  const [draft, setDraft] = useState<{ text: string; model?: string } | null>(null);
  const [pendingUser, setPendingUser] = useState<ChatMessage | null>(null);
  const [picker, setPicker] = useState(false);
  const [open, setOpen] = useState<Asset | null>(null);
  const abortRef = useRef<AbortController | null>(null);
  const bottomRef = useRef<HTMLDivElement>(null);
  const fileRef = useRef<HTMLInputElement>(null);
  const { uploadFiles, busy: uploading } = useUploader();

  async function loadList() {
    const l = await api<ChatSummary[]>('/chats');
    setList(l);
    return l;
  }
  async function openChat(id: string) {
    setChat(await api<ChatT>(`/chats/${id}`));
    setDraft(null);
    setPendingUser(null);
  }
  async function createChat() {
    const c = await api<ChatT>('/chats', { body: { modelId: chat?.modelId || 'auto' } });
    setChat(c);
    await loadList();
    return c;
  }

  useEffect(() => {
    (async () => {
      const h = takeHandoff();
      if (h?.image) setAttached([h.image]);
      if (h?.prompt) setInput(h.prompt);
      const l = await loadList();
      if (l[0]) await openChat(l[0].id);
    })();
  }, []); // eslint-disable-line react-hooks/exhaustive-deps

  useEffect(() => {
    bottomRef.current?.scrollIntoView({ behavior: 'smooth', block: 'end' });
  }, [chat?.messages.length, draft?.text, pendingUser]);

  async function send(text = input) {
    const content = text.trim();
    if ((!content && !attached.length) || draft) return;
    const c = chat || (await createChat());
    const images = attached;
    setInput('');
    setAttached([]);
    setPendingUser({ id: 'pending', role: 'user', content, images, createdAt: Date.now() });
    setDraft({ text: '' });
    const ctrl = new AbortController();
    abortRef.current = ctrl;
    try {
      await streamChat(
        c.id,
        { content, images },
        {
          onModel: (m) => setDraft((d) => ({ text: d?.text || '', model: m.label })),
          onDelta: (t) => setDraft((d) => ({ text: (d?.text || '') + t, model: d?.model })),
          onDone: async () => {
            await openChat(c.id);
            await loadList();
            await reloadAssets();
          },
        },
        ctrl.signal,
      );
    } catch (e) {
      if ((e as Error).name !== 'AbortError') toast((e as Error).message, 'err');
      await openChat(c.id).catch(() => undefined);
    } finally {
      abortRef.current = null;
      setDraft(null);
      setPendingUser(null);
    }
  }

  async function runAction(msg: ChatMessage, index: number) {
    if (!chat) return;
    try {
      await api(`/chats/${chat.id}/messages/${msg.id}/run`, { body: { index } });
      await openChat(chat.id);
    } catch (e) {
      toast((e as Error).message, 'err');
    }
  }

  async function patchChat(body: Partial<ChatT>) {
    if (!chat) return;
    setChat(await api<ChatT>(`/chats/${chat.id}`, { method: 'PATCH', body }));
  }

  // Ergebnis-Jobs regelmäßig nachladen, solange Aufträge laufen (neue Job-IDs aus Folgeschritten)
  useEffect(() => {
    if (!chat) return;
    const waiting = chat.messages.some((m) => m.actions?.some((a) => !a.jobId && !a.error));
    if (!waiting || !chat.autoRun) return;
    const t = setInterval(() => openChat(chat.id), 4000);
    return () => clearInterval(t);
  }, [chat]); // eslint-disable-line react-hooks/exhaustive-deps

  const messages = [...(chat?.messages || []), ...(pendingUser ? [pendingUser] : [])];

  return (
    <div className="chat-layout">
      <aside className="chat-list">
        <button className="btn primary" onClick={() => createChat().then(() => setInput(''))}>
          <Icon name="plus" size={15} /> Neuer Chat
        </button>
        <div className="chat-list-items">
          {list.map((c) => (
            <div key={c.id} className={`chat-item ${chat?.id === c.id ? 'on' : ''}`} onClick={() => openChat(c.id)}>
              <span className="grow" style={{ minWidth: 0, overflow: 'hidden', textOverflow: 'ellipsis', whiteSpace: 'nowrap' }}>
                {c.title}
              </span>
              <button
                className="x"
                title="Chat löschen"
                onClick={async (e) => {
                  e.stopPropagation();
                  if (!confirm(`„${c.title}“ löschen?`)) return;
                  await api(`/chats/${c.id}`, { method: 'DELETE' });
                  const l = await loadList();
                  if (chat?.id === c.id) (l[0] ? openChat(l[0].id) : setChat(null));
                }}
              >
                ×
              </button>
            </div>
          ))}
        </div>
      </aside>

      <section className="chat-main">
        <div className="chat-head">
          <select className="select chat-mobile-select" value={chat?.id || ''} onChange={(e) => (e.target.value ? openChat(e.target.value) : createChat())}>
            <option value="">+ Neuer Chat</option>
            {list.map((c) => (
              <option key={c.id} value={c.id}>
                {c.title}
              </option>
            ))}
          </select>
          <div className="grow" style={{ minWidth: 200 }}>
            <ModelPicker task="llm" value={chat?.modelId || 'auto'} onChange={(modelId) => (chat ? patchChat({ modelId }) : undefined)} />
          </div>
          <div className="chat-autorun">
            <Switch checked={chat?.autoRun ?? true} onChange={(autoRun) => patchChat({ autoRun })} label={<span className="faint">Aufträge automatisch starten</span>} />
          </div>
        </div>

        <div className="chat-scroll">
          {messages.length === 0 && !draft && (
            <div className="chat-empty">
              <div className="brand-logo" style={{ width: 54, height: 54, borderRadius: 16 }}>
                <Icon name="chat" size={26} />
              </div>
              <h2>Was möchtest du erschaffen?</h2>
              <p className="muted">Frag nach Ideen, Drehbüchern und Prompts – oder sag einfach, was entstehen soll. MUSII erzeugt Bilder, Videos, Stimmen und Musik direkt im Chat.</p>
              <div className="chat-suggestions">
                {SUGGESTIONS.map((s) => (
                  <button key={s} className="chip" onClick={() => send(s)}>
                    {s}
                  </button>
                ))}
              </div>
            </div>
          )}

          {messages.map((m) => (
            <div key={m.id} className={`msg ${m.role}`}>
              <div className="bubble">
                {m.images && m.images.length > 0 && (
                  <div className="thumbs" style={{ marginBottom: m.content ? 8 : 0 }}>
                    {m.images.map((id) => {
                      const a = assetById(id);
                      return a ? (
                        <div key={id} onClick={() => setOpen(a)} style={{ cursor: 'zoom-in' }}>
                          <Thumb asset={a} />
                        </div>
                      ) : null;
                    })}
                  </div>
                )}
                {m.role === 'assistant' ? <Markdown text={m.content} /> : m.content && <div style={{ whiteSpace: 'pre-wrap' }}>{m.content}</div>}
                {m.error && <div className="msg-error">{m.error}</div>}
                {m.actions?.map((a, i) => (
                  <div key={i} className="action-card">
                    <div className="row" style={{ justifyContent: 'space-between' }}>
                      <b>
                        <Icon name="sparkles" size={14} /> {a.label}
                      </b>
                      {!a.jobId && (
                        <button className="btn small primary" onClick={() => runAction(m, i)}>
                          {a.error ? 'Erneut' : 'Erzeugen'}
                        </button>
                      )}
                    </div>
                    {a.request.prompt && <div className="faint action-prompt">{a.request.prompt}</div>}
                    {a.error && <div className="msg-error">{a.error}</div>}
                    {!a.jobId && !a.error && chat?.autoRun && Object.values(a.request).includes('@last') && <div className="faint">wartet auf den vorherigen Schritt …</div>}
                    {a.jobId && <ChatJob jobId={a.jobId} onOpen={setOpen} />}
                  </div>
                ))}
                {m.role === 'assistant' && m.modelId && <div className="msg-meta">{modelById(m.modelId)?.label || m.modelId}</div>}
              </div>
            </div>
          ))}

          {draft && (
            <div className="msg assistant">
              <div className="bubble">
                {draft.text ? <Markdown text={draft.text.replace(/```musii[\s\S]*?(```|$)/g, '\n_⚙️ Auftrag wird vorbereitet …_\n')} /> : <span className="typing"><i /><i /><i /></span>}
                <div className="msg-meta">{draft.model || 'denkt nach …'}</div>
              </div>
            </div>
          )}
          <div ref={bottomRef} />
        </div>

        <div className="composer">
          {attached.length > 0 && (
            <div className="thumbs" style={{ marginBottom: 8, maxWidth: 420 }}>
              {attached.map((id) => {
                const a = assetById(id);
                return a ? <Thumb key={id} asset={a} onRemove={() => setAttached((l) => l.filter((x) => x !== id))} /> : null;
              })}
            </div>
          )}
          <div className="composer-box">
            <button className="icon-btn" title="Bild anhängen (hochladen)" onClick={() => fileRef.current?.click()} disabled={uploading}>
              {uploading ? <span className="spinner sm" /> : <Icon name="clip" size={16} />}
            </button>
            <button className="icon-btn" title="Aus der Bibliothek anhängen" onClick={() => setPicker(true)}>
              <Icon name="grid" size={15} />
            </button>
            <textarea
              value={input}
              rows={1}
              placeholder="Nachricht an MUSII …"
              title="Enter = senden, Shift+Enter = neue Zeile"
              onChange={(e) => setInput(e.target.value)}
              onKeyDown={(e) => {
                if (e.key === 'Enter' && !e.shiftKey && !e.nativeEvent.isComposing) {
                  e.preventDefault();
                  send();
                }
              }}
              onPaste={async (e) => {
                const files = Array.from(e.clipboardData.files).filter((f) => f.type.startsWith('image/'));
                if (files.length) {
                  e.preventDefault();
                  const up = await uploadFiles(files);
                  setAttached((l) => [...l, ...up.map((a) => a.id)].slice(0, 6));
                }
              }}
            />
            {draft ? (
              <button className="icon-btn send" title="Stopp" onClick={() => abortRef.current?.abort()}>
                <Icon name="stop" size={16} />
              </button>
            ) : (
              <button className="icon-btn send" title="Senden" onClick={() => send()} disabled={!input.trim() && !attached.length}>
                <Icon name="send" size={16} />
              </button>
            )}
          </div>
          <input
            ref={fileRef}
            type="file"
            accept="image/*"
            multiple
            hidden
            onChange={async (e) => {
              if (e.target.files?.length) {
                const up = await uploadFiles(e.target.files);
                setAttached((l) => [...l, ...up.map((a) => a.id)].slice(0, 6));
              }
              e.target.value = '';
            }}
          />
        </div>
      </section>
      {picker && (
        <LibraryPicker
          kind="image"
          multi
          onClose={() => setPicker(false)}
          onPick={(ids) => {
            setAttached((l) => [...l, ...ids.filter((i) => !l.includes(i))].slice(0, 6));
            setPicker(false);
          }}
        />
      )}
      {open && <Lightbox asset={open} onClose={() => setOpen(null)} />}
    </div>
  );
}

function ChatJob({ jobId, onOpen }: { jobId: string; onOpen: (a: Asset) => void }) {
  const { jobs } = useStore();
  const job = jobs.find((j) => j.id === jobId);
  if (!job) return <div className="faint">Auftrag gestartet …</div>;
  return (
    <div className="chat-results">
      <JobCard job={job} onOpen={onOpen} />
    </div>
  );
}

