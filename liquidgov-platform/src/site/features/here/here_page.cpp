// here_page.cpp: the room box on a page, its settings card and the signup fields
#include "site/features/here/here.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/html.hpp"
#include "site/core/http.hpp"
#include "site/core/state.hpp"
#include "site/core/text.hpp"
#include "site/core/ws_limits.hpp"
#include "site/ui/assets.hpp"
#include "site/ui/favicon_cookies.hpp"
#include "liquidgov/platform/session.hpp"

namespace liquidgov::site {

// The map box of a page with dots (the map walker's portal arrives there): a profile /u/<name> is "user:<name>",
// as the map names people (map_rules.cpp). Any other page: "" (the walker arrives at you).
static std::string here_box_id(const std::string& page) {
    return page.rfind("/u/", 0) == 0 && page.size() > 3 ? "user:" + page.substr(3) : std::string();
}

std::string here_page_bits(const std::string& viewer, const std::string& page) {
    if (viewer.empty() || here_room_for(page).empty() || g_drop_off) return "";   // droplet hidden: not here either
    auto choice = g_store.here_choice(viewer);
    if (!choice) {
        auto btn = [&](const char* v, const char* label, const char* cls) {
            return std::string("<form class=\"inline\" method=\"POST\" action=\"/here/choice\">"
                   "<input type=\"hidden\" name=\"choice\" value=\"") + v + "\"><input type=\"hidden\" name=\"back\" value=\"" +
                   html_escape(page) + "\"><button class=\"" + cls + "\" type=\"submit\">" + label + "</button></form>";
        };
        return "<div class=\"card lg-here-ask\" id=\"here-ask\"><h2>Show yourself on profile pages?</h2>"
               "<p>People on a profile page can show up as small round pictures with their handle, moving around the "
               "page. You'd see others who said yes, and they'd see you. Your spot on the page is never saved. You can "
               "change this any time in <a href=\"/settings#here\">Settings</a>.</p>"
               "<div class=\"row\">" + btn("1", "Yes, show me", "") + btn("0", "No, keep me hidden", "ghost") + "</div></div>";
    }
    if (!*choice) return "";
    // usernames and /u/ paths are [A-Za-z0-9._-] only (valid_username), so JSON-escaped text can't end the script
    return "<script>window.LG_HERE={\"me\":\"" + json_escape(viewer) + "\",\"page\":\"" + json_escape(page) +
           "\",\"box\":\"" + json_escape(here_box_id(page)) +
           "\"};</script><script src=\"" + asset_url("walker.js") + "\" defer></script>"
           "<script src=\"" + asset_url("here.js") + "\" defer></script>"
           "<script src=\"" + asset_url("here_media.js") + "\" defer></script>";
}

std::string here_settings_card(const std::string& user) {
    auto choice = g_store.here_choice(user);
    auto radio = [&](const char* v, bool on, const char* label) {
        return std::string("<label class=\"row\" style=\"gap:.5rem;margin:.45rem 0\"><input type=\"radio\" name=\"here\" value=\"") +
               v + "\" required" + (on ? " checked" : "") + "> <span>" + label + "</span></label>";
    };
    return "<div class=\"card\" id=\"here\"><h2>Dots on profile pages</h2>"
           "<p class=\"muted\">Show yourself as a small round picture with your handle on profile pages you visit, "
           "moving around the page. You see others who chose yes; they see you. Your spot is never saved. People "
           "you blocked, or who blocked you, never see you.</p>"
           + std::string(choice ? "" : "<p class=\"warn\">You haven't chosen yet, so you're hidden.</p>") +
           "<form method=\"POST\" action=\"/here/choice\"><input type=\"hidden\" name=\"back\" value=\"/settings#here\">"
           + radio("1", choice && *choice, "Yes, show me") + radio("0", choice && !*choice, "No, keep me hidden") +
           "<button type=\"submit\">Save</button></form></div>";
}

std::string here_signup_fields() {
    return "<fieldset class=\"lg-here-signup\" style=\"border:1px solid var(--rule);border-radius:var(--rmd);padding:.6rem .9rem;margin:1rem 0 0\">"
           "<legend style=\"padding:0 .3rem;font-weight:600\">Show me on profile pages</legend>"
           "<p class=\"muted\" style=\"margin:.2rem 0\">People on a profile page can show up as small round pictures "
           "with their handle, moving around. Choose one; you can change it later in Settings.</p>"
           "<label class=\"row\" style=\"gap:.5rem\"><input type=\"radio\" name=\"here\" value=\"1\" required> <span>Yes, show me</span></label>"
           "<label class=\"row\" style=\"gap:.5rem\"><input type=\"radio\" name=\"here\" value=\"0\" required> <span>No, keep me hidden</span></label>"
           "</fieldset>";
}

}  // namespace liquidgov::site
