// http_responses.cpp: links back to a post or proposal, time text, the signed-in account, and HTTP response builders
#include "site/core/http.hpp"
#include "site/core/adapters_store.hpp"
#include "site/ui/favicon_cookies.hpp"

namespace liquidgov::site {

// Date only, not a UTC timestamp -- the server can't know a visitor's
// timezone, so "2026-09-13 05:18 UTC" was just engineer-speak with no way
// to be locally correct. A bare date reads honestly everywhere it's used
// (posts, "member since", session activity, jukebox history) without
// needing a client-side reformat script for something this minor.
// Back to the page a post action came from, at that post (CODE-SCAN-UX A1, Brief 4 item 9: a 303 without a fragment
// lands at the top on iPhone Safari). Any #fragment the page had is replaced; no usable Referer is /feed.
// with_anchor: the same rule for every action that should come back at its item (posts, proposals).
std::string with_anchor(std::string url, const std::string& anchor) {
    auto hash = url.find('#');
    if (hash != std::string::npos) url.erase(hash);
    return url + "#" + anchor;
}
std::string back_to_post(const std::string& referer, std::uint64_t pid) {
    std::string back = referer;
    if (back.empty() || back.rfind("http", 0) != 0) back = "/feed";
    return with_anchor(back, "post-" + std::to_string(pid));
}
// Back to the page a proposal action came from (its next=, else /officials for a race, else /proposals), at that
// proposal (CODE-SCAN-UX A1, Brief 6 item 3: votes and reactions sit mid-page on a long list).
// err: a flash_error code added to the query (Brief 7 item 5: a refused answer says so where you are).
std::string back_to_proposal(const std::string& next, const Proposal& p, const std::string& err) {
    std::string back = safe_next_path(next);
    if (back.empty()) back = p.is_office ? "/officials" : "/proposals";
    if (!err.empty()) {
        auto hash = back.find('#');
        if (hash != std::string::npos) back.erase(hash);
        back += (back.find('?') == std::string::npos ? "?err=" : "&err=") + err;
    }
    return with_anchor(back, "proposal-" + std::to_string(p.id));
}

std::string fmt_time(std::int64_t t) {
    if (t <= 0) return "";
    std::time_t tt = static_cast<std::time_t>(t);
    std::tm tm{};
    gmtime_r(&tt, &tm);
    char buf[40];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", &tm);
    return buf;
}

std::optional<PlatformAccount> account_from_req(const std::string& headers) {
    auto sid = cookie_of(headers);
    auto sess=g_store.get_session(sid);
    if(!sess) return std::nullopt;
    g_store.touch_session(sid);
    return g_store.find_by_id(sess->account);
}
// Every response may be framed only by liquidgov.us itself (the map's right-hand
// field), so nobody can disguise our buttons (clickjacking). Sent on EVERY page,
// not only framed loads (Brandon 2026-11-13, security gate run 43503116478):
// browsers that send no Sec-Fetch-Dest were unguarded. object-src 'none' and
// base-uri 'self' block plugin objects and a planted <base> tag. A full
// script-src policy waits until the last inline scripts move to assets/.
std::string frame_guard() {
    return "Content-Security-Policy: frame-ancestors 'self'; object-src 'none'; base-uri 'self'\r\n"
           "X-Frame-Options: SAMEORIGIN\r\n";
}
std::string http_ok(const std::string& body, const std::string& extra) {
    std::ostringstream o;
    o<<"HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\nContent-Length: "<<body.size()<<"\r\n"<<frame_guard()<<extra<<"\r\n"<<body;
    return o.str();
}
std::string http_raw(const char* status, const char* ctype, const std::string& body, const std::string& extra) {
    std::ostringstream o;
    o<<"HTTP/1.1 "<<status<<"\r\nContent-Type: "<<ctype<<"\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\nContent-Length: "<<body.size()<<"\r\n"<<frame_guard()<<extra<<"\r\n"<<body;
    return o.str();
}
std::string http_code(const char* status, const std::string& body) {
    return http_raw(status, "text/html; charset=utf-8", body);
}
std::string http_redir(const std::string& loc, const std::string& extra) {
    std::ostringstream o;
    o<<"HTTP/1.1 303 See Other\r\nLocation: "<<loc<<"\r\nContent-Length: 0\r\nConnection: close\r\n"<<frame_guard()<<extra<<"\r\n";
    return o.str();
}

}  // namespace liquidgov::site
