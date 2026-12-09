#define NOMINMAX
#include "apps.hpp"
#include "json.hpp"

#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <utility>
#include <vector>

using json = nlohmann::json;

namespace {

// "Google Chrome!" -> "googlechrome"
std::string squash(const std::string& s) {
    std::string o;
    for (unsigned char c : s)
        if (std::isalnum(c)) o += (char)std::tolower(c);
    return o;
}

size_t edit_distance(const std::string& a, const std::string& b) {
    std::vector<size_t> prev(b.size() + 1), cur(b.size() + 1);
    for (size_t j = 0; j <= b.size(); ++j) prev[j] = j;
    for (size_t i = 1; i <= a.size(); ++i) {
        cur[0] = i;
        for (size_t j = 1; j <= b.size(); ++j) {
            size_t cost = (a[i - 1] == b[j - 1]) ? 0 : 1;
            cur[j] = std::min({prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + cost});
        }
        std::swap(prev, cur);
    }
    return prev[b.size()];
}

bool launch(const std::string& target) {
    HINSTANCE r = ShellExecuteA(nullptr, "open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return (INT_PTR)r > 32;
}

}  // namespace

bool AppLauncher::load(const std::string& path) {
    std::ifstream f(path);
    if (!f.good()) return false;
    try {
        json j = json::parse(f, nullptr, true, true);
        for (auto it = j.begin(); it != j.end(); ++it) {
            AppEntry e;
            e.name = it.key();
            const json& v = it.value();
            if (v.is_string()) {
                e.target = v.get<std::string>();
            } else {
                e.target = v.value("target", std::string());
                if (v.contains("aliases"))
                    for (const auto& a : v.at("aliases")) e.aliases.push_back(a.get<std::string>());
            }
            if (!e.target.empty()) m_apps.push_back(std::move(e));
        }
    } catch (const std::exception& ex) {
        std::cerr << "[Apps] Could not read " << path << ": " << ex.what() << std::endl;
        return false;
    }
    return true;
}

std::string AppLauncher::handle(const std::string& text) {
    // split into lowercase words (letters and digits only)
    std::vector<std::string> w;
    {
        std::istringstream in(text);
        std::string tok;
        while (in >> tok) {
            std::string c;
            for (unsigned char ch : tok)
                if (std::isalnum(ch)) c += (char)std::tolower(ch);
            if (!c.empty()) w.push_back(c);
        }
    }

    static const std::set<std::string> fillers =
        {"please", "can", "could", "would", "you", "kindly", "just", "hey"};
    size_t i = 0;
    while (i < w.size() && fillers.count(w[i])) ++i;
    if (i + 1 >= w.size()) return "";

    const std::string& verb = w[i];
    if (verb != "open" && verb != "launch" && verb != "start") return "";

    static const std::set<std::string> skip =
        {"the", "app", "application", "website", "site", "please", "for", "me",
         "up", "my", "a", "an", "program", "page", "on", "to"};
    std::string want, spoken;
    for (size_t k = i + 1; k < w.size(); ++k) {
        if (skip.count(w[k])) continue;
        want += w[k];
        if (!spoken.empty()) spoken += ' ';
        spoken += w[k];
    }
    if (want.empty()) return "";

    // find the closest name or alias (tolerates small speech-recognition errors)
    const AppEntry* best = nullptr;
    size_t best_d = 99;
    for (const auto& app : m_apps) {
        std::vector<std::string> names = app.aliases;
        names.push_back(app.name);
        for (const auto& n : names) {
            std::string s = squash(n);
            if (s.empty()) continue;
            size_t limit = s.size() <= 4 ? 0 : (s.size() <= 7 ? 1 : 2);
            size_t d = edit_distance(want, s);
            if (d <= limit && d < best_d) { best_d = d; best = &app; }
        }
    }

    if (!best) {
        std::cout << "[Apps] No match for: " << spoken << std::endl;
        if (verb == "start") return "";   // "start the day..." goes to the brain instead
        return "I don't have " + spoken + " in my app list.";
    }

    std::cout << "[Apps] Opening " << best->name << " -> " << best->target << std::endl;
    if (launch(best->target)) return "Opening " + best->name + ".";
    return "I could not open " + best->name + ". Please check its path in the app list.";
}