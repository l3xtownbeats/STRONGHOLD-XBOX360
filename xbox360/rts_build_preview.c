#include "rts_build_preview.h"
#include <string.h>
static const char *reason_text(StrongholdBuildValidation v) {
 switch(v) {
 case STRONGHOLD_BUILD_VALIDATION_OK: return "Можно строить";
 case STRONGHOLD_BUILD_VALIDATION_WATER: return "Вода — нельзя строить";
 case STRONGHOLD_BUILD_VALIDATION_SLOPE: return "Слишком крутой склон";
 case STRONGHOLD_BUILD_VALIDATION_OCCUPIED: return "Место занято";
 case STRONGHOLD_BUILD_VALIDATION_ENEMY_ZONE: return "Вражеская территория";
 case STRONGHOLD_BUILD_VALIDATION_OUT_OF_MAP: return "За пределами карты";
 case STRONGHOLD_BUILD_VALIDATION_UNAVAILABLE:
 default: return "Проверка размещения недоступна";
 }
}
void stronghold_build_preview_init(StrongholdBuildPreviewState *s) {
 if(s) memset(s,0,sizeof(*s));
}
void stronghold_build_preview_update(StrongholdBuildPreviewState *s,
 const StrongholdPadCommandOutput *c, uint64_t frame, int32_t x, int32_t y,
 uint32_t dt, StrongholdBuildValidation v, StrongholdBuildPreviewOutput *o) {
 if(!o) return;
 memset(o,0,sizeof(*o)); o->frame_number=frame; o->tile_x=x; o->tile_y=y;
 o->validation=v; o->reason_ru=reason_text(v);
 if(!s || !c) return;
 if(c->context!=STRONGHOLD_PAD_CONTEXT_BUILD &&
    c->context!=STRONGHOLD_PAD_CONTEXT_TEMPLATE) {
  s->initialized=false; s->stable_ms=0; return;
 }
 o->visible=true;
 o->color=v==STRONGHOLD_BUILD_VALIDATION_OK ? STRONGHOLD_BUILD_HINT_GREEN :
  (v==STRONGHOLD_BUILD_VALIDATION_UNAVAILABLE ? STRONGHOLD_BUILD_HINT_YELLOW : STRONGHOLD_BUILD_HINT_RED);
 if(v!=STRONGHOLD_BUILD_VALIDATION_OK) { s->initialized=false; s->stable_ms=0; }
 else {
  bool same=s->initialized && s->tile_x==x && s->tile_y==y &&
   s->category==c->category && s->template_kind==c->template_kind;
  if(!same) {
   s->initialized=true; s->tile_x=x; s->tile_y=y;
   s->category=c->category; s->template_kind=c->template_kind; s->stable_ms=0;
  } else {
   if(dt>STRONGHOLD_BUILD_PREVIEW_MAX_DELTA_MS) dt=STRONGHOLD_BUILD_PREVIEW_MAX_DELTA_MS;
   if(UINT32_MAX-s->stable_ms<dt) s->stable_ms=UINT32_MAX; else s->stable_ms+=dt;
  }
 }
 o->stable_ms=s->stable_ms;
 if(c->actions&STRONGHOLD_ACTION_CONFIRM) {
  if(v==STRONGHOLD_BUILD_VALIDATION_OK && s->initialized &&
     s->stable_ms>=STRONGHOLD_BUILD_CONFIRM_DWELL_MS) o->confirm_accepted=true;
  else o->confirm_blocked=true;
 }
}
