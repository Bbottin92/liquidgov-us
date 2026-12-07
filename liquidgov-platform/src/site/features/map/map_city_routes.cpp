// map_city_routes.cpp: the city list and city pages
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

std::optional<std::string> map_routes_city(Route& r) {
    LG_ROUTE_LOCALS(r)
    if(method=="GET"&&path.rfind("/city/",0)==0&&path.size()>10&&path.compare(path.size()-4,4,"/map")==0) {
        if(!acc) return need_login();
        const std::string raw = url_decode(path.substr(6, path.size()-6-4));
        const std::string key = city_key(raw);
        if (key.empty()) return http_redir("/map");
        if (key != raw) return http_redir("/city/"+url_encode(key)+"/map");
        auto groups = g_store.communities_in_city(key);
        if (groups.empty() && g_store.proposals_in_city(key).empty())
            return http_code("404 Not Found", wrap("No map here yet", user, unread,
                "<h1>Nothing names this city yet</h1><div class=\"card\"><p><a href=\"/map\">MAINstream</a></p></div>"));
        std::string name = groups.empty() ? key : groups.front().city;
        for (const auto& cu : g_store.cities_in_use()) if (cu.key == key) { name = cu.name; break; }
        std::string html = "<p class=\"muted\"><a href=\"/map\">MAINstream</a> &rsaquo; "+html_escape(name)+"</p>"
            "<h1>"+html_escape(name)+"</h1>"
            "<p class=\"lede\">Point at a box to light up its lines. Click it to open it. "
            "<a href=\"/city/"+url_encode(key)+"\">List view</a></p>"
            + city_map_svg(key, name, user) + kCityMapStyle +
            "<p class=\"cmaplegend\"><span class=\"lg-in\">in this city</span><span class=\"lg-member\">member of</span>"
            "<span class=\"lg-touches\">touches</span><span class=\"lg-wrote\">wrote</span>"
            "<span class=\"lg-commented\">commented</span></p>"
            "<p class=\"muted\">Only people who chose to be listed here appear. A city on LiquidGov is a label, not a government.</p>";
        return pg(name+" map", html);
    }
    if(method=="GET"&&path=="/city") return http_redir("/communities"); // the city list lives on Groups
    if(method=="GET"&&path.rfind("/city/",0)==0) {
        if(!acc) return need_login();
        const std::string raw = url_decode(path.substr(6));
        const std::string key = city_key(raw);
        if (key.empty()) return http_redir("/communities");
        if (key != raw) return http_redir("/city/"+url_encode(key)); // /city/Fresno,%20CA -> /city/fresno-ca
        auto groups = g_store.communities_in_city(key);
        if (groups.empty()) {
            // Proposals and tags for a city are kept while no group names it
            // (Brandon 2026-11-06), so point to them instead of hiding them.
            const auto kept = g_store.proposals_in_city(key).size();
            std::string kept_html;
            if (kept > 0) {
                kept_html = "<p>"+std::to_string(kept)+(kept==1?" proposal is":" proposals are")+
                    " still about this city. <a href=\"/proposals?city="+url_encode(key)+"\">See "+
                    (kept==1?"it":"them")+"</a>. They show here again once a group names the city.</p>";
            }
            return http_code(kept > 0 ? "200 OK" : "404 Not Found", wrap("No groups here yet", user, unread,
                "<h1>No groups name this city yet</h1><div class=\"card\">"
                "<p>Anyone can start one. Give it a city when you do, and it shows up here.</p>"+kept_html+
                "<p><a href=\"/communities\">Groups</a></p></div>"));
        }
        std::string name = groups.front().city;
        for (const auto& cu : g_store.cities_in_use()) if (cu.key == key) { name = cu.name; break; }
        std::set<std::string> people;
        for (const auto& c : groups) for (const auto& m : g_store.members_of(c.slug)) people.insert(m);
        std::string html = "<h1>"+html_escape(name)+"</h1>"
            "<p class=\"lede\">People here started these groups. A city on LiquidGov is a label, not a government.</p>"
            "<p><a href=\"/city/"+url_encode(key)+"/map\">Map view</a> &middot; <a href=\"/map\">MAINstream</a></p>"
            + flash_error(qs) +
            "<p class=\"muted\">"+std::to_string(groups.size())+(groups.size()==1?" group":" groups")+" &middot; "+
            std::to_string(people.size())+(people.size()==1?" person":" people")+" in them</p>"
            "<div class=\"card\"><ul class=\"plain\">";
        for (const auto& c : groups) {
            const auto members = g_store.members_of(c.slug).size();
            html += "<li style=\"margin:.6rem 0\"><a href=\"/c/"+html_escape(c.slug)+"\"><strong>"+html_escape(c.name)+"</strong></a> "
                    "<span class=\"muted\">/"+html_escape(c.slug)+" &middot; "+html_escape(category_label(c.category))+
                    (c.subcategory.empty() ? std::string() : " &middot; "+html_escape(c.subcategory))+" &middot; "+
                    std::to_string(members)+(members==1?" member":" members")+
                    (g_store.is_member(c.slug, user) ? " &middot; you're in" : "")+"</span>"+
                    (c.about.empty() ? std::string() : "<p class=\"muted\">"+html_escape(c.about)+"</p>")+"</li>";
        }
        html += "</ul></div>";
        {
            const auto tags = g_store.city_tags(key);
            bool viewer_in_city = false;
            for (const auto& c : groups) if (g_store.is_member(c.slug, user)) { viewer_in_city = true; break; }
            html += "<div class=\"card\"><h2>Departments and councils</h2>"
                    "<p class=\"muted\">Named by people in this city's groups. A proposal can say which ones it touches. "
                    "Nothing here is sent to the city.</p>";
            if (viewer_in_city) {
                html += "<form method=\"POST\" action=\"/city/"+url_encode(key)+"/tag\">"
                        "<label>Add one</label><div class=\"row\">"
                        "<input name=\"tag\" maxlength=\"80\" required placeholder=\"Parks, city council\">"
                        "<button>Add</button></div></form>";
            } else {
                html += "<p class=\"muted\">Join a group in this city to add one.</p>";
            }
            if (tags.empty()) html += "<p class=\"empty\">None named yet.</p>";
            else {
                html += "<ul class=\"plain\">";
                for (const auto& tag : tags) html += "<li>"+html_escape(tag)+"</li>";
                html += "</ul>";
            }
            html += "</div>";

            auto city_props = g_store.proposals_in_city(key);
            std::reverse(city_props.begin(), city_props.end());
            const std::string back = "/city/"+url_encode(key);
            html += "<div class=\"card\"><h2>Proposals</h2>"
                    "<p class=\"muted\">Unofficial straw poll. Discussion only. Nothing is sent to the city.</p>";
            if (city_props.empty()) html += "<p class=\"empty\">None for this city yet.</p>";
            else {
                auto carries = [](const Proposal& p, const std::string& tag) {
                    for (const auto& have : p.tags) if (have == tag) return true;
                    return false;
                };
                for (const auto& tag : tags) {
                    std::vector<Proposal> bucket;
                    for (const auto& p : city_props) if (carries(p, tag)) bucket.push_back(p);
                    if (bucket.empty()) continue;
                    html += "<h3>"+html_escape(tag)+"</h3>";
                    for (const auto& p : bucket) html += proposal_block(p, user, back);
                }
                std::vector<Proposal> untagged;
                for (const auto& p : city_props) if (p.tags.empty()) untagged.push_back(p);
                if (!untagged.empty()) {
                    html += "<h3>Not tagged</h3>";
                    for (const auto& p : untagged) html += proposal_block(p, user, back);
                }
            }
            html += "<p><a href=\"/proposals?city="+url_encode(key)+"\">Open a proposal for this city</a></p></div>";
        }
        html += "<div class=\"card\"><h2>People here</h2>"
                "<p class=\"muted\">People in these groups who chose to be listed. Nobody is listed unless they ask.</p>";
        bool viewer_in = false;
        for (const auto& c : groups) if (g_store.is_member(c.slug, user)) { viewer_in = true; break; }
        if (viewer_in) {
            const bool listed = g_store.is_city_listed(key, user);
            html += "<form method=\"POST\" action=\"/city/"+url_encode(key)+"/list\" style=\"margin:.4rem 0\">"
                    "<input type=\"hidden\" name=\"on\" value=\""+std::string(listed ? "0" : "1")+"\">"
                    "<button>"+std::string(listed ? "Stop listing me" : "List me here")+"</button></form>";
        } else {
            html += "<p class=\"muted\">Join a group in this city to be listed here.</p>";
        }
        auto listed = g_store.people_listed_in_city(key);
        if (listed.empty()) html += "<p class=\"empty\">Nobody has chosen to be listed yet.</p>";
        else {
            html += "<ul class=\"plain\">";
            for (const auto& name : listed) {
                if (name != user && (g_store.is_blocked(user, name) || g_store.is_blocked(name, user))) continue;
                html += "<li class=\"who\" style=\"margin:.4rem 0\">"+portrait_tag(name, "sm")+
                        "<div><a href=\"/u/"+html_escape(name)+"\">"+html_escape(name)+"</a>";
                if (name == user) html += " <span class=\"muted\">you</span>";
                else if (g_store.are_friends(user, name)) html += " <span class=\"muted\">Friends</span>";
                else {
                    html += "<form class=\"inline\" method=\"POST\" action=\"/friends\">"
                            "<input type=\"hidden\" name=\"who\" value=\""+html_escape(name)+"\">"
                            "<input type=\"hidden\" name=\"next\" value=\""+html_escape("/city/"+url_encode(key))+"\">"
                            "<button type=\"submit\">Add friend</button></form>";
                }
                html += "</div></li>";
            }
            html += "</ul>";
        }
        html += "</div><div class=\"card\"><p><a href=\"/communities?city="+url_encode(name)+"\">Start a group in "+
                html_escape(name)+"</a></p><p class=\"muted\">Anyone can start one. There's no minimum size.</p></div>";
        return pg(name, html);
    }

    if (method=="POST" && path.rfind("/city/", 0)==0 && path.size() > 11
        && path.compare(path.size()-5, 5, "/list")==0) {
        if (!acc) return need_login();
        const std::string raw = url_decode(path.substr(6, path.size() - 6 - 5));
        const std::string key = city_key(raw);
        if (key.empty()) return http_redir("/communities");
        const bool on = parse_form(body)["on"] != "0";
        if (!g_store.set_city_listed(key, user, on))
            return http_redir("/city/"+url_encode(key)+"?err=list");
        return http_redir("/city/"+url_encode(key));
    }

    if (method=="POST" && path.rfind("/city/", 0)==0 && path.size() > 10
        && path.compare(path.size()-4, 4, "/tag")==0) {
        if (!acc) return need_login();
        const std::string raw = url_decode(path.substr(6, path.size() - 6 - 4));
        const std::string key = city_key(raw);
        if (key.empty()) return http_redir("/communities");
        const std::string dest = "/city/"+url_encode(key);
        if (!g_store.in_city(key, user)) return http_redir(dest+"?err=ctag");
        if (!g_store.add_city_tag(key, user, parse_form(body)["tag"]))
            return http_redir(dest+"?err=ctagname");
        return http_redir(dest);
    }
    return std::nullopt;
}

}  // namespace liquidgov::site
