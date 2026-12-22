/* declaracoes minimas X11/GLX/GL p/ o teste (VM sem headers de dev) */
typedef struct _XDisplay Display; typedef unsigned long Window; typedef unsigned long XID;
typedef struct { void *visual; XID visualid; int screen; int depth; int c_class;
  unsigned long red_mask,green_mask,blue_mask; int colormap_size,bits_per_rgb; } XVisualInfo;
typedef struct __GLXcontextRec *GLXContext;
Display *XOpenDisplay(const char*); int XDefaultScreen(Display*);
#define DefaultScreen(d) XDefaultScreen(d)
Window XRootWindow(Display*,int);
#define RootWindow(d,s) XRootWindow(d,s)
Window XCreateSimpleWindow(Display*,Window,int,int,unsigned,unsigned,unsigned,unsigned long,unsigned long);
int XMapWindow(Display*,Window);
XVisualInfo *glXChooseVisual(Display*,int,int*);
GLXContext glXCreateContext(Display*,XVisualInfo*,GLXContext,int);
int glXMakeCurrent(Display*,Window,GLXContext);
void glXSwapBuffers(Display*,Window);
void *glXGetProcAddressARB(const unsigned char*);
#define GLX_RGBA 4
#define GLX_DOUBLEBUFFER 5
#define GLX_DEPTH_SIZE 12
#define None 0L
void glViewport(int,int,int,int); void glClearColor(float,float,float,float);
void glClear(unsigned); void glEnable(unsigned); void glBlendFunc(unsigned,unsigned);
void glBegin(unsigned); void glEnd(void); void glColor4f(float,float,float,float);
void glVertex2f(float,float);
#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_DEPTH_BUFFER_BIT 0x100
#define GL_DEPTH_TEST 0x0B71
#define GL_BLEND 0x0BE2
#define GL_SRC_ALPHA 0x302
#define GL_ONE_MINUS_SRC_ALPHA 0x303
#define GL_QUADS 7
