// settings_export_routes.cpp: the intro setting and the data export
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

std::optional<std::string> settings_routes_export(Route& r) {
    LG_ROUTE_LOCALS(r)
    // The intro video's toggle on its own page (the intro's "Turn off in Settings" link): open to everyone, since a
    // logged-out visitor's choice is kept on their browser (intro.js); signed in, it is the account's.
    if(method=="GET"&&path=="/settings/intro") {
        std::string html = "<h1>Settings</h1>";
        if (acc) html += "<p class=\"muted\"><a href=\"/settings\">&lsaquo; All settings</a></p>";
        html += intro_setting_card(acc ? user : std::string(), acc && g_store.prefs_of(user).intro_every_visit);
        return pg("Settings", html);
    }
    if(method=="POST"&&path=="/settings/intro") {
        if(!acc) return need_login();
        auto f = parse_form(body);
        auto p = g_store.prefs_of(user);
        p.intro_every_visit = f[kIntroPref]=="1";
        g_store.set_prefs(user, p);
        return http_redir("/settings#intro");
    }

    if(method=="GET"&&path=="/export") {
        if(!acc) return need_login();
        std::ostringstream o;
        o << "LiquidGov.US platform export\n";
        o << "This is platform data. It is not the governance kernel.\n\n";
        o << "username: " << user << "\n";
        o << "created_at: " << fmt_time(acc->created_at) << "\n";
        o << "blurb: " << g_store.blurb(acc->id) << "\n";
        o << "profile css:\n" << g_store.author_css(acc->id) << "\n\n";
        {
            auto hc = g_store.here_choice(user);
            o << "dots on profile pages: " << (!hc ? "not chosen (hidden)" : *hc ? "yes" : "no") << "\n\n";
        }
        for (const auto& s : g_store.styles())
            if (s.author == user) o << "published style #" << s.id << " \"" << s.name << "\":\n" << s.css << "\n\n";
        o << "friends:\n";
        for (auto& n : g_store.friends_of(user)) o << "  " << n << "\n";
        o << "\ncommunities:\n";
        for (auto& c : g_store.communities_of(user)) o << "  " << c.slug << " " << c.name << "\n";
        o << "\nposts you wrote:\n";
        for (auto& p : g_store.posts_by(user)) {
            o << "  [" << fmt_time(p.ts) << "] ";
            if (!p.community.empty()) o << "/" << p.community << " ";
            o << p.text << "\n";
        }
        o << "\nmessages you sent:\n";
        for (auto& m : g_store.mail_sent_by(user)) {
            o << "  to " << m.to << " [" << fmt_time(m.ts) << "] " << m.text << "\n";
        }
        auto pr = g_store.prefs_of(user);
        o << "\nsettings:\n";
        o << "  findability: " << static_cast<int>(pr.findability) << "\n";
        o << "  group_invite_confirm: " << (pr.group_invite_confirm?"yes":"no") << "\n";
        std::string extra = "Content-Disposition: attachment; filename=\"liquidgov-export.txt\"\r\n";
        extra += "Cache-Control: no-store\r\n";
        return http_raw("200 OK", "text/plain; charset=utf-8", o.str(), extra);
    }
    return std::nullopt;
}

}  // namespace liquidgov::site
