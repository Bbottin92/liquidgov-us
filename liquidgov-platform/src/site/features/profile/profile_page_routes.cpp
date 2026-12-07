// profile_page_routes.cpp: a person's public page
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

std::optional<std::string> profile_routes_page(Route& r) {
    LG_ROUTE_LOCALS(r)
    if(method=="GET"&&path.rfind("/u/",0)==0) {
        const std::string who = path.substr(3);
        if (!valid_username(who))
            return http_code("404 Not Found", wrap("Not found", user, unread, "<div class=\"card\"><p>No such profile.</p></div>"));
        auto found = g_store.find_by_username(who);
        if (!found)
            return http_code("404 Not Found", wrap("Not found", user, unread, "<div class=\"card\"><p>No such profile.</p></div>"));
        if (acc && g_store.is_blocked(user, found->username))
            return http_code("404 Not Found", wrap("Not found", user, unread, "<div class=\"card\"><p>No such profile.</p></div>"));
        const bool is_owner = acc && acc->username == found->username;
        const bool is_friend = acc && !is_owner && g_store.are_friends(user, found->username);
        auto target_prefs = g_store.prefs_of(found->username);
        if (!visible_to(target_prefs.profile_visibility, is_owner, acc.has_value(), is_friend)) {
            return http_code("200 OK", wrap(found->username, user, unread,
                "<div class=\"card\"><p>This profile is private.</p></div>"));
        }
        auto committees = g_store.communities_of(found->username);
        std::string committees_html;
        if (!committees.empty()) {
            committees_html = "<p class=\"eyebrow\" style=\"margin-top:1rem\">Groups</p>"
                               "<div style=\"display:flex;flex-wrap:wrap;gap:.4rem\">";
            for (const auto& c : committees) {
                committees_html += "<a class=\"chip\" href=\"/c/"+html_escape(c.slug)+"\" style=\"text-decoration:none\">"+
                                    html_escape(c.name)+"</a>";
            }
            committees_html += "</div>";
        }
        // A real button, centered at the top of the page -- not the old
        // underlined text link buried under the portrait, easy to miss
        // and inconsistent with every other primary action on the site.
        // Owner-only: is_owner is the same check the rest of this page
        // already uses to decide what a stranger versus the account
        // itself gets to see here.
        std::string html = !is_owner ? "" :
            "<p class=\"row\" style=\"justify-content:center;margin:0 0 1rem\">"
            "<a class=\"btn\" href=\"/me\">Edit profile</a></p>";
        // Dots on profile pages: the one-time choice card, or the dots script for someone who chose Yes. Outside the
        // styled area, so no profile CSS can hide or restyle the card or the dots.
        html += here_page_bits(acc ? user : "", "/u/" + found->username);
        // Profile CSS styles this whole page below the site header (Brandon 2026-11-12). Stored CSS is checked again
        // with today's rules: CSS saved under the older, sandbox-era filter that fails them is not shown (its owner
        // is told on /me). The "plain view" link sits OUTSIDE the styled area, so no style can hide or fake it, and
        // ?plain=1 drops the CSS entirely (unreadable colors, accessibility, a hostile style).
        const std::string stored_css = g_store.author_css(found->id);
        const bool css_ok = !stored_css.empty() && sanitize_author_css(stored_css).ok;
        const bool plain = qs["plain"] == "1";
        const std::string self_url = "/u/" + html_escape(found->username);
        if (css_ok) {
            // A profile whose CSS came from a published style credits it (Brandon 2026-11-12: the library should be
            // findable). Same rules as /me's "based on" and the library's own: only while the style is still listed
            // and visible to this viewer (blocks, today's filter). Outside the styled area, so no CSS can hide or fake it.
            if (!plain) {
                if (auto base = g_store.style_based_on(found->username); base && style_visible_to(*base, acc ? user : "")) {
                    html += "<p class=\"muted lg-style-credit\" style=\"text-align:right;margin:0 0 .25rem\">Style: <a href=\"/styles#style-" +
                            std::to_string(base->id) + "\">" + html_escape(base->name) + "</a> by <a href=\"/u/" +
                            html_escape(base->author) + "\">" + html_escape(base->author) + "</a></p>";
                }
            }
            html += plain
                ? "<p class=\"muted lg-plain-view\" style=\"text-align:right;margin:0 0 .5rem\">Plain view. <a href=\""
                      + self_url + "\">Show " + html_escape(found->username) + "'s style</a></p>"
                : "<p class=\"muted lg-plain-view\" style=\"text-align:right;margin:0 0 .5rem\"><a href=\""
                      + self_url + "?plain=1\">Plain view</a></p>";
            if (!plain) html += author_css_block(stored_css);
        }
        // contain:paint makes this outer div the box every fixed/absolute child is positioned and clipped in, so no
        // style can cover the header or nav; author selectors can't reach it (they are all nested under the scope).
        // .lg-theme stays inside the scope so CSS written for the old frame (.lg-theme h1{...}) still matches.
        html += "<div class=\"lg-profile-outer\" style=\"contain:paint;isolation:isolate;position:relative\">"
                "<div class=\"lg-profile-scope\"><div class=\"lg-theme\">";
        // A profile-background drawing is the identity card's own
        // background now, not a separate sandboxed iframe (that iframe
        // used to show a near-empty white box -- just a duplicate
        // username heading plus the drawing bleeding through -- for
        // anyone with frames but no custom theme). #profilecard only
        // gets the id (and the <style> block only gets emitted) when
        // there's actually a drawing to show.
        auto canvas_frame_ids = g_store.canvas_frames(found->id);
        std::string card_css = profile_canvas_css(found->username, canvas_frame_ids.size(),
                                                    g_store.canvas_timelapse(found->id));
        html += card_css.empty() ? "" : "<style>"+card_css+"</style>";
        html += std::string("<div class=\"card\"") + (canvas_frame_ids.empty() ? "" : " id=\"profilecard\"") +
            "><div class=\"who\">"+portrait_tag(found->username,"")+
            "<div><h1>"+html_escape(found->username)+"</h1>";
        {
            auto pr = g_store.profile_of(found->username);
            if (!pr.display_name.empty())
                html += "<p class=\"lede\" style=\"margin:.2rem 0 .4rem\">"+html_escape(pr.display_name)+"</p>";
            auto bio = g_store.blurb(found->id);
            std::string bits;
            if (!pr.living.empty()) bits += html_escape(pr.living);
            if (!pr.hometown.empty()) bits += (bits.empty()?"":" · ")+std::string("from ")+html_escape(pr.hometown);
            if (!pr.career.empty()) bits += (bits.empty()?"":" · ")+html_escape(pr.career);
            if (!pr.school.empty()) bits += (bits.empty()?"":" · ")+html_escape(pr.school);
            if (!bits.empty()) html += "<p class=\"muted\">"+bits+"</p>";
            if (!bio.empty()) html += "<p>"+html_escape(bio)+"</p>";
            if (!pr.interests.empty()) html += "<p class=\"muted\">"+html_escape(pr.interests)+"</p>";
        }
        html +=
            "<table class=\"record\">"
            "<tr><td>Standing</td><td>Associate &middot; good</td></tr>"
            "<tr><td>Enrolled</td><td>"+html_escape(fmt_time(found->created_at))+"</td></tr>"
            "</table></div></div>"+committees_html;
        // (The old sandboxed /u/<name>/theme frame is gone from this page: the CSS styles the page itself now. The
        // /theme route still answers; it is on the bloat list.)
        if (is_owner) {
            // Edit profile is now the centered button at the top of the
            // page (see above) -- nothing further needed here.
        } else if (acc && g_store.are_friends(user, found->username)) {
            html += "<p class=\"row\"><a class=\"btn\" href=\"/mail?with="+html_escape(found->username)+"\">Message</a>"
                    "<form class=\"inline\" method=\"POST\" action=\"/friends/unfriend\" "
                    "onsubmit=\"return confirm('Unfriend "+html_escape(found->username)+"? You will leave every group you share with them. They stay in those groups.');\">"
                    "<input type=\"hidden\" name=\"who\" value=\""+html_escape(found->username)+"\">"
                    "<button class=\"ghost\" type=\"submit\">Unfriend</button></form></p>";
        } else if (acc) {
            html += "<form method=\"POST\" action=\"/friends\"><input type=\"hidden\" name=\"who\" value=\""+
                    html_escape(found->username)+"\"><button>Send friend request</button></form>";
        }
        html += "</div>";
        html += portrait_history_public_html(found->username);   // only when its owner chose to show them
        html += jukebox_widget(found->username, is_owner, user, qs);
        // "Play my Juketube when someone opens my profile" -- off by
        // default. Signed-in visitors only (the floating widget doesn't
        // exist for a logged-out guest, so there'd be nothing to tune),
        // and never for the owner's own visit to their own page --
        // is_owner is already computed above for exactly this branch.
        if (acc && !is_owner && g_store.jukebox_autoplay(found->username)) {
            // wrap() appends the floating widget's own markup+script right
            // after </main> (see its comment -- keeps the widget alive
            // across soft-nav, which only ever touches <main>'s innerHTML),
            // which means __lgTuneStation isn't defined yet at the point
            // this inline script -- inside <main> -- actually runs.
            // setTimeout(0) pushes the call past the rest of this initial
            // parse, by which point the widget's script further down the
            // document has already executed and defined it.
            html += "<script>(function(){"
                    "setTimeout(function(){"
                    "if(window.__lgTuneStation)window.__lgTuneStation('u:"+found->username+"');"
                    "},0);"
                    "})();</script>";
        }
        {
            // A post's own audience (the /feed "Anybody"/"Friends"/"Groups"
            // chips) gates it here, not the account-wide posts_visibility
            // setting -- that blanket still governs only a GroupsOnly post
            // shown on this list (unchanged; a community's real audience is
            // its membership, this is just "does this profile show its
            // posts at all" for those).
            auto theirPosts = g_store.posts_by(found->username);
            std::reverse(theirPosts.begin(), theirPosts.end());
            std::vector<Post> shown;
            for (const auto& p : theirPosts) {
                bool ok;
                if (is_owner) {
                    ok = true;
                } else if (p.audience == PostAudience::GroupsOnly) {
                    ok = visible_to(target_prefs.posts_visibility, is_owner, acc.has_value(), is_friend);
                } else if (p.audience == PostAudience::Anybody) {
                    ok = std::find(p.exceptions.begin(), p.exceptions.end(), user) == p.exceptions.end();
                } else { // Friends, possibly also posted into a community
                    ok = is_friend && target_prefs.posts_visibility != Visibility::OnlyMe &&
                         (p.friend_allowlist.empty() ||
                          std::find(p.friend_allowlist.begin(), p.friend_allowlist.end(), user) !=
                              p.friend_allowlist.end());
                }
                if (ok) shown.push_back(p);
            }
            if (is_owner || !shown.empty()) {
                html += "<h2>Posts</h2><p class=\"muted eyebrow\">"+std::to_string(shown.size())+
                        (shown.size()==1?" entry":" entries")+"</p>";
                for (const auto& p : shown) html += "<div class=\"card\">"+post_block(p, user)+"</div>";
            }
        }
        html += "</div></div></div>";  // .lg-theme, .lg-profile-scope, .lg-profile-outer
        return pg(found->username, html);
    }
    return std::nullopt;
}

}  // namespace liquidgov::site
