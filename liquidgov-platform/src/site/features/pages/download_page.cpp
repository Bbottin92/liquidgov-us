// download_page.cpp: the remEMBERer download page (/remember) and the installer's file name.
// The installer and its checksum (<installer>.sha256) are NOT in the repository: they are placed on the server in the downloads folder (LIQUIDGOV_DOWNLOADS, default downloads/),
// so the page says "not available yet" until they are. An optional Monero address is read from monero-address.txt there and shown only if it looks like one.
// The two pictures (the remEMBERer banner and Monero's own symbol) are site assets, listed in ui/static_files.cpp.
#include "site/features/pages/download_page.hpp"
#include "site/core/html.hpp"

namespace liquidgov::site {

namespace {
const char* const kVersion = "0.1.0";   // the one place the shipped version is written on the site

// where the installer, its checksum and the optional Monero address sit: LIQUIDGOV_DOWNLOADS, else "downloads" beside the program
std::string downloads_dir() {
    const char* d = std::getenv("LIQUIDGOV_DOWNLOADS");
    return (d && *d) ? std::string(d) : std::string("downloads");
}

std::string first_line(const std::string& file) {
    std::ifstream in(file, std::ios::binary);
    std::string line;
    if (in) std::getline(in, line);
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ')) line.pop_back();
    return line;
}

bool is_hex64(const std::string& s) {
    if (s.size() != 64) return false;
    for (char c : s) if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
    return true;
}

// one small benefit card
std::string benefit(const std::string& title, const std::string& text) {
    return "<div class=\"card\" style=\"flex:1 1 200px;margin:0\"><h3 style=\"margin-top:0\">" + title + "</h3><p class=\"muted\" style=\"margin-bottom:0\">" + text + "</p></div>";
}
}  // namespace

std::string download_file_name() { return std::string("remEMBERer-Setup-") + kVersion + ".exe"; }
std::string download_file_path() { return downloads_dir() + "/" + download_file_name(); }

bool looks_like_monero_address(const std::string& s) {
    if (s.size() != 95 || (s[0] != '4' && s[0] != '8')) return false;
    static const std::string base58 = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";
    for (char c : s) if (base58.find(c) == std::string::npos) return false;
    return true;
}

std::string download_body() {
    std::string out =
        "<!--lg:icon=/assets/remember-icon.png-->"   // the tab shows remEMBERer's own icon (page_icon.cpp)
        "<!--lg:share-title=remEMBERer: your AI helpers forget. This remembers.-->"   // the shared-link card (page_share.cpp)
        "<!--lg:share-desc=A small free program that keeps the lessons you and your AI helpers learn, so the same mistake doesn't happen twice.-->"
        "<!--lg:share-image=/assets/remember-share.png-->"
        "<div style=\"text-align:center;margin:.4rem 0 1.2rem\">"
        "<img src=\"/assets/remember-logo.png\" alt=\"remEMBERer\" width=\"320\" height=\"84\" style=\"max-width:80%;height:auto\"></div>"
        "<h1 style=\"text-align:center;margin-top:0\">Your AI helpers forget. This remembers.</h1>"
        "<p class=\"lede\" style=\"text-align:center\">remEMBERer is a small program that keeps the lessons you and your AI helpers learn, "
        "so the same mistake doesn't happen twice. It lives on your own computer and works without the internet.</p>"
        "<div style=\"display:flex;flex-wrap:wrap;gap:.8rem;margin:1rem 0\">" +
        benefit("Yours alone", "Everything stays on your computer. No account, no cloud, nothing sent anywhere.") +
        benefit("Lessons that stick", "Fix a mistake once and it is remembered, so you stop explaining the same thing again.") +
        benefit("Connects when you choose", "Save a file from your map to share with LiquidGov.US, and bring a snapshot of the collective back. You decide what leaves.") +
        "</div>";

    std::ifstream have(download_file_path(), std::ios::binary);
    if (have) {
        const std::string sum = first_line(download_file_path() + ".sha256");
        out += "<div class=\"card\" style=\"text-align:center\"><h2 style=\"margin-top:0\">Download for Windows</h2>"
               "<p class=\"row\" style=\"justify-content:center\"><a class=\"btn\" href=\"/download/" + download_file_name() + "\">Download " + html_escape(download_file_name()) + "</a></p>"
               "<p class=\"muted\">Free, and no account needed. This is an early version and the installer is not code-signed yet, so Windows may ask you to confirm before it runs. "
               "To check the file is the one published here, compare its SHA-256 checksum";
        if (is_hex64(sum)) out += ":<br><code style=\"word-break:break-all\">" + html_escape(sum) + "</code>";
        out += ".</p></div>";
    } else {
        out += "<div class=\"card\" style=\"text-align:center\"><h2 style=\"margin-top:0\">Download for Windows</h2><p class=\"muted\">The installer is not available here yet.</p></div>";
    }

    const std::string xmr = first_line(downloads_dir() + "/monero-address.txt");
    if (looks_like_monero_address(xmr))
        out += "<div class=\"card\" style=\"text-align:center\">"
               "<img src=\"/assets/monero-symbol.png\" alt=\"Monero\" width=\"72\" height=\"72\" style=\"display:block;margin:0 auto .4rem\">"
               "<h2 style=\"margin-top:0\">Keep it going</h2>"
               "<p>remEMBERer is made by one person and is free for everyone. If it helps you and you would like to chip in for a meal or the electric bill, "
               "Monero is welcome: private, no account, no middleman. No pressure: it works exactly the same either way.</p>"
               "<p class=\"muted\" style=\"margin-bottom:.3rem\">Monero address (tap to select it):</p>"
               "<p><code style=\"word-break:break-all;user-select:all;display:block;padding:.6rem;border-radius:8px\">" + html_escape(xmr) + "</code></p></div>";

    out += "<p class=\"muted\" style=\"text-align:center\">It never talks to LiquidGov.US directly: you carry files between them yourself, and you choose what goes in them.</p>";
    return out;
}

}  // namespace liquidgov::site
