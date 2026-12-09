#ifndef TRANSCRIBER_HPP
#define TRANSCRIBER_HPP

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <utility>
#include <vector>

struct whisper_context;

// Loads the Whisper model once and transcribes sentences on a worker thread,
// so the WebSocket thread is never blocked.
class Transcriber {
public:
    using TextCallback = std::function<void(const std::string&)>;

    explicit Transcriber(const std::string& model_path);
    ~Transcriber();

    Transcriber(const Transcriber&) = delete;
    Transcriber& operator=(const Transcriber&) = delete;

    bool ok() const { return m_ctx != nullptr; }

    // Called with the text of every finished sentence (on the worker thread)
    void set_text_callback(TextCallback cb) { m_on_text = std::move(cb); }

    // 16 kHz mono int16 audio of one sentence
    void submit(std::vector<int16_t> pcm);

private:
    void worker_loop();
    std::string transcribe(const std::vector<int16_t>& pcm);

    whisper_context* m_ctx = nullptr;
    std::thread m_thread;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::queue<std::vector<int16_t>> m_queue;
    bool m_stop = false;
    TextCallback m_on_text;
};

#endif