// profile_edit_routes.cpp: saving your profile, css and picture
#include "site/features/profile/profile_routes.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/html.hpp"
#include "site/core/http.hpp"
#include "site/core/multipart.hpp"
#include "site/features/feed/composer.hpp"
#include "site/features/feed/post_block.hpp"
#include "site/features/jukebox/jukebox_widget.hpp"
#include "site/features/profile/portrait.hpp"
#include "site/features/profile/portrait_history.hpp"
#include "site/features/profile/profile_css.hpp"
#include "site/features/here/here.hpp"
#include "site/features/styles/styles.hpp"
#include "site/ui/wrap.hpp"

namespace liquidgov::site {

std::optional<std::string> profile_routes_edit(Route& r) {
    LG_ROUTE_LOCALS(r)
    if(method=="POST"&&path=="/me/profile") {
        if(!acc) return need_login();
        auto f = parse_form(body);
        auto display = trim_ws(f["display_name"]);
        if (display.empty() || display.size() > 80) return http_redir("/me?err=profile");
        Profile p = g_store.profile_of(user);
        p.display_name = display;
        p.hometown = trim_ws(f["hometown"]).substr(0, 80);
        p.living = trim_ws(f["living"]).substr(0, 80);
        p.interests = trim_ws(f["interests"]).substr(0, 200);
        p.career = trim_ws(f["career"]).substr(0, 80);
        p.school = trim_ws(f["school"]).substr(0, 80);
        g_store.set_profile(user, p);
        g_store.set_blurb(acc->id, trim_ws(f["bio"]).substr(0, 500));
        return http_redir("/me");
    }
    if(method=="POST"&&path=="/me/css") {
        if(!acc) return need_login();
        auto f = parse_form(body);
        const std::string& raw_css = f["css"];
        auto check = sanitize_author_css(raw_css);
        if (!check.ok) return http_redir("/me?err=css&reason=" + check.code);
        g_store.set_author_css(acc->id, raw_css);
        return http_redir("/me?ok=css");
    }
    if(method=="POST"&&path=="/me/avatar") {
        if(!acc) return need_login();
        auto hdr_end = req.find("\r\n\r\n");
        std::string hdrs = hdr_end==std::string::npos ? req : req.substr(0, hdr_end);
        auto file = multipart_file(header_value(hdrs, "Content-Type"), body, "photo");
        if (!file || file->empty()) return http_redir("/me?err=image");
        auto r = save_portrait_keeping_history(acc->id, *file);   // the portrait it replaces moves into the history
        if (r.error == SaveAvatarError::TooLarge) return http_redir("/me?err=portraitlarge");
        if (r.error == SaveAvatarError::FailedScan) return http_redir("/me?err=scan");
        if (r.error != SaveAvatarError::None) return http_redir("/me?err=image");
        return http_redir("/me");
    }
    if(method=="POST"&&path=="/me/avatar/clear") {
        if(!acc) return need_login();
        remove_portrait_keeping_history(acc->id);
        return http_redir("/me");
    }
    return std::nullopt;
}

}  // namespace liquidgov::site
