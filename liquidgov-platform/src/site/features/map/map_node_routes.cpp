// map_node_routes.cpp: a pain page, map instance css, search and one node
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

namespace {
// Spatial step 10: instance id -> the admin's CSS. Only touched inside route handlers, which run under g_mu.
std::map<std::string, std::string>& instance_css() { static std::map<std::string, std::string> m; return m; }
// the node's JSON with its instance CSS added as "css" (checked again here: stored text is never trusted blind)
std::string with_instance_css(std::string node_json, const std::string& id) {
    auto it = instance_css().find(id);
    if (it == instance_css().end() || node_json.empty() || node_json.back() != '}' || !sanitize_author_css(it->second).ok) return node_json;
    node_json.pop_back();
    return node_json + ",\"css\":\"" + json_escape(it->second) + "\"}";
}
}  // namespace

std::optional<std::string> map_routes_node(Route& r) {
    LG_ROUTE_LOCALS(r)
    // One flowed subject. The owner is sent back to their private list.
    // Anyone else sees the phrase and who flowed it, and only when that
    // person is visible to them. A Still box looks the same as a missing one.
    if(method=="GET"&&path.rfind("/pain/",0)==0&&path.size()>6&&path.find('/',6)==std::string::npos) {
        if(!acc) return need_login();
        std::uint64_t id = 0;
        const std::string digits = path.substr(6);
        if (digits.size() <= 19 && digits.find_first_not_of("0123456789") == std::string::npos)
            try { id = std::stoull(digits); } catch (...) { id = 0; }
        auto p = id ? g_store.pain_by_id(id) : std::nullopt;
        auto missing = [&]() {
            return http_code("404 Not Found", wrap("Not found", user, unread,
                "<div class=\"card\"><p>No such subject.</p></div>"));
        };
        if (!p) return missing();
        if (p->owner == user) return http_redir("/problems#pain" + std::to_string(p->id));
        if (!p->kept || !p->flowed || !map_person_ok(p->owner, user)) return missing();
        const std::string eyebrow = p->kind == "wish" ? std::string("Want") : std::string("Problem");
        std::string html = "<div class=\"card\"><span class=\"eyebrow\">" + eyebrow +
            "</span><h1 style=\"margin:.1rem 0\">" + html_escape(p->phrase) + "</h1>"
            "<p>Flowed by <a href=\"/u/" + html_escape(p->owner) + "\">" + html_escape(p->owner) + "</a>.</p>";
        html += also_flowed_html(subject_matches(user, *p));
        html += "<p class=\"muted\">This is the subject they chose to show.</p>"
            "<p><a href=\"/map?focus=pain:" + std::to_string(p->id) + "\">See it on the map</a></p></div>";
        return pg(p->phrase, html);
    }
    // Spatial step 10: an admin's CSS for an instance (a map box), shown only while a droplet is Inside it. One operator-only
    // edit path: id = a box on the map, css = the CSS ("" clears it). It must pass the same filter as profile CSS
    // (sanitize_author_css: no scripts or loads, no escapes, braces balanced) and is checked again on every delivery.
    // Kept in memory (gone at a restart): a stored record would be a store-format change.
    if(method=="POST"&&path=="/map/instance-css") {
        if(!acc) return http_raw("401 Unauthorized","application/json; charset=utf-8","{\"error\":\"login\"}");
        if(!is_operator(user)) return http_raw("403 Forbidden","application/json; charset=utf-8","{\"error\":\"operators only\"}");
        auto f = parse_form(body);
        const std::string id = f["id"], css = f["css"];
        if (id.empty() || id.size() > 64 || !map_gnode(id, user))
            return http_raw("404 Not Found","application/json; charset=utf-8","{\"error\":\"not a box on the map\"}");
        if (css.size() > 4000) return http_raw("400 Bad Request","application/json; charset=utf-8","{\"error\":\"too long\"}");
        if (css.empty()) { instance_css().erase(id); return http_raw("200 OK","application/json; charset=utf-8","{\"ok\":true,\"css\":false}"); }
        const auto check = sanitize_author_css(css);
        if (!check.ok) return http_raw("400 Bad Request","application/json; charset=utf-8","{\"error\":\"" + json_escape(check.code) + "\"}");
        instance_css()[id] = css;
        return http_raw("200 OK","application/json; charset=utf-8","{\"ok\":true,\"css\":true}");
    }
    // One box and its connections, as JSON, for assets/lgmap.js.
    // Search on the map (Brandon 2026-11-15: "there should be a search bar at the top where you can search for stuff"):
    // then words in posts, comments and your messages, and dates and times (map_search.cpp). tz: the searcher's offset
    // from UTC in minutes east, so "yesterday" and "3pm" are their own.
    if(method=="GET"&&path=="/map/search") {
        if(!acc) return http_raw("401 Unauthorized","application/json; charset=utf-8","{\"error\":\"login\"}");
        int tz = 0;
        try { tz = qs.count("tz") ? std::stoi(qs.at("tz")) : 0; } catch (...) { tz = 0; }
        return http_raw("200 OK","application/json; charset=utf-8",
                        map_search_json(user, qs.count("q") ? qs.at("q") : std::string(), tz), "Cache-Control: no-store\r\n");
    }
    if(method=="GET"&&path=="/map/node") {
        if(!acc) return http_raw("401 Unauthorized","application/json; charset=utf-8","{\"error\":\"login\"}");
        const std::string id = qs.count("n") ? qs.at("n") : std::string("root");
        auto n = map_gnode(id, user);
        if (!n) return http_raw("404 Not Found","application/json; charset=utf-8","{\"error\":\"not found\"}");
        const MapCtx ctx = map_ctx(user); // relevance colours, for this viewer only
        map_add_sub(*n, user);
        outside_fill_interest(*n);   // an interest of yours with a Wikipedia article carries its short summary (outside.hpp)
        std::string out = "{\"node\":" + with_instance_css(map_node_json(*n, map_relevance(*n, ctx)), id) + ",\"links\":[";
        bool first = true;
        auto linked = map_links(id, user);
        outside_fill_interests(linked);   // your interest boxes carry their Wikipedia summaries when the list is drawn
        for (auto l : linked) {
            if (!first) out += ",";
            first = false;
            map_add_sub(l.to, user);
            out += "{\"node\":" + with_instance_css(map_node_json(l.to, map_relevance(l.to, ctx)), l.to.id) + ",\"edge\":\"" + json_escape(l.edge) + "\"}";
        }
        out += "]}";
        return http_raw("200 OK","application/json; charset=utf-8", out, "Cache-Control: no-store\r\n");
    }
    return std::nullopt;
}

}  // namespace liquidgov::site
