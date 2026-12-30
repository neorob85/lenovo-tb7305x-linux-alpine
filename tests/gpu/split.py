# split.py FILE N > file: one shader for each variable of shader N, to find the instruction that goes wrong
import sys,re
t=open(sys.argv[1]).read().split('\0')[int(sys.argv[2])]; i=t.rindex('gl_FragColor'); d=0; L=[]
for l in t[:i].split('\n'):
    m=re.match(r'(float|vec4) (a\d+)=',l)
    if m and d==0: L+= [m[2]] if m[1]=='float' else [m[2]+'.'+c for c in 'xyzw']
    d+=l.count('{')-l.count('}') if not l.startswith('void') else 0
print(L,file=sys.stderr)
sys.stdout.write(''.join(t[:i]+'gl_FragColor=vec4(fract(clamp(%s,-9.,9.)*.05+.5),0,0,1);}\n\0'%v for v in L))
