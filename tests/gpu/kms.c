// SPDX-License-Identifier: GPL-2.0
// kms [/dev/dri/cardN [pictures [seconds to wait]]]: OpenGL ES on the real screen, with the same steps as Slint: GBM surface, EGL, page flips.
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <string.h>
#include <errno.h>
#include <gbm.h>
#include <xf86drm.h>
#include <xf86drmMode.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#define CK(x) do { if (!(x)) { printf("%s failed: egl 0x%x errno %s\n", #x, eglGetError(), strerror(errno)); return 1; } printf("ok %s\n", #x); } while (0)
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;}
int main(int c,char**v){
  setvbuf(stdout,0,_IONBF,0);
  int fd=open(c>1?v[1]:"/dev/dri/card0",O_RDWR|O_CLOEXEC); CK(fd>=0);
  drmSetMaster(fd);
  drmModeRes*r=drmModeGetResources(fd); CK(r);
  drmModeConnector*k=drmModeGetConnector(fd,r->connectors[0]); CK(k&&k->count_modes);
  drmModeModeInfo m=k->modes[0]; unsigned crtc=r->crtcs[0]; printf("mode %dx%d\n",m.hdisplay,m.vdisplay);
  struct gbm_device*g=gbm_create_device(fd); CK(g); printf("gbm backend %s\n",gbm_device_get_backend_name(g));
  struct gbm_surface*s=gbm_surface_create(g,m.hdisplay,m.vdisplay,GBM_FORMAT_XRGB8888,GBM_BO_USE_SCANOUT|GBM_BO_USE_RENDERING); CK(s);
  EGLDisplay d=eglGetPlatformDisplay(EGL_PLATFORM_GBM_KHR,g,NULL); CK(d); EGLint a,b; CK(eglInitialize(d,&a,&b));
  printf("EGL %s %s\n",eglQueryString(d,EGL_VENDOR),eglQueryString(d,EGL_VERSION));
  EGLint at[]={EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_STENCIL_SIZE,8,EGL_NONE};
  EGLConfig cf[64],cfg=0; EGLint n=0; CK(eglChooseConfig(d,at,cf,64,&n)); printf("%d configs\n",n);
  for(int i=0;i<n;i++){EGLint f,al;eglGetConfigAttrib(d,cf[i],EGL_NATIVE_VISUAL_ID,&f);eglGetConfigAttrib(d,cf[i],EGL_ALPHA_SIZE,&al);if(f==GBM_FORMAT_XRGB8888&&!cfg)cfg=cf[i];}
  CK(cfg); eglBindAPI(EGL_OPENGL_ES_API); EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
  EGLContext x=eglCreateContext(d,cfg,NULL,ca); CK(x!=EGL_NO_CONTEXT);
  EGLSurface w=eglCreatePlatformWindowSurface(d,cfg,s,NULL); CK(w!=EGL_NO_SURFACE); CK(eglMakeCurrent(d,w,w,x));
  printf("%s | %s\n",glGetString(GL_RENDERER),glGetString(GL_VERSION));
  struct gbm_bo*old=0; unsigned oldfb=0; double t0=now(),cpu; int N=c>2?atoi(v[2]):120; struct timespec q;
  for(int i=0;i<N;i++){
    glDisable(GL_SCISSOR_TEST); glClearColor(.1,.1,.2,1); glClear(GL_COLOR_BUFFER_BIT); glEnable(GL_SCISSOR_TEST);
    glScissor((i*8)%m.hdisplay,100,100,200); glClearColor(1,.5,0,1); glClear(GL_COLOR_BUFFER_BIT);
    glScissor(0,0,60,30); glClearColor(0,1,0,1); glClear(GL_COLOR_BUFFER_BIT); // green: bottom left
    if(!eglSwapBuffers(d,w)){printf("swap 0x%x\n",eglGetError());return 1;}
    struct gbm_bo*o=gbm_surface_lock_front_buffer(s); if(!o){puts("lock failed");return 1;}
    unsigned fb=0,h[4]={gbm_bo_get_handle(o).u32},p[4]={gbm_bo_get_stride(o)},of[4]={0};
    if(!i)printf("bo stride %u modifier %llx\n",p[0],(unsigned long long)gbm_bo_get_modifier(o));
    if(drmModeAddFB2(fd,m.hdisplay,m.vdisplay,GBM_FORMAT_XRGB8888,h,p,of,&fb,0)){perror("addfb");return 1;}
    if(!i){ if(drmModeSetCrtc(fd,crtc,fb,0,0,&k->connector_id,1,&m)){perror("setcrtc");return 1;} }
    else { if(drmModePageFlip(fd,crtc,fb,DRM_MODE_PAGE_FLIP_EVENT,0)){perror("flip");return 1;} drmEventContext e={.version=2}; drmHandleEvent(fd,&e); }
    if(oldfb)drmModeRmFB(fd,oldfb); oldfb=fb; if(old)gbm_surface_release_buffer(s,old); old=o;
  }
  clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&q); cpu=q.tv_sec*1e3+q.tv_nsec/1e6;
  printf("%d frames, %.1f fps, cpu %.1f ms each\n",N,N*1e3/(now()-t0),cpu/N); puts("PASS"); sleep(c>3?atoi(v[3]):0); return 0;}
