// map_rules.cpp: who may see whom and which posts show on the map
#include "site/features/map/map_rules.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/html.hpp"
#include "site/core/http.hpp"
#include "site/features/outside/outside.hpp"
#include "site/features/pains/pains.hpp"
#include "site/features/map/map_graph.hpp"

namespace liquidgov::site {

// ---- Map privacy rules, shared by every map view ------------------------
// May `viewer` see person `u` as a box on the map? Never someone blocked
// either way; never someone who turned "Show me on the map" off or whose
// profile is hidden from this viewer. You always see yourself.
bool map_person_ok(const std::string& u, const std::string& viewer) {
    if (u.empty()) return false;
    if (u == viewer) return true;
    if (!g_store.find_by_username(u)) return false; // deleted account
    if (!viewer.empty() && (g_store.is_blocked(viewer, u) || g_store.is_blocked(u, viewer))) return false;
    if (!g_store.map_prefs_of(u).show) return false;
    return visible_to(g_store.prefs_of(u).profile_visibility, false, !viewer.empty(),
                      !viewer.empty() && g_store.are_friends(viewer, u));
}

// The viewer has Flowed this same subject on a box of their own.
// Anyone who has not gets no match list: the subject can be visible
// without turning it into a directory of who else shares it.
bool viewer_flowed_subject(const std::string& viewer, const std::string& phrase) {
    const std::string key = pain_subject_key(phrase);
    if (key.empty() || viewer.empty()) return false;
    for (const auto& p : g_store.pains_of(viewer))
        if (p.kept && p.flowed && pain_subject_key(p.phrase) == key) return true;
    return false;
}

// Other people who Flowed this subject and whom the viewer may see.
// One row per person. The viewer and this box's owner are left out.
// Empty unless the viewer Flowed it too. No count is returned.
std::vector<PainPoint> subject_matches(const std::string& viewer, const PainPoint& p) {
    std::vector<PainPoint> out;
    if (!p.kept || !p.flowed || !viewer_flowed_subject(viewer, p.phrase)) return out;
    std::set<std::string> seen;
    seen.insert(viewer);
    seen.insert(p.owner);
    for (const auto& q : g_store.flowed_with_subject(p.phrase)) {
        if (!seen.insert(q.owner).second) continue;
        if (!map_person_ok(q.owner, viewer)) continue;
        out.push_back(q);
        if (out.size() >= 20) break; // leftover names are omitted, never counted
    }
    return out;
}

std::string also_flowed_html(const std::vector<PainPoint>& people) {
    if (people.empty()) return {};
    std::string h = "<p class=\"muted\">Also flowed by ";
    for (std::size_t i = 0; i < people.size(); ++i) {
        if (i) h += ", ";
        h += "<a href=\"/u/" + html_escape(people[i].owner) + "\">" + html_escape(people[i].owner) + "</a>";
    }
    h += ".</p>";
    return h;
}

// Is `viewer` a member of a group this post was shared to (its page's group or one of its extra groups)? Membership
// is read from g_store.is_member, its one source.
bool map_post_in_viewers_group(const Post& p, const std::string& viewer) {
    if (viewer.empty()) return false;
    if (!p.community.empty() && g_store.is_member(p.community, viewer)) return true;
    for (const auto& g : p.extra_groups) if (g_store.is_member(g, viewer)) return true;
    return false;
}

// May `viewer` see this post as a box? The same audience rules as the
// author's profile page, plus the author's "Show my posts" map setting.
bool map_post_ok(const Post& p, const std::string& viewer) {
    if (p.author == viewer) return true;
    if (!map_person_ok(p.author, viewer) || !g_store.map_prefs_of(p.author).posts) return false;
    switch (p.audience) {
        case PostAudience::Anybody:
            return std::find(p.exceptions.begin(), p.exceptions.end(), viewer) == p.exceptions.end();
        case PostAudience::GroupsOnly:
            return map_post_in_viewers_group(p, viewer);
        default: { // Friends
            // Shared to a group too (posted on its page, or Friends + Groups from /feed): that group's members see it,
            // friends or not (Brandon 2026-11-12 "show group posts to group members"). Blocks and the author's
            // "Show my posts" were checked above, so they still hide it.
            if (map_post_in_viewers_group(p, viewer)) return true;
            if (!g_store.are_friends(viewer, p.author)) return false;
            if (g_store.prefs_of(p.author).posts_visibility == Visibility::OnlyMe) return false;
            return p.friend_allowlist.empty() ||
                   std::find(p.friend_allowlist.begin(), p.friend_allowlist.end(), viewer) != p.friend_allowlist.end();
        }
    }
}

}  // namespace liquidgov::site
