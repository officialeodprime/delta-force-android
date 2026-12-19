/* Android touch controls: left = move stick (WASD), right = look drag / tap = click, buttons at the right edge. */
#include <math.h>
extern void dsr_gl_rect(int x,int y,int w,int h,float r,float g,float b);
#define LOOK_SENS 0.5   /* DirectInput units per touch pixel: raise to turn faster */
enum { B_FIRE, B_ZOOM, B_RELOAD, B_JUMP, B_CROUCH, B_WEAPON, B_ESC, B_KB, NB };
typedef struct { int x,y,s; float r,g,b; } Btn;
typedef struct { SDL_FingerID id; int on,role,btn; float x0,y0,x,y,px,py; Uint32 t0; } Fng;   /* role 1 stick, 2 look, 3 button */
static Fng fng[8]; static int bdown[NB],wasd[4],stick_on,tap_stage,dw,dh; static Uint32 tap_t;
static void layout(Btn *b,int W,int H) {
 double u=H/6.0;
#define BT(i,xx,yy,ss,R_,G_,B_) b[i]=(Btn){(int)(xx),(int)(yy),(int)(ss),R_,G_,B_}
 BT(B_FIRE,W-2.2*u,H-2.2*u,1.8*u,1,0.2f,0.2f);   BT(B_ZOOM,W-1.3*u,H-3.6*u,1.1*u,0,1,1);
 BT(B_RELOAD,W-2.7*u,H-3.6*u,1.1*u,1,1,0);       BT(B_JUMP,W-3.9*u,H-1.5*u,1.1*u,0.2f,1,0.2f);
 BT(B_CROUCH,W-3.9*u,H-2.8*u,1.1*u,0.3f,0.5f,1); BT(B_WEAPON,W-3.9*u,H-4.1*u,1.1*u,1,0.3f,1);
 BT(B_ESC,W-1.0*u,0.1*u,0.9*u,1,1,1);            BT(B_KB,0.1*u,0.1*u,0.9*u,1,1,1);
#undef BT
}
static void mouse_btn(int right,int down) {
 w32_di_mouse_button(right?1:0,down); unsigned bm=right?2:1; if(down) buttons|=bm; else buttons&=~bm;
 w32_keys[right?2:1]=down?128:0; post(right?(down?0x204:0x205):(down?0x201:0x202),mk(),pos_lp());
}
static void vkey(SDL_Scancode sc,int down) { key_event(keymap(sc),down,0); }
static void btn_act(int i,int down) {
 switch(i) {
 case B_FIRE: mouse_btn(0,down); break;
 case B_ZOOM: mouse_btn(1,down); break;
 case B_RELOAD: vkey(SDL_SCANCODE_R,down); break;
 case B_JUMP: vkey(SDL_SCANCODE_SPACE,down); break;
 case B_CROUCH: vkey(SDL_SCANCODE_C,down); break;
 case B_ESC: vkey(SDL_SCANCODE_ESCAPE,down); break;
 case B_WEAPON: if(down) { w32_di_mouse_wheel(120); post(0x20a,((uint32_t)(int16_t)120<<16)|mk(),pos_lp()); } break;
 case B_KB: if(down) { if(SDL_IsTextInputActive()) SDL_StopTextInput(); else SDL_StartTextInput(); } break;
 }
 bdown[i]=down;
}
static void stick_update(float dx,float dy,int u) {
 static const SDL_Scancode k[4]={SDL_SCANCODE_W,SDL_SCANCODE_A,SDL_SCANCODE_S,SDL_SCANCODE_D};
 float r=0.45f*u; int want[4]={dy<-r,dx<-r,dy>r,dx>r};
 for(int i=0;i<4;i++) if(want[i]!=wasd[i]) { wasd[i]=want[i]; vkey(k[i],want[i]); }
}
static void look(float dx,float dy) {
 static double fx,fy; fx+=dx*LOOK_SENS; fy+=dy*LOOK_SENS; int ix=(int)fx,iy=(int)fy; fx-=ix; fy-=iy;
 uint32_t gw,gh; dsr_mode_size(&gw,&gh); double sc=fmax(gw/(double)dw,gh/(double)dh);
 rel_motion(dx*sc,dy*sc); if(ix||iy) w32_di_mouse_move(ix,iy);
}
static void tap_at(float px,float py) {
 uint32_t gw,gh; dsr_mode_size(&gw,&gh); if(!gw||!gh) return;
 double sc=fmin(dw/(double)gw,dh/(double)gh); int x=(int)((px-(dw-gw*sc)/2)/sc),y=(int)((py-(dh-gh*sc)/2)/sc);
 if(x<0) x=0; if(y<0) y=0; if(x>=(int)gw) x=gw-1; if(y>=(int)gh) y=gh-1;
 vcur_x=x; vcur_y=y; w32_set_cursor(x,y); post(0x200,mk(),pos_lp()); tap_stage=1; tap_t=SDL_GetTicks();
}
static void touch_tick(void) {
 Uint32 n=SDL_GetTicks();
 if(tap_stage==1 && n-tap_t>=80) { mouse_btn(0,1); tap_stage=2; tap_t=n; }
 else if(tap_stage==2 && n-tap_t>=120) { mouse_btn(0,0); tap_stage=0; }
}
static Fng *fget(SDL_FingerID id,int create) {
 for(int i=0;i<8;i++) if(fng[i].on && fng[i].id==id) return &fng[i];
 if(create) for(int i=0;i<8;i++) if(!fng[i].on) { memset(&fng[i],0,sizeof fng[i]); fng[i].on=1; fng[i].id=id; return &fng[i]; }
 return NULL;
}
static void touch_event(const SDL_Event *e) {
 SDL_GL_GetDrawableSize(window,&dw,&dh); if(dw<=0||dh<=0) return;
 float px=e->tfinger.x*dw, py=e->tfinger.y*dh; int u=dh/6; Btn b[NB]; layout(b,dw,dh);
 if(e->type==SDL_FINGERDOWN) {
  Fng *f=fget(e->tfinger.fingerId,1); if(!f) return;
  f->x0=f->x=f->px=px; f->y0=f->y=f->py=py; f->t0=SDL_GetTicks(); f->role=2;
  for(int i=0;i<NB;i++) if(px>=b[i].x && px<b[i].x+b[i].s && py>=b[i].y && py<b[i].y+b[i].s) { f->role=3; f->btn=i; btn_act(i,1); return; }
  if(px<dw*0.4f && py>dh*0.2f && !stick_on) { f->role=1; stick_on=1; }
  return;
 }
 Fng *f=fget(e->tfinger.fingerId,0); if(!f) return;
 float dx=px-f->px, dy=py-f->py; f->px=f->x=px; f->py=f->y=py;
 if(e->type==SDL_FINGERMOTION) { if(f->role==1) stick_update(px-f->x0,py-f->y0,u); else if(f->role==2) look(dx,dy); return; }
 if(f->role==3) btn_act(f->btn,0);
 else if(f->role==1) { stick_on=0; stick_update(0,0,u); }
 else if(f->role==2 && SDL_GetTicks()-f->t0<250 && hypotf(px-f->x0,py-f->y0)<0.3f*u) tap_at(px,py);
 f->on=0;
}
static void box(int x,int y,int s,int t,float r,float g,float bl,int H) {
 int yy=H-y-s; dsr_gl_rect(x,yy,s,t,r,g,bl); dsr_gl_rect(x,yy+s-t,s,t,r,g,bl); dsr_gl_rect(x,yy,t,s,r,g,bl); dsr_gl_rect(x+s-t,yy,t,s,r,g,bl);
}
static void touch_draw(int W,int H) {
 Btn b[NB]; layout(b,W,H); int u=H/6, t=H>600?4:2;
 for(int i=0;i<NB;i++) {
  box(b[i].x,b[i].y,b[i].s,t,b[i].r,b[i].g,b[i].b,H);
  if(bdown[i]) { int in=b[i].s/4; dsr_gl_rect(b[i].x+in,H-b[i].y-b[i].s+in,b[i].s-2*in,b[i].s-2*in,b[i].r,b[i].g,b[i].b); }
 }
 for(int i=0;i<8;i++) if(fng[i].on && fng[i].role==1) {
  box((int)fng[i].x0-u,(int)fng[i].y0-u,2*u,t,1,1,1,H); int d=u/2; dsr_gl_rect((int)fng[i].x-d/2,H-(int)fng[i].y-d/2,d,d,1,1,1);
 }
}
