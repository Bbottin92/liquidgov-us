#!/bin/bash
# Put Put the remEMBERer logo on the /remember tab icon and shared-link card, with the earlier header logo, remEMBERer on /apps and the modular split of http, map, jukebox, admin, here, canvas and the route files on liquidgov.us. Run from WSL. on liquidgov.us. Run from WSL.
# Refuses unless the only argument is: go
# Set LIQUIDGOV_DEPLOY_KEY to your own private key (a Windows path).
#   LIQUIDGOV_DEPLOY_KEY=C:/Users/Brandon/.ssh/id_ed25519_grok bash deploy/remember3-go.sh go
#
# Read-only preflight, then a dry run. A content file outside the allow-list
# stops the script before the backup. Then: copy the running binary to
# liquidgov_http.pre-remember3, sync, chown, build -j1, restart, read the journal,
# public checks. No sleep after that. pre-city, pre-flow, pre-match and pre-iphone are left in place.
set -euo pipefail
if [ "${1:-}" != "go" ] && [ "${1:-}" != "dry" ]; then
  echo "Refusing. This restarts liquidgov.us. Run: bash deploy/remember3-go.sh go"
  exit 2
fi
KEY="${LIQUIDGOV_DEPLOY_KEY:-}"
if [ -z "$KEY" ]; then
  echo "Set LIQUIDGOV_DEPLOY_KEY to your own ssh private key."
  exit 2
fi

winpath() {
  local p="$1"
  case "$p" in
    /mnt/?/*)
      local drive="${p:5:1}"
      echo "${drive^^}:${p:6}"
      ;;
    *)
      echo "$p"
      ;;
  esac
}

ROOT=$(cd "$(dirname "$0")/.." && pwd)
SSH=/mnt/c/Windows/System32/OpenSSH/ssh.exe
HOST=root@143.198.159.58
WINKEY=$(winpath "$KEY")
[ -x "$SSH" ]
if [ "${1:-}" = "dry" ]; then echo "DRY RUN (nothing on the server changes) from $ROOT"; else echo "RESTARTING liquidgov.us from $ROOT"; fi

remote() {
  "$SSH" -i "$WINKEY" -o IdentitiesOnly=yes -o StrictHostKeyChecking=accept-new "$HOST" bash -s -- "$1" < "$ROOT/deploy/remember3-remote.sh"
}

export LIQUIDGOV_DEPLOY_KEY="$WINKEY"
export LIQUIDGOV_DEPLOY_SSH="$SSH -i $WINKEY -o IdentitiesOnly=yes"

PRELOG="${TMPDIR:-/tmp}/remember3-preflight.txt"
# WSL vsock accept4/110 can drop the read-only preflight ssh too (polish1, 2026-11-10). One retry; any other
# failure, or a second drop, stops here (tests/repo/preflight_retry_check.py).
try=0
while true; do
  try=$((try + 1))
  if remote preflight 2>&1 | tee "$PRELOG"; then
    break
  fi
  if [ "$try" -ge 2 ] || ! grep -q "accept4 failed" "$PRELOG"; then
    echo PREFLIGHT_FAILED
    exit 1
  fi
  echo WSL_PREFLIGHT_RETRY
done
if ! grep -q '^ACTIVE=active$' "$PRELOG"; then echo PREFLIGHT_REFUSED; exit 1; fi
# a leftover copy that is byte-identical to the running program is this deploy's own, from an attempt that stopped
# after the backup (q56): the backup step reuses it. Any other leftover copy still refuses.
if ! grep -qE '^PRE_REMEMBER3_(ABSENT|SAME_AS_RUNNING)$' "$PRELOG"; then echo PREFLIGHT_REFUSED; exit 1; fi
if ! grep -q '^PRE_FLOW_PRESENT$' "$PRELOG"; then echo PREFLIGHT_REFUSED; exit 1; fi
if ! grep -q '^PRE_CITY_PRESENT$' "$PRELOG"; then echo PREFLIGHT_REFUSED; exit 1; fi
if ! grep -q '^PREFLIGHT_DONE$' "$PRELOG"; then echo PREFLIGHT_REFUSED; exit 1; fi

DRYLOG="${TMPDIR:-/tmp}/remember3-dry-run.txt"
# WSL vsock accept4/110 has closed rsync before any backup. One retry.
# Any other rsync failure stops here.
try=0
while true; do
  try=$((try + 1))
  if LIQUIDGOV_DEPLOY_DRY_RUN=1 bash "$ROOT/deploy/sync-to-droplet.sh" | tee "$DRYLOG"; then
    break
  fi
  if [ "$try" -ge 2 ] || ! grep -q "accept4 failed" "$DRYLOG"; then
    exit 1
  fi
  echo WSL_RSYNC_RETRY
done

python3 - "$DRYLOG" << 'PY'
import sys
allow = {
    "assets/apps/00-heading.html",
    "assets/apps/10-liquidgov.html",
    "assets/apps/20-liquidgov-how-to-add.html",
    "assets/apps/30-remember.html",
    "assets/remember-icon.png",
    "assets/remember-share.png",
    "src/site/core/http.cpp",
    "src/site/core/http_headers.cpp",
    "src/site/core/http_responses.cpp",
    "src/site/core/http_text.cpp",
    "src/site/core/http_wire.cpp",
    "src/site/features/admin/admin.cpp",
    "src/site/features/admin/admin.hpp",
    "src/site/features/admin/admin_comments.cpp",
    "src/site/features/admin/admin_lists.cpp",
    "src/site/features/admin/admin_proposals.cpp",
    "src/site/features/admin/admin_styles.cpp",
    "src/site/features/assets/apps_page.cpp",
    "src/site/features/assets/apps_page.hpp",
    "src/site/features/assets/assets_routes.cpp",
    "src/site/features/canvas/canvas.cpp",
    "src/site/features/canvas/canvas_icons.cpp",
    "src/site/features/canvas/canvas_icons.hpp",
    "src/site/features/feed/feed_compose_routes.cpp",
    "src/site/features/feed/feed_mix.cpp",
    "src/site/features/feed/feed_mix.hpp",
    "src/site/features/feed/feed_post_routes.cpp",
    "src/site/features/feed/feed_routes.cpp",
    "src/site/features/feed/feed_routes.hpp",
    "src/site/features/here/here.cpp",
    "src/site/features/here/here.hpp",
    "src/site/features/here/here_page.cpp",
    "src/site/features/here/here_ticket.cpp",
    "src/site/features/jukebox/jukebox_add_form.cpp",
    "src/site/features/jukebox/jukebox_coverflow.cpp",
    "src/site/features/jukebox/jukebox_lookup_routes.cpp",
    "src/site/features/jukebox/jukebox_me_routes.cpp",
    "src/site/features/jukebox/jukebox_owner_routes.cpp",
    "src/site/features/jukebox/jukebox_routes.cpp",
    "src/site/features/jukebox/jukebox_routes.hpp",
    "src/site/features/jukebox/jukebox_widget.cpp",
    "src/site/features/jukebox/jukebox_widget.hpp",
    "src/site/features/mail/mail_group_page_routes.cpp",
    "src/site/features/mail/mail_group_post_routes.cpp",
    "src/site/features/mail/mail_routes.cpp",
    "src/site/features/mail/mail_routes.hpp",
    "src/site/features/mail/mail_send_routes.cpp",
    "src/site/features/map/map_city_routes.cpp",
    "src/site/features/map/map_gnode.cpp",
    "src/site/features/map/map_links.cpp",
    "src/site/features/map/map_node_routes.cpp",
    "src/site/features/map/map_routes.cpp",
    "src/site/features/map/map_routes.hpp",
    "src/site/features/map/map_rules.cpp",
    "src/site/features/map/map_rules.hpp",
    "src/site/features/map/map_words.cpp",
    "src/site/features/pages/download_page.cpp",
    "src/site/features/profile/profile_edit_routes.cpp",
    "src/site/features/profile/profile_page_routes.cpp",
    "src/site/features/profile/profile_routes.cpp",
    "src/site/features/profile/profile_routes.hpp",
    "src/site/features/settings/settings_account_routes.cpp",
    "src/site/features/settings/settings_export_routes.cpp",
    "src/site/features/settings/settings_privacy_routes.cpp",
    "src/site/features/settings/settings_routes.cpp",
    "src/site/features/settings/settings_routes.hpp",
    "src/site/sources.cmake",
    "src/site/ui/page_icon.cpp",
    "src/site/ui/page_icon.hpp",
    "src/site/ui/page_marker.cpp",
    "src/site/ui/page_marker.hpp",
    "src/site/ui/page_share.cpp",
    "src/site/ui/page_share.hpp",
    "src/site/ui/remember_link.cpp",
    "src/site/ui/remember_link.hpp",
    "src/site/ui/shell.cpp",
    "src/site/ui/static_files.cpp",
    "tests/e2e/download_page.sh",
}
bad = []
content = []
for raw in open(sys.argv[1], encoding="utf-8", errors="replace"):
    line = raw.rstrip("\r\n")
    if len(line) < 12 or line[0] not in ".<>c*h":
        continue
    if line[0] == "*":
        if "deleting" in line:
            bad.append(line)
        continue
    if line[0] == ".":
        continue
    if line[1] == "d":
        continue
    path = line[11:].strip()
    content.append(path)
    if path not in allow:
        bad.append(line)
missing = sorted(allow - set(content))
print("CONTENT", len(content))
for path in content:
    print("SEND", path)
if missing:
    print("MISSING", " ".join(missing))
    bad.append("missing expected file")
if bad:
    print("DRY_REFUSED")
    for item in bad:
        print(item)
    sys.exit(1)
print("DRY_OK")
PY

# dry: stop here, before the backup (added by make-go.py)
# CI gate (added by make-go.py): deploy/ci-gate.sh
bash "$ROOT/deploy/ci-gate.sh" "${1:-}" || exit 1
if [ "${1:-}" = "dry" ]; then echo "DRY_ONLY_DONE: nothing on the server was changed. Run with go to deploy."; exit 0; fi

remote backup
cd "$ROOT"
unset LIQUIDGOV_DEPLOY_DRY_RUN
SYNCLOG="${TMPDIR:-/tmp}/remember3-sync.txt"
try=0
while true; do
  try=$((try + 1))
  if bash deploy/sync-to-droplet.sh | tee "$SYNCLOG"; then
    break
  fi
  if [ "$try" -ge 2 ] || ! grep -q "accept4 failed" "$SYNCLOG"; then
    exit 1
  fi
  echo WSL_RSYNC_RETRY
done
remote chown
remote build
journal="${TMPDIR:-/tmp}/remember3-restart-journal.txt"
remote restart | tee "$journal"
if grep -E "unknown record type|store open failed" "$journal"; then
  echo ROLLBACK_NEEDED
  exit 1
fi
echo GO_DONE
python3 "$ROOT/deploy/city-live-check.py"
echo CHECK_DONE
# records (added by make-go.py): the ctx log line and notes.md bullet from THIS run's real output
# (Brandon 2026-11-08); reached only after the public checks passed (set -e; city-live-check exits 1)
REC_COMMIT=$(sed -n 's/^Deploying commit \([0-9a-f][0-9a-f]*\).*/\1/p' "$SYNCLOG" | tail -1) || true
REC_PID=$(remote preflight 2>/dev/null | sed -n 's/^PID=\([0-9][0-9]*\)$/\1/p' | tail -1) || true
if [ -z "$REC_COMMIT" ] || [ -z "$REC_PID" ]; then
  echo "RECORD_FAILED: commit '$REC_COMMIT' / PID '$REC_PID' not found; write the records by hand from the log above"
else
  echo "RECORD ctx log: python C:/Users/Brandon/shared-context/tools/ctx.py log <who> deploy \"liquidgov.us Put the remEMBERer logo on the /remember tab icon and shared-link card, with the earlier hea... (remember3)\" --result ok --ref $REC_COMMIT"
  echo "RECORD notes.md: - **$(TZ=America/Los_Angeles date '+%Y-%m-%d %H:%M') PT -- Put the remEMBERer logo on the /remember tab icon and shared-link card, with the earlier header logo, remEMBERer on /apps and the modular split of http, map, jukebox, admin, here, canvas and the route files on liquidgov.us. Run from WSL. (remember3) LIVE (commit \`$REC_COMMIT\`, PID $REC_PID, public checks FAILS 0).**"
fi
