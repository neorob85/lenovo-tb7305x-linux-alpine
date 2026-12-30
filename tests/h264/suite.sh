#!/bin/sh
# suite.sh dir [vdtest options]: decode all the streams of a directory and compare them with name.md5
d=$1; shift
for f in $d/*.h264; do n=$(basename ${f%.h264}); printf '%-26s ' $n; $(dirname $0)/vdtest "$@" $f 2>/tmp/vdtest.err | python3 $(dirname $0)/md5.py $d/$n.md5 | tr '\n' ' '; tail -1 /tmp/vdtest.err; done
