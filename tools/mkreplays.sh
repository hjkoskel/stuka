#!/bin/sh
# Records the replays from the scripted flights:
#   tests/replays/NAME.rep  from each flight in tests/*.script (regression)
#   data/demos/demoN.rep    from the lines of tools/demos.txt (attract mode)
# A replay holds a checksum of the state it ends in, so these must be
# recorded again after a deliberate change to the simulation:
#   make replays
set -e
cd "$(dirname "$0")/.."
mkdir -p tests/replays data/demos

for s in tests/*.script; do
    args=$(sed -n 's/^#args //p' "$s")
    case " $args " in *" --title "*) continue;; esac     # menus, not a sortie
    ticks=$(sed -n 's/^#ticks //p' "$s")
    name=$(basename "$s" .script)
    ./stuka_headless $args --no-save --script "$s" --ticks "${ticks:-2400}" \
        --record "tests/replays/$name.rep" > /dev/null
    echo "recorded tests/replays/$name.rep"
done

n=0
grep -v '^#' tools/demos.txt | while read -r script ticks args; do
    [ -n "$script" ] || continue
    n=$((n + 1))
    ./stuka_headless $args --no-save --script "$script" --ticks "$ticks" \
        --record "data/demos/demo$n.rep" > /dev/null
    echo "recorded data/demos/demo$n.rep"
done
