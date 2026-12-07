// apps_page.cpp: builds the /apps body from the fragment files in a folder (name order). Reads only; the route passes the folder in.
#include "site/features/assets/apps_page.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace liquidgov::site {

std::string apps_page_body(const std::string& dir) {
    namespace fs = std::filesystem;
    std::error_code ec;
    std::vector<fs::path> parts;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->is_regular_file(ec) && it->path().extension() == ".html") parts.push_back(it->path());
    }
    std::sort(parts.begin(), parts.end());
    std::string body;
    for (const auto& p : parts) {
        std::ifstream in(p, std::ios::binary);
        std::ostringstream s; s << in.rdbuf();
        body += s.str();
    }
    return body;
}

}  // namespace liquidgov::site
