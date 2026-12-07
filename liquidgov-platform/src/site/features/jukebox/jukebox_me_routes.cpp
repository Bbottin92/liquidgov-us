// jukebox_me_routes.cpp: adding, removing and settings for your own jukebox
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

std::optional<std::string> jukebox_routes_me(Route& r) {
    LG_ROUTE_LOCALS(r)
    if(method=="POST"&&path=="/me/jukebox/add") {
        if(!acc) return need_login();
        auto url = trim_ws(parse_form(body)["url"]);
        auto id = extract_youtube_id(url);
        if (!id) return http_redir("/me?err=url");
        if (!g_store.add_jukebox_track(user, *id, user)) return http_redir("/me?err=full");
        return http_redir("/me");
    }
    if(method=="POST"&&path=="/me/jukebox/remove") {
        if(!acc) return need_login();
        g_store.remove_jukebox_track(user, parse_form(body)["video_id"]);
        return http_redir("/me");
    }
    if(method=="POST"&&path=="/me/jukebox/play-settings") {
        if(!acc) return need_login();
        auto f = parse_form(body);
        g_store.set_jukebox_autoplay(user, f["autoplay"]=="1");
        g_store.set_jukebox_relay_target(user, trim_ws(f["relay"]));
        return http_redir("/me?ok=jplay");
    }
    if(method=="POST"&&path=="/me/jukebox/policy") {
        if(!acc) return need_login();
        auto f = parse_form(body);
        int pv = 0;
        try { pv = std::stoi(f["policy"]); } catch (...) { pv = 0; }
        if (pv < 0 || pv > 2) pv = 0;
        auto p = g_store.prefs_of(user);
        p.jukebox_policy = static_cast<JukeboxPolicy>(pv);
        g_store.set_prefs(user, p);
        return http_redir("/settings");
    }
    return std::nullopt;
}

}  // namespace liquidgov::site
