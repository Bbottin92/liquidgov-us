// map_links.cpp: building the links out of one map node
#include "site/features/map/map_rules.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/html.hpp"
#include "site/core/http.hpp"
#include "site/features/outside/outside.hpp"
#include "site/features/pains/pains.hpp"
#include "site/features/map/map_graph.hpp"

namespace liquidgov::site {

std::vector<GLink> map_links(const std::string& id, const std::string& viewer) {
    constexpr std::size_t kMax = 40; // per kind, newest first where it matters
    std::vector<GLink> out;
    std::set<std::string> seen;
    auto link = [&](const std::string& to, const std::string& edge) {
        if (to == id || seen.count(to)) return;
        auto n = map_gnode(to, viewer);
        if (!n) return;
        seen.insert(to);
        out.push_back({*n, edge});
    };
    auto person_groups_ok = [&](const std::string& u) { return u == viewer || g_store.map_prefs_of(u).groups; };
    auto person_comments_ok = [&](const std::string& u) { return u == viewer || g_store.map_prefs_of(u).comments; };
    auto prop_links = [&](const Proposal& p) {
        if (!p.city.empty()) link("city:" + p.city, "in");
        for (const auto& t : p.tags) link("dept:" + p.city + "|" + t, "touches");
        link("user:" + p.author, "wrote");
        for (const auto& r : g_store.proposal_replies_of(p.id))
            if (person_comments_ok(r.author)) link("user:" + r.author, "commented");
        {   // and the comments themselves, each a pool (the newest 12)
            auto rs = g_store.proposal_replies_of(p.id);
            for (std::size_t i = rs.size() > 12 ? rs.size() - 12 : 0; i < rs.size(); ++i) link("rcom:" + std::to_string(rs[i].id), "commented");
        }
    };
    auto colon = id.find(':');
    const std::string type = colon == std::string::npos ? id : id.substr(0, colon);
    const std::string rest = colon == std::string::npos ? "" : id.substr(colon + 1);

    if (id == "you") {
        if (viewer.empty()) return out;
        // A kind with nothing in it is left off; Places always has the whole site. Clockwise from the top in the order
        // of the map SPEC's mockup A (Brandon's seven kinds, then your own Problems). Events always shows, even empty
        // (Brandon 2026-11-11 4:30 PM decision 1), so people see the map has a place for events before M1.4.
        // Market and Social (map globes, Brandon 2026-11-20 "add all four now") always show too, like Events.
        for (const char* k : {"politics", "friends", "events", "market", "social", "feeds", "places", "groups", "interests",
                              "problems"}) {
            bool any = std::string(k) == "events" || std::string(k) == "market" || std::string(k) == "social";
            map_mine_links(k, viewer, [&](const std::string& to, const std::string&) {
                if (!any && to != "you" && map_gnode(to, viewer)) any = true;
            });
            if (any) link(std::string("mine:") + k, "yours");
        }
    } else if (type == "mine") {
        if (!map_gnode(id, viewer)) return out;
        link("you", "yours");
        map_mine_links(rest, viewer, link);
    } else if (type == "feed") {
        if (!map_gnode(id, viewer)) return out;
        link("mine:feeds", "yours");
        map_feed_posts(rest, viewer, 12, [&](const Post& p) { link("post:" + std::to_string(p.id), "posted"); return true; });
    } else if (type == "topic") {
        auto t = map_gnode(id, viewer);   // an article Wikipedia has; the pool leads to what the site holds about it
        if (!t) return out;
        map_topic_links(t->label, viewer, link, true);
    } else if (type == "int") {
        if (!map_gnode(id, viewer)) return out; // only your own interests
        link("mine:interests", "yours");
        map_interest_links(rest, viewer, link);
    } else if (id == "root") {
        if (!viewer.empty()) link("you", "in");
        for (const auto& cu : g_store.cities_in_use()) link("city:" + cu.key, "in");
        link("sitewide", "in");
    } else if (id == "sitewide") {
        auto props = g_store.all_proposals();
        std::reverse(props.begin(), props.end());
        std::size_t n = 0;
        for (const auto& p : props) if (p.city.empty() && n++ < kMax) link("prop:" + std::to_string(p.id), "in");
        n = 0;
        for (const auto& c : g_store.all_communities()) if (c.city.empty() && n++ < kMax) link("group:" + c.slug, "in");
    } else if (type == "city") {
        link("root", "in");
        for (const auto& c : g_store.communities_in_city(rest)) link("group:" + c.slug, "in");
        for (const auto& t : g_store.city_tags(rest)) link("dept:" + rest + "|" + t, "in");
        auto props = g_store.proposals_in_city(rest);
        std::reverse(props.begin(), props.end());
        for (std::size_t i = 0; i < props.size() && i < kMax; ++i)
            if (props[i].tags.empty()) link("prop:" + std::to_string(props[i].id), "in");
        for (const auto& u : g_store.people_listed_in_city(rest)) link("user:" + u, "lives");
    } else if (type == "group") {
        auto c = g_store.community(rest);
        if (!c) return out;
        link(c->city.empty() ? std::string("sitewide") : "city:" + city_key(c->city), "in");
        for (const auto& m : g_store.members_of(rest)) if (person_groups_ok(m)) link("user:" + m, "member");
        auto posts = g_store.posts_in(rest, kMax);
        for (const auto& p : posts) if (map_post_ok(p, viewer)) link("post:" + std::to_string(p.id), "posted");
    } else if (type == "user") {
        if (!map_person_ok(rest, viewer)) return out;
        if (person_groups_ok(rest))
            for (const auto& c : g_store.communities_of(rest)) link("group:" + c.slug, "member");
        for (const auto& cu : g_store.cities_in_use())
            if (g_store.is_city_listed(cu.key, rest)) link("city:" + cu.key, "lives");
        for (const auto& p : g_store.all_proposals()) {
            if (p.author == rest) link("prop:" + std::to_string(p.id), "wrote");
            else if (person_comments_ok(rest))
                for (const auto& r : g_store.proposal_replies_of(p.id))
                    if (r.author == rest) { link("prop:" + std::to_string(p.id), "commented"); break; }
        }
        auto posts = g_store.posts_by(rest);
        std::reverse(posts.begin(), posts.end());
        std::size_t n = 0;
        for (const auto& p : posts) if (n < kMax && map_post_ok(p, viewer)) { link("post:" + std::to_string(p.id), "posted"); ++n; }
        // Kept boxes on this person. Theirs are all visible to them. Anyone
        // else's map shows a box only after that person Flows it (map_gnode
        // also applies the block and show-me gates).
        for (const auto& p : g_store.pains_of(rest)) {
            if (!p.kept) continue;
            if (rest != viewer && !p.flowed) continue;
            link("pain:" + std::to_string(p.id), "noticed");
        }
        // Friends: you always see your own; anyone else's only when both agreed.
        for (const auto& f : g_store.friends_of(rest)) {
            const bool mine = rest == viewer || f == viewer;
            if (mine || (g_store.map_prefs_of(rest).friends && g_store.map_prefs_of(f).friends)) link("user:" + f, "friends");
        }
    } else if (type == "dept") {
        auto bar = rest.find('|');
        if (bar == std::string::npos) return out;
        const std::string key = rest.substr(0, bar), tag = rest.substr(bar + 1);
        link("city:" + key, "in");
        for (const auto& p : g_store.proposals_in_city(key))
            if (std::find(p.tags.begin(), p.tags.end(), tag) != p.tags.end()) link("prop:" + std::to_string(p.id), "touches");
    } else if (type == "prop") {
        auto n = map_gnode(id, viewer);
        if (!n) return out;
        auto p = g_store.proposal_by_id(std::stoull(rest));
        if (!p) return out;
        if (p->city.empty()) link("sitewide", "in");
        prop_links(*p);
    } else if (type == "pain") {
        if (!map_gnode(id, viewer)) return out; // private, hidden, or missing
        auto p = g_store.pain_by_id(std::stoull(rest));
        if (!p) return out;
        link("user:" + p->owner, "noticed");
        // Departments, proposals and groups stay on the owner's own view.
        if (viewer == p->owner) {
            const auto m = pain_matches(*p);
            for (const auto& [key, tag] : m.depts) link("dept:" + key + "|" + tag, "could-act");
            for (const auto& pr : m.props) link("prop:" + std::to_string(pr.id), "about");
            for (const auto& c : m.groups) link("group:" + c.slug, "working-on");
        }
        // Same subject, only for someone who Flowed it themselves. A person
        // who can see the box but did not Flow it gets no match edges.
        // Hidden people fail map_gnode and are skipped. No edge carries a count.
        if (p->kept && p->flowed && viewer_flowed_subject(viewer, p->phrase)) {
            std::set<std::string> owners;
            owners.insert(p->owner);
            std::size_t n = 0;
            for (const auto& q : g_store.flowed_with_subject(p->phrase)) {
                if (n >= 8) break;
                if (!owners.insert(q.owner).second) continue;
                const auto before = out.size();
                link("pain:" + std::to_string(q.id), "same subject");
                if (out.size() > before) ++n;
            }
        }
    } else if (type == "post") {
        auto n = map_gnode(id, viewer);
        if (!n) return out;
        auto p = g_store.post_by_id(std::stoull(rest));
        if (!p) return out;
        link("user:" + p->author, "posted");
        if (!p->community.empty()) link("group:" + p->community, "posted");
        for (const auto& g : p->extra_groups) link("group:" + g, "posted");
        if (p->repost_of_id) link("post:" + std::to_string(p->repost_of_id), "shared");
        // its comments, each a pool (the newest 12)
        auto rs = g_store.replies_of(p->id);
        for (std::size_t i = rs.size() > 12 ? rs.size() - 12 : 0; i < rs.size(); ++i) link("pcom:" + std::to_string(rs[i].id), "commented");
    } else if (type == "pcom" || type == "rcom") {
        auto n = map_gnode(id, viewer);
        if (!n) return out;
        const auto k = std::stoull(rest);
        if (type == "pcom") { if (auto r = g_store.post_reply_by_id(k)) link("post:" + std::to_string(r->post_id), "on"); }
        else if (auto r = g_store.proposal_reply_by_id(k)) link("prop:" + std::to_string(r->proposal_id), "on");
        if (!n->by.empty()) link("user:" + n->by, "wrote");
    }
    return out;
}

}  // namespace liquidgov::site
