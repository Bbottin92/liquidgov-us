// feed_mix.cpp: the Unfamiliar-posts mix-in: which tabs take it, how often, and its settings menu
#include "site/features/feed/feed_mix.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/html.hpp"
#include "site/core/http.hpp"
#include "site/core/multipart.hpp"
#include "site/features/feed/composer.hpp"
#include "site/features/feed/post_block.hpp"
#include "site/features/map/map_rules.hpp"
#include "site/features/pains/pains.hpp"
#include "site/ui/favicon_cookies.hpp"
#include "site/ui/wrap.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <vector>

namespace liquidgov::site {

// Mix-in (feed filters slice 5, Brandon 2026-11-20): the tabs Unfamiliar posts may be mixed into (not Unread, which
// is about what is new, nor Unfamiliar itself), and how often for one tab: its own choice, else the usual one, except
// Friends, which stays off unless chosen on that tab ("people I chose").
bool mixable_view(const std::string& v) {
    return v == "all" || v == "friends" || v == "committees" || v == "discussed" || v == "friendsfirst";
}
int mix_every_for(const FeedMix& m, const std::string& view) {
    if (!mixable_view(view)) return 0;
    const auto it = m.per_view.find(view);
    if (it != m.per_view.end()) return it->second;
    return view == "friends" ? 0 : m.every;
}
std::string mix_name(int every) {
    return every == 10 ? "Rarely" : every == 5 ? "Sometimes" : every == 3 ? "Often" : "Off";
}
// The feed's corner menu: the usual setting, and this tab's own.
std::string mix_menu(const FeedMix& m, const std::string& view) {
    auto opts = [](int chosen, bool with_usual, bool usual_chosen, const std::string& usual_label) {
        std::string o;
        if (with_usual)
            o += "<option value=\"usual\"" + std::string(usual_chosen ? " selected" : "") + ">" + usual_label + "</option>";
        for (int v : {0, 10, 5, 3}) {
            const std::string label = v == 0 ? "Off" : mix_name(v) + " (1 post in " + std::to_string(v) + ")";
            o += "<option value=\"" + std::to_string(v) + "\"" + (!usual_chosen && chosen == v ? " selected" : "") + ">" +
                 label + "</option>";
        }
        return o;
    };
    std::string html = "<details class=\"feedmix\"><summary>Mix-in: " + mix_name(mix_every_for(m, view)) + "</summary>"
        "<form method=\"POST\" action=\"/feed/mix\"><input type=\"hidden\" name=\"view\" value=\"" + html_escape(view) + "\">"
        "<p class=\"muted\">Now and then, a post from outside your circle (people you haven't met, groups you're not in) "
        "is mixed in, with a line saying why. Worked out from your own activity only.</p>"
        "<label for=\"mixevery\">Usually</label><select id=\"mixevery\" name=\"every\">" + opts(m.every, false, false, "") + "</select>";
    if (mixable_view(view)) {
        const auto it = m.per_view.find(view);
        html += "<label for=\"mixtab\">On this tab</label><select id=\"mixtab\" name=\"tab_every\">" +
            opts(it == m.per_view.end() ? 0 : it->second, true, it == m.per_view.end(),
                 view == "friends" ? "Off unless chosen here (Friends)" : "Same as usual") + "</select>";
    }
    return html + "<button type=\"submit\">Save</button></form></details>";
}

}  // namespace liquidgov::site
