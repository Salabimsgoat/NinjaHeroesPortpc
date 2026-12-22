/* stub libEGL p/ teste: swap = glXSwapBuffers, query = 1366x768 */
#include "gldecl.h"
extern Display *g_dpy; extern Window g_win;
typedef unsigned int EGLBoolean;
EGLBoolean eglSwapBuffers(void*d,void*s){(void)d;(void)s;glXSwapBuffers(g_dpy,g_win);return 1;}
EGLBoolean eglQuerySurface(void*d,void*s,int attr,int*v){(void)d;(void)s;
  *v = attr==0x3057?1366:768; return 1;}
void *eglGetCurrentContext(void){return (void*)0xC0FFEE;}
void *eglGetProcAddress(const char*n){return (void*)glXGetProcAddressARB((const unsigned char*)n);}
