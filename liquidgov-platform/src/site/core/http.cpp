// http.cpp: URL encoding, safe next-paths and form/query parsing
#include "site/core/http.hpp"
#include "site/core/adapters_store.hpp"
#include "site/ui/favicon_cookies.hpp"

namespace liquidgov::site {

std::string url_decode(const std::string& s) {
    std::string o;
    for (size_t i=0;i<s.size();++i) {
        if (s[i]=='+') o+=' ';
        else if (s[i]=='%' && i+2<s.size()) { int v=0; std::stringstream ss; ss<<std::hex<<s.substr(i+1,2); ss>>v; o+=char(v); i+=2; }
        else o+=s[i];
    }
    return o;
}
// Percent-encodes for safe embedding in a query string. Needed specifically
// for values that didn't come through our own validation (e.g. a raw login
// username attempt, which -- unlike a stored account's username -- isn't
// guaranteed to be in valid_username's restricted charset).
std::string url_encode(const std::string& s) {
    static const char* kHex = "0123456789ABCDEF";
    std::string o;
    for (unsigned char c : s) {
        if ((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='~') o += char(c);
        else { o += '%'; o += kHex[c >> 4]; o += kHex[c & 0xf]; }
    }
    return o;
}

// Relative path only. Used as a post-login landing so /world and /feed
// don't dump a new member on a generic /login with no way back.
std::string safe_next_path(const std::string& n) {
    if (n.size() < 2 || n[0] != '/' || n[1] == '/') return {};
    if (n.find('\r') != std::string::npos || n.find('\n') != std::string::npos) return {};
    if (n.find('\\') != std::string::npos || n.find("://") != std::string::npos) return {};
    if (n.size() > 200) return {};
    if (n.rfind("/login", 0) == 0 || n.rfind("/signup", 0) == 0 || n.rfind("/logout", 0) == 0) return {};
    return n;
}
std::string login_url(const std::string& next) {
    auto n = safe_next_path(next);
    if (n.empty()) return "/login";
    return "/login?next=" + url_encode(n);
}
int count_digits(const std::string& s) {
    int n = 0;
    for (unsigned char c : s) if (c >= '0' && c <= '9') ++n;
    return n;
}

std::map<std::string,std::string> parse_form(const std::string& body) {
    std::map<std::string,std::string> m; std::stringstream ss(body); std::string part;
    while (std::getline(ss,part,'&')) { auto eq=part.find('='); if(eq==std::string::npos) continue;
        m[url_decode(part.substr(0,eq))]=url_decode(part.substr(eq+1)); }
    return m;
}
std::map<std::string,std::string> parse_qs(const std::string& path) {
    std::map<std::string,std::string> m;
    auto q = path.find('?');
    if (q==std::string::npos) return m;
    return parse_form(path.substr(q+1));
}

}  // namespace liquidgov::site
