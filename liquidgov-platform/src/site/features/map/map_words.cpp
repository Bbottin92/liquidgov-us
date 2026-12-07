// map_words.cpp: splitting text into words and matching a person's interests
#include "site/features/map/map_rules.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/html.hpp"
#include "site/core/http.hpp"
#include "site/features/outside/outside.hpp"
#include "site/features/pains/pains.hpp"
#include "site/features/map/map_graph.hpp"

namespace liquidgov::site {

// ---- Interests on the map (map SPEC phase 1, section 3.7; Brandon 2026-11-11 "yes, build phase 1") ----------
// Your interests are the comma items of your profile's Interests line, read at view time (no record type). A box id is
// int:<key>: the item's words, lowercase, joined by '-' ("Public Transit" -> public-transit); its label is the item as
// typed. Matching is by whole words, so "parks" never matches "Sparkshop" or "Parking"; a simple plural counts as the
// same word ("park" = "parks", "bus" = "buses"; side agent 2026-11-11), nothing looser.
std::vector<std::string> map_words(const std::string& text) {
    std::vector<std::string> out;
    std::string cur;
    auto flush = [&]() { if (!cur.empty()) out.push_back(cur); cur.clear(); };
    const auto* s = reinterpret_cast<const unsigned char*>(text.data());
    for (std::size_t i = 0, n = text.size(); i < n; ++i) {
        const unsigned char c = s[i];
        // curly quotes and apostrophes (U+2018/2019/201C/201D, what an iPhone types: "Kids’") separate words like ' does
        if (c == 0xE2 && i + 2 < n && s[i + 1] == 0x80 && (s[i + 2] == 0x98 || s[i + 2] == 0x99 || s[i + 2] == 0x9C || s[i + 2] == 0x9D)) {
            flush(); i += 2; continue;
        }
        // accented capitals (Latin-1, U+00C0-00DE except the multiplication sign) lowercase like ASCII: CAFÉ = café
        if (c == 0xC3 && i + 1 < n && s[i + 1] >= 0x80 && s[i + 1] <= 0x9E && s[i + 1] != 0x97) {
            cur.push_back(static_cast<char>(0xC3)); cur.push_back(static_cast<char>(s[i + 1] + 0x20)); ++i; continue;
        }
        if (std::isalnum(c) || c >= 0x80) cur.push_back(static_cast<char>(std::tolower(c))); // bytes >= 0x80: UTF-8 letters
        else flush();
    }
    flush();
    return out;
}
// A word and the singulars it could be: parks -> {parks, park}, buses -> {buses, buse, bus}, houses -> {houses, house,
// hous}, boxes -> {boxes, boxe, box}, cities -> {cities, city}. Two words match when they share a form, so park = parks,
// bus = buses, house = houses; "parking" and "sparks" never meet "park". "-es" is dropped only after s, x, z, ch, sh
// (where English adds it), so James never becomes "jam" (Grok Bot's check 2026-11-11); a few words that only look
// plural keep their s ("news" is not "new"). Words of 3 letters or fewer are left alone ("bus", "gas").
std::vector<std::string> map_word_forms(const std::string& w) {
    static const std::set<std::string> kNotPlural{"news", "series", "species"};
    std::vector<std::string> f{w};
    const auto n = w.size();
    if (kNotPlural.count(w)) return f;
    auto ends = [&](const char* s) { const std::string e(s); return n >= e.size() && w.compare(n - e.size(), e.size(), e) == 0; };
    if (n > 3 && ends("s") && !ends("ss")) f.push_back(w.substr(0, n - 1));
    if (n > 4 && (ends("ses") || ends("xes") || ends("zes") || ends("ches") || ends("shes"))) f.push_back(w.substr(0, n - 2));
    if (n > 4 && ends("ies")) f.push_back(w.substr(0, n - 3) + "y");
    return f;
}
std::set<std::string> map_folded_words(const std::string& text) {
    std::set<std::string> out;
    for (const auto& w : map_words(text)) for (auto& f : map_word_forms(w)) out.insert(std::move(f));
    return out;
}
// Every word of the interest appears as a whole word in the text (any shared form).
bool map_interest_matches(const std::string& interest, const std::set<std::string>& text_words) {
    const auto words = map_words(interest);
    if (words.empty()) return false;
    for (const auto& w : words) {
        bool hit = false;
        for (const auto& f : map_word_forms(w)) if (text_words.count(f)) { hit = true; break; }
        if (!hit) return false;
    }
    return true;
}
std::vector<MapInterest> map_interests_of(const std::string& user) {
    std::vector<MapInterest> out;
    std::set<std::string> seen;
    auto add = [&](std::string item) {
        while (!item.empty() && std::isspace(static_cast<unsigned char>(item.front()))) item.erase(item.begin());
        while (!item.empty() && std::isspace(static_cast<unsigned char>(item.back()))) item.pop_back();
        std::string key;
        for (const auto& w : map_words(item)) key += (key.empty() ? "" : "-") + w;
        if (key.empty() || key.size() > 60 || out.size() >= 12 || !seen.insert(key).second) return;
        std::string label;  // runs of spaces inside an item become one ("Public   Transit" -> "Public Transit")
        for (char c : item) if (!(c == ' ' && !label.empty() && label.back() == ' ')) label.push_back(c);
        out.push_back({key, label});
    };
    std::string cur;
    for (char c : g_store.profile_of(user).interests) {
        if (c == ',' || c == ';') { add(cur); cur.clear(); } else cur.push_back(c);
    }
    add(cur);
    return out;
}

}  // namespace liquidgov::site
