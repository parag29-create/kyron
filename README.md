# Kyron - AI Voice Assistant

A low-latency AI voice assistant powered by a C++ backend and a JavaScript (Web Audio API) frontend.
**An open-source, Jarvis-style voice assistant for your desktop.**

Talk to your computer and it does things for you: open Chrome, search the web, launch apps, and answer back in a spoken voice. Kyron is built to make everyday computer tasks faster and hands-free, and speech recognition runs locally, so your voice stays on your machine.

> **Status:** early-stage, actively under development. Some features below are still on the roadmap. See [Features](#features) for what works today.

---

## Features

Update the checkboxes to match what works right now.

- [x] Local speech recognition with [whisper.cpp](https://github.com/ggerganov/whisper.cpp)
- [x] Voice activity detection with [libfvad](https://github.com/dpirch/libfvad)
- [x] Real-time audio streaming between the browser and the backend (WebSockets)
- [x] Web frontend for microphone capture and audio playback
- [x] Configurable apps and commands through `config/apps.json`
- [ ] Open apps and websites by voice (e.g. "open Chrome")
- [ ] Web search by voice (e.g. "search for ...")
- [ ] Spoken replies (text-to-speech)
- [ ] Wake word ("Hey Kyron")
- [ ] System controls (volume, brightness, etc.)

## How it works

```
Microphone (browser)
        |
        v
  Frontend (JavaScript)  --- WebSocket --->  Backend (C++)
                                               |-- libfvad: detects when you are speaking
                                               |-- whisper.cpp: converts speech to text
                                               |-- command handler: runs the matching action
        ^                                      |
        |------------- spoken / text reply ---'
```

1. The browser captures your voice and streams it to the backend.
2. The backend detects speech and transcribes it locally.
3. Kyron matches the text to a command and carries it out.
4. Kyron replies to you.

## Tech stack

| Part | Technology |
|------|------------|
| Backend | C++17, CMake |
| Speech-to-text | [whisper.cpp](https://github.com/ggerganov/whisper.cpp) |
| Voice activity detection | [libfvad](https://github.com/dpirch/libfvad) |
| Networking | [uWebSockets](https://github.com/uNetworking/uWebSockets) / [uSockets](https://github.com/uNetworking/uSockets) |
| Frontend | HTML, CSS, JavaScript |

## Project structure

```
kyron/
├── backend/        C++ server: audio pipeline and command handling
├── frontend/       Web UI: microphone capture and audio playback
├── config/         apps.json: apps and commands Kyron can run
├── models/         Whisper model files (not included, see below)
├── third_party/    Git submodules: whisper.cpp, libfvad, uWebSockets, uSockets
└── CMakeLists.txt  Build configuration
```

## Getting started

### Requirements

- A C++17 compiler (Visual Studio 2022 on Windows, or GCC/Clang on Linux/macOS)
- [CMake](https://cmake.org/download/) 3.15 or newer
- [Git](https://git-scm.com/)
- A modern browser (Chrome or Edge recommended) with microphone access

### 1. Clone with submodules

Kyron depends on libraries stored as Git submodules, so clone with:

```bash
git clone --recurse-submodules https://github.com/parag29-create/kyron.git
cd kyron
```

If you already cloned without that flag:

```bash
git submodule update --init --recursive
```

### 2. Download a Whisper model

Model files are large, so they are **not** stored in this repository. Download one and place it in the `models/` folder:

- [`ggml-base.en.bin`](https://huggingface.co/ggerganov/whisper.cpp/tree/main) is faster and lighter
- [`ggml-small.en.bin`](https://huggingface.co/ggerganov/whisper.cpp/tree/main) is more accurate and slower

```
kyron/models/ggml-base.en.bin
```

### 3. Build

```bash
cmake -B build
cmake --build build --config Release
```

### 4. Run

```bash
# Windows
.\build\Release\kyron.exe

# Linux / macOS
./build/kyron
```

Then open `http://localhost:<PORT>` in your browser, allow microphone access, and start talking.

> Replace `kyron.exe` and `<PORT>` with the real executable name and port used by your build.

## Configuration

Apps and commands are defined in `config/apps.json`. Add an entry to teach Kyron a new app:

```json
{
  "apps": [
    {
      "name": "chrome",
      "aliases": ["chrome", "browser", "google chrome"],
      "path": "C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe"
    }
  ]
}
```

> This is an example. Adjust it to match the actual format of your `config/apps.json`.

## Example commands

- "Open Chrome"
- "Search for how to learn C++"
- "Open Notepad"

## Roadmap

- [ ] Wake word detection
- [ ] Natural text-to-speech replies
- [ ] More built-in commands and system controls
- [ ] Better accuracy and lower response latency
- [ ] Linux and macOS support
- [ ] Tests and continuous integration
- [ ] Plugin system so anyone can add new commands

## Contributing

Contributions are welcome, even small ones such as fixing a typo, improving the docs, or adding a new command.

1. Fork the repository
2. Create a branch: `git checkout -b my-feature`
3. Commit your changes: `git commit -m "Add my feature"`
4. Push the branch: `git push origin my-feature`
5. Open a Pull Request

If you find a bug or have an idea, please [open an issue](https://github.com/parag29-create/kyron/issues).

## License

Add a license so others know how they can use your code. [MIT](https://choosealicense.com/licenses/mit/) is a common choice. On GitHub, click **Add file → Create new file**, name it `LICENSE`, and pick a template.

## Acknowledgments

- [whisper.cpp](https://github.com/ggerganov/whisper.cpp) by Georgi Gerganov
- [libfvad](https://github.com/dpirch/libfvad)
- [uWebSockets](https://github.com/uNetworking/uWebSockets) and [uSockets](https://github.com/uNetworking/uSockets)

## Author

Built by **Parag Patil** ([@parag29-create](https://github.com/parag29-create)).
