#!/bin/bash
set -euo pipefail
pulseaudio --start --exit-idle-time=-1
pactl load-module module-null-sink sink_name=pepekeytest
export PULSE_SOURCE=pepekeytest.monitor
espeak -v en-us -s 135 -w "$RUNNER_TEMP/fixture.wav" 'Hello, this is a test of speech recognition on my computer.'
timeout 30 /opt/pepekey/pepekey --smoke-test >"$RUNNER_TEMP/test.log" &
pid=$!
for i in {1..100}; do
 if grep -q LISTENING "$RUNNER_TEMP/test.log"; then break; fi
 sleep 0.1
done
sleep 0.4
paplay --device=pepekeytest "$RUNNER_TEMP/fixture.wav"
wait "$pid" || { cat "$RUNNER_TEMP/test.log"; exit 1; }
cat "$RUNNER_TEMP/test.log"
grep -Ei 'hello|test|speech|computer' "$RUNNER_TEMP/test.log"

# Exercise the normal single-instance command path and the Xvfb clipboard.
export XDG_CONFIG_HOME="$RUNNER_TEMP/pepekey-config"
mkdir -p "$XDG_CONFIG_HOME"
printf 11 >"$XDG_CONFIG_HOME/pepekey.conf"
/opt/pepekey/pepekey --toggle &
app_pid=$!
trap 'kill "$app_pid" 2>/dev/null || true' EXIT
for i in {1..100}; do
 if pactl list short source-outputs | grep -q .; then break; fi
 sleep 0.1
done
pactl list short source-outputs | grep -q .
sleep 0.4
paplay --device=pepekeytest "$RUNNER_TEMP/fixture.wav"
sleep 0.4
timeout 10 /opt/pepekey/pepekey --toggle
for i in {1..80}; do
 if timeout 2 xclip -selection clipboard -out >"$RUNNER_TEMP/paste.txt" 2>/dev/null && [[ -s "$RUNNER_TEMP/paste.txt" ]]; then break; fi
 sleep 0.1
done
grep -Ei 'hello|test|speech|computer' "$RUNNER_TEMP/paste.txt"
echo 'Desktop toggle and clipboard OK'
