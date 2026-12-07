#include "site/features/map/map_routes.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/html.hpp"
#include "site/core/http.hpp"
#include "site/core/names_categories.hpp"
#include "site/core/text.hpp"
#include "site/features/feed/composer.hpp"
#include "site/features/map/map_graph.hpp"
#include "site/features/map/map_page.hpp"
#include "site/features/map/map_rules.hpp"
#include "site/features/map/map_search.hpp"
#include "site/features/map/map_svg.hpp"
#include "site/features/outside/outside.hpp"
#include "site/features/pains/pains.hpp"
#include "site/features/profile/profile_css.hpp"
#include "site/features/profile/portrait.hpp"
#include "site/features/proposals/proposals.hpp"
#include "site/ui/assets.hpp"
#include "site/ui/wrap.hpp"

namespace liquidgov::site {

std::optional<std::string> map_routes_pages(Route& r) {
    LG_ROUTE_LOCALS(r)
    // /city/<key>: every group that names this city (city proposals build
    // plan, slice 1). A city is a label people chose, not an AVND locality.
    // Map view (slice 6): /map is the MAINstream; /city/<key>/map is one city's branch.
    if(method=="GET"&&path=="/map") {
        if(!acc) return need_login();
        // Interactive map (assets/lgmap.js): click a box and its connections
        // grow out of it; its page opens in the field on the right, which can
        // fill the window; MAINstream shrinks it back. <noscript> keeps the
        // plain drawing for browsers without JavaScript.
        std::string focus;
        if (qs.count("focus") && map_gnode(qs.at("focus"), user)) focus = qs.at("focus");
        return pg("Map", map_page_body(user, focus));
    }
    // Your own wishes and pain points. Owner only; nobody else has a way in.
    if(method=="GET"&&path=="/problems") {
        if(!acc) return need_login();
        const bool on = g_store.map_prefs_of(user).pains;
        std::string html = "<h1>Your problems and solutions</h1>"
            "<p class=\"lede\">Things you said you wish for or are tired of, so you can find what and who could help. "
            "Only you can see this page. Flow puts one kept subject on the map for people who can see you. "
            "Flowing it also shows you who else Flowed that same subject.</p>";
        const bool looked_none = on && qs.count("looked") && qs.at("looked") == "none";
        if (!on) html += "<div class=\"card\"><p>This is turned off, so nothing is being noticed. "
                         "<a href=\"/settings#map-privacy\">Turn it on in Settings</a>.</p></div>";
        else {
            html += "<p class=\"muted\">It reads your new posts, proposals, proposal comments, and messages you sent. "
                    "<a href=\"/settings#map-privacy\">Change this</a></p>";
            html += "<form method=\"POST\" action=\"/problems/look\">"
                    "<button type=\"submit\">Look at what I've written</button></form>";
            html += "<p class=\"muted\">This reads posts, proposals, proposal comments, and messages you already wrote. "
                    "Each one is offered here as Keep or Forget before it is a box. "
                    "Friends posts, group posts, and messages stay on your map only. "
                    "It does not read the other person's messages, or reposts.</p>";
            if (looked_none) html += "<p class=\"muted\">Nothing new in what you've written.</p>";
        }
        auto all = g_store.pains_of(user);
        auto source_link = [](const PainPoint& p) -> std::string {
            auto post_href = [](const std::string& source, std::size_t skip, const char* label) {
                return " <a class=\"muted\" href=\"/post/" + html_escape(source.substr(skip)) + "\">" + label + "</a>";
            };
            if (p.source.rfind("post:", 0) == 0) return post_href(p.source, 5, "from your post");
            if (p.source.rfind("fpost:", 0) == 0) return post_href(p.source, 6, "from a friends post");
            if (p.source.rfind("gpost:", 0) == 0) return post_href(p.source, 6, "from a group post");
            if (p.source.rfind("prop:", 0) == 0) return " <a class=\"muted\" href=\"/proposals?id=" + html_escape(p.source.substr(5)) + "\">from your proposal</a>";
            if (p.source.rfind("mail:", 0) == 0) return " <span class=\"muted\">from a message you sent</span>";
            if (p.source.rfind("gmsg:", 0) == 0) return " <span class=\"muted\">from a group message you sent</span>";
            return " <span class=\"muted\">from your comment</span>";
        };
        auto label = [](const PainPoint& p) { return std::string(p.kind == "wish" ? "Want" : "Problem"); };
        auto button = [](const char* action, std::uint64_t id, const char* text, bool ghost) {
            return std::string("<form method=\"POST\" action=\"/problems/") + action + "\" style=\"display:inline\">"
                   "<input type=\"hidden\" name=\"id\" value=\"" + std::to_string(id) + "\"><button" +
                   (ghost ? " class=\"ghost\"" : "") + ">" + text + "</button></form> ";
        };
        std::string sugg, kept;
        for (const auto& p : all) {
            if (!p.kept) {
                sugg += "<li style=\"margin:.6rem 0\"><span class=\"eyebrow\">" + label(p) + "</span> <strong>" +
                        html_escape(p.phrase) + "</strong>" + source_link(p) + "<div style=\"margin-top:.3rem\">" +
                        button("keep", p.id, "Keep", false) + button("forget", p.id, "Forget", true) + "</div></li>";
                continue;
            }
            const auto m = pain_matches(p);
            std::string body;
            if (!m.depts.empty()) {
                body += "<p class=\"muted\" style=\"margin:.4rem 0 .1rem\">Who could act</p><p>";
                for (const auto& [key, tag] : m.depts)
                    body += "<a class=\"chip\" href=\"/proposals?city=" + url_encode(key) + "\">" + html_escape(tag) + "</a> ";
                body += "</p>";
            }
            if (!m.props.empty()) {
                body += "<p class=\"muted\" style=\"margin:.4rem 0 .1rem\">Proposals about it</p><ul class=\"plain\">";
                for (const auto& pr : m.props)
                    body += "<li><a href=\"/proposals?id=" + std::to_string(pr.id) + "\">" + html_escape(pr.title) + "</a></li>";
                body += "</ul>";
            }
            if (!m.groups.empty()) {
                body += "<p class=\"muted\" style=\"margin:.4rem 0 .1rem\">Groups working on it</p><p>";
                for (const auto& c : m.groups)
                    body += "<a class=\"chip\" href=\"/c/" + url_encode(c.slug) + "\">" + html_escape(c.name) + "</a> ";
                body += "</p>";
            }
            if (body.empty()) body = "<p class=\"muted\">No possible solutions on the site yet. You could start one.</p>";
            else body = "<p class=\"eyebrow\" style=\"margin-top:.6rem\">Possible solutions</p>" + body;
            const std::string start = "/proposals?title=" + url_encode(p.phrase) +
                                      (m.city_key.empty() ? std::string() : "&city=" + url_encode(m.city_key)) + "#new";
            const bool shareable = pain_can_flow(p.source);
            const std::string flow_note = !shareable
                ? std::string("This stays on your map. Other people do not see it.")
                : p.flowed
                    ? std::string("This subject is on the map for people who can see you.")
                    : std::string("Flow puts this subject on the map for people who can see you.");
            const std::string flow_btn = !shareable ? std::string()
                : p.flowed ? button("still", p.id, "Still", true)
                           : button("flow", p.id, "Flow", false);
            const std::string also = also_flowed_html(subject_matches(user, p));
            kept += "<div class=\"card\" id=\"pain" + std::to_string(p.id) + "\"><span class=\"eyebrow\">" + label(p) +
                    "</span><h3 style=\"margin:.1rem 0\">" + html_escape(p.phrase) + "</h3>" + source_link(p) + body +
                    "<p style=\"margin-top:.6rem\"><a href=\"" + html_escape(start) + "\">Start a proposal about this</a> &middot; "
                    "<a href=\"/map?focus=pain:" + std::to_string(p.id) + "\">See it on your map</a></p>" +
                    "<p class=\"muted\">" + flow_note + "</p>" + also +
                    flow_btn + button("forget", p.id, "Forget", true) + "</div>";
        }
        if (!sugg.empty())
            html += "<div class=\"card\"><h2>Noticed</h2><p class=\"muted\">Keep the ones that are real. "
                    "Ones you don't keep disappear after 30 days.</p><ul class=\"plain\">" + sugg + "</ul></div>";
        if (!kept.empty()) html += "<h2>Kept</h2>" + kept;
        if (all.empty() && on && !looked_none)
            html += "<div class=\"card\"><p class=\"empty\">Nothing yet.</p><p class=\"muted\">When you write something like "
                    "&ldquo;I wish the buses ran later&rdquo; in a public post, a proposal or a comment, it shows up here.</p></div>";
        return pg("Problems and solutions", html);
    }
    if(method=="POST"&&(path=="/problems/keep"||path=="/problems/forget"||path=="/problems/flow"||path=="/problems/still")) {
        if(!acc) return need_login();
        auto f = parse_form(body);
        std::uint64_t id = 0;
        const std::string raw = f["id"];
        if (!raw.empty() && raw.size() <= 19 && raw.find_first_not_of("0123456789") == std::string::npos)
            try { id = std::stoull(raw); } catch (...) { id = 0; }
        // Owner-only checks live in the store; someone else's id just does nothing.
        if (id && path == "/problems/keep") g_store.keep_pain(user, id);
        else if (id && path == "/problems/forget") g_store.forget_pain(user, id);
        else if (id && path == "/problems/flow") {
            auto owned = g_store.pain_by_id(id);
            if (owned && owned->owner == user && pain_can_flow(owned->source)) g_store.flow_pain(user, id, true);
        }
        else if (id && path == "/problems/still") g_store.flow_pain(user, id, false);
        const bool stay = id && path != "/problems/forget";
        return http_redir(stay ? "/problems#pain" + std::to_string(id) : std::string("/problems"));
    }
    // Older public writing, only when this person asks. Same Keep/Forget
    // suggestions as a new post. A switch that is off reads nothing.
    if(method=="POST"&&path=="/problems/look") {
        if(!acc) return need_login();
        const int added = look_public_words(user);
        if (added < 0 || added > 0) return http_redir("/problems");
        return http_redir("/problems?looked=none");
    }
    return std::nullopt;
}

std::optional<std::string> map_routes(Route& r) {
    if (auto o = map_routes_pages(r)) return o;
    if (auto o = map_routes_node(r)) return o;
    if (auto o = map_routes_city(r)) return o;
    return std::nullopt;
}

}  // namespace liquidgov::site
