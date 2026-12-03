#include "map_projection.h"
#include <limits.h>
#include <stddef.h>
bool stronghold_map_project_tile(uint16_t sx,uint16_t sy,uint16_t hw,uint16_t hh,int32_t ox,int32_t oy,StrongholdMapPixel *p)
{
 if(p==NULL)return false; p->x=0;p->y=0;
 if(sx>400u||sy>400u||hw==0u||hh==0u)return false;
 const int64_t x=(int64_t)ox+((int32_t)sx-(int32_t)sy)*(int64_t)hw;
 const int64_t y=(int64_t)oy+((int32_t)sx+(int32_t)sy)*(int64_t)hh;
 if(x<INT32_MIN||x>INT32_MAX||y<INT32_MIN||y>INT32_MAX)return false;
 p->x=(int32_t)x;p->y=(int32_t)y;return true;
}
