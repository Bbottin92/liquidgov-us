#!/usr/bin/env bash
# The remEMBERer download page (/remember) and its one installer file (Brandon 2026-12-06: "there should be somewhere to download remEMBERer on the liquidgov site",
# "maybe people could donate monero for the time being"). The installer, its checksum and an optional Monero address live in the downloads folder
# (LIQUIDGOV_DOWNLOADS), never in the repository:
#   1. With the folder filled: the page links the installer, shows its checksum and the Monero address; the file downloads byte for byte as an attachment.
#   2. A Monero "address" that is not one (script text, wrong length) is not shown; a checksum that is not 64 hex characters is not shown.
#   3. With the folder empty: the page says it is not available yet, shows no link and no address, and the download address answers 404.
#   4. Only the one built file name is ever served; other names under /download/ are not.
#   5. The footer links /remember on every page.
# Usage: bash download_page.sh <path to liquidgov_http> <path to liquidgov_e2e_seed>
# Throwaway store, port 18143. Never touches the live site.
set -u
BIN=$(readlink -f "$1"); SEED=$(readlink -f "$2")
HERE=$(cd "$(dirname "$0")/../.." && pwd)
W=/tmp/lg-download-page; rm -rf "$W"; mkdir -p "$W/blobs" "$W/dl"
PORT=18143; URL=http://127.0.0.1:$PORT
NAME=remEMBERer-Setup-0.1.0.exe
fails=0; passes=0
ok()  { echo "PASS $1"; passes=$((passes+1)); }
bad() { echo "FAIL $1"; fails=$((fails+1)); }
check() { if eval "$2"; then ok "$1"; else bad "$1 ($3)"; fi; }

if curl -s -o /dev/null --max-time 2 $URL/; then echo "port $PORT is busy; refusing"; exit 2; fi
[ -x "$BIN" ] && [ -x "$SEED" ] || { echo "missing binaries"; exit 2; }
$SEED "$W/store.lgp" > "$W/sessions.txt" || { echo "seed failed"; exit 1; }

SERVER=""
start() {
    (cd "$HERE" && exec env -u LIQUIDGOV_OPERATORS LIQUIDGOV_STORE=$W/store.lgp LIQUIDGOV_BLOBS=$W/blobs LIQUIDGOV_DOWNLOADS="$1" LIQUIDGOV_PORT=$PORT \
        "$BIN") >> "$W/server.log" 2>&1 &
    SERVER=$!
    for i in $(seq 50); do
        kill -0 $SERVER 2>/dev/null || { echo "server died"; cat "$W/server.log"; exit 1; }
        curl -s -o /dev/null --max-time 1 $URL/ && return
        sleep 0.2
    done
    echo "server did not start"; kill $SERVER; exit 1
}
stop() { [ -n "$SERVER" ] && kill $SERVER 2>/dev/null; wait $SERVER 2>/dev/null; SERVER=""; }
trap stop EXIT
page() { curl -s -o "$W/$2" -w '%{http_code}' "$URL$1"; }

# a stand-in installer (not a real program), its checksum, and a well-formed Monero address (4, then 94 base58 characters)
head -c 4096 /dev/urandom > "$W/dl/$NAME"
SUM=$(sha256sum "$W/dl/$NAME" | cut -d' ' -f1); echo "$SUM" > "$W/dl/$NAME.sha256"
XMR="4$(printf 'A%.0s' $(seq 94))"; echo "$XMR" > "$W/dl/monero-address.txt"

# 1. filled
start "$W/dl"
r=$(page /remember full.html); check "precondition: /remember answers 200" '[ "$r" = 200 ]' "$r"
check "the page links the installer" 'grep -q "href=\"/download/'$NAME'\"" $W/full.html' "no link"
check "the page shows the checksum" 'grep -q "$SUM" $W/full.html' "no checksum"
check "the page shows the Monero address" 'grep -q "$XMR" $W/full.html' "no address"
r=$(curl -s -D "$W/h.txt" -o "$W/got.exe" -w '%{http_code}' "$URL/download/$NAME")
check "the installer downloads" '[ "$r" = 200 ]' "$r"
check "the downloaded bytes are the file's bytes" 'cmp -s $W/got.exe $W/dl/'$NAME "differs"
check "it is sent as an attachment that browsers must not sniff" 'grep -qi "^Content-Disposition: attachment" $W/h.txt && grep -qi "^X-Content-Type-Options: nosniff" $W/h.txt' "headers"
check "the page shows the remEMBERer banner and Monero's symbol" 'grep -q "src=\"/assets/remember-logo.png\"" $W/full.html && grep -q "src=\"/assets/monero-symbol.png\"" $W/full.html' "no image tags"
# the tab icon and the shared-link card show remEMBERer, not LiquidGov (Brandon 2026-12-06)
check "the tab icon is remEMBERer's" 'grep -q "<link rel=\"icon\" href=\"/assets/remember-icon.png\" type=\"image/png\">" $W/full.html && ! grep -q "href=\"/favicon.svg\"" $W/full.html' "icon link"
check "the shared-link card names remEMBERer and uses its image" 'grep -q "og:image\" content=\"https://liquidgov.us/assets/remember-share.png\"" $W/full.html && grep -q "twitter:image\" content=\"https://liquidgov.us/assets/remember-share.png\"" $W/full.html && grep -q "og:title\" content=\"remEMBERer" $W/full.html' "og tags"
# (the <!--lg:...--> marker comments stay in the HTML, invisible, like <!--lg:no-drop-->; they carry only public text)
r=$(page / home.html); check "other pages keep the LiquidGov icon and card" 'grep -q "href=\"/favicon.svg\"" $W/home.html && ! grep -q "remember-share" $W/home.html' "home changed"
for img in remember-logo monero-symbol remember-icon remember-share; do
    r=$(curl -s -o "$W/$img.png" -w '%{http_code} %{content_type}' "$URL/assets/$img.png")
    check "/assets/$img.png is served as a PNG" '[ "$r" = "200 image/png" ] && [ "$(head -c 4 $W/$img.png | tail -c 3)" = PNG ]' "$r"
done
r=$(page /download/other.exe o.html); check "another name under /download/ is not served" '[ "$r" = 404 ]' "$r"
r=$(curl -s --path-as-is -o "$W/o2.html" -w '%{http_code}' "$URL/download/../store.lgp"); check "a path out of the folder is not served" '[ "$r" = 404 ]' "$r"
r=$(page / home.html); check "the footer links /remember" 'grep -q "<a href=\"/remember\">" $W/home.html' "no link"
stop

# 2. odd contents are not shown
echo '<script>alert(1)</script>' > "$W/dl/monero-address.txt"; echo "not-a-checksum" > "$W/dl/$NAME.sha256"
start "$W/dl"
r=$(page /remember odd.html); check "precondition: /remember answers 200 with odd files" '[ "$r" = 200 ]' "$r"
check "script text in the address file is not shown, and no donation card or Monero picture with it" '! grep -q "alert(1)" $W/odd.html && ! grep -q "Keep it going" $W/odd.html && ! grep -q "monero-symbol" $W/odd.html' "shown"
check "a checksum that is not 64 hex characters is not shown" '! grep -q "not-a-checksum" $W/odd.html' "shown"
stop

# 3. empty
rm -f "$W/dl/"*
start "$W/dl"
r=$(page /remember none.html); check "precondition: /remember answers 200 with nothing to download" '[ "$r" = 200 ]' "$r"
check "it says the installer is not available yet, with no link, and shows no Monero picture without an address" 'grep -q "not available here yet" $W/none.html && ! grep -q "/download/" $W/none.html && ! grep -q "monero-symbol" $W/none.html' "no message, a link or a picture"
r=$(page /download/$NAME gone.html); check "the download address answers 404 when there is no file" '[ "$r" = 404 ]' "$r"
stop

echo "download page: $passes passed, $fails failed"
[ "$fails" = 0 ]
