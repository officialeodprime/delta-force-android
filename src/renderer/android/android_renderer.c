/* Android: software-mode-only GLES3 renderer for the DSR protocol.
 * Surfaces are RGBA8 textures holding BGRA bytes; the shader swaps R and B. */
#include "../linux/renderer.h"
#include "../../dsr/dsr_proto.h"
#include <GLES3/gl3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXSURF 65536
long dsr_stat[8];
typedef struct { GLuint tex; uint32_t w,h,fmt,level,root; int used; } Surf;
struct DSRRenderer { Surf *s; uint32_t presented; GLuint prog,vao; GLint loc; };

static const char *VS =
"#version 300 es\n"
"out vec2 uv;\n"
"void main() { vec2 c=vec2(float(gl_VertexID&1),float((gl_VertexID>>1)&1));\n"
" gl_Position=vec4(c.x*2.0-1.0,1.0-c.y*2.0,0.0,1.0); uv=c; }\n";
static const char *FS =
"#version 300 es\n"
"precision mediump float;\n"
"in vec2 uv; out vec4 o; uniform sampler2D image;\n"
"void main() { o=vec4(texture(image,uv).bgr,1.0); }\n";

static GLuint mk(GLenum t, const char *src) {
 GLuint s=glCreateShader(t); glShaderSource(s,1,&src,NULL); glCompileShader(s);
 GLint ok=0; glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
 if(!ok) { char log[512]; glGetShaderInfoLog(s,512,NULL,log); fprintf(stderr,"shader: %s\n",log); }
 return s;
}
static Surf *surf(DSRRenderer *r, uint32_t id) { return id && id<MAXSURF && r->s[id].used ? &r->s[id] : NULL; }

DSRRenderer *dsr_gl_create(const char *dir) {
 (void)dir;
 DSRRenderer *r=calloc(1,sizeof *r); if(!r) return NULL;
 r->s=calloc(MAXSURF,sizeof(Surf)); if(!r->s) { free(r); return NULL; }
 GLuint v=mk(GL_VERTEX_SHADER,VS), f=mk(GL_FRAGMENT_SHADER,FS);
 r->prog=glCreateProgram(); glAttachShader(r->prog,v); glAttachShader(r->prog,f); glLinkProgram(r->prog);
 GLint ok=0; glGetProgramiv(r->prog,GL_LINK_STATUS,&ok);
 if(!ok) { char log[512]; glGetProgramInfoLog(r->prog,512,NULL,log); fprintf(stderr,"link: %s\n",log); }
 glDeleteShader(v); glDeleteShader(f);
 r->loc=glGetUniformLocation(r->prog,"image");
 glGenVertexArrays(1,&r->vao);
 return r;
}
void dsr_gl_destroy(DSRRenderer *r) {
 if(!r) return;
 for(uint32_t i=1;i<MAXSURF;i++) if(r->s[i].used && r->s[i].root==i && r->s[i].tex) glDeleteTextures(1,&r->s[i].tex);
 glDeleteProgram(r->prog); glDeleteVertexArrays(1,&r->vao); free(r->s); free(r);
}

static void create_surface(DSRRenderer *r, const uint32_t *p) {
 uint32_t id=p[0],w=p[1],h=p[2],fmt=p[4],parent=p[5],level=p[6];
 if(!id || id>=MAXSURF || !w || !h) return;
 Surf *s=&r->s[id];
 if(s->used && s->root==id && s->tex) glDeleteTextures(1,&s->tex);
 memset(s,0,sizeof *s); s->w=w; s->h=h; s->fmt=fmt; s->level=level; s->root=id; s->used=1;
 Surf *pa = parent!=id ? surf(r,parent) : NULL;
 if(pa) { s->tex=pa->tex; s->root=pa->root; return; }
 if(fmt==3 || (fmt>=4 && fmt<=9)) return;
 glGenTextures(1,&s->tex); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,s->tex);
 glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
}

static void upload(DSRRenderer *r, const uint32_t *p, uint32_t size) {
 Surf *s=surf(r,p[0]); if(!s) return;
 uint32_t x=p[1],y=p[2],w=p[3],h=p[4],pitch=p[5];
 if(s->fmt==3 || s->fmt>=4 || !s->tex || s->level || !w || !h) return;
 if((uint64_t)pitch<(uint64_t)w*4 || 24ull+(uint64_t)pitch*h>size) return;
 if((uint64_t)x+w>s->w || (uint64_t)y+h>s->h) return;
 glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,s->tex);
 glPixelStorei(GL_UNPACK_ROW_LENGTH,pitch/4);
 glTexSubImage2D(GL_TEXTURE_2D,0,x,y,w,h,GL_RGBA,GL_UNSIGNED_BYTE,p+6);
 glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
}

int dsr_gl_exec(DSRRenderer *r, uint32_t op, const uint8_t *data, uint32_t size) {
 const uint32_t *p=(const uint32_t *)data;
 switch(op) {
 case DSR_SURFACE_CREATE: if(size>=28) create_surface(r,p); break;
 case DSR_SURFACE_DESTROY:
  if(size>=4 && p[0]<MAXSURF) {
   Surf *s=&r->s[p[0]];
   if(s->used && s->root==p[0] && s->tex) glDeleteTextures(1,&s->tex);
   memset(s,0,sizeof *s);
  }
  break;
 case DSR_SURFACE_UPLOAD: if(size>=24) upload(r,p,size); break;
 case DSR_PRESENT: if(size<4) return 0; r->presented=p[0]; return 1;
 default: break;
 }
 return 0;
}

void dsr_gl_size(DSRRenderer *r, uint32_t *w, uint32_t *h) {
 Surf *s=surf(r,r->presented); *w=s?s->w:0; *h=s?s->h:0;
}

void dsr_gl_present(DSRRenderer *r, int width, int height) {
 Surf *s=surf(r,r->presented); if(!s || !s->tex || width<=0 || height<=0) return;
 glBindFramebuffer(GL_FRAMEBUFFER,0); glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST);
 glViewport(0,0,width,height); glClearColor(0,0,0,1); glClear(GL_COLOR_BUFFER_BIT);
 double sc=(double)width/s->w; if((double)height/s->h<sc) sc=(double)height/s->h;
 int w=(int)(s->w*sc),h=(int)(s->h*sc); glViewport((width-w)/2,(height-h)/2,w,h);
 glUseProgram(r->prog); glBindVertexArray(r->vao);
 glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,s->tex); glUniform1i(r->loc,0);
 glDrawArrays(GL_TRIANGLE_STRIP,0,4);
}

void dsr_gl_queries(DSRRenderer *r, volatile uint32_t *results) { (void)r; (void)results; }
void dsr_gl_poll_queries(DSRRenderer *r) { (void)r; }
void dsr_gl_readback(DSRRenderer *r, void *data, size_t size, volatile uint32_t *done) {
 (void)r; (void)data; (void)size; if(done) *done=1;
}
int dsr_gl_screenshot(DSRRenderer *r, const char *path) { (void)r; (void)path; return -1; }
int dsr_gl_display_screenshot(const char *path, int width, int height) { (void)path; (void)width; (void)height; return -1; }

void dsr_gl_rect(int x,int y,int w,int h,float r,float g,float b) {
 glEnable(GL_SCISSOR_TEST); glScissor(x,y,w,h); glClearColor(r,g,b,1); glClear(GL_COLOR_BUFFER_BIT); glDisable(GL_SCISSOR_TEST);
}
