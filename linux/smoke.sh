#!/bin/bash
set -euo pipefail
pulseaudio --start --exit-idle-time=-1
pactl load-module module-null-sink sink_name=voxkeytest
export PULSE_SOURCE=voxkeytest.monitor
espeak -v en-us -s 135 -w "$RUNNER_TEMP/fixture.wav" 'Hello, this is a test of speech recognition on my computer.'
timeout 30 /opt/voxkey/voxkey --smoke-test >"$RUNNER_TEMP/test.log" &
pid=$!
for i in {1..100}; do
 if grep -q LISTENING "$RUNNER_TEMP/test.log"; then break; fi
 sleep 0.1
done
sleep 0.4
paplay --device=voxkeytest "$RUNNER_TEMP/fixture.wav"
wait "$pid" || { cat "$RUNNER_TEMP/test.log"; exit 1; }
cat "$RUNNER_TEMP/test.log"
grep -Ei 'hello|test|speech|computer' "$RUNNER_TEMP/test.log"
