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

std::optional<std::string> profile_routes_me(Route& r) {
    LG_ROUTE_LOCALS(r)
    if(method=="GET"&&path=="/me") {
        if(!acc) return need_login();
        std::string err = flash_error(qs);
        std::string html;
        // No Publish/Discard bar any more (Brandon 2026-11-11 4:50 PM, Brief 4 item 11): every form[data-draft] here
        // saves itself, see draft_publish_script.
        html += "<div class=\"card\"><div class=\"who\">"+portrait_tag(user,"")+"<div><h1>"+html_escape(user)+"</h1>"
            "<p class=\"muted\">Platform profile · <a href=\"/u/"+html_escape(user)+"\">public page</a> · member since "+
            html_escape(fmt_time(acc->created_at))+"</p></div></div>"+err+
            "<p class=\"muted\">Self-portrait &mdash; draw one with the same tools as the "
            "<a href=\"/me/portrait\">portrait tool</a>.</p>";
        // Remove portrait (back 2026-11-17, q104): the form left /me in 6c4291e while POST /me/avatar/clear stayed, so a
        // member could not take their own portrait down. Shown only when there is one to remove.
        // 2026-11-20 (Brandon's phone check): one tap removed it for good. Now it asks first, and the portrait moves to
        // Earlier portraits on /me/portrait, where one tap loads it back.
        if (g_store.get(acc->id))
            html += "<form method=\"POST\" action=\"/me/avatar/clear\" class=\"row\" "
                    "onsubmit=\"return confirm('Remove your portrait? It moves to Earlier portraits on the portrait page, "
                    "where you can bring it back.');\">"
                    "<button type=\"submit\" class=\"ghost\">Remove portrait</button></form>";
        if (g_store.get(acc->id) || !g_store.portrait_history(acc->id).empty())
            html += "<p class=\"muted\"><a href=\"/me/portrait#oldportraits\">Earlier portraits</a></p>";
        html += "<p class=\"muted\">A platform account is not a citizen identity.</p></div>";
        {
            auto prof = g_store.profile_of(user);
            auto bio = g_store.blurb(acc->id);
            html += "<div class=\"card\"><h2>About you</h2>"
                "<form method=\"POST\" action=\"/me/profile\" data-draft=\"1\">"
                "<label>Name <span class=\"muted\">(people can find you by it)</span></label><input name=\"display_name\" required maxlength=\"80\" autocomplete=\"nickname\" value=\""+html_escape(prof.display_name)+"\">"
                "<label>Hometown</label><input name=\"hometown\" maxlength=\"80\" value=\""+html_escape(prof.hometown)+"\">"
                "<label>Where you live now</label><input name=\"living\" maxlength=\"80\" value=\""+html_escape(prof.living)+"\">"
                "<label>Bio</label><textarea name=\"bio\" maxlength=\"500\">"+html_escape(bio)+"</textarea>"
                "<label>Interests</label><input name=\"interests\" maxlength=\"200\" placeholder=\"comma-separated\" value=\""+html_escape(prof.interests)+"\">"
                "<label>Career</label><input name=\"career\" maxlength=\"80\" value=\""+html_escape(prof.career)+"\">"
                "<label>School</label><input name=\"school\" maxlength=\"80\" value=\""+html_escape(prof.school)+"\">"
                "</form>"
                "<p class=\"muted\">Email stays a fingerprint from signup. It is not shown and cannot be changed here.</p></div>";
        }
        {
            auto n_frames = g_store.canvas_frames(acc->id).size();
            std::string canvas_status = n_frames == 0
                ? "No drawing yet &mdash; your profile uses the default background."
                : (std::to_string(n_frames) + " frame" + (n_frames==1?"":"s") + " saved, "
                   + (g_store.canvas_timelapse(acc->id) ? "looping as your background." : "last one shown as your background."));
            html += "<div class=\"card\"><h2>Canvas</h2>"
                "<p class=\"muted\">"+canvas_status+"</p>"
                "<p class=\"row\"><a class=\"btn\" href=\"/me/canvas\">Open the canvas</a></p></div>";
        }
        {
            auto current_css = g_store.author_css(acc->id);
            std::string css_msg;
            // The page-top banner (see `err` above) already covers ?err=css
            // -- this is just the success case, which has no other home.
            if (qs["ok"]=="css") css_msg = "<p class=\"ok\">Saved. See it at <a href=\"/u/"+html_escape(user)+"\">your public profile</a>.</p>";
            // CSS saved under the older sandbox-era filter can fail today's rules; the profile then shows the plain
            // look, and this says why (Brandon 2026-11-12).
            if (!current_css.empty()) {
                auto now = sanitize_author_css(current_css);
                if (!now.ok)
                    css_msg += "<p class=\"err\">Your saved CSS isn't shown on your profile: " +
                               html_escape(css_reject_message(now.code)) + " Change it and save again.</p>";
            }
            html += "<div class=\"card\" id=\"profile-css\"><h2>Profile CSS</h2>"
                // the style library, findable from here (Brandon 2026-11-12: "i dont really see anything with the style library")
                "<p class=\"row\" style=\"margin:.2rem 0 .6rem\"><a class=\"btn ghost\" href=\"/styles\">Browse styles</a></p>"
                "<p class=\"muted\">Styles your whole profile page (/u/"+html_escape(user)+
                ") below the site header. Use .lg-theme to style the whole area. Visitors can always switch to a "
                "plain view. Escapes (\\), the &amp; selector, url(), image functions, @import and @-rules other "
                "than @media, @supports and @container are rejected outright, not silently stripped. "
                "Limit " + std::to_string(kAuthorCssMaxBytes/1000) + "KB. Leave empty to use the default look.</p>"
                + css_msg +
                "<form method=\"POST\" action=\"/me/css\" data-draft=\"1\">"
                "<textarea name=\"css\" rows=\"8\" spellcheck=\"false\" "
                // 16px, not .85rem: under 16px iOS Safari zooms the page in on focus and leaves it zoomed (2026-11-07)
                "style=\"font-family:ui-monospace,Consolas,monospace;font-size:16px\" "
                "placeholder=\".lg-theme h1{color:#a23b3b}\">"+html_escape(current_css)+"</textarea>"
                "</form>" + styles_me_card(user, !current_css.empty(), qs) + "</div>";
        }
        html += jukebox_widget(user, true, user, qs);
        {
            // Off by default -- visiting a profile shouldn't ambush anyone
            // with sound. "Play this Juketube instead" is stored as-is;
            // an invalid value (self, a stranger who blocked you, a cycle)
            // is never rejected here, just quietly inert at read time (see
            // jukebox_effective_owner) -- same posture as findability
            // elsewhere: a miss looks like a miss, not an error message.
            std::string jmsg = qs["ok"]=="jplay" ? "<p class=\"ok\">Saved.</p>" : "";
            html += "<div class=\"card\"><h2>Play settings</h2>"+jmsg+
                "<form method=\"POST\" action=\"/me/jukebox/play-settings\" data-draft=\"1\">"
                "<label><input type=\"checkbox\" name=\"autoplay\" value=\"1\""+
                (g_store.jukebox_autoplay(user) ? " checked" : "")+
                "> Play my Juketube when someone opens my profile</label>"
                "<label style=\"display:block;margin-top:.5rem\">Play this Juketube instead</label>"
                "<input name=\"relay\" placeholder=\"another person&rsquo;s Juketube, or empty for your own\" autocomplete=\"off\" "
                "value=\""+html_escape(g_store.jukebox_relay_target(user))+"\">"
                "</form></div>";
        }
        html += draft_publish_script();
        return pg("Profile", html);
    }
    return std::nullopt;
}

std::optional<std::string> profile_routes(Route& r) {
    if (auto o = profile_routes_me(r)) return o;
    if (auto o = profile_routes_page(r)) return o;
    if (auto o = profile_routes_edit(r)) return o;
    return std::nullopt;
}

}  // namespace liquidgov::site
