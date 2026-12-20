/*
 * Free Sample Finder – Live-API-Teil (Max [js], ES5)
 *
 * "insert <pfad>"  -> legt die Datei als Audio-Clip in Live an.
 * "target 0|1"     -> 0 = Session (freier Clip-Slot), 1 = Arrangement (Playhead).
 *
 * Ziel-Spur: die ausgewählte Audiospur; ist eine MIDI-Spur ausgewählt
 * (z. B. die Spur mit diesem Device), wird eine neue Audiospur angelegt
 * bzw. die zuletzt vom Device angelegte wiederverwendet.
 * Benötigt Live 12 (ClipSlot/Track.create_audio_clip).
 */
autowatch = 1;
inlets = 1;
outlets = 1;

var target = 0;
var lastCreatedTrackId = 0;

function status(msg) {
  outlet(0, "set", msg);
}

function target_mode(v) {
  target = v ? 1 : 0;
}

function isAudioTrack(api) {
  if (!api || Number(api.id) === 0) return false;
  if (String(api.type) !== "Track") return false;
  return Number(api.get("has_audio_input")) === 1 && Number(api.get("has_midi_input")) === 0;
}

function findTargetTrack(song) {
  var sel = new LiveAPI("live_set view selected_track");
  if (isAudioTrack(sel)) return sel;

  if (lastCreatedTrackId) {
    var prev = new LiveAPI("id " + lastCreatedTrackId);
    if (isAudioTrack(prev)) return prev;
  }

  // Neue Audiospur direkt rechts neben der aktuellen Spur anlegen
  var count = song.getcount("tracks");
  var index = count;
  for (var i = 0; i < count; i++) {
    var t = new LiveAPI("live_set tracks " + i);
    if (Number(t.id) === Number(sel.id)) {
      index = i + 1;
      break;
    }
  }
  song.call("create_audio_track", index);
  var created = new LiveAPI("live_set tracks " + index);
  created.set("name", "Free Samples");
  lastCreatedTrackId = Number(created.id);
  return created;
}

function trackIndex(song, track) {
  var count = song.getcount("tracks");
  for (var i = 0; i < count; i++) {
    if (Number(new LiveAPI("live_set tracks " + i).id) === Number(track.id)) return i;
  }
  return -1;
}

function baseName(p) {
  var s = String(p).replace(/\\/g, "/");
  s = s.substring(s.lastIndexOf("/") + 1);
  return s.replace(/\.[^.]+$/, "");
}

function insert() {
  var p = arrayfromargs(arguments).join(" ");
  if (!p) return;
  try {
    var song = new LiveAPI("live_set");
    var track = findTargetTrack(song);
    var tIndex = trackIndex(song, track);
    var clipName = baseName(p).replace(/ \[[0-9a-f]{6}\]$/, "");

    if (target === 1) {
      var pos = Number(song.get("current_song_time"));
      track.call("create_audio_clip", p, pos);
      status("Im Arrangement eingefügt: " + clipName);
      return;
    }

    var slots = track.getcount("clip_slots");
    var free = -1;
    var selScene = new LiveAPI("live_set view selected_scene");
    var selSceneIdx = -1;
    for (var s = 0; s < slots; s++) {
      var sc = new LiveAPI("live_set scenes " + s);
      if (Number(sc.id) === Number(selScene.id)) selSceneIdx = s;
    }
    // bevorzugt: ausgewählte Szene, sonst erster freier Slot
    if (selSceneIdx >= 0) {
      var cand = new LiveAPI("live_set tracks " + tIndex + " clip_slots " + selSceneIdx);
      if (Number(cand.get("has_clip")) === 0) free = selSceneIdx;
    }
    for (var k = 0; free < 0 && k < slots; k++) {
      var slot = new LiveAPI("live_set tracks " + tIndex + " clip_slots " + k);
      if (Number(slot.get("has_clip")) === 0) free = k;
    }
    if (free < 0) {
      song.call("create_scene", -1);
      free = track.getcount("clip_slots") - 1;
    }
    var target_slot = new LiveAPI("live_set tracks " + tIndex + " clip_slots " + free);
    target_slot.call("create_audio_clip", p);
    var clip = new LiveAPI("live_set tracks " + tIndex + " clip_slots " + free + " clip");
    if (Number(clip.id) !== 0) clip.set("name", clipName);
    status("Eingefügt: Spur " + (tIndex + 1) + ", Slot " + (free + 1) + " – " + clipName);
  } catch (e) {
    status("Einfügen in Live nicht möglich (Live 12 nötig). Datei liegt im Ordner – per Browser ziehen.");
    post("FreeSampleFinder insert error: " + e + "\n");
  }
}
