#!/bin/sh
# strict.sh CMD ARGS... - run a cc65 tool and fail on any warning. A linker
# warning such as "jmp (abs) across page border" is a crash on the 6502.
# (After MELEE64's tools/cl65.sh.)
out=$("$@" 2>&1)
st=$?
[ -n "$out" ] && printf '%s\n' "$out" >&2
[ $st -ne 0 ] && exit $st
if printf '%s\n' "$out" | grep -q 'Warning'; then
    echo "strict.sh: warning: failing the build" >&2
    rm -f "$(printf '%s\n' "$@" | sed -n '/^-o$/{n;p;}')"
    exit 1
fi
