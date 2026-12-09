# Kyron - AI Voice Assistant

A low-latency AI voice assistant powered by a C++ backend and a JavaScript (Web Audio API) frontend.

## Project Structure
- `backend/`: C++ core engine (WebSocket server, PCM Audio Processor, STT/LLM/TTS wrappers)
- `frontend/`: Web UI with `AudioWorkletProcessor` for 16kHz PCM streaming and gapless audio playback
