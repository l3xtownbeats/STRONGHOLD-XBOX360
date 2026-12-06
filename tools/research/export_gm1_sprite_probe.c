#include "gm1_decode.h"
#include "tgx_decode.h"
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static bool read_file(const char *path, uint8_t **bytes, size_t *size) {
    FILE *f=fopen(path,"rb"); if(!f) return false;
    if(fseek(f,0,SEEK_END)!=0){fclose(f);return false;}
    long n=ftell(f); if(n<=0||fseek(f,0,SEEK_SET)!=0){fclose(f);return false;}
    uint8_t *p=(uint8_t*)malloc((size_t)n); if(!p){fclose(f);return false;}
    bool ok=fread(p,1,(size_t)n,f)==(size_t)n && ferror(f)==0;
    if(fclose(f)!=0) ok=false; if(!ok){free(p);return false;}
    *bytes=p;*size=(size_t)n;return true;
}
static uint32_t u32le(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static bool write_rgba(const char *dir,uint32_t i,const uint8_t *rgba,size_t bytes){
    char path[1024];int n=snprintf(path,sizeof(path),"%s/%04" PRIu32 ".rgba",dir,i+1u);
    if(n<=0||(size_t)n>=sizeof(path))return false;FILE *f=fopen(path,"wb");if(!f)return false;
    bool ok=fwrite(rgba,1,bytes,f)==bytes;if(fclose(f)!=0)ok=false;return ok;
}
int main(int argc,char **argv){
    if(argc!=3){fprintf(stderr,"usage: export_gm1_sprite_probe INPUT.gm1 OUTPUT_DIR\n");return 2;}
    uint8_t *file=NULL;size_t file_size=0;
    if(!read_file(argv[1],&file,&file_size)){fprintf(stderr,"INPUT_READ_FAIL: %s\n",argv[1]);return 2;}
    if(file_size<88u+5120u){free(file);return 1;}
    const uint32_t count=u32le(file+12u),type=u32le(file+20u);
    if(count==0u||count>2048u||(type!=3u&&type!=5u)){fprintf(stderr,"UNSUPPORTED_GM1 count=%" PRIu32 " type=%" PRIu32 "\n",count,type);free(file);return 1;}
    const size_t offsets=88u+5120u,sizes=offsets+(size_t)count*4u,headers=sizes+(size_t)count*4u,data=headers+(size_t)count*16u;
    if(data>file_size){free(file);return 1;}
    char mp[1024];int pn=snprintf(mp,sizeof(mp),"%s/manifest.csv",argv[2]);
    if(pn<=0||(size_t)pn>=sizeof(mp)){free(file);return 2;}FILE *manifest=fopen(mp,"wb");
    if(!manifest){free(file);return 2;}
    fputs("index,type,width,height,offset_x,offset_y,part,parts,tile_offset_y,direction,horizontal_offset,part_width,entry_size,rgba_bytes,status,file\n",manifest);
    bool all_ok=true;
    for(uint32_t i=0;i<count;++i){
        StrongholdGm1EntryInfo info;if(!stronghold_gm1_get_entry_info(file,file_size,i,&info)){all_ok=false;break;}
        uint8_t *rgba=NULL;size_t rgba_bytes=0;bool ok=false;
        if(type==5u){
            StrongholdGm1Image image={0};ok=stronghold_gm1_decode_image(file,file_size,i,&image);
            if(ok){rgba=image.rgba;rgba_bytes=image.rgba_bytes;image.rgba=NULL;}stronghold_gm1_image_free(&image);
        }else{
            const size_t off=info.entry_offset,size=info.entry_size,data_bytes=file_size-data;
            const uint64_t pixels=(uint64_t)info.width*(uint64_t)info.height;
            if(size>=512u&&off<=data_bytes&&size<=data_bytes-off&&pixels>0u&&pixels<=16u*1024u*1024u&&pixels<=SIZE_MAX/4u){
                rgba_bytes=(size_t)pixels*4u;rgba=(uint8_t*)calloc(1u,rgba_bytes);
                if(rgba){const size_t overlay_size=size-512u;ok=overlay_size==0u||stronghold_tgx_decode_rle(file+data+off+512u,overlay_size,info.width,info.height,NULL,0u,rgba,rgba_bytes);}
            }
        }
        if(ok)ok=write_rgba(argv[2],i,rgba,rgba_bytes);if(!ok)all_ok=false;
        fprintf(manifest,"%" PRIu32 ",%" PRIu32 ",%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%" PRIu32 ",%zu,%s,%04" PRIu32 ".rgba\n",
            i,type,(unsigned)info.width,(unsigned)info.height,(unsigned)info.offset_x,(unsigned)info.offset_y,
            (unsigned)info.part,(unsigned)info.parts,(unsigned)info.tile_offset_y,(unsigned)info.direction,
            (unsigned)info.horizontal_offset,(unsigned)info.part_width,info.entry_size,rgba_bytes,ok?"PASS":"FAIL",i+1u);
        free(rgba);
        if(!ok)fprintf(stderr,"GM1_ENTRY_DECODE_FAIL index=%" PRIu32 " type=%" PRIu32 " part=%u/%u size=%" PRIu32 "\n",i,type,(unsigned)info.part,(unsigned)info.parts,info.entry_size);
    }
    if(fclose(manifest)!=0)all_ok=false;
    printf("GM1_SPRITE_PROBE_%s records=%" PRIu32 " type=%" PRIu32 "\n",all_ok?"PASS":"FAIL",count,type);
    free(file);return all_ok?0:1;
}
