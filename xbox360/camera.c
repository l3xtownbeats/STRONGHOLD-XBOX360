#include "camera.h"
static int32_t clamp_axis(int32_t v,int32_t m){return v<0?0:(v>m?m:v);}
void stronghold_camera_step(StrongholdCamera*c,int32_t ax,int32_t ay,int32_t speed,int32_t mx,int32_t my)
{
 if(!c)return;if(speed<0)speed=0;if(mx<0)mx=0;if(my<0)my=0;
 c->remainder_x+=ax*speed;c->remainder_y+=ay*speed;
 c->x+=c->remainder_x/1000;c->y+=c->remainder_y/1000;
 c->remainder_x%=1000;c->remainder_y%=1000;
 int32_t x=c->x,y=c->y;c->x=clamp_axis(x,mx);c->y=clamp_axis(y,my);
 if(c->x!=x)c->remainder_x=0;if(c->y!=y)c->remainder_y=0;
}
void stronghold_camera_center(StrongholdCamera*c,int32_t mx,int32_t my)
{if(!c)return;if(mx<0)mx=0;if(my<0)my=0;c->x=mx/2;c->y=my/2;c->remainder_x=0;c->remainder_y=0;}
