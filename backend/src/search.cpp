#define NOMINMAX
#include "search.hpp"
#include "json.hpp"

#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using json = nlohmann::json;

namespace {

std::string http_get(const std::wstring& host, const std::wstring& path) {
    std::string body;
    HINTERNET s = WinHttpOpen(L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) Kyron/1.0",
                              WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) return body;
    WinHttpSetTimeouts(s, 5000, 5000, 8000, 8000);
    HINTERNET c = WinHttpConnect(s, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", path.c_str(), nullptr,
                                         WINHTTP_NO_REFERER,
                                         WINHTTP_DEFAULT_ACCEPT_TYPES,
                                         WINHTTP_FLAG_SECURE)
                    : nullptr;
    if (r && WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(r, nullptr)) {
        for (;;) {
            DWORD avail = 0;
            if (!WinHttpQueryDataAvailable(r, &avail) || avail == 0) break;
            std::string chunk(avail, '\0');
            DWORD got = 0;
            if (!WinHttpReadData(r, chunk.data(), avail, &got) || got == 0) break;
            body.append(chunk.data(), got);
        }
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
    return body;
}

std::string url_encode(const std::string& s) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char ch : s) {
        if (isalnum(ch) || ch == '-' || ch == '_' || ch == '.' || ch == '~') out += (char)ch;
        else if (ch == ' ') out += '+';
        else { out += '%'; out += hex[ch >> 4]; out += hex[ch & 15]; }
    }
    return out;
}

void replace_all(std::string& s, const std::string& from, const std::string& to) {
    for (size_t p = 0; (p = s.find(from, p)) != std::string::npos; p += to.size())
        s.replace(p, from.size(), to);
}

std::string clean_html(const std::string& s) {
    std::string out;
    bool in_tag = false;
    for (char ch : s) {
        if (ch == '<') in_tag = true;
        else if (ch == '>') in_tag = false;
        else if (!in_tag) out += ch;
    }
    replace_all(out, "&amp;", "&");
    replace_all(out, "&quot;", "\"");
    replace_all(out, "&#x27;", "'");
    replace_all(out, "&#39;", "'");
    replace_all(out, "&lt;", "<");
    replace_all(out, "&gt;", ">");
    replace_all(out, "\n", " ");
    return out;
}

std::vector<std::string> ddg_snippets(const std::string& query, size_t max_results) {
    std::wstring path = L"/html/?q=";
    std::string enc = url_encode(query);
    path.append(enc.begin(), enc.end());

    std::string html = http_get(L"html.duckduckgo.com", path);
    std::vector<std::string> out;

    std::cout << "[DEBUG] search page bytes: " << html.size() << std::endl;
    if (html.size() > 0) std::cout << html.substr(0, 300) << std::endl;

    size_t pos = 0;
    while (out.size() < max_results) {
        pos = html.find("result__snippet", pos);
        if (pos == std::string::npos) break;
        size_t start = html.find('>', pos);
        if (start == std::string::npos) break;
        size_t end = html.find("</a>", start);
        if (end == std::string::npos) break;
        std::string snip = clean_html(html.substr(start + 1, end - start - 1));
        if (!snip.empty()) out.push_back(snip);
        pos = end;
    }
    return out;
}

// ---------- Live weather (Open-Meteo: free, no API key) ----------
const char* kDefaultCity = "Kolhapur";   // used when you don't say a city

std::string to_lower(std::string s) {
    for (auto& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

std::wstring widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }

// "what is the weather in Pune today" -> "Pune"
std::string extract_city(const std::string& text) {
    std::string low = to_lower(text);
    size_t w = low.find("weather");
    if (w == std::string::npos) w = low.find("temperature");
    if (w == std::string::npos) w = low.find("forecast");
    if (w == std::string::npos) return "";

    static const char* preps[] = {" in ", " at ", " of ", " for "};
    size_t best = std::string::npos, plen = 0;
    for (const char* p : preps) {
        size_t x = low.find(p, w);
        if (x != std::string::npos && (best == std::string::npos || x < best)) {
            best = x;
            plen = std::strlen(p);
        }
    }
    if (best == std::string::npos) return "";

    std::istringstream in(text.substr(best + plen));
    static const char* stop[] = {"today", "now", "right", "tomorrow", "currently",
                                 "tonight", "like", "please", "this", "outside"};
    std::string word, city;
    while (in >> word) {
        std::string clean;
        for (unsigned char c : word)
            if (std::isalpha(c) || c == '-' || c == '\'') clean += (char)c;
        if (clean.empty()) continue;
        std::string lw = to_lower(clean);
        bool is_stop = false;
        for (const char* s : stop) if (lw == s) is_stop = true;
        if (is_stop) break;
        if (!city.empty()) city += ' ';
        city += clean;
    }
    return city;
}

const char* weather_text(int c) {
    switch (c) {
        case 0: return "clear sky";
        case 1: return "mostly clear";
        case 2: return "partly cloudy";
        case 3: return "overcast";
        case 45: case 48: return "foggy";
        case 51: case 53: case 55: return "drizzle";
        case 56: case 57: return "freezing drizzle";
        case 61: return "light rain";
        case 63: return "moderate rain";
        case 65: return "heavy rain";
        case 66: case 67: return "freezing rain";
        case 71: case 73: case 75: case 77: return "snow";
        case 80: case 81: case 82: return "rain showers";
        case 85: case 86: return "snow showers";
        case 95: return "thunderstorm";
        case 96: case 99: return "thunderstorm with hail";
        default: return "unknown conditions";
    }
}

// Returns "" if the question is not about weather
std::string weather_prompt(const std::string& text) {
    std::string low = to_lower(text);
    if (low.find("weather") == std::string::npos &&
        low.find("temperature") == std::string::npos &&
        low.find("forecast") == std::string::npos)
        return "";

    std::string city = extract_city(text);
    if (city.empty()) city = kDefaultCity;
    std::cout << "[Weather] Looking up: " << city << std::endl;

    auto fail = [&](const std::string& why) {
        return "The user asked: \"" + text + "\". " + why +
               " Say so in one short sentence and do not guess.";
    };

    try {
        std::string geo = http_get(L"geocoding-api.open-meteo.com",
            L"/v1/search?count=1&language=en&format=json&name=" + widen(url_encode(city)));
        if (geo.empty()) return fail("You could not reach the weather service.");

        json g = json::parse(geo);
        if (!g.contains("results") || g.at("results").empty())
            return fail("You could not find a place called " + city + ".");

        const json& r = g.at("results").at(0);
        double lat = r.at("latitude").get<double>();
        double lon = r.at("longitude").get<double>();
        std::string place = r.value("name", city);
        std::string admin = r.value("admin1", std::string());
        std::string country = r.value("country", std::string());
        if (!admin.empty()) place += ", " + admin;
        if (!country.empty()) place += ", " + country;

        std::string path = "/v1/forecast?latitude=" + std::to_string(lat) +
            "&longitude=" + std::to_string(lon) +
            "&current=temperature_2m,relative_humidity_2m,apparent_temperature,"
            "weather_code,wind_speed_10m"
            "&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max"
            "&timezone=auto&forecast_days=1";
        std::string fc = http_get(L"api.open-meteo.com", widen(path));
        if (fc.empty()) return fail("You could not reach the weather service.");

        json f = json::parse(fc);
        auto num = [](const json& j, double def) {
            return j.is_number() ? j.get<double>() : def;
        };
        const json& cur = f.at("current");
        const json& d = f.at("daily");

        long temp  = std::lround(num(cur.at("temperature_2m"), 0));
        long feels = std::lround(num(cur.at("apparent_temperature"), 0));
        long hum   = std::lround(num(cur.at("relative_humidity_2m"), 0));
        long wind  = std::lround(num(cur.at("wind_speed_10m"), 0));
        int  code  = (int)num(cur.at("weather_code"), -1);
        long hi    = std::lround(num(d.at("temperature_2m_max").at(0), 0));
        long lo    = std::lround(num(d.at("temperature_2m_min").at(0), 0));
        double rain = num(d.at("precipitation_probability_max").at(0), -1);

        std::ostringstream p;
        p << "Answer the question using ONLY this live weather data. "
             "Reply in one or two short spoken sentences, with temperatures in degrees Celsius.\n\n"
          << "Weather in " << place << " right now: " << temp << " degrees Celsius (feels like "
          << feels << "), " << weather_text(code) << ", humidity " << hum
          << " percent, wind " << wind << " kilometres per hour. Today's high is " << hi
          << " and the low is " << lo << ".";
        if (rain >= 0) p << " Chance of rain today: " << std::lround(rain) << " percent.";
        p << "\n\nQuestion: " << text;
        return p.str();
    } catch (const std::exception& e) {
        std::cout << "[Weather] Error: " << e.what() << std::endl;
        return fail("You could not read the weather data.");
    }
}

bool needs_web(const std::string& text) {
    std::string t = text;
    std::transform(t.begin(), t.end(), t.begin(),
                   [](unsigned char c) { return (char)tolower(c); });
    static const char* keys[] = {
        "ceo", "president", "prime minister", "who is", "who won", "latest",
        "news", "today", "current", "currently", "right now", "recent",
        "price", "score", "weather", "update", "headline", "this week",
        "2025", "2026"};
    for (const char* k : keys)
        if (t.find(k) != std::string::npos) return true;
    return false;
}

}  // namespace

std::string augment_with_web(const std::string& text) {
    std::string w = weather_prompt(text);
    if (!w.empty()) return w;

    if (!needs_web(text)) return text;

    std::cout << "[Searching the web...]" << std::endl;
    auto snippets = ddg_snippets(text, 4);

    if (snippets.empty()) {
        std::cout << "[Web search returned nothing]" << std::endl;
        return "The user asked: \"" + text + "\". You could not check live information "
               "right now. Say so in one short sentence and do not guess.";
    }

    std::ostringstream p;
    p << "Answer the question using ONLY the web results below. "
         "If they do not contain the answer, say you could not find it. "
         "Reply in one or two short spoken sentences.\n\nWeb results:\n";
    for (size_t i = 0; i < snippets.size(); ++i)
        p << (i + 1) << ". " << snippets[i] << "\n";
    p << "\nQuestion: " << text;
    return p.str();
}