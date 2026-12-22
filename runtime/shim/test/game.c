/* "jogo" falso p/ provar o overlay: cena colorida, swap via stub EGL,
 * injecao de teclas por tempo (nhne_overlay_inject_key do shim).
 * Uso: game [both|keys] [segundos] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <time.h>
#include "gldecl.h"
Display *g_dpy; Window g_win;
unsigned int eglSwapBuffers(void*,void*);
static double now(void){struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);
  return ts.tv_sec+ts.tv_nsec/1e9;}
int main(int argc,char**argv){
  const char*mode=argc>1?argv[1]:"both";
  double dur=argc>2?atof(argv[2]):3.0;
  g_dpy=XOpenDisplay(NULL); if(!g_dpy){fprintf(stderr,"sem display\n");return 1;}
  int attrs[]={GLX_RGBA,GLX_DOUBLEBUFFER,GLX_DEPTH_SIZE,24,None};
  XVisualInfo*vi=glXChooseVisual(g_dpy,DefaultScreen(g_dpy),attrs);
  g_win=XCreateSimpleWindow(g_dpy,RootWindow(g_dpy,vi->screen),0,0,1366,768,0,0,0);
  XMapWindow(g_dpy,g_win);
  GLXContext ctx=glXCreateContext(g_dpy,vi,NULL,1);
  glXMakeCurrent(g_dpy,g_win,ctx);
  void (*inject)(int,int)=dlsym(RTLD_DEFAULT,"nhne_overlay_inject_key");
  int step=0;
  if(!strcmp(mode,"keys")&&inject){ inject(59,1); inject(59,0); } /* F1 */
  double t0=now(); int frames=0;
  while(now()-t0<dur){
    glViewport(0,0,1366,768);
    glClearColor(0.10f,0.25f,0.45f,1); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST); glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_QUADS);
    for(int i=0;i<40;i++){ float x=(i%10)*130+20,y=(i/10)*170+40;
      glColor4f(0.2f+0.02f*i,0.7f,0.3f,0.9f);
      glVertex2f(x/683-1,1-y/384);glVertex2f((x+90)/683-1,1-y/384);
      glVertex2f((x+90)/683-1,1-(y+110)/384);glVertex2f(x/683-1,1-(y+110)/384); }
    glEnd();
    eglSwapBuffers(NULL,(void*)0x1234);
    frames++;
    if(!strcmp(mode,"keys")&&inject){
      double el=now()-t0;
      struct{double t;int a,b;} seq[]={
        {0.6,60,60},          /* F2 abre */
        {0.8,108,108},        /* baixo */
        {1.0,108,108},        /* baixo -> fps */
        {1.2,105,105},        /* esquerda: 60->30 */
        {1.5,108,108},        /* volume */
        {1.7,106,106},        /* volume +5 */
        {2.0,108,108},        /* controle 0 */
        {2.2,28,28},          /* Enter: captura */
        {2.5,45,45}};         /* tecla X */
      if(step<9&&el>seq[step].t){inject(seq[step].a,1);inject(seq[step].b,0);step++;}
    }
  }
  printf("frames=%d em %.2fs = %.1f fps\n",frames,now()-t0,frames/(now()-t0));
  return 0;
}
