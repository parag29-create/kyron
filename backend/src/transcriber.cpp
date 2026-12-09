#include "transcriber.hpp"
#include "whisper.h"
#include <cctype>
#include <iostream>
#include <utility>

namespace {
// Removes (sound effects), [tags] and *actions*; returns "" if no real words remain
std::string clean_transcript(const std::string& s) {
    std::string out;
    int depth = 0;
    for (char c : s) {
        if (c == '(' || c == '[') { depth++; continue; }
        if ((c == ')' || c == ']') && depth > 0) { depth--; continue; }
        if (depth == 0 && c != '*') out += c;
    }
    size_t b = out.find_first_not_of(" \t\r\n");
    size_t e = out.find_last_not_of(" \t\r\n");
    if (b == std::string::npos) return "";
    out = out.substr(b, e - b + 1);

    bool has_letter = false;
    for (unsigned char c : out) if (std::isalnum(c)) { has_letter = true; break; }
    if (!has_letter) return "";

    std::string low = out;
    for (auto& ch : low) ch = (char)std::tolower((unsigned char)ch);
    if (low == "you" || low == "you." ||
        low.find("thanks for watching") != std::string::npos)
        return "";
    return out;
}
}  // namespace

Transcriber::Transcriber(const std::string& model_path) {
    whisper_context_params cp = whisper_context_default_params();
    cp.use_gpu = false; // CPU build for now
    m_ctx = whisper_init_from_file_with_params(model_path.c_str(), cp);
    if (!m_ctx) {
        std::cerr << "[Whisper] Could not load model: " << model_path << std::endl;
        return;
    }
    std::cout << "[Whisper] Model loaded: " << model_path << std::endl;
    m_thread = std::thread(&Transcriber::worker_loop, this);
}

Transcriber::~Transcriber() {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_stop = true;
    }
    m_cv.notify_all();
    if (m_thread.joinable()) m_thread.join();
    if (m_ctx) whisper_free(m_ctx);
}

void Transcriber::submit(std::vector<int16_t> pcm) {
    if (!m_ctx) return;
    {
        std::cout << "[DEBUG] submit() received " << pcm.size() / 16 << " ms" << std::endl;
        std::lock_guard<std::mutex> lock(m_mutex);
        m_queue.push(std::move(pcm));
    }
    m_cv.notify_one();
}

void Transcriber::worker_loop() {
    std::cout << "[DEBUG] Whisper worker thread running" << std::endl;
    while (true) {
        std::vector<int16_t> pcm;
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_cv.wait(lock, [this] { return m_stop || !m_queue.empty(); });
            if (m_stop && m_queue.empty()) return;
            pcm = std::move(m_queue.front());
            m_queue.pop();
        }

        std::cout << "[Whisper] Transcribing " << pcm.size() / 16 << " ms of audio..." << std::endl;
        std::string text = transcribe(pcm);
        std::cout << "[Whisper raw] \"" << text << "\"" << std::endl;

        text = clean_transcript(text);
        if (text.empty()) {
            std::cout << "[Whisper] Nothing to answer (empty or sound tags only)" << std::endl;
            continue;
        }

        std::cout << "[You said] " << text << std::endl;
        if (m_on_text) m_on_text(text);
    }
}

std::string Transcriber::transcribe(const std::vector<int16_t>& pcm) {
    std::vector<float> audio(pcm.size());
    for (size_t i = 0; i < pcm.size(); ++i) audio[i] = pcm[i] / 32768.0f;

    whisper_full_params wp = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
    wp.language = "en";
    wp.n_threads = 4;
    wp.print_progress = false;
    wp.print_realtime = false;
    wp.print_special = false;
    wp.print_timestamps = false;
    wp.no_timestamps = true;
    wp.no_context = true;
    wp.initial_prompt = "Kyron is a voice assistant. Open Chrome, YouTube, Notepad, VS Code."; 
    
    if (whisper_full(m_ctx, wp, audio.data(), (int)audio.size()) != 0) {
        std::cout << "[Whisper] Transcription failed" << std::endl;
        return "";
    }

    std::string result;
    const int n = whisper_full_n_segments(m_ctx);
    for (int i = 0; i < n; ++i) {
        result += whisper_full_get_segment_text(m_ctx, i);
    }
    return result;
}