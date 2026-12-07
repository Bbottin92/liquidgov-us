// admin_comments.cpp: admin comments and departments pages
#include "site/features/admin/admin.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/text.hpp"
#include "site/core/html.hpp"
#include "site/core/http.hpp"
#include "site/features/mail/mail_attachments.hpp"
#include "site/features/preview/preview.hpp"

namespace liquidgov::site {

// Comments on posts and on proposals, newest first, each deletable on its own (Brandon 2026-11-08). q searches
// author and text across all of them.
std::string admin_comments_page(const std::string& q, const std::string& msg) {
    std::string html = admin_header() + admin_nav("comments") + admin_search_form("/admin/comments", q);
    if (!msg.empty()) html += "<p class=\"muted\" role=\"status\">" + html_escape(msg) + "</p>";
    const std::size_t limit = q.empty() ? 100 : 100000;
    struct Row { std::string on, parent_href, author, text; std::uint64_t id; std::int64_t ts; };
    std::vector<Row> rows;
    for (const auto& r : g_store.recent_post_replies(limit))
        rows.push_back({"post", "/post/" + std::to_string(r.post_id), r.author, r.text, r.id, r.ts});
    for (const auto& r : g_store.recent_proposal_replies(limit))
        rows.push_back({"proposal", "/proposals?id=" + std::to_string(r.proposal_id), r.author, r.text, r.id, r.ts});
    if (!q.empty())
        rows.erase(std::remove_if(rows.begin(), rows.end(), [&](const Row& r) {
            return !admin_matches(r.author, q) && !admin_matches(r.text, q); }), rows.end());
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.ts > b.ts; });
    if (rows.size() > 300) rows.resize(300);
    if (rows.empty()) {
        html += "<p class=\"empty\">" + std::string(q.empty() ? "No comments yet." : "No comment matches.") + "</p>";
        return html;
    }
    html += "<p class=\"muted\">Delete removes only that comment; a copy goes to the moderation archive first.</p>"
            "<div style=\"overflow-x:auto\"><table class=\"register\"><tr><th>On</th><th>Author</th><th>When</th><th>Comment</th><th></th></tr>";
    for (const auto& r : rows) {
        std::string excerpt = r.text.substr(0, 160);
        if (r.text.size() > 160) excerpt += "\xE2\x80\xA6";
        html += "<tr><td><a href=\"" + r.parent_href + "\">" + r.on + "</a></td>"
                "<td><a href=\"/u/" + html_escape(r.author) + "\">" + html_escape(r.author) + "</a></td>"
                "<td>" + html_escape(fmt_time(r.ts)) + "</td><td>" + html_escape(excerpt) + "</td>"
                "<td><form method=\"POST\" action=\"/admin/comments/delete\" onsubmit=\"return confirm('Delete this comment?');\">"
                "<input type=\"hidden\" name=\"on\" value=\"" + r.on + "\"><input type=\"hidden\" name=\"id\" value=\"" + std::to_string(r.id) + "\">"
                "<button class=\"danger\" type=\"submit\">Delete</button></form></td></tr>";
    }
    html += "</table></div>";
    return html;
}

// One deleted city department/council, archived like a deleted comment (same <store>.moderation.jsonl; refused if
// unwritable), with the proposals that named it so a hand restore can re-tag them.
bool archive_deleted_city_tag(const std::string& key, const std::string& tag, const std::vector<std::uint64_t>& props,
                              const std::string& by) {
    std::string ids;
    for (auto id : props) ids += (ids.empty() ? "" : ",") + std::to_string(id);
    const std::string line = "{\"deleted_by\":\"" + json_escape(by) + "\",\"deleted_at\":" + std::to_string(std::time(nullptr)) +
        ",\"city_tag_city\":\"" + json_escape(key) + "\",\"city_tag\":\"" + json_escape(tag) + "\",\"proposals\":[" + ids + "]}\n";
    const std::string path = std::string(store_path_from_env()) + ".moderation.jsonl";
    std::ofstream out(path, std::ios::app | std::ios::binary);
    if (!out) {
        std::cerr << "moderation archive not writable: " << path << "\n";
        return false;
    }
    out << line;
    out.flush();
    return static_cast<bool>(out);
}

// Departments and councils named on city pages, each deletable (open item "moderation gap left: delete city
// departments/councils", Brandon OK'd 2026-11-08). q searches the city and the name.
std::string admin_departments_page(const std::string& q, const std::string& msg) {
    std::string html = admin_header() + admin_nav("departments") + admin_search_form("/admin/departments", q, "City or name");
    if (!msg.empty()) html += "<p class=\"muted\" role=\"status\">" + html_escape(msg) + "</p>";
    // the city's name ("Fresno, CA"), not its key ("fresno-ca"), as the city page shows it (sweep 2026-11-09)
    std::map<std::string, std::string> city_names;
    for (const auto& cu : g_store.cities_in_use()) city_names[cu.key] = cu.name;
    auto city_name = [&](const std::string& key) { auto it = city_names.find(key); return it == city_names.end() ? key : it->second; };
    auto rows = g_store.all_city_tags();
    if (!q.empty())
        rows.erase(std::remove_if(rows.begin(), rows.end(), [&](const std::pair<std::string, std::string>& r) {
            return !admin_matches(r.first, q) && !admin_matches(city_name(r.first), q) && !admin_matches(r.second, q); }),
            rows.end());
    if (rows.empty()) {
        html += "<p class=\"empty\">" + std::string(q.empty() ? "No departments or councils yet." : "Nothing matches.") + "</p>";
        return html;
    }
    html += "<p class=\"muted\">Delete removes it from the city page and from every proposal that names it; a copy goes "
            "to the moderation archive first.</p>"
            "<div style=\"overflow-x:auto\"><table class=\"register\"><tr><th>City</th><th>Department or council</th>"
            "<th>Proposals</th><th></th></tr>";
    for (const auto& [key, tag] : rows) {
        const auto n = g_store.proposals_with_city_tag(key, tag).size();
        html += "<tr><td><a href=\"/city/" + url_encode(key) + "\">" + html_escape(city_name(key)) + "</a></td>"
                "<td>" + html_escape(tag) + "</td><td>" + std::to_string(n) + "</td>"
                "<td><form method=\"POST\" action=\"/admin/departments/delete\" "
                "onsubmit=\"return confirm('Delete this department or council?');\">"
                "<input type=\"hidden\" name=\"city\" value=\"" + html_escape(key) + "\">"
                "<input type=\"hidden\" name=\"tag\" value=\"" + html_escape(tag) + "\">"
                "<button class=\"danger\" type=\"submit\">Delete</button></form></td></tr>";
    }
    html += "</table></div>";
    return html;
}

}  // namespace liquidgov::site
