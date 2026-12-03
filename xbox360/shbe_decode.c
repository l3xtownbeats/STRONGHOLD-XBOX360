#include "shbe_decode.h"
#include <string.h>
static uint16_t u16be(const uint8_t *p){return (uint16_t)(((uint16_t)p[0]<<8)|p[1]);}
static uint32_t u32be(const uint8_t *p){return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static uint32_t crc32_bytes(const uint8_t *p,size_t n){
 uint32_t c=0xFFFFFFFFu; for(size_t i=0;i<n;++i){c^=p[i];for(uint32_t b=0;b<8u;++b){uint32_t m=(uint32_t)-(int32_t)(c&1u);c=(c>>1)^(0xEDB88320u&m);}} return c^0xFFFFFFFFu;
}
bool stronghold_shbe_decode_rgba8(uint8_t *data,size_t size,StrongholdShbeImage *image){
 if(image==NULL)return false; *image=(StrongholdShbeImage){0};
 if(data==NULL||size<24u)return false;
 if(memcmp(data,"SHBE",4u)!=0||u16be(data+4u)!=STRONGHOLD_SHBE_VERSION||u16be(data+6u)!=STRONGHOLD_SHBE_KIND_RGBA8)return false;
 uint32_t count=u32be(data+8u), expected_crc=u32be(data+12u);
 const uint8_t *payload=data+16u; size_t payload_size=size-16u;
 uint32_t w=u32be(payload),h=u32be(payload+4u);
 if(w==0u||h==0u||w>STRONGHOLD_SHBE_MAX_DIMENSION||h>STRONGHOLD_SHBE_MAX_DIMENSION||(size_t)w>SIZE_MAX/(size_t)h)return false;
 size_t pixels=(size_t)w*(size_t)h;
 if(pixels>UINT32_MAX||pixels>SIZE_MAX/4u||count!=(uint32_t)pixels)return false;
 size_t rgba_bytes=pixels*4u;
 if(rgba_bytes>SIZE_MAX-8u||payload_size!=8u+rgba_bytes||crc32_bytes(payload,payload_size)!=expected_crc)return false;
 image->width=w;image->height=h;image->pixel_count=(uint32_t)pixels;image->rgba_bytes=rgba_bytes;image->rgba=data+24u;return true;
}
