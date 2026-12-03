#include "shbe_decode.h"
#include <assert.h>
#include <stdint.h>
#include <string.h>
static uint8_t valid[]={ 'S','H','B','E',0,1,0,2,0,0,0,2,0xE4,0x29,0xF0,0x57,
 0,0,0,2,0,0,0,1,0xFF,0,0,0xFF,0,0xFF,0,0xFF };
int main(void){
 StrongholdShbeImage image={0};assert(stronghold_shbe_decode_rgba8(valid,sizeof(valid),&image));
 assert(image.width==2&&image.height==1&&image.pixel_count==2&&image.rgba_bytes==8&&image.rgba==valid+24);
 assert(image.rgba[0]==255&&image.rgba[3]==255&&image.rgba[5]==255&&image.rgba[7]==255);
 uint8_t bad[sizeof(valid)];memcpy(bad,valid,sizeof(bad));bad[31]^=1;assert(!stronghold_shbe_decode_rgba8(bad,sizeof(bad),&image)&&image.rgba==NULL);
 memcpy(bad,valid,sizeof(bad));bad[7]=3;assert(!stronghold_shbe_decode_rgba8(bad,sizeof(bad),&image));
 memcpy(bad,valid,sizeof(bad));bad[11]=3;assert(!stronghold_shbe_decode_rgba8(bad,sizeof(bad),&image));
 memcpy(bad,valid,sizeof(bad));bad[23]=0;assert(!stronghold_shbe_decode_rgba8(bad,sizeof(bad),&image));
 memcpy(bad,valid,sizeof(bad));bad[19]=bad[20]=bad[21]=bad[22]=0;assert(!stronghold_shbe_decode_rgba8(bad,sizeof(bad),&image));
 assert(!stronghold_shbe_decode_rgba8(valid,sizeof(valid)-1,&image));
 assert(!stronghold_shbe_decode_rgba8(NULL,sizeof(valid),&image));assert(!stronghold_shbe_decode_rgba8(valid,sizeof(valid),NULL));return 0;
}
