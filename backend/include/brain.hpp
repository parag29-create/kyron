#ifndef BRAIN_HPP
#define BRAIN_HPP

#include <string>
#include <utility>
#include <vector>

// Sends your sentence to a local Ollama model and returns Kyron's reply.
class Brain {
public:
    explicit Brain(std::string model = "llama3.2:3b",
                   std::string host = "127.0.0.1",
                   int port = 11434);

    // user_text is saved in the chat history.
    // prompt (optional) is what the model actually receives, for example
    // the question plus web results.
    std::string ask(const std::string& user_text, const std::string& prompt = "");

private:
    std::string m_model;
    std::string m_host;
    int m_port;
    std::vector<std::pair<std::string, std::string>> m_history; // role, content
};

#endif