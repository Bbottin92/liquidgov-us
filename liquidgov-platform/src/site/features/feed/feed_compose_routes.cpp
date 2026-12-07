// feed_compose_routes.cpp: the feed mix setting and posting to the feed
#include "site/features/feed/feed_routes.hpp"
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

std::optional<std::string> feed_routes_compose(Route& r) {
    LG_ROUTE_LOCALS(r)
    if(method=="POST"&&path=="/feed/mix") {
        if(!acc) return need_login();
        auto f = parse_form(body);
        FeedMix m = g_store.feed_mix_of(user);
        auto rate = [](const std::string& v, int fallback) {
            return (v == "0" || v == "3" || v == "5" || v == "10") ? std::stoi(v) : fallback;
        };
        m.every = rate(f["every"], m.every);
        const std::string view = f["view"];
        if (mixable_view(view) && f.count("tab_every")) {
            if (f["tab_every"] == "usual") m.per_view.erase(view);
            else if (const int v = rate(f["tab_every"], -1); v >= 0) m.per_view[view] = v;
        }
        g_store.set_feed_mix(user, m);
        return http_redir(mixable_view(view) || view == "unread" || view == "unfamiliar" ? "/feed?filter=" + view : "/feed");
    }
    if(method=="POST"&&path=="/feed") {
        if(!acc) return need_login();
        auto hdr_end = req.find("\r\n\r\n");
        std::string hdrs = hdr_end==std::string::npos ? req : req.substr(0, hdr_end);
        auto c = read_composer_post(hdrs, body);
        if (!c.ok) return http_redir(std::string("/feed?err=")+c.err);
        auto text = trim_ws(c.text);
        if (!text.empty() || !c.attachment_blob_id.empty()) {
            // anybody/friends/groups and the except/friend/group lists come
            // from feed_composer_card's own hidden fields and checkbox
            // groups -- absent (JS-off, or an older cached page) means the
            // same static defaults that markup ships with: Friends, all
            // friends, no group, exactly today's one and only behavior
            // before this existed.
            std::string ctype = header_value(hdrs, "Content-Type");
            bool anybody, friends_on, groups_on;
            std::vector<std::string> except_raw, friend_raw, group_raw;
            if (ctype.find("multipart/form-data") != std::string::npos) {
                anybody = multipart_field(ctype, body, "anybody") == "1";
                friends_on = multipart_field(ctype, body, "friends") == "1";
                groups_on = multipart_field(ctype, body, "groups") == "1";
                except_raw = multipart_field_all(ctype, body, "except");
                friend_raw = multipart_field_all(ctype, body, "friend");
                group_raw = multipart_field_all(ctype, body, "group");
            } else {
                auto f = parse_form(body);
                anybody = f["anybody"] == "1";
                friends_on = f["friends"] == "1";
                groups_on = f["groups"] == "1";
                except_raw = parse_form_multi(body, "except");
                friend_raw = parse_form_multi(body, "friend");
                group_raw = parse_form_multi(body, "group");
            }
            // Anybody is exclusive; "nothing chosen" falls back to today's
            // only behavior (Friends, all friends) -- never trust the
            // client's own idea of these three past this normalization.
            if (anybody) { friends_on = false; groups_on = false; }
            if (!anybody && !friends_on && !groups_on) friends_on = true;

            const auto my_friends = g_store.friends_of(user);
            auto is_a_friend = [&](const std::string& n) {
                return std::find(my_friends.begin(), my_friends.end(), n) != my_friends.end();
            };
            std::vector<std::string> exceptions, friend_allowlist, groups;
            if (anybody) {
                for (const auto& n : except_raw) if (is_a_friend(trim_ws(n))) exceptions.push_back(trim_ws(n));
            }
            if (friends_on) {
                for (const auto& n : friend_raw) if (is_a_friend(trim_ws(n))) friend_allowlist.push_back(trim_ws(n));
            }
            // A group needs an actual, current membership -- same
            // join-to-post rule as posting from the community's own page
            // (see POST /c/<slug>). A checked slug that isn't (anymore) a
            // real membership is just dropped, not trusted from the client.
            if (groups_on) {
                for (const auto& s : group_raw) {
                    auto slug = trim_ws(s);
                    if (!slug.empty() && g_store.is_member(slug, user)) groups.push_back(slug);
                }
                if (groups.empty()) return http_redir("/feed?err=nogroup");
            }

            std::string community = groups.empty() ? "" : groups.front();
            std::vector<std::string> extra_groups(groups.empty() ? groups : std::vector<std::string>(groups.begin()+1, groups.end()));
            const PostAudience audience = anybody ? PostAudience::Anybody
                : (groups_on && !friends_on) ? PostAudience::GroupsOnly
                : PostAudience::Friends;
            const auto new_post = g_store.add_post(user, text, community, "", 0, c.attachment_blob_id, c.attachment_mime,
                              audience, exceptions, friend_allowlist, extra_groups);
            // Reposts are someone else's words. Anything else this person
            // wrote is noticed: Anybody can be Flowed; the rest stay private.
            if (new_post) {
                Post noted;
                noted.id = new_post;
                noted.audience = audience;
                noted.community = community;
                noted.extra_groups = extra_groups;
                notice_pains(user, text, post_pain_source(noted));
            }
        }
        return http_redir("/feed");
    }
    return std::nullopt;
}

}  // namespace liquidgov::site
