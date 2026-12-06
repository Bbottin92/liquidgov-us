#pragma once
// download_page.hpp: the remEMBERer download page (download_page.cpp).
#include "site/common.hpp"

namespace liquidgov::site {

// The page body for /remember: what the program is, the download (only when the installer file is on this server), its checksum, and an optional Monero address.
std::string download_body();

// The installer's file name for this version, and the address that serves it. One place for the version, so the page, the route and the checks agree.
std::string download_file_name();
std::string download_file_path();

// A Monero main-address looks like 95 base58 characters starting with 4 or 8. Anything else is not shown, so a stray file can never put odd text on the page.
bool looks_like_monero_address(const std::string& s);

}  // namespace liquidgov::site
