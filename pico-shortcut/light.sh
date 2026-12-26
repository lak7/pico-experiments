#!/bin/sh
# The helper that runs the Pico's light: ./light.sh install | remove | status
cd "$(dirname "$0")" || exit 1
ID=local.pico-light; P=$HOME/Library/LaunchAgents/$ID.plist; U=gui/$(id -u)
case "$1" in
install)
  mkdir -p "$HOME/Library/LaunchAgents"
  cat > "$P" <<X
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>Label</key><string>$ID</string>
  <key>ProgramArguments</key><array><string>/usr/bin/python3</string><string>$PWD/light.py</string></array>
  <key>RunAtLoad</key><true/>
  <key>KeepAlive</key><true/>
  <key>StandardOutPath</key><string>/tmp/pico-light.log</string>
  <key>StandardErrorPath</key><string>/tmp/pico-light.log</string>
</dict></plist>
X
  plutil -lint -s "$P" || exit 1
  launchctl bootout "$U/$ID" 2>/dev/null; sleep 1
  launchctl bootstrap "$U" "$P" && echo installed ;;
remove) launchctl bootout "$U/$ID"; rm -f "$P"; echo removed ;;
status) launchctl print "$U/$ID" 2>/dev/null | grep -E '^	(state|pid) ' || echo "not running"; ./light.py status; tail -5 /tmp/pico-light.log ;;
*) echo "usage: ./light.sh install | remove | status" ;;
esac
