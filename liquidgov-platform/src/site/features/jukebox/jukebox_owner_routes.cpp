// jukebox_owner_routes.cpp: actions on a person's jukebox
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

std::optional<std::string> jukebox_routes_owner(Route& r) {
    LG_ROUTE_LOCALS(r)
    // A guest's one-shot request on someone else's jukebox. Gated by the
    // owner's JukeboxPolicy, the owner's block list, and one outstanding
    // request per guest -- add_jukebox_track itself only enforces the
    // account/id/cap checks it always has. Also reachable by the owner
    // themselves (posting from their own /u/<username> page rather than
    // /me), in which case none of the guest gates apply -- same as /me/jukebox/add.
    if(method=="POST"&&path.rfind("/u/",0)==0&&path.size()>15&&
       path.compare(path.size()-12,12,"/jukebox/add")==0) {
        const std::string who = path.substr(3, path.size()-3-12);
        if(!acc) return need_login();
        if (!valid_username(who)) return http_redir("/");
        auto found = g_store.find_by_username(who);
        if (!found) return http_redir("/");
        if (who != user) {
            if (g_store.is_blocked(who, user)) return http_redir("/u/"+who+"?err=denied");
            auto policy = g_store.prefs_of(who).jukebox_policy;
            bool allowed = policy == JukeboxPolicy::Anyone ||
                           (policy == JukeboxPolicy::Friends && g_store.are_friends(user, who));
            if (!allowed) return http_redir("/u/"+who+"?err=denied");
            for (const auto& t : g_store.jukebox_of(who)) {
                if (t.queued_by == user) return http_redir("/u/"+who+"?err=pending");
            }
        }
        auto url = trim_ws(parse_form(body)["url"]);
        auto id = extract_youtube_id(url);
        if (!id) return http_redir("/u/"+who+"?err=url");
        if (!g_store.add_jukebox_track(who, *id, user)) return http_redir("/u/"+who+"?err=full");
        return http_redir("/u/"+who);
    }
    // Fired by the floating widget's own player when a personal channel's
    // current track actually finishes -- see pollPersonal's onStateChange
    // handling in jukebox_script. complete_jukebox_track looks up the
    // track's own stored queued_by itself (never trusts anything from the
    // client beyond the video id), so this is safe to call from anyone
    // signed in, owner or visitor. Resolved through the same one-hop
    // relay as /jukebox/now -- a completion has to land on whichever
    // queue is actually playing, not the page it was fired from.
    if(method=="POST"&&path.rfind("/u/",0)==0&&path.size()>20&&
       path.compare(path.size()-17,17,"/jukebox/complete")==0) {
        const std::string who = path.substr(3, path.size()-3-17);
        if(!acc) return need_login();
        if (valid_username(who)) {
            auto jf = parse_form(body);
            const auto jb_owner = g_store.jukebox_effective_owner(who);
            if (jf["skip"] == "1") g_store.skip_jukebox_track(jb_owner, jf["video_id"]);
            else g_store.complete_jukebox_track(jb_owner, jf["video_id"]);
        }
        return http_ok("ok");
    }
    // The polling widget's substitute for a WebSocket connect/disconnect
    // on a personal station (see personal_heartbeat_locked/
    // personal_freeze_locked above) -- a personal jukebox has never had a
    // live socket. Signed-in only, unlike listening itself (open to any
    // visitor who can view the profile): an anonymous visitor can still
    // hear it, it just never counts toward who's "still here" for
    // freeze/resume. video_id must match what's actually at the front of
    // the effective queue right now -- same distrust as complete_
    // jukebox_track, so a stale or mismatched client can't stomp another
    // track's saved position.
    if(method=="POST"&&path.rfind("/u/",0)==0&&path.size()>15&&
       path.compare(path.size()-12,12,"/jukebox/pos")==0) {
        const std::string who = path.substr(3, path.size()-3-12);
        if(!acc) return need_login();
        if (!valid_username(who)) return http_ok("ok");
        auto found_pos = g_store.find_by_username(who);
        if (!found_pos) return http_ok("ok");
        const std::string effective_owner = g_store.jukebox_effective_owner(who);
        auto tracks = g_store.jukebox_of(effective_owner);
        if (tracks.empty()) return http_ok("ok");
        auto form = parse_form(body);
        if (form["video_id"] != tracks.front().video_id) return http_ok("ok");
        const std::string station = "u:" + effective_owner;
        const std::string sid = cookie_of(req);
        const auto now = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        std::lock_guard<std::mutex> lock(g_personal_mu);
        if (form["freeze"] == "1") {
            std::optional<std::int64_t> client_offset;
            if (!form["offset"].empty()) {
                try { client_offset = std::stoll(form["offset"]); } catch (...) {}
            }
            personal_freeze_locked(station, tracks.front().video_id, sid, client_offset, now);
        } else {
            personal_heartbeat_locked(station, tracks.front().video_id, sid, now);
        }
        return http_ok("ok");
    }
    // A signed-in viewer follows someone's personal jukebox as a "channel"
    // in their own floating widget (jukebox_script's Follow button). This
    // is a real, server-recorded subscription -- not just this device's
    // own station list -- specifically so the owner can see how many
    // people are tuned in (jukebox_widget's subscriber count, owner_view
    // only). Listening itself was already open to anyone who could view
    // the profile; the same profile_visibility/block gates as the page
    // itself apply here so this can't be used to probe a private profile.
    if(method=="POST"&&path.rfind("/u/",0)==0&&path.size()>21&&
       path.compare(path.size()-18,18,"/jukebox/subscribe")==0) {
        const std::string who = path.substr(3, path.size()-3-18);
        if(!acc) return http_code("401 Unauthorized", "");
        if (!valid_username(who) || who == user) return http_code("404 Not Found", "");
        auto found = g_store.find_by_username(who);
        if (!found) return http_code("404 Not Found", "");
        if (g_store.is_blocked(who, user)) return http_code("403 Forbidden", "");
        auto target_prefs = g_store.prefs_of(who);
        if (!visible_to(target_prefs.profile_visibility, false, true, g_store.are_friends(user, who)))
            return http_code("403 Forbidden", "");
        g_store.subscribe_jukebox(user, who);
        return http_ok("ok");
    }
    if(method=="POST"&&path.rfind("/u/",0)==0&&path.size()>23&&
       path.compare(path.size()-20,20,"/jukebox/unsubscribe")==0) {
        const std::string who = path.substr(3, path.size()-3-20);
        if(!acc) return http_code("401 Unauthorized", "");
        if (valid_username(who)) g_store.unsubscribe_jukebox(user, who);
        return http_ok("ok");
    }
    return std::nullopt;
}

}  // namespace liquidgov::site
