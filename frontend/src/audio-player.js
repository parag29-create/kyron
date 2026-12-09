export class AudioStreamPlayer {
  // Set sampleRate to the rate your TTS voice outputs (often 22050 or 24000).
  constructor(sampleRate = 16000) {
    this.sampleRate = sampleRate;
    this.audioCtx = null;
    this.nextStartTime = 0;
    this.sources = new Set(); // chunks that are scheduled or playing
  }

  init() {
    if (!this.audioCtx) {
      this.audioCtx = new (window.AudioContext || window.webkitAudioContext)({
        sampleRate: this.sampleRate,
      });
    }
    if (this.audioCtx.state === 'suspended') {
      this.audioCtx.resume();
    }
  }

  // Play an incoming Int16 PCM chunk, queued right after the previous one (no gaps).
  playChunk(arrayBuffer) {
    this.init();
    const int16Data = new Int16Array(arrayBuffer);
    const float32Data = new Float32Array(int16Data.length);

    for (let i = 0; i < int16Data.length; i++) {
      float32Data[i] = int16Data[i] / 32768;
    }

    const buffer = this.audioCtx.createBuffer(1, float32Data.length, this.sampleRate);
    buffer.getChannelData(0).set(float32Data);

    const source = this.audioCtx.createBufferSource();
    source.buffer = buffer;
    source.connect(this.audioCtx.destination);

    // Track it so clear() can stop it, and forget it when it finishes.
    this.sources.add(source);
    source.onended = () => this.sources.delete(source);

    const currentTime = this.audioCtx.currentTime;
    if (this.nextStartTime < currentTime) {
      this.nextStartTime = currentTime;
    }

    source.start(this.nextStartTime);
    this.nextStartTime += buffer.duration;
  }

  // Stop everything now, including chunks already queued (use to interrupt the assistant).
  clear() {
    this.sources.forEach((s) => {
      try { s.stop(); } catch { /* already finished */ }
    });
    this.sources.clear();
    this.nextStartTime = 0;
  }
}