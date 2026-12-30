// SPDX-License-Identifier: GPL-2.0
// speed: like pixels.c, but it measures 1 and 8 full screen layers with different shaders
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <gbm.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/resource.h>
#define W 1024
#define H 600
static double now(){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static double cpu(){struct rusage r;getrusage(RUSAGE_SELF,&r);return r.ru_utime.tv_sec+r.ru_stime.tv_sec+(r.ru_utime.tv_usec+r.ru_stime.tv_usec)*1e-6;}
static GLuint sh(GLenum t,const char*s){GLuint o=glCreateShader(t);GLint ok;glShaderSource(o,1,&s,0);glCompileShader(o);glGetShaderiv(o,GL_COMPILE_STATUS,&ok);if(!ok){char b[999];glGetShaderInfoLog(o,999,0,b);printf("shader: %s\n",b);exit(1);}return o;}
static GLuint prog(const char*v,const char*f){GLuint p=glCreateProgram();GLint ok;glAttachShader(p,sh(GL_VERTEX_SHADER,v));glAttachShader(p,sh(GL_FRAGMENT_SHADER,f));glBindAttribLocation(p,0,"p");glLinkProgram(p);glGetProgramiv(p,GL_LINK_STATUS,&ok);if(!ok){puts("link");exit(1);}return p;}
static int bad;static unsigned char*px;
static void check(const char*n,int x,int y,int r,int g,int b,int tol){unsigned char*c=px+(y*W+x)*4;int ok=abs(c[0]-r)<=tol&&abs(c[1]-g)<=tol&&abs(c[2]-b)<=tol;if(!ok)bad++;printf("%s (%d,%d) = %d,%d,%d expected %d,%d,%d %s\n",n,x,y,c[0],c[1],c[2],r,g,b,ok?"ok":"WRONG");}
#define BENCH(name,n,...) {glFinish();double a=now(),c=cpu();for(int f=0;f<n;f++){__VA_ARGS__;glFinish();}double d=now()-a;printf("%-34s %6.1f fps  %5.1f ms  cpu %4.1f ms\n",name,n/d,d/n*1e3,(cpu()-c)/n*1e3);}
int main(){
 int fd=open("/dev/dri/renderD128",O_RDWR);struct gbm_device*g=gbm_create_device(fd);
 PFNEGLGETPLATFORMDISPLAYEXTPROC gp=(void*)eglGetProcAddress("eglGetPlatformDisplayEXT");
 EGLDisplay d=getenv("SURFACELESS")?gp(EGL_PLATFORM_SURFACELESS_MESA,EGL_DEFAULT_DISPLAY,0):gp(EGL_PLATFORM_GBM_KHR,g,0);EGLint a,b;
 if(!eglInitialize(d,&a,&b)){printf("eglInitialize %#x\n",eglGetError());return 1;}
 eglBindAPI(EGL_OPENGL_ES_API);EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
 EGLContext x=eglCreateContext(d,EGL_NO_CONFIG_KHR,0,ca);if(!eglMakeCurrent(d,0,0,x)){printf("current %#x\n",eglGetError());return 1;}
 printf("%s | %s | %s\n",glGetString(GL_VENDOR),glGetString(GL_RENDERER),glGetString(GL_VERSION));
 GLuint t[2],fb;glGenTextures(2,t);glGenFramebuffers(1,&fb);
 glBindTexture(GL_TEXTURE_2D,t[0]);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,W,H,0,GL_RGBA,GL_UNSIGNED_BYTE,0);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
 glBindFramebuffer(GL_FRAMEBUFFER,fb);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t[0],0);
 printf("framebuffer %s\n",glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE?"complete":"INCOMPLETE");
 px=malloc(W*H*4);unsigned char*im=malloc(W*H*4);for(int i=0;i<W*H;i++){im[i*4]=i%W/4;im[i*4+1]=i/W/3;im[i*4+2]=128;im[i*4+3]=255;}
 glBindTexture(GL_TEXTURE_2D,t[1]);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,W,H,0,GL_RGBA,GL_UNSIGNED_BYTE,im);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
 GLuint col=prog("attribute vec4 p;void main(){gl_Position=p;}","precision mediump float;uniform vec4 c;void main(){gl_FragColor=c;}");
 GLuint tex=prog("attribute vec4 p;varying vec2 u;void main(){gl_Position=p;u=p.xy*.5+.5;}","precision mediump float;varying vec2 u;uniform sampler2D s;uniform float o;void main(){gl_FragColor=texture2D(s,u)*o;}");
 glViewport(0,0,W,H);glEnableVertexAttribArray(0);
 float full[]={-1,-1,1,-1,-1,1,1,1},left[]={-1,-1,0,-1,-1,1,0,1};
 glClearColor(1,.5,0,1);glClear(GL_COLOR_BUFFER_BIT);glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,px);check("clear",500,300,255,128,0,1);
 glUseProgram(col);glUniform4f(glGetUniformLocation(col,"c"),0,0,.5,.5);glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
 glVertexAttribPointer(0,2,GL_FLOAT,0,0,left);glDrawArrays(GL_TRIANGLE_STRIP,0,4);glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,px);
 check("blend",100,300,128,64,128,2);check("outside",900,300,255,128,0,1);
 glDisable(GL_BLEND);glUseProgram(tex);glUniform1f(glGetUniformLocation(tex,"o"),1);glVertexAttribPointer(0,2,GL_FLOAT,0,0,full);glDrawArrays(GL_TRIANGLE_STRIP,0,4);glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,px);
 check("texture",100,90,25,30,128,2);check("texture",1000,590,250,196,128,2);
 int diff=0;for(int i=0;i<W*H*4;i++)if(abs(px[i]-im[i])>2)diff++;printf("texture: %d of %d values differ\n",diff,W*H*4);if(diff)bad++;

 GLuint add=prog("attribute vec4 p;varying vec2 u;void main(){gl_Position=p;u=p.xy*.5+.5;}","precision mediump float;varying vec2 u;void main(){gl_FragColor=vec4(u,0.,.5);}");
 GLuint hv=prog("attribute vec4 p;varying vec2 u;void main(){gl_Position=p;u=p.xy*.5+.5;}","precision highp float;varying vec2 u;uniform float o;void main(){vec4 a=vec4(u,o,o);for(int i=0;i<16;i++)a=a*a+vec4(.1,.2,.3,.4);gl_FragColor=a;}");
 GLuint t1;glGenTextures(1,&t1);
 #define LAY(n) for(int k=0;k<n;k++)glDrawArrays(GL_TRIANGLE_STRIP,0,4)
 glDisable(GL_BLEND);
 for(int bl=0;bl<2;bl++){ if(bl){glEnable(GL_BLEND);puts("-- blend");}
 glUseProgram(col); BENCH("uniform colour x1",20,LAY(1)); BENCH("uniform colour x8",10,LAY(8));
 glUseProgram(add); BENCH("varying x1",20,LAY(1)); BENCH("varying x8",10,LAY(8));
 glUseProgram(hv); BENCH("64 mad x1",10,LAY(1)); BENCH("64 mad x8",5,LAY(8));
 glUseProgram(tex); BENCH("texture linear x1",10,LAY(1)); BENCH("texture linear x8",5,LAY(8));
 }
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
 BENCH("texture nearest x8",5,LAY(8));
 glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,16,16,0,GL_RGBA,GL_UNSIGNED_BYTE,im); BENCH("texture 16x16 x8",5,LAY(8));
 glViewport(0,0,W/2,H/2); BENCH("texture 16x16 x8, quarter area",5,LAY(8));
 glViewport(0,0,8,8); BENCH("texture 16x16 x8, 8x8 pixels",5,LAY(8));
 printf("GL error %#x\n%s\n",glGetError(),bad?"FAIL":"PASS");return bad;
}
