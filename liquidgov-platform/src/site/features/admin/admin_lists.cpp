// admin_lists.cpp: admin communities and log pages
#include "site/features/admin/admin.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/text.hpp"
#include "site/core/html.hpp"
#include "site/core/http.hpp"
#include "site/features/mail/mail_attachments.hpp"
#include "site/features/preview/preview.hpp"

namespace liquidgov::site {

std::string admin_communities_page() {
    std::string html = admin_header() + admin_nav("communities");
    auto communities = g_store.all_communities();
    if (communities.empty()) {
        html += "<p class=\"empty\">No groups yet.</p>";
        return html;
    }
    html += "<div style=\"overflow-x:auto\"><table class=\"register\"><tr>"
            "<th>Name</th><th>Owner</th><th>Members</th><th>Actions</th></tr>";
    for (const auto& c : communities) {
        html += "<tr><td><a href=\"/c/"+html_escape(c.slug)+"\">"+html_escape(c.name)+"</a> "
                "<span class=\"muted\">/"+html_escape(c.slug)+"</span></td>"
                "<td><a href=\"/u/"+html_escape(c.owner)+"\">"+html_escape(c.owner)+"</a></td>"
                "<td>"+std::to_string(g_store.members_of(c.slug).size())+"</td>"
                "<td><details style=\"display:inline-block\"><summary class=\"muted\" style=\"cursor:pointer;display:inline\">Delete&hellip;</summary>"
                "<form method=\"POST\" action=\"/admin/communities/delete\" style=\"margin-top:.3rem\">"
                "<input type=\"hidden\" name=\"slug\" value=\""+html_escape(c.slug)+"\">"
                "<input name=\"confirm\" placeholder=\"type &ldquo;delete&rdquo;\" autocomplete=\"off\">"
                "<button class=\"danger\" type=\"submit\">Delete group</button></form></details>"
                "<p class=\"muted\" style=\"margin:.3rem 0 0\">Posts already made here keep their room "
                "name but stop being reachable -- they are not deleted.</p></td></tr>";
    }
    html += "</table></div>";
    return html;
}

std::string admin_log_page() {
    std::string html = admin_header() + admin_nav("log");
    auto entries = g_store.recent_audit_log(50);
    if (entries.empty()) {
        html += "<p class=\"empty\">No operator actions yet.</p>";
        return html;
    }
    html += "<div style=\"overflow-x:auto\"><table class=\"register\"><tr>"
            "<th>When</th><th>Operator</th><th>Action</th><th>Target</th></tr>";
    for (const auto& e : entries) {
        html += "<tr><td>"+html_escape(fmt_time(e.ts))+"</td>"
                "<td>"+html_escape(e.operator_name)+"</td>"
                "<td>"+html_escape(e.action)+"</td>"
                "<td>"+html_escape(e.target)+"</td></tr>";
    }
    html += "</table></div>";
    return html;
}

}  // namespace liquidgov::site
