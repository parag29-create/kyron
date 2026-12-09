import { AudioStreamPlayer } from './audio-player.js';

const WS_URL = 'ws://127.0.0.1:9001';

let ws = null;
let audioCtx = null;
let mediaStream = null;
let workletNode = null;
const player = new AudioStreamPlayer(16000);

const statusEl = document.getElementById('status');
const startBtn = document.getElementById('startBtn');
const stopBtn = document.getElementById('stopBtn');

function setStatus(text, active = false) {
  statusEl.textContent = 'Status: ' + text;
  statusEl.className = active ? 'active' : '';
}

// Safe to call more than once.
function cleanup() {
  if (workletNode) {
    workletNode.port.onmessage = null;
    workletNode.disconnect();
    workletNode = null;
  }
  if (mediaStream) {
    mediaStream.getTracks().forEach((t) => t.stop());
    mediaStream = null;
  }
  if (audioCtx) {
    audioCtx.close().catch(() => {});
    audioCtx = null;
  }
  if (ws) {
    ws.onopen = ws.onmessage = ws.onerror = ws.onclose = null;
    ws.close();
    ws = null;
  }
  player.clear();
  startBtn.disabled = false;
  stopBtn.disabled = true;
}

startBtn.addEventListener('click', async () => {
  startBtn.disabled = true;
  setStatus('Requesting microphone...');

  // 1. Microphone first, so a denial is caught and shown.
  try {
    mediaStream = await navigator.mediaDevices.getUserMedia({ audio: true });
  } catch (err) {
    console.error(err);
    cleanup();
    setStatus('Microphone blocked - allow it in the address bar');
    return;
  }

  // 2. Audio graph: mic -> worklet -> muted gain -> speakers (muted, so no echo).
  try {
    audioCtx = new AudioContext({ sampleRate: 16000 });
    await audioCtx.audioWorklet.addModule('./src/audio-processor.js');
    const source = audioCtx.createMediaStreamSource(mediaStream);
    workletNode = new AudioWorkletNode(audioCtx, 'pcm-audio-processor');
    const mute = audioCtx.createGain();
    mute.gain.value = 0;
    source.connect(workletNode);
    workletNode.connect(mute);
    mute.connect(audioCtx.destination);
  } catch (err) {
    console.error(err);
    cleanup();
    setStatus('Audio setup failed - see the browser console');
    return;
  }

  // 3. webSocket to the C++ backend.
  setStatus('Connecting...');
  let failed = false;
  ws = new WebSocket(WS_URL);
  ws.binaryType = 'arraybuffer';
  attachKyronVoice(ws);        // <-- add this line

  ws.onopen = () => {
    setStatus('Connected & Listening', true);
    stopBtn.disabled = false;
  };
  ws.onmessage = (event) => {
    if (typeof event.data !== 'string') player.playChunk(event.data);
  };
  ws.onerror = () => { failed = true; };
  ws.onclose = () => {
    cleanup();
    setStatus(failed
      ? 'Cannot reach backend - is kyron_backend.exe running?'
      : 'Disconnected');
  };


  workletNode.port.onmessage = (event) => {
    if (ws && ws.readyState === WebSocket.OPEN) ws.send(event.data);
  };
});

stopBtn.addEventListener('click', () => {
  cleanup();
  setStatus('Offline');
});



// ---- Kyron voice reply (text to speech in the browser) ----
let kyronSpeakId = 0;

function setMicEnabled(on) {
  if (mediaStream) mediaStream.getAudioTracks().forEach((t) => { t.enabled = on; });
}

function pickVoice() {
  const voices = speechSynthesis.getVoices();
  return voices.find((v) => /^en-(IN|GB|US)/i.test(v.lang) && /natural|online|google/i.test(v.name))
      || voices.find((v) => /^en/i.test(v.lang))
      || null;
}

function kyronSpeak(text) {
  if (!text || !('speechSynthesis' in window)) return;
  speechSynthesis.cancel();

  const id = ++kyronSpeakId;
  const u = new SpeechSynthesisUtterance(text);
  const v = pickVoice();
  if (v) u.voice = v;

  const done = () => {
    if (id !== kyronSpeakId) return;
    setTimeout(() => { if (id === kyronSpeakId) setMicEnabled(true); }, 400);
  };
  u.onend = done;
  u.onerror = done;

  setMicEnabled(false);
  setTimeout(done, Math.max(4000, text.length * 120));
  speechSynthesis.speak(u);
}

function attachKyronVoice(socket) {
  socket.addEventListener('message', (ev) => {
    if (typeof ev.data !== 'string') return;
    let msg;
    try { msg = JSON.parse(ev.data); } catch (e) { return; }
    if (msg.type === 'reply') { console.log('Kyron:', msg.text); kyronSpeak(msg.text); }
    else if (msg.type === 'you') { console.log('You:', msg.text); }
  });
}

if ('speechSynthesis' in window) speechSynthesis.getVoices();