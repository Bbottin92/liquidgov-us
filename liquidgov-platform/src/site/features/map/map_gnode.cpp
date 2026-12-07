// map_gnode.cpp: building one node of the map graph
#include "site/features/map/map_rules.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/html.hpp"
#include "site/core/http.hpp"
#include "site/features/outside/outside.hpp"
#include "site/features/pains/pains.hpp"
#include "site/features/map/map_graph.hpp"

namespace liquidgov::site {

std::optional<GNode> map_gnode(const std::string& id, const std::string& viewer) {
    auto colon = id.find(':');
    const std::string type = colon == std::string::npos ? id : id.substr(0, colon);
    const std::string rest = colon == std::string::npos ? "" : id.substr(colon + 1);
    auto as_u64 = [](const std::string& s) -> std::optional<std::uint64_t> {
        if (s.empty() || s.size() > 19) return std::nullopt;
        for (char c : s) if (c < '0' || c > '9') return std::nullopt;
        return std::stoull(s);
    };
    if (id == "root") return GNode{"root", "MAINstream", "root", ""};
    if (id == "sitewide") return GNode{"sitewide", "Sitewide", "sitewide", "/proposals"};
    // M1.1 (Brandon 2026-11-10): the signed-in map starts at you, and its first ring is kinds of connection. Both are
    // the viewer's own, derived at read time (no record type); "you" is always the person asking, never anyone else.
    if (id == "you") {
        if (viewer.empty()) return std::nullopt;
        return GNode{"you", viewer, "you", "/u/" + url_encode(viewer)};
    }
    if (type == "mine") {
        if (viewer.empty()) return std::nullopt;
        // Map globes (Brandon 2026-11-20): Friends, Events, Market and Social each hold a globe that opens their
        // street-map page /globe/<kind> (the pool's page symbol is drawn as a globe, lgmap.js).
        if (rest == "friends") return GNode{id, "Friends", "mine", "/globe/friends"};
        if (rest == "groups") return GNode{id, "Groups", "mine", "/communities"};
        if (rest == "places") return GNode{id, "Places", "mine", ""};
        if (rest == "politics") return GNode{id, "Politics", "mine", "/proposals"};
        if (rest == "problems") return GNode{id, "Problems", "mine", "/problems"};
        // map SPEC phase 1 (Brandon 2026-11-11): Events stays empty until M1.4 (shown anyway, "None yet"), Feeds
        // (never Drawings), Interests from your profile
        if (rest == "events") return GNode{id, "Events", "mine", "/globe/events"};
        if (rest == "market") return GNode{id, "Market", "mine", "/globe/market"};
        if (rest == "social") return GNode{id, "Social", "mine", "/globe/social"};
        if (rest == "feeds") return GNode{id, "Feeds", "mine", "/feed"};
        if (rest == "interests") return GNode{id, "Interests", "mine", "/me"};
        return std::nullopt;
    }
    if (type == "topic") {   // any topic with a Wikipedia article (features/outside); a made-up one is simply not found
        GNode g;
        if (outside_topic(rest, g)) return g;
        return std::nullopt;
    }
    if (type == "int") { // one of YOUR interests; anyone else asking for it gets nothing
        if (viewer.empty()) return std::nullopt;
        for (const auto& i : map_interests_of(viewer))
            if (i.key == rest) return GNode{id, i.label, "interest", ""};
        return std::nullopt;
    }
    if (type == "feed") { // one of your feeds; its posts are what you may see anyway (map_post_ok)
        if (viewer.empty()) return std::nullopt;
        if (rest == "friends") return GNode{id, "Friends' posts", "feed", "/feed"};
        if (rest == "groups") return GNode{id, "Your groups' posts", "feed", "/feed"};
        if (rest == "anybody-near") return GNode{id, "Posts near you", "feed", "/feed"};
        if (rest == "mine") return GNode{id, "Your posts", "feed", "/u/" + url_encode(viewer)};
        return std::nullopt;
    }
    if (type == "city") {
        if (rest.empty() || city_key(rest) != rest) return std::nullopt;
        std::string name;
        for (const auto& cu : g_store.cities_in_use()) if (cu.key == rest) name = cu.name;
        if (name.empty() && g_store.proposals_in_city(rest).empty()) return std::nullopt;
        return GNode{id, name.empty() ? rest : name, "city", "/city/" + url_encode(rest)};
    }
    if (type == "group") {
        auto c = g_store.community(rest);
        if (!c) return std::nullopt;
        return GNode{id, c->name, "group", "/c/" + url_encode(c->slug)};
    }
    if (type == "user") {
        if (!map_person_ok(rest, viewer)) return std::nullopt;
        // the name they show (Brandon 2026-11-16: "theres nowhere for people to type in their actual name"); the handle stays
        // as the second line so two people with the same name can be told apart
        const std::string shown = g_store.profile_of(rest).display_name;
        GNode g{id, shown.empty() ? rest : shown, "person", "/u/" + url_encode(rest)};
        if (!shown.empty() && shown != rest) g.sub = "@" + rest;
        return g;
    }
    if (type == "dept") {
        auto bar = rest.find('|');
        if (bar == std::string::npos) return std::nullopt;
        const std::string key = rest.substr(0, bar), tag = rest.substr(bar + 1);
        for (const auto& t : g_store.city_tags(key))
            if (t == tag) return GNode{id, tag, "dept", "/proposals?city=" + url_encode(key)};
        return std::nullopt;
    }
    if (type == "prop") {
        auto n = as_u64(rest);
        if (!n) return std::nullopt;
        auto p = g_store.proposal_by_id(*n);
        if (!p) return std::nullopt;
        return GNode{id, p->title, "prop", "/proposals?id=" + std::to_string(p->id), "", p->body, p->author, p->ts};
    }
    // A comment is a pool of its own (Brandon 2026-11-16): pcom:<id> on a post, rcom:<id> on a proposal. Shown to whoever
    // may see the post (map_post_ok; proposals are public), minus a commenter blocked either way with the viewer.
    if (type == "pcom" || type == "rcom") {
        auto n = as_u64(rest);
        if (!n) return std::nullopt;
        std::string text, author, page;
        std::int64_t ts = 0;
        if (type == "pcom") {
            auto r = g_store.post_reply_by_id(*n);
            if (!r) return std::nullopt;
            auto post = g_store.post_by_id(r->post_id);
            if (!post || !map_post_ok(*post, viewer)) return std::nullopt;
            text = r->text; author = r->author; ts = r->ts; page = "/post/" + std::to_string(post->id);
        } else {
            auto r = g_store.proposal_reply_by_id(*n);
            if (!r || !g_store.proposal_by_id(r->proposal_id)) return std::nullopt;
            text = r->text; author = r->author; ts = r->ts; page = "/proposals?id=" + std::to_string(r->proposal_id);
        }
        if (author != viewer && (g_store.is_blocked(viewer, author) || g_store.is_blocked(author, viewer))) return std::nullopt;
        std::string label = text;
        for (char& ch : label) if (ch == '\n' || ch == '\r' || ch == '\t') ch = ' ';
        return GNode{id, label, "comment", page, "", text, author, ts};
    }
    if (type == "pain") { // a kept wish or pain point. Private until its owner Flows it.
        auto n = as_u64(rest);
        if (!n || viewer.empty()) return std::nullopt;
        auto p = g_store.pain_by_id(*n);
        if (!p || !p->kept) return std::nullopt;
        if (p->owner == viewer)
            return GNode{id, p->phrase, "pain", "/problems#pain" + std::to_string(p->id)};
        // Other people see the subject only. The href is not the owner's list.
        if (!p->flowed || !map_person_ok(p->owner, viewer)) return std::nullopt;
        return GNode{id, p->phrase, "pain", "/pain/" + std::to_string(p->id)};
    }
    if (type == "post") {
        auto n = as_u64(rest);
        if (!n) return std::nullopt;
        auto p = g_store.post_by_id(*n);
        if (!p || !map_post_ok(*p, viewer)) return std::nullopt;
        std::string label = p->text.empty() ? "(attachment)" : p->text;
        for (char& ch : label) if (ch == '\n' || ch == '\r' || ch == '\t') ch = ' ';
        return GNode{id, label, "post", "/post/" + std::to_string(p->id), "", p->text, p->author, p->ts};
    }
    return std::nullopt;
}

// The items under one of your kind boxes (defined after map_ctx, which it uses).

// The posts of one of your feeds, newest first, at most `limit`, each one you may see (map_post_ok). emit returns false
// to stop early. Defined after map_ctx (Near you uses your cities).

// The groups, proposals and people under one of your interests (defined after map_ctx).

}  // namespace liquidgov::site
