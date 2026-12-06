// download_page.cpp: the remEMBERer download page (/remember) and the installer's file name.
// The installer and its checksum (<installer>.sha256) are NOT in the repository: they are placed on the server in the downloads folder (LIQUIDGOV_DOWNLOADS, default downloads/),
// so the page says "not available yet" until they are. An optional Monero address is read from monero-address.txt there and shown only if it looks like one.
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
        "<h1>remEMBERer</h1>"
        "<p class=\"lede\">A program for your own computer that keeps the lessons you and your AI helpers have learned, so a mistake you fixed once is not made again. "
        "It works without the internet and never connects to this site.</p>";

    std::ifstream have(download_file_path(), std::ios::binary);
    if (have) {
        const std::string sum = first_line(download_file_path() + ".sha256");
        out += "<div class=\"card\"><h2>Download for Windows</h2>"
               "<p class=\"row\"><a class=\"btn\" href=\"/download/" + download_file_name() + "\">Download " + html_escape(download_file_name()) + "</a></p>"
               "<p class=\"muted\">No account needed. This is an early version and the installer is not code-signed yet, so Windows may ask you to confirm before it runs. "
               "To check the file is the one published here, compare its SHA-256 checksum";
        if (is_hex64(sum)) out += ": <code>" + html_escape(sum) + "</code>";
        out += ".</p></div>";
    } else {
        out += "<div class=\"card\"><h2>Download for Windows</h2><p class=\"muted\">The installer is not available here yet.</p></div>";
    }

    out += "<div class=\"card\"><h2>How it connects to this site</h2>"
           "<p>It never talks to LiquidGov.US directly. You can save a small file from your map (only what you choose to share), bring it here yourself, "
           "and later bring a snapshot of the collective back as a file. Each pool you bring in is its own layer you can filter or remove.</p></div>";

    const std::string xmr = first_line(downloads_dir() + "/monero-address.txt");
    if (looks_like_monero_address(xmr))
        out += "<div class=\"card\"><h2>Support it</h2>"
               "<p>If you want to help, you can donate Monero. It is optional, needs no account, and nothing is tracked here.</p>"
               "<p><code style=\"word-break:break-all\">" + html_escape(xmr) + "</code></p></div>";

    return out;
}

}  // namespace liquidgov::site
