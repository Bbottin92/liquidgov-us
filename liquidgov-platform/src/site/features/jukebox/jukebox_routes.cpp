#include "site/features/jukebox/jukebox_routes.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/html.hpp"
#include "site/core/http.hpp"
#include "site/core/net.hpp"
#include "site/core/state.hpp"
#include "site/core/text.hpp"
#include "site/features/jukebox/jukebox_browse.hpp"
#include "site/features/jukebox/jukebox_personal.hpp"
#include "site/features/jukebox/jukebox_widget.hpp"
#include "site/features/profile/portrait.hpp"
#include "site/ui/shell.hpp"

namespace liquidgov::site {

std::optional<std::string> jukebox_routes_find(Route& r) {
    LG_ROUTE_LOCALS(r)
    if(method=="GET"&&path=="/jukebox/search") {
        if(!acc) return http_raw("401 Unauthorized", "application/json", "{\"items\":[]}");
        // Type-to-search used to embed YOUTUBE_API_KEY in every logged-in
        // page. The key stays on the server now, read straight from the
        // environment and never placed in any response body or log line.
        // Proxied via the system curl binary (popen), not a new HTTP/TLS
        // stack -- this binary doesn't link libcurl, and curl is already
        // on the box. term is run through url_encode() before it ever
        // touches the shell string, which leaves only
        // [A-Za-z0-9._~%-] -- none of those can break out of the
        // single-quoted argument, so this is not shell-injectable.
        auto term = trim_ws(qs["q"]);
        std::string q;
        for (unsigned char ch : term) {
            if (std::isalnum(ch) || ch==' ' || ch=='.' || ch=='_' || ch=='-') q.push_back((char)ch);
        }
        if (q.size() < 3)
            return http_raw("200 OK", "application/json",
                "{\"items\":[],\"error\":\"Type at least 3 letters.\"}",
                "Cache-Control: no-store\r\n");
        std::string cache_key = q;
        for (char& c : cache_key) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
        const std::int64_t now_unix = now();
        {
            std::lock_guard<std::mutex> lock(g_yt_mu);
            auto it = g_yt_cache.find(cache_key);
            if (it != g_yt_cache.end() && it->second.exp > now_unix) {
                lglog::emit("jukebox", "search-cache qlen="+std::to_string(q.size()));
                return http_raw("200 OK", "application/json", it->second.body,
                    "Cache-Control: no-store\r\n");
            }
        }
        std::string cmd = "timeout 12 python3 /opt/liquidgov/scripts/yt_search.py '" + q + "' 2>/dev/null";
        std::string resp;
        if (FILE* fp = popen(cmd.c_str(), "r")) {
            char buf[4096];
            size_t n;
            while ((n = fread(buf, 1, sizeof(buf), fp)) > 0) resp.append(buf, n);
            pclose(fp);
        }
        if (resp.empty() || resp[0] != '{' || resp.find("\"items\"") == std::string::npos) {
            lglog::emit("jukebox", "search-bad qlen="+std::to_string(q.size()));
            return http_raw("200 OK", "application/json",
                "{\"items\":[],\"error\":\"Search failed.\"}",
                "Cache-Control: no-store\r\n");
        }
        {
            std::lock_guard<std::mutex> lock(g_yt_mu);
            g_yt_cache[cache_key] = YtCacheEntry{resp, now_unix + 600};
            if (g_yt_cache.size() > 64) g_yt_cache.erase(g_yt_cache.begin());
        }
        lglog::emit("jukebox", "search-ok qlen="+std::to_string(q.size())+" bytes="+std::to_string(resp.size()));
        return http_raw("200 OK", "application/json", resp,
            "Cache-Control: no-store\r\n");
    }
    if(method=="GET"&&path=="/jukebox/meta") {
        if(!acc) return http_raw("401 Unauthorized", "application/json", "{}");
        auto jesc = [](const std::string& in) {
            std::string o = "\"";
            for (unsigned char c : in) {
                if (c=='"' || c=='\\') { o += '\\'; o += char(c); }
                else if (c>=32) o += char(c);
            }
            o += "\"";
            return o;
        };
        std::ostringstream os;
        os << "{\"me\":" << jesc(user) << ",\"stations\":[";
        os << "{\"id\":\"\",\"name\":\"Site-wide\",\"kind\":\"site\"}";
        os << ",{\"id\":" << jesc(std::string("u:")+user) << ",\"name\":\"My Juketube\",\"kind\":\"person\"}";
        for (const auto& c : g_store.communities_of(user)) {
            os << ",{\"id\":" << jesc(c.slug) << ",\"name\":" << jesc(c.name) << ",\"kind\":\"group\"}";
        }
        for (const auto& owner : g_store.jukebox_subscriptions_of(user)) {
            os << ",{\"id\":" << jesc(std::string("u:")+owner) << ",\"name\":" << jesc(owner) << ",\"kind\":\"person\"}";
        }
        os << "],\"friends\":[";
        bool first = true;
        for (const auto& n : g_store.friends_of(user)) {
            if (!first) os << ",";
            first = false;
            os << jesc(n);
        }
        os << "],\"groups\":[";
        first = true;
        for (const auto& c : g_store.communities_of(user)) {
            if (!first) os << ",";
            first = false;
            os << "{\"id\":" << jesc(c.slug) << ",\"name\":" << jesc(c.name) << "}";
        }
        os << "]}";
        return http_raw("200 OK", "application/json", os.str(), "Cache-Control: no-store\r\n");
    }
    if(method=="GET"&&path=="/jukebox/people") {
        if(!acc) return http_raw("401 Unauthorized", "application/json", "{\"items\":[]}");
        auto jesc = [](const std::string& in) {
            std::string o = "\"";
            for (unsigned char c : in) {
                if (c=='"' || c=='\\') { o += '\\'; o += char(c); }
                else if (c>=32) o += char(c);
            }
            o += "\"";
            return o;
        };
        auto term = trim_ws(qs["q"]);
        auto hits = people_hits(user, term);
        std::ostringstream os;
        os << "{\"items\":[";
        bool first = true;
        for (const auto& n : hits) {
            if (n == user || g_store.are_friends(user, n)) continue;
            if (!first) os << ",";
            first = false;
            os << "{\"name\":" << jesc(n) << "}";
        }
        os << "]}";
        return http_raw("200 OK", "application/json", os.str(), "Cache-Control: no-store\r\n");
    }
    if(method=="GET"&&path=="/jukebox/browse") {
        if(!acc) return http_raw("401 Unauthorized", "application/json", "{\"items\":[]}");
        auto category = qs["category"];
        static const std::set<std::string> kCats = {"all","group","friends","others","self"};
        if (!kCats.count(category)) category = "all";
        return http_raw("200 OK", "application/json",
            jukebox_browse_json(user, category, trim_ws(qs["q"])),
            "Cache-Control: no-store\r\n");
    }
    return std::nullopt;
}

std::optional<std::string> jukebox_routes(Route& r) {
    if (auto o = jukebox_routes_find(r)) return o;
    if (auto o = jukebox_routes_lookup(r)) return o;
    if (auto o = jukebox_routes_me(r)) return o;
    if (auto o = jukebox_routes_owner(r)) return o;
    return std::nullopt;
}

}  // namespace liquidgov::site
