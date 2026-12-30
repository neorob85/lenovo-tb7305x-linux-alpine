# random GLSL ES fragment shaders: gen.py N SEED > file (shaders separated by \0)
import random,sys
R=random.Random(int(sys.argv[2])); N=int(sys.argv[1])
def lit(): return '('+repr(round(R.choice([0.,1.,.5,2.,-1.,R.uniform(-2,2),R.uniform(0,1),R.uniform(-8,8)]),4))+')'
class G:
    def __init__(s): s.v=['u.x','u.y','w.x','w.y','w.z']; s.vecs=['vec4(u,w.xy)','w']; s.n=0; s.o=[]
    def f(s,d=0):
        k=R.random()
        if d>3 or k<.22: return R.choice(s.v)
        if k<.32: return lit()
        if k<.45: return 'k[%d].%s'%(R.randrange(16),R.choice('xyzw'))
        a=lambda:s.f(d+1); k=R.randrange(20)
        return [lambda:'(%s+%s)'%(a(),a()),lambda:'(%s-%s)'%(a(),a()),lambda:'(%s*%s)'%(a(),a()),lambda:'(%s*%s+%s)'%(a(),a(),a()),
         lambda:'min(%s,%s)'%(a(),a()),lambda:'max(%s,%s)'%(a(),a()),lambda:'clamp(%s,0.,1.)'%a(),lambda:'abs(%s)'%a(),lambda:'(-%s)'%a(),
         lambda:'floor(%s)'%a(),lambda:'fract(%s)'%a(),lambda:'sqrt(abs(%s)+.01)'%a(),lambda:'(%s/(abs(%s)+.25))'%(a(),a()),
         lambda:'mix(%s,%s,clamp(%s,0.,1.))'%(a(),a(),a()),lambda:'step(%s,%s)'%(a(),a()),lambda:'(%s<%s?%s:%s)'%(a(),a(),a(),a()),
         lambda:'dot(%s,%s)'%(s.vec(d+1),s.vec(d+1)),lambda:'length(%s)'%s.vec(d+1),lambda:'sin(clamp(%s,-3.,3.))'%a(),lambda:'pow(abs(%s)+.1,clamp(%s,-1.,1.))'%(a(),a())][k]()
    def vec(s,d):
        k=R.random()
        if k<.3: return R.choice(s.vecs)
        if k<.6: return 'k[%d]'%R.randrange(16)
        if k<.8: return 'vec4(%s,%s,%s,%s)'%tuple(s.f(d+2) for _ in range(4))
        return '(%s*%s+%s)'%(s.vec(d+1) if d<3 else 'w','k[%d]'%R.randrange(16),R.choice(s.vecs))
    def stmt(s,ind=0):
        k=R.random(); n='a%d'%s.n
        if k<.5 or ind>1:
            s.n+=1; s.o.append('float %s=clamp(%s,-9.,9.);'%(n,s.f())); s.v.append(n)
        elif k<.62:
            s.n+=1; s.o.append('vec4 %s=clamp(%s,-9.,9.);'%(n,s.vec(0))); s.vecs.append(n); s.v+=[n+'.'+c for c in 'xyzw']
        elif k<.72:
            s.n+=1; s.o.append('vec4 %s=texture2D(t,fract(vec2(%s,%s)*.1));'%(n,R.choice(s.v),R.choice(s.v))); s.vecs.append(n); s.v+=[n+'.'+c for c in 'xyzw']
        elif k<.93:
            s.n+=1; s.o.append('float %s=%s;'%(n,s.f())); c=R.choice(['%s<%s'%(s.f(2),s.f(2)),'k[%d].x>%s'%(R.randrange(16),lit()),'int(k[%d].z)==%d'%(R.randrange(16),R.randrange(3))])
            for h in ('if(%s){'%c,'}else{'):
                if h[0]=='}' and R.random()<.3: break
                s.o.append(h); v,ve=list(s.v),list(s.vecs)
                for _ in range(R.randrange(1,5)): s.stmt(ind+1)
                s.o.append('%s=clamp(%s,-9.,9.);'%(n,s.f())); s.v,s.vecs=v,ve
            s.o.append('}'); s.o.append('%s=clamp(%s,-9.,9.);'%(n,n)); s.v.append(n)
        elif k<.97:
            s.n+=1; s.o.append('float %s=%s;for(int i=0;i<%d;i++){%s=clamp(%s*.9+%s,-9.,9.);}'%(n,R.choice(s.v),R.randrange(2,30),n,n,s.f(2))); s.v.append(n)
        elif ind==0: s.o.append('if(%s<%s)discard;'%(s.f(2),lit()))
out=[]
for i in range(N):
    g=G()
    for _ in range(R.randrange(2,14)): g.stmt()
    e=','.join('fract(clamp(%s,-9.,9.)*.05+.5)'%g.f() for _ in range(3))
    out.append('precision highp float;varying vec2 u;varying vec4 w;uniform vec4 k[16];uniform sampler2D t;\nvoid main(){\n'+'\n'.join(g.o)+'\ngl_FragColor=vec4(%s,%s);}\n'%(e,'clamp(%s,0.,1.)'%g.f()))
sys.stdout.write('\0'.join(out)+'\0')
