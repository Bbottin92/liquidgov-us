// jukebox_lookup_routes.cpp: history, channel, oembed, listen and a person's jukebox page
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

std::optional<std::string> jukebox_routes_lookup(Route& r) {
    LG_ROUTE_LOCALS(r)
    if(method=="GET"&&path=="/jukebox/history") {
        if(!acc) return http_raw("401 Unauthorized", "application/json", "{\"items\":[]}");
        // ?station=<id> (bug fix: the History section never showed a shared station's own
        // history -- the standalone jukebox page always sent `station=`, but this route only
        // ever understood `for=`, so it silently fell back to the viewer's OWN personal
        // plays instead. "" is the site-wide station, a real and distinct value from "no
        // station param at all" -- qs.count, not qs[].empty(), is what tells them apart.
        if (qs.count("station")) {
            // The saved history first (Brandon 2026-11-21 "theres no history appearing": the in-memory list was all
            // there was, and every restart, so every deploy, emptied it). The memory list only covers a store that
            // has nothing saved yet. tests/e2e/juketube_history.sh
            std::vector<CommunityTrack> hist;
            for (const auto& h : g_store.jukebox_history_of(kStationHistoryPrefix + qs.at("station")))
                hist.push_back(CommunityTrack{h.video_id, h.queued_by});
            if (hist.empty()) {
                std::lock_guard<std::mutex> lock(g_community_mu);
                const auto& mem = g_community_history_by_station[qs.at("station")];
                hist.assign(mem.begin(), mem.end());
            }
            std::string out = "{\"items\":[";
            for (auto it = hist.rbegin(); it != hist.rend(); ++it) {
                if (it != hist.rbegin()) out += ",";
                out += "{\"video_id\":\"" + json_escape(it->video_id) + "\",\"queued_by\":\"" +
                       json_escape(it->queued_by) + "\"}";
            }
            out += "]}";
            return http_raw("200 OK", "application/json", out, "Cache-Control: no-store\r\n");
        }
        // ?for=<personal-owner> scopes to whatever personal channel is
        // actively tuned in on the caller's widget; empty (nothing tuned yet)
        // falls back to the viewer's own plays, same as an owner with no
        // plays of their own yet falls back to nothing rather than erroring.
        auto for_owner = trim_ws(qs["for"]);
        auto hist = (!for_owner.empty() && valid_username(for_owner)) ? g_store.jukebox_history_of(for_owner)
                                                                        : std::vector<JukeboxHistoryEntry>{};
        if (hist.empty()) hist = g_store.jukebox_history_of(user);
        std::reverse(hist.begin(), hist.end());
        if (hist.size() > 15) hist.resize(15);
        std::string out = "{\"items\":[";
        for (std::size_t i = 0; i < hist.size(); ++i) {
            if (i) out += ",";
            out += "{\"video_id\":\"" + json_escape(hist[i].video_id) + "\",\"queued_by\":\"" +
                   json_escape(hist[i].queued_by) + "\"}";
        }
        out += "]}";
        return http_raw("200 OK", "application/json", out, "Cache-Control: no-store\r\n");
    }
    // Title/creator for one video in the coverflow carousel (see
    // jukebox_widget's owner-view build). oEmbed needs no API key at all
    // (unlike the Data API v3 search this file already proxies) -- id is
    // never anything but an already-queued, already-validated 11-char
    // YouTube id, checked again here since it's about to go straight into
    // a shell command via popen.
    if(method=="GET"&&path=="/jukebox/channel") {
        if(!acc) return http_raw("401 Unauthorized", "application/json", "{\"items\":[]}");
        auto cid = trim_ws(qs["id"]);
        if (cid.size() < 10)
            return http_raw("200 OK", "application/json",
                "{\"items\":[],\"error\":\"bad channel\"}", "Cache-Control: no-store\r\n");
        for (char ch : cid) {
            if (!(std::isalnum(static_cast<unsigned char>(ch)) || ch=='_' || ch=='-'))
                return http_raw("200 OK", "application/json",
                    "{\"items\":[],\"error\":\"bad channel\"}", "Cache-Control: no-store\r\n");
        }
        std::string cmd = "timeout 12 python3 /opt/liquidgov/scripts/yt_search.py --channel '" + cid + "' 2>/dev/null";
        std::string resp;
        if (FILE* fp = popen(cmd.c_str(), "r")) {
            char buf[4096]; size_t n;
            while ((n = fread(buf, 1, sizeof(buf), fp)) > 0) resp.append(buf, n);
            pclose(fp);
        }
        if (resp.empty() || resp[0] != '{' || resp.find("\"items\"") == std::string::npos)
            return http_raw("200 OK", "application/json",
                "{\"items\":[],\"error\":\"No videos on that channel.\"}", "Cache-Control: no-store\r\n");
        return http_raw("200 OK", "application/json", resp, "Cache-Control: no-store\r\n");
    }
    if(method=="GET"&&path=="/jukebox/oembed") {
        if(!acc) return http_raw("401 Unauthorized", "application/json", "{}");
        auto id = qs["id"];
        bool valid_id = id.size() == 11;
        if (valid_id) for (unsigned char c : id)
            if (!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-')) { valid_id = false; break; }
        if (!valid_id) return http_raw("400 Bad Request", "application/json", "{}");
        std::string url = "https://www.youtube.com/oembed?format=json&url=" +
            url_encode("https://www.youtube.com/watch?v=" + id);
        std::string resp = curl_get(url, 5);
        // Juketube B (Brandon 2026-11-08): YouTube's oEmbed answers 401 "Unauthorized" when the owner blocks
        // embedding and 404 "Not Found" / 400 "Bad Request" for a removed or private video (curl_get keeps the body),
        // so the picker can say so before the room tries it. Empty or anything else = unknown: "{}" as before.
        if (resp.rfind("Unauthorized", 0) == 0 || resp.rfind("Forbidden", 0) == 0)
            return http_raw("200 OK", "application/json", "{\"embeddable\":false}", "Cache-Control: no-store\r\n");
        if (resp.rfind("Not Found", 0) == 0 || resp.rfind("Bad Request", 0) == 0)
            return http_raw("200 OK", "application/json", "{\"embeddable\":false,\"missing\":true}", "Cache-Control: no-store\r\n");
        if (resp.empty() || resp[0] != '{')
            return http_raw("200 OK", "application/json", "{}", "Cache-Control: no-store\r\n");
        auto title = oembed_json_string_field(resp, "title");
        auto author = oembed_json_string_field(resp, "author_name");
        std::string out = "{\"title\":\""+json_escape(title)+"\",\"author_name\":\""+json_escape(author)+"\",\"embeddable\":true}";
        // A video's title/uploader essentially never changes -- fine to
        // cache in the browser across the session instead of re-curling
        // every time the same track scrolls back into focus.
        return http_raw("200 OK", "application/json", out, "Cache-Control: private, max-age=86400\r\n");
    }
    if(method=="GET"&&path=="/listen") {
        // Deliberately not wrap()/pg(): this window IS the player, full-page
        // nav chrome and a second (redundant) floating-widget toggle would
        // just be noise in a small popout.
        if(!acc) return need_login();
        return http_ok(page_wrap("Listen", "",
            "<div style=\"padding:.75rem\">" + jukebox_standalone_page(youtube_api_key_from_env(), user) + "</div>"));
    }
    // Polled by the floating widget every few seconds while a personal
    // channel is the active station (see pollPersonal in jukebox_script) --
    // the widget's substitute for the WebSocket push the site-wide/
    // community stations get, since a personal jukebox is an ordinary HTTP
    // queue with no live sync (jukebox_widget's own comment). Shape matches
    // the community WS snapshot exactly so the client can share one handler.
    // Must come before the generic GET /u/<username> handler just below --
    // that one only expects a bare username after "/u/" and would otherwise
    // 404 this as an invalid username before this more specific route ever
    // gets a look (caught live: fetching this returned the generic
    // "Not found" page instead of JSON).
    if(method=="GET"&&path.rfind("/u/",0)==0&&path.size()>15&&
       path.compare(path.size()-12,12,"/jukebox/now")==0) {
        const std::string who = path.substr(3, path.size()-3-12);
        if (!valid_username(who)) return http_code("404 Not Found", "");
        auto found_now = g_store.find_by_username(who);
        if (!found_now) return http_code("404 Not Found", "");
        if (acc && g_store.is_blocked(who, user)) return http_code("404 Not Found", "");
        auto target_prefs = g_store.prefs_of(who);
        const bool is_owner = acc && user == who;
        const bool is_friend = acc && !is_owner && g_store.are_friends(user, who);
        if (!visible_to(target_prefs.profile_visibility, is_owner, acc.has_value(), is_friend))
            return http_code("404 Not Found", "");
        // "Play this Juketube instead" (see /me): who's page this is and
        // whose queue actually plays here can differ, one hop only.
        const std::string effective_owner = g_store.jukebox_effective_owner(who);
        auto tracks = g_store.jukebox_of(effective_owner);
        std::ostringstream os;
        os << "{";
        if (!tracks.empty()) {
            const auto& t = tracks.front();
            os << "\"now\":{\"video_id\":\"" << t.video_id << "\",\"queued_by\":\"" << t.queued_by
               << "\",\"elapsed\":" << personal_jukebox_elapsed("u:"+effective_owner, t.video_id) << "}";
        } else {
            os << "\"now\":null";
        }
        os << ",\"upcoming\":" << (tracks.empty() ? 0 : tracks.size() - 1);
        os << ",\"queue\":[";
        {
            bool qfirst = true;
            for (size_t qi = 1; qi < tracks.size(); ++qi) {
                if (!qfirst) os << ",";
                qfirst = false;
                os << "{\"video_id\":\"" << tracks[qi].video_id << "\",\"queued_by\":\"" << tracks[qi].queued_by << "\"}";
            }
        }
        os << "]}";
        return http_raw("200 OK", "application/json", os.str());
    }
    return std::nullopt;
}

}  // namespace liquidgov::site
