// settings_privacy_routes.cpp: map, privacy, notify, blocks and account deletion
#include "site/features/settings/settings_routes.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/html.hpp"
#include "site/core/http.hpp"
#include "site/features/feed/composer.hpp"
#include "site/features/here/here.hpp"
#include "site/features/credibility/credibility.hpp"
#include "site/ui/favicon_cookies.hpp"
#include "site/ui/shell.hpp"

namespace liquidgov::site {

std::optional<std::string> settings_routes_privacy(Route& r) {
    LG_ROUTE_LOCALS(r)
    if(method=="POST"&&path=="/settings/map") {
        if(!acc) return need_login();
        auto f=parse_form(body);
        MapPrefs mp;
        mp.show = f["show"] == "1";
        mp.groups = f["groups"] == "1";
        mp.posts = f["posts"] == "1";
        mp.comments = f["comments"] == "1";
        mp.friends = f["friends"] == "1";
        mp.pains = f["pains"] == "1";
        g_store.set_map_prefs(user, mp); // pains off deletes what it found
        return http_redir("/settings#map-privacy");
    }
    if(method=="POST"&&path=="/settings/privacy") {
        if(!acc) return need_login();
        auto f=parse_form(body);
        auto p = g_store.prefs_of(user);
        int fv = 1;
        try { fv = std::stoi(f["findability"]); } catch (...) { fv = 1; }
        if (fv < 0 || fv > 2) fv = 1;
        p.findability = static_cast<Findability>(fv);
        p.group_invite_confirm = f["group_invite_confirm"] == "1";
        p.presence_hide = f["presence_hide"] == "1";
        auto vis_of = [&](const std::string& field, Visibility fallback) {
            int v = static_cast<int>(fallback);
            try { v = std::stoi(f[field]); } catch (...) { v = static_cast<int>(fallback); }
            if (v < 0 || v > 3) v = static_cast<int>(fallback);
            return static_cast<Visibility>(v);
        };
        p.profile_visibility = vis_of("profile_visibility", p.profile_visibility);
        p.posts_visibility = vis_of("posts_visibility", p.posts_visibility);
        g_store.set_prefs(user, p);
        return http_redir("/settings");
    }
    if(method=="POST"&&path=="/settings/notify") {
        if(!acc) return need_login();
        auto f=parse_form(body);
        auto p = g_store.prefs_of(user);
        p.notify_friend = f["notify_friend"]=="1";
        p.notify_message = f["notify_message"]=="1";
        p.notify_group = f["notify_group"]=="1";
        g_store.set_prefs(user, p);
        return http_redir("/settings");
    }
    if(method=="POST"&&path=="/settings/unblock") {
        if(!acc) return need_login();
        g_store.unblock(user, parse_form(body)["who"]);
        return http_redir("/settings");
    }
    if(method=="POST"&&path=="/settings/block") {
        if(!acc) return need_login();
        auto f = parse_form(body);
        auto who = trim_ws(f["who"]);
        if (valid_username(who) && who != user) g_store.block(user, who, trim_ws(f["reason"]));
        return http_redir("/settings");
    }
    if(method=="POST"&&path=="/settings/delete") {
        if(!acc) return need_login();
        auto confirm = trim_ws(parse_form(body)["confirm"]);
        if (confirm != user) return http_redir("/settings?err=delete");
        clear_avatar(g_blobs, g_store, acc->id);
        g_store.delete_account(acc->id);
        return http_redir("/", clear_cookie());
    }
    return std::nullopt;
}

}  // namespace liquidgov::site
