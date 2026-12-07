// http_text.cpp: small text helpers, hashing, operator check and the delete-confirm check
#include "site/core/http.hpp"
#include "site/core/adapters_store.hpp"
#include "site/ui/favicon_cookies.hpp"

namespace liquidgov::site {

std::string trim_ws(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && (s[a]==' '||s[a]=='\t'||s[a]=='\r'||s[a]=='\n')) ++a;
    while (b > a && (s[b-1]==' '||s[b-1]=='\t'||s[b-1]=='\r'||s[b-1]=='\n')) --b;
    return s.substr(a, b-a);
}

// ASCII-only is fine here -- every email this ever runs on already passed
// looks_like_email (an ASCII shape check), and lowercasing is only ever
// used for the ml-tag dedup key, not for anything that has to be
// Unicode-correct.
std::string lowercase_ascii(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

// sha256_hex (liquidgov_blob) takes bytes, not a std::string -- this is
// the one place that conversion happens, for hashing a password-reset
// token before it's stored (see POST /forgot / POST /reset).
std::string sha256_hex_of(const std::string& s) {
    return sha256_hex(std::vector<std::uint8_t>(s.begin(), s.end()));
}

// Genesis operator tools (/admin, see its own comment) gate on this, not a
// second login -- same session as everyone else, just a username on a
// list. LIQUIDGOV_OPERATORS is comma-separated exact usernames (no
// wildcards, no roles); unset means the one-person default this site has
// actually always had. Checked fresh on every request, not cached, so
// changing the env var and restarting is the entire revocation story.
bool is_operator(const std::string& username) {
    if (username.empty()) return false;
    const char* env = std::getenv("LIQUIDGOV_OPERATORS");
    std::string list = (env && env[0]) ? env : "Bbottin";
    std::size_t i = 0;
    while (i <= list.size()) {
        auto comma = list.find(',', i);
        std::string name = trim_ws(list.substr(i, comma == std::string::npos ? std::string::npos : comma - i));
        if (!name.empty() && name == username) return true;
        if (comma == std::string::npos) break;
        i = comma + 1;
    }
    return false;
}

// The operator panel's delete confirmations (accounts, communities) ask
// for the word "delete" typed back, not the username/slug -- short enough
// to not be annoying, still enough friction that a stray click can't fire
// it. Case-insensitive so "Delete" doesn't quietly fail.
bool confirm_says_delete(const std::string& s) {
    if (s.size() != 6) return false;
    for (std::size_t i = 0; i < 6; ++i) {
        char c = s[i];
        char lc = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
        if (lc != "delete"[i]) return false;
    }
    return true;
}

}  // namespace liquidgov::site
