// admin.cpp: the admin chrome, overview, accounts and posts pages
#include "site/features/admin/admin.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/text.hpp"
#include "site/core/html.hpp"
#include "site/core/http.hpp"
#include "site/features/mail/mail_attachments.hpp"
#include "site/features/preview/preview.hpp"

namespace liquidgov::site {

// Genesis operator tools -- /admin and friends. Not Phase 2, not CitizenId,
// not an election: this is whoever is_operator() names keeping the
// *website* running (locking a spam account, deleting a post, closing a
// community that's gone bad), not a second office. Same login as everyone
// else -- is_operator() gates by username, not a second credential -- no
// shell, no direct file access, no impersonation. Every route below checks
// is_operator() on both GET and POST; a signed-in non-operator gets a
// plain 404 (see handle()'s admin_404 lambda), so /admin isn't advertised
// to anyone it isn't for, and it never appears in the public nav -- only
// in the operator's own account menu (see nav()).
std::string admin_nav(const char* active) {
    auto tab = [&](const char* href, const char* key, const char* label) {
        const bool on = std::string(active) == key;
        return "<a class=\"btn"+std::string(on?"":" ghost")+"\" href=\""+href+"\">"+label+"</a>";
    };
    return "<div class=\"row\" style=\"margin:.5rem 0 1.2rem\">"
        +tab("/admin","overview","Overview")
        +tab("/admin/accounts","accounts","Accounts")
        +tab("/admin/posts","posts","Posts")
        +tab("/admin/proposals","proposals","Proposals")
        +tab("/admin/comments","comments","Comments")
        +tab("/admin/departments","departments","Departments")
        +tab("/admin/styles","styles","Styles")
        +tab("/admin/preview","preview","Preview")
        +tab("/admin/communities","communities","Groups")
        +tab("/admin/log","log","Log")
        +"</div>";
}

std::string admin_header() {
    return "<h1>Operator tools</h1>"
           "<p class=\"muted\">Temporary. Not a seat. See <a href=\"/control\">who holds control</a> "
           "for the public disclosure this backs.</p>";
}

std::string fmt_bytes(std::size_t n) {
    if (n < 1024) return std::to_string(n)+" B";
    if (n < 1024*1024) return std::to_string(n/1024)+" KiB";
    return std::to_string(n/(1024*1024))+" MiB";
}

std::string admin_overview_page() {
    std::size_t store_bytes = 0;
    {
        std::ifstream in(store_path_from_env(), std::ios::binary | std::ios::ate);
        if (in) store_bytes = static_cast<std::size_t>(in.tellg());
    }
    return admin_header() + admin_nav("overview") +
        "<div class=\"stattiles\">"
        "<div class=\"stattile\"><strong>"+std::to_string(g_store.account_count())+"</strong><span>Accounts</span></div>"
        "<div class=\"stattile\"><strong>"+std::to_string(g_store.all_communities().size())+"</strong><span>Groups</span></div>"
        "<div class=\"stattile\"><strong>"+std::to_string(g_store.post_count())+"</strong><span>Posts</span></div>"
        "<div class=\"stattile\"><strong>"+std::to_string(g_store.all_proposals().size())+"</strong><span>Open proposals</span></div>"
        "</div>"
        "<p class=\"muted\" style=\"margin-top:.8rem\">Store file: "+fmt_bytes(store_bytes)+"</p>"
        "<p class=\"muted\">You cannot restart the process from here &mdash; that's still SSH and systemd.</p>";
}

// The "Programs in mail" cell: what this person may send, and a form to
// choose the kinds and the size (one person at a time -- each gets their
// own list and limit). Operators always have every kind up to the ceiling.
std::string admin_programs_cell(const std::string& username) {
    const std::uint64_t ceiling_mb = program_ceiling_bytes() / (1024 * 1024);
    if (is_operator(username))
        return "<span class=\"muted\">Every kind, up to " + fmt_size(program_ceiling_bytes()) + " (admin)</span>";
    auto g = g_store.program_grant(username);
    std::string html = g ? html_escape(program_kinds_text(g->kinds)) + "<br><span class=\"muted\">up to " +
                               fmt_size(std::min<std::uint64_t>(g->max_bytes, program_ceiling_bytes())) + "</span>"
                         : std::string("<span class=\"muted\">None</span>");
    const std::uint64_t cur_mb = g ? std::max<std::uint64_t>(1, std::min<std::uint64_t>(g->max_bytes / (1024 * 1024), ceiling_mb)) : 25;
    html += "<details><summary class=\"muted\" style=\"cursor:pointer\">" + std::string(g ? "Change&hellip;" : "Allow&hellip;") +
            "</summary><form method=\"POST\" action=\"/admin/accounts/programs\" style=\"margin-top:.3rem\">"
            "<input type=\"hidden\" name=\"username\" value=\"" + html_escape(username) + "\">";
    for (const auto& k : program_kinds()) {
        const bool on = g && (g->kinds & static_cast<std::uint32_t>(k.kind));
        html += std::string("<label style=\"display:block\"><input type=\"checkbox\" name=\"k_") + k.slug + "\"" +
                (on ? " checked" : "") + "> " + html_escape(k.label) + "</label>";
    }
    html += "<label style=\"display:block;margin-top:.3rem\">Largest file (MB) "
            "<input type=\"number\" name=\"max_mb\" min=\"1\" max=\"" + std::to_string(ceiling_mb) +
            "\" step=\"1\" value=\"" + std::to_string(cur_mb) + "\" style=\"width:5rem\"></label>"
            "<p class=\"muted\" style=\"margin:.2rem 0\">Server limit " + fmt_size(program_ceiling_bytes()) +
            ". Untick everything to stop them sending programs. Programs are not virus-checked: allow only people "
            "you trust, and only the kinds they need.</p>"
            "<button class=\"ghost\" type=\"submit\">Save</button></form></details>";
    return html;
}

std::string admin_accounts_page(const std::string& viewer, const std::string& q) {
    std::string html = admin_header() + admin_nav("accounts") +
        "<form method=\"GET\" action=\"/admin/accounts\" class=\"row\" style=\"margin-bottom:.8rem\">"
        "<input name=\"q\" value=\""+html_escape(q)+"\" placeholder=\"Filter by username\" style=\"flex:1\">"
        "<button type=\"submit\" class=\"ghost\">Filter</button></form>";
    auto accounts = g_store.all_accounts();
    std::vector<PlatformAccount> shown;
    for (const auto& a : accounts) {
        if (q.empty() || a.username.compare(0, q.size(), q) == 0) shown.push_back(a);
    }
    if (shown.empty()) {
        html += "<p class=\"empty\">No accounts match.</p>";
        return html;
    }
    html += "<div style=\"overflow-x:auto\"><table class=\"register\"><tr>"
            "<th>Username</th><th>Created</th><th>Locked</th><th>Sessions</th><th>Programs in mail</th><th>Actions</th></tr>";
    for (const auto& a : shown) {
        const bool locked = g_store.is_locked(a.username);
        const bool self = a.username == viewer;
        html += "<tr><td><a href=\"/u/"+html_escape(a.username)+"\">"+html_escape(a.username)+"</a></td>"
                "<td>"+html_escape(fmt_time(a.created_at))+"</td>"
                "<td>"+std::string(locked?"Yes":"No")+"</td>"
                "<td>"+std::to_string(g_store.sessions_for(a.id).size())+"</td>"
                "<td>"+admin_programs_cell(a.username)+"</td><td>";
        if (self) {
            html += "<span class=\"muted\">(you)</span>";
        } else {
            html += "<form class=\"inline\" method=\"POST\" action=\"/admin/accounts/"+
                    std::string(locked?"unlock":"lock")+"\">"
                    "<input type=\"hidden\" name=\"username\" value=\""+html_escape(a.username)+"\">"
                    "<button class=\"ghost\" type=\"submit\">"+std::string(locked?"Unlock":"Lock")+"</button></form> "
                    "<form class=\"inline\" method=\"POST\" action=\"/admin/accounts/logout-all\">"
                    "<input type=\"hidden\" name=\"username\" value=\""+html_escape(a.username)+"\">"
                    "<button class=\"ghost\" type=\"submit\">Sign out all devices</button></form> "
                    "<details style=\"display:inline-block\"><summary class=\"muted\" style=\"cursor:pointer;display:inline\">Delete&hellip;</summary>"
                    "<form method=\"POST\" action=\"/admin/accounts/delete\" style=\"margin-top:.3rem\">"
                    "<input type=\"hidden\" name=\"username\" value=\""+html_escape(a.username)+"\">"
                    "<input name=\"confirm\" placeholder=\"type &ldquo;delete&rdquo;\" autocomplete=\"off\">"
                    "<button class=\"danger\" type=\"submit\">Delete account</button></form></details>";
        }
        html += "</td></tr>";
    }
    html += "</table></div>";
    return html;
}

// Case-insensitive "does hay contain needle" for operator searches.
bool admin_matches(const std::string& hay, const std::string& needle) {
    auto low = [](std::string s) { for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
    return low(hay).find(low(needle)) != std::string::npos;
}

std::string admin_search_form(const char* action, const std::string& q, const char* hint) {
    return "<form method=\"GET\" action=\"" + std::string(action) + "\" class=\"row\" style=\"margin:0 0 1rem\">"
           "<input name=\"q\" placeholder=\"" + std::string(hint) + "\" value=\"" + html_escape(q) + "\" style=\"flex:1;font-size:16px\">"
           "<button type=\"submit\">Search</button></form>";
}

std::string admin_posts_page(const std::string& q) {
    std::string html = admin_header() + admin_nav("posts") + admin_search_form("/admin/posts", q);
    // Without a search: the 80 newest. With one: every post whose author is q or whose text contains q, newest first
    // (Brandon 2026-11-08: older abusive posts could not be reached from the 80-newest list).
    std::vector<Post> posts;
    if (q.empty()) {
        posts = g_store.recent_posts(80);
    } else {
        auto all = g_store.all_posts();
        for (auto it = all.rbegin(); it != all.rend() && posts.size() < 500; ++it)
            if (admin_matches(it->author, q) || admin_matches(it->text, q)) posts.push_back(*it);
        html += "<p class=\"muted\">" + std::to_string(posts.size()) + (posts.size() == 500 ? "+" : "") + " matching.</p>";
    }
    if (posts.empty()) {
        html += "<p class=\"empty\">" + std::string(q.empty() ? "No posts yet." : "No post matches.") + "</p>";
        return html;
    }
    html += "<div style=\"overflow-x:auto\"><table class=\"register\"><tr>"
            "<th>Id</th><th>Author</th><th>When</th><th>Text</th><th></th></tr>";
    for (const auto& p : posts) {
        std::string excerpt = p.text.substr(0, 80);
        if (p.text.size() > 80) excerpt += "\xE2\x80\xA6";
        html += "<tr><td>"+std::to_string(p.id)+"</td>"
                "<td><a href=\"/u/"+html_escape(p.author)+"\">"+html_escape(p.author)+"</a></td>"
                "<td>"+html_escape(fmt_time(p.ts))+"</td>"
                "<td>"+html_escape(excerpt)+"</td>"
                "<td><form method=\"POST\" action=\"/admin/posts/delete\" "
                "onsubmit=\"return confirm('Delete this post?');\">"
                "<input type=\"hidden\" name=\"id\" value=\""+std::to_string(p.id)+"\">"
                "<button class=\"danger\" type=\"submit\">Delete</button></form></td></tr>";
    }
    html += "</table></div>";
    return html;
}

}  // namespace liquidgov::site
