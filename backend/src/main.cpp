#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <set>
#include <string>
#include <string_view>
#include <vector>
#include "apps.hpp"
#include "App.h"
#include "audio_processor.hpp"
#include "brain.hpp"
#include "json.hpp"
#include "search.hpp"
#include "transcriber.hpp"

using json = nlohmann::json;

// One Whisper model shared by all connections
static Transcriber* g_transcriber = nullptr;

struct PerSocketData {
    AudioProcessor processor;
};

using WS = uWS::WebSocket<false, true, PerSocketData>;
static std::set<WS*> g_clients;      // only touched on the server thread
static uWS::Loop* g_loop = nullptr;

// Send text to every connected browser. Safe to call from any thread.
static void broadcast(const std::string& type, const std::string& text) {
    if (!g_loop) return;
    std::string payload = json{{"type", type}, {"text", text}}
        .dump(-1, ' ', false, json::error_handler_t::replace);
    g_loop->defer([payload]() {
        for (WS* ws : g_clients) ws->send(payload, uWS::OpCode::TEXT);
    });
}

static bool contains_wake_word(std::string t) {
    std::transform(t.begin(), t.end(), t.begin(),
                   [](unsigned char c) { return (char)std::tolower(c); });
    static const char* names[] = {"kyron", "kairon", "cairon", "kiron", "cyron"};
    for (const char* n : names)
        if (t.find(n) != std::string::npos) return true;
    return false;
}

static std::string strip_wake_word(const std::string& text) {
    std::string out = text;
    auto lower = [](std::string s) {
        for (auto& c : s) c = (char)std::tolower((unsigned char)c);
        return s;
    };

    static const char* names[] = {"kyron", "kairon", "cairon", "kiron", "cyron"};
    for (const char* n : names) {
        size_t len = std::strlen(n);
        size_t pos;
        while ((pos = lower(out).find(n)) != std::string::npos) out.erase(pos, len);
    }

    auto trim_front = [](std::string& s) {
        size_t i = 0;
        while (i < s.size() && !std::isalnum((unsigned char)s[i])) i++;
        s.erase(0, i);
    };
    trim_front(out);

    static const char* greetings[] = {"hello", "hey", "okay", "ok", "hi"};
    for (const char* g : greetings) {
        size_t len = std::strlen(g);
        std::string low = lower(out);
        if (low.compare(0, len, g) == 0 &&
            (low.size() == len || !std::isalpha((unsigned char)low[len]))) {
            out.erase(0, len);
            trim_front(out);
            break;
        }
    }

    while (!out.empty() && (out.back() == ' ' || out.back() == ',')) out.pop_back();
    return out;
}

int main(int argc, char** argv) {
    std::cout << "[Kyron Backend] Starting Voice Assistant Core Engine..." << std::endl;

    std::string model_path = "models/ggml-base.en.bin";
    if (argc > 1) model_path = argv[1];

    {
        std::ifstream check(model_path, std::ios::binary);
        if (!check.good()) {
            std::cerr << "[Fatal Error] Model file not found: " << model_path << "\n"
                      << "Run the backend from C:\\kyron, or pass the model path as an argument."
                      << std::endl;
            return 1;
        }
    }

    // Created before the transcriber, so they are destroyed after it
    Brain brain;
    using Clock = std::chrono::steady_clock;
    auto last_active = Clock::now() - std::chrono::hours(1);
    
    AppLauncher apps;
    if (apps.load("config/apps.json"))
        std::cout << "[Apps] Loaded " << apps.size() << " apps/websites" << std::endl;
    else
        std::cout << "[Apps] config/apps.json not found or invalid" << std::endl;

    Transcriber transcriber(model_path);
    if (!transcriber.ok()) {
        std::cerr << "[Fatal Error] Whisper model could not be loaded." << std::endl;
        return 1;
    }
    g_transcriber = &transcriber;
    g_loop = uWS::Loop::get();

    transcriber.set_text_callback([&brain, &last_active, &apps](const std::string& raw) {
        bool awake = (Clock::now() - last_active) < std::chrono::seconds(30);
        if (!awake && !contains_wake_word(raw)) {
            std::cout << "[Ignored] Say \"Kyron\" first." << std::endl;
            return;
        }

        std::string text = strip_wake_word(raw);
        last_active = Clock::now();

        if (text.size() < 2) {
            std::string hello = "Yes, I'm listening.";
            std::cout << "[Kyron] " << hello << std::endl;
            broadcast("reply", hello);
            return;
        }
        
        std::string app_reply = apps.handle(text);
        if (!app_reply.empty()) {
            std::cout << "[Kyron] " << app_reply << std::endl;
            broadcast("reply", app_reply);
            last_active = Clock::now();
            return;
        }

        std::cout << "[Question] " << text << std::endl;
        broadcast("you", text);

        std::string prompt = augment_with_web(text);
        std::cout << "[Kyron is thinking...]" << std::endl;
        std::string reply = brain.ask(text, prompt);
        std::cout << "[Kyron] " << reply << std::endl;

        broadcast("reply", reply);
        last_active = Clock::now();
    });

    uWS::App()
        .ws<PerSocketData>("/*", {
            .open = [](auto* ws) {
                PerSocketData* session = ws->getUserData();
                g_clients.insert(ws);

                session->processor.set_utterance_callback(
                    [](std::vector<int16_t> pcm) {
                        if (g_transcriber) g_transcriber->submit(std::move(pcm));
                    });

                std::cout << "[Client Connected] Audio session initialized." << std::endl;
            },
            .message = [](auto* ws, std::string_view message, uWS::OpCode opCode) {
                if (opCode == uWS::OpCode::BINARY) {
                    PerSocketData* session = ws->getUserData();

                    size_t sample_count = message.size() / sizeof(int16_t);
                    if (sample_count == 0) return;

                    std::vector<int16_t> pcm(sample_count);
                    std::memcpy(pcm.data(), message.data(), sample_count * sizeof(int16_t));

                    session->processor.process_pcm_frame(pcm.data(), sample_count);
                }
            },
            .close = [](auto* ws, int code, std::string_view message) {
                g_clients.erase(ws);
                std::cout << "\n[Client Disconnected] Session ended." << std::endl;
            }
        })
        .listen(9001, [](auto* listen_socket) {
            if (listen_socket) {
                std::cout << "[Server Ready] Listening for WebSockets on ws://127.0.0.1:9001" << std::endl;
            } else {
                std::cerr << "[Fatal Error] Failed to open port 9001" << std::endl;
            }
        })
        .run();

    g_transcriber = nullptr;
    g_loop = nullptr;
    return 0;
}