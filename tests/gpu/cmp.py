# cmp.py A B: compares two results of "shaders"; a pixel is different if a colour is off by more than 4 of 255
import sys
a=open(sys.argv[1],'rb').read(); b=open(sys.argv[2],'rb').read(); P=64*64*4; assert len(a)==len(b),(len(a),len(b)); bad=[]
for i in range(len(a)//P):
    x,y=a[i*P:i*P+P],b[i*P:i*P+P]; d=sum(1 for j in range(0,P,4) if any(min(abs(x[j+c]-y[j+c]),255-abs(x[j+c]-y[j+c]) if c<3 else 255)>4 for c in range(4)))
    if d>64*64*.01: bad.append((d*100//4096,i))
print(len(a)//P,'shaders,',len(bad),'with more than 1% of different pixels',sorted(bad,reverse=True)[:25])
