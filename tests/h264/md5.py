# compares the frames on stdin (NV12, size from the framemd5 reference) with the reference
import sys, hashlib
ref, size = [], 0
for l in open(sys.argv[1]):
    if l[0] != '#':
        f = l.split(','); size = int(f[4]); ref.append((size, f[5].strip()))
got = []; i = 0
while True:
    s = ref[min(i, len(ref) - 1)][0]; b = sys.stdin.buffer.read(s)
    if len(b) < s: break
    got.append(hashlib.md5(b).hexdigest()); i += 1
r = [x[1] for x in ref]; bad = [i for i, (a, b) in enumerate(zip(r, got)) if a != b]
print('%-7s %d/%d wrong %d %s' % ('OK' if r == got else 'DIFF', len(got), len(r), len(bad), bad[:6]))
