// settings_account_routes.cpp: sessions, password and hints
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

std::optional<std::string> settings_routes_account(Route& r) {
    LG_ROUTE_LOCALS(r)
    if(method=="POST"&&path=="/settings/revoke") {
        if(!acc) return need_login();
        auto target = parse_form(body)["sid"];
        bool current = target == sid;
        bool owned = false;
        for (const auto& s : g_store.sessions_for(acc->id)) {
            if (s.id == target) { owned = true; break; }
        }
        if (owned) logout(g_store, target);
        if (current) return http_redir("/login", clear_cookie());
        return http_redir("/settings");
    }
    if(method=="POST"&&path=="/settings/logout-all") {
        if(!acc) return need_login();
        logout_all_devices(g_store, acc->id, sid);
        return http_redir("/settings");
    }
    if(method=="POST"&&path=="/settings/password") {
        if(!acc) return need_login();
        auto f=parse_form(body);
        // A Google-only account has no real password yet -- its hash is
        // the same dummy_hash() placeholder login() uses for a timing-
        // safe "unknown username" rejection, which by design never
        // verifies against anything. Skip the current-password check
        // only for that exact placeholder; a real account still has to
        // prove its current password like always.
        const bool has_real_password = acc->password_hash != dummy_hash();
        if ((has_real_password && !verify_password(f["current"], acc->password_hash)) || f["next"].empty())
            return http_redir("/settings/password?err=password");
        if (f["next"].size() < 8)
            return http_redir("/settings/password?err=short");
        if (g_breach.is_breached(f["next"]))
            return http_redir("/settings/password?err=password");
        g_store.set_password_hash(acc->id, hash_password(f["next"]));
        return http_redir("/settings?ok=password");
    }
    // Hints for newcomers (Brandon 2026-11-16): on=0|1 turns the phase off or on, dismiss=<id> is "got it" for one hint,
    // reset=1 shows the dismissed ones again. ajax=1 answers "ok"; otherwise back to the page you were on.
    if(method=="POST"&&path=="/settings/hints") {
        if(!acc) return need_login();
        auto f=parse_form(body);
        HintPrefs h = g_store.hints_of(user);
        if (f.count("on")) h.on = f["on"] == "1";
        if (f.count("dismiss") && !f["dismiss"].empty()) h.dismissed.push_back(f["dismiss"]);   // set_hints drops a bad id
        if (f["reset"] == "1") h.dismissed.clear();
        g_store.set_hints(user, h);
        if (f["ajax"] == "1") return http_ok("ok");
        std::string back = header_value(req, "Referer"), host = header_value(req, "Host");
        if (host.empty() || (back.rfind("https://" + host + "/", 0) != 0 && back.rfind("http://" + host + "/", 0) != 0))
            back = "/settings#hints";
        return http_redir(back);
    }
    return std::nullopt;
}

}  // namespace liquidgov::site
