// jukebox_widget.cpp: the global Juketube widget and its standalone page
#include "site/features/jukebox/jukebox_widget.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/text.hpp"
#include "site/core/html.hpp"
#include "site/ui/assets.hpp"
#include "site/core/http.hpp"
#include "site/features/jukebox/jukebox_script.hpp"
#include "site/features/feed/composer.hpp"

namespace liquidgov::site {

// The site-wide station (id "") plus every community this account belongs
// to, as a JS array-literal source -- not strict JSON, embedded directly
// into jukebox_script's <script> via string concatenation, so each field
// goes through js_string_literal the same way every other server string
// gets safely embedded into inline JS on this site.
std::string jukebox_stations_js(const std::string& user) {
    std::ostringstream os;
    os << "[{id:" << js_string_literal("") << ",name:" << js_string_literal("Site-wide") << "}";
    if (!user.empty()) {
        for (const auto& c : g_store.communities_of(user)) {
            os << ",{id:" << js_string_literal(c.slug) << ",name:" << js_string_literal(c.name) << "}";
        }
        // Personal channels this account has already subscribed to (see
        // FileStore::subscribe_jukebox) -- embedded here so a returning
        // visit shows the right name in the station list without the
        // widget needing to ask the server about each id one at a time.
        // Anyone can still *add* a new personal channel from the widget by
        // typing a username, which is what actually calls /subscribe.
        for (const auto& owner : g_store.jukebox_subscriptions_of(user)) {
            os << ",{id:" << js_string_literal("u:" + owner) << ",name:" << js_string_literal(owner + "\xE2\x80\x99s Juketube") << "}";
        }
    }
    os << "]";
    return os.str();
}

// Floating embedded widget: jukebox-icon toggle + collapsible panel,
// injected on every logged-in page via wrap(). "Pop out" opens /listen in a real
// separate window — see jukebox_script's comment for why that, and not
// requestPictureInPicture, is what actually survives navigating this
// (deliberately multi-page) site.
std::string global_jukebox_widget(const std::string& yt_key, const std::string& user) {
    (void)yt_key; (void)user;
    return "<link rel=\"stylesheet\" href=\""+asset_url("juketube.css")+"\">"
           "<div id=\"juketube-root\"></div>"
           "<script src=\""+asset_url("tip.js")+"\" defer></script><script src=\""+asset_url("juketube.js")+"\" defer></script><script src=\""+asset_url("push.js")+"\" defer></script>";
}

std::string jukebox_standalone_page(const std::string& yt_key, const std::string& user) {
    return "<div id=\"jbroot\" style=\"max-width:400px;margin:0 auto\">"
           + jukebox_panel_body(true) + "</div>"
           + jukebox_script(yt_key, true, jukebox_stations_js(user), user);
}

}  // namespace liquidgov::site
