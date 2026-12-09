#ifndef APPS_HPP
#define APPS_HPP

#include <string>
#include <vector>

struct AppEntry {
    std::string name;                  // spoken name, e.g. "chrome"
    std::string target;                // exe name, full path, or URL
    std::vector<std::string> aliases;  // other names people may say
};

// Opens only apps and websites listed in apps.json (allowlist).
class AppLauncher {
public:
    bool load(const std::string& path);
    size_t size() const { return m_apps.size(); }

    // If the sentence is an "open / launch / start <something>" command,
    // does it and returns a short spoken reply. Otherwise returns "".
    std::string handle(const std::string& text);

private:
    std::vector<AppEntry> m_apps;
};

#endif