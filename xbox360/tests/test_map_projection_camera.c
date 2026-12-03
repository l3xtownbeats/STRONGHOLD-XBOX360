#include "map_projection.h"
#include "camera.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
int main(void){
 StrongholdMapPixel p;
 assert(stronghold_map_project_tile(200,200,16,8,640,40,&p)&&p.x==640&&p.y==3240);
 assert(stronghold_map_project_tile(400,0,16,8,640,40,&p)&&p.x==7040&&p.y==3240);
 assert(!stronghold_map_project_tile(401,0,16,8,0,0,&p));
 assert(!stronghold_map_project_tile(0,0,0,8,0,0,&p));
 assert(!stronghold_map_project_tile(400,400,65535,65535,INT_MAX,INT_MAX,&p));
 StrongholdCamera c={0};stronghold_camera_step(&c,500,-250,10,100,100);
 assert(c.x==5&&c.y==0&&c.remainder_x==0&&c.remainder_y==0);
 stronghold_camera_step(&c,1000,1000,10,100,100);assert(c.x==15&&c.y==10);
 stronghold_camera_center(&c,101,81);assert(c.x==50&&c.y==40&&c.remainder_x==0&&c.remainder_y==0);
 puts("PASS: M2 diamond projection and M3 fixed-point camera bounds");return 0;
}
