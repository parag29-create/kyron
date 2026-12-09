class PCMAudioProcessor extends AudioWorkletProcessor {
  process(inputs, outputs, parameters) {
    const input = inputs[0];
    if (input.length > 0) {
      const float32Channel = input[0];
      const int16Buffer = new Int16Array(float32Channel.length);

      for (let i = 0; i < float32Channel.length; i++) {
        const sample = Math.max(-1, Math.min(1, float32Channel[i]));
        int16Buffer[i] = sample < 0 ? sample * 0x8000 : sample * 0x7FFF;
      }

      this.port.postMessage(int16Buffer.buffer, [int16Buffer.buffer]);
    }
    return true;
  }
}

registerProcessor('pcm-audio-processor', PCMAudioProcessor);