#include "brain.hpp"
#include "httplib.h"
#include "json.hpp"
#include <iostream>

using json = nlohmann::json;

namespace {
    const char* kSystemPrompt =
        "You are Kyron, a friendly voice assistant. "
        "Reply in one to three short spoken sentences. "
        "No markdown, no lists, no emojis.";
    constexpr size_t kMaxHistory = 12; // last 6 exchanges
}

Brain::Brain(std::string model, std::string host, int port)
    : m_model(std::move(model)), m_host(std::move(host)), m_port(port) {}

std::string Brain::ask(const std::string& user_text, const std::string& prompt) {
    json messages = json::array();
    messages.push_back({{"role", "system"}, {"content", kSystemPrompt}});
    for (const auto& m : m_history) {
        messages.push_back({{"role", m.first}, {"content", m.second}});
    }
    messages.push_back({{"role", "user"},
                        {"content", prompt.empty() ? user_text : prompt}});

    json body = {{"model", m_model}, {"messages", messages}, {"stream", false}};

    httplib::Client cli(m_host, m_port);
    cli.set_connection_timeout(5);
    cli.set_read_timeout(120);

    auto res = cli.Post("/api/chat", body.dump(), "application/json");
    if (!res) {
        return "I can't reach my brain. Is Ollama running?";
    }
    if (res->status != 200) {
        std::cerr << "[Brain] HTTP " << res->status << ": " << res->body << std::endl;
        return "My brain returned an error.";
    }

    try {
        json j = json::parse(res->body);
        std::string reply = j["message"]["content"].get<std::string>();

        // history keeps only the plain question, not the long web prompt
        m_history.emplace_back("user", user_text);
        m_history.emplace_back("assistant", reply);
        while (m_history.size() > kMaxHistory) {
            m_history.erase(m_history.begin(), m_history.begin() + 2);
        }
        return reply;
    } catch (const std::exception& e) {
        std::cerr << "[Brain] Could not read reply: " << e.what() << std::endl;
        return "I could not understand my brain's answer.";
    }
}