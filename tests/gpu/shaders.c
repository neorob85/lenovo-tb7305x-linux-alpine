// SPDX-License-Identifier: GPL-2.0
// shaders FILE RESULT: draws 64x64 pixels with each shader made by gen.py and writes them (RGBA) to RESULT.
// SURFACELESS=1 runs it on a PC without a screen.
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <gbm.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define W 64
#define H 64
static GLuint sh(GLenum t,const char*s){GLuint o=glCreateShader(t);GLint ok;glShaderSource(o,1,&s,0);glCompileShader(o);glGetShaderiv(o,GL_COMPILE_STATUS,&ok);if(!ok){char b[999];glGetShaderInfoLog(o,999,0,b);printf("shader: %s\n",b);return 0;}return o;}
static GLuint prog(const char*v,const char*f){GLuint p=glCreateProgram();GLint ok;glAttachShader(p,sh(GL_VERTEX_SHADER,v));glAttachShader(p,sh(GL_FRAGMENT_SHADER,f));glBindAttribLocation(p,0,"p");glLinkProgram(p);glGetProgramiv(p,GL_LINK_STATUS,&ok);if(!ok){puts("link");exit(1);}return p;}
static unsigned char*px;
int main(int ac,char**av){
 if(ac!=3){puts("shaders FILE RESULT");return 1;}
 struct gbm_device*g=0;if(!getenv("SURFACELESS"))g=gbm_create_device(open("/dev/dri/renderD128",O_RDWR));
 PFNEGLGETPLATFORMDISPLAYEXTPROC gp=(void*)eglGetProcAddress("eglGetPlatformDisplayEXT");
 EGLDisplay d=getenv("SURFACELESS")?gp(EGL_PLATFORM_SURFACELESS_MESA,EGL_DEFAULT_DISPLAY,0):gp(EGL_PLATFORM_GBM_KHR,g,0);EGLint a,b;
 if(!eglInitialize(d,&a,&b)){printf("eglInitialize %#x\n",eglGetError());return 1;}
 eglBindAPI(EGL_OPENGL_ES_API);EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
 EGLContext x=eglCreateContext(d,EGL_NO_CONFIG_KHR,0,ca);if(!eglMakeCurrent(d,0,0,x)){printf("current %#x\n",eglGetError());return 1;}
 printf("%s | %s | %s\n",glGetString(GL_VENDOR),glGetString(GL_RENDERER),glGetString(GL_VERSION));

 GLuint t[2],fb;glGenTextures(2,t);glGenFramebuffers(1,&fb);
 glBindTexture(GL_TEXTURE_2D,t[0]);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,W,H,0,GL_RGBA,GL_UNSIGNED_BYTE,0);
 glBindFramebuffer(GL_FRAMEBUFFER,fb);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t[0],0);
 unsigned char im[16*16*4];for(int i=0;i<1024;i++)im[i]=(i*2654435761u)>>24;
 glBindTexture(GL_TEXTURE_2D,t[1]);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,16,16,0,GL_RGBA,GL_UNSIGNED_BYTE,im);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
 FILE*f=fopen(av[1],"rb");fseek(f,0,2);long n=ftell(f);rewind(f);char*s=malloc(n+1);fread(s,1,n,f);s[n]=0;f=fopen(av[2],"wb");
 px=malloc(W*H*4);float q[]={-1,-1,1,-1,-1,1,1,1},k[64];for(int i=0;i<64;i++)k[i]=((int)((i*7919u+13)%97)-48)/16.f;for(int i=0;i<16;i++)k[i*4+2]=i%4;
 glViewport(0,0,W,H);glEnableVertexAttribArray(0);glVertexAttribPointer(0,2,GL_FLOAT,0,0,q);
 int c=0;for(char*p=s;p<s+n;p+=strlen(p)+1,c++){
  GLuint o=prog("attribute vec4 p;varying vec2 u;varying vec4 w;void main(){gl_Position=p;u=p.xy*2.;w=vec4(p.x*p.y,p.yx*.7+.3,1.5-p.x);}",p);
  glUseProgram(o);glUniform4fv(glGetUniformLocation(o,"k"),16,k);
  if(c%2){glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);}else glDisable(GL_BLEND);
  glClearColor(.2,.4,.6,.8);glClear(GL_COLOR_BUFFER_BIT);glDrawArrays(GL_TRIANGLE_STRIP,0,4);
  glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,px);fwrite(px,1,W*H*4,f);glDeleteProgram(o);}
 fclose(f);printf("%d shaders, GL error %#x\n",c,glGetError());return 0;}
