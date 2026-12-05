#include "rts_build_preview.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static StrongholdPadCommandOutput build(void) {
 StrongholdPadCommandOutput c; memset(&c,0,sizeof(c));
 c.context=STRONGHOLD_PAD_CONTEXT_BUILD; c.category=STRONGHOLD_BUILD_CATEGORY_DEFENSE;
 c.template_kind=STRONGHOLD_TEMPLATE_TOWER; return c;
}
static void test_dwell_gate(void) {
 StrongholdBuildPreviewState s; StrongholdBuildPreviewOutput o; StrongholdPadCommandOutput c=build();
 stronghold_build_preview_init(&s);
 stronghold_build_preview_update(&s,&c,1,12,19,0,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 c.actions=STRONGHOLD_ACTION_CONFIRM;
 stronghold_build_preview_update(&s,&c,2,12,19,100,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 assert(o.confirm_blocked && !o.confirm_accepted);
 c.actions=0;
 stronghold_build_preview_update(&s,&c,3,12,19,100,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 stronghold_build_preview_update(&s,&c,4,12,19,100,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 assert(o.stable_ms==300);
 c.actions=STRONGHOLD_ACTION_CONFIRM;
 stronghold_build_preview_update(&s,&c,5,12,19,16,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 assert(o.confirm_accepted && !o.confirm_blocked);
}
static void test_target_and_template_reset(void) {
 StrongholdBuildPreviewState s; StrongholdBuildPreviewOutput o; StrongholdPadCommandOutput c=build();
 stronghold_build_preview_init(&s);
 stronghold_build_preview_update(&s,&c,1,1,2,0,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 stronghold_build_preview_update(&s,&c,2,1,2,100,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 stronghold_build_preview_update(&s,&c,3,1,3,100,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 assert(o.stable_ms==0);
 stronghold_build_preview_update(&s,&c,4,1,3,100,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 assert(o.stable_ms==100);
 c.template_kind=STRONGHOLD_TEMPLATE_FARM;
 stronghold_build_preview_update(&s,&c,5,1,3,100,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 assert(o.stable_ms==0);
}
static void test_invalid_unavailable_and_context(void) {
 StrongholdBuildPreviewState s; StrongholdBuildPreviewOutput o; StrongholdPadCommandOutput c=build();
 stronghold_build_preview_init(&s);
 stronghold_build_preview_update(&s,&c,1,8,9,0,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 stronghold_build_preview_update(&s,&c,2,8,9,100,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 stronghold_build_preview_update(&s,&c,3,8,9,100,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 c.actions=STRONGHOLD_ACTION_CONFIRM;
 stronghold_build_preview_update(&s,&c,4,8,9,100,STRONGHOLD_BUILD_VALIDATION_WATER,&o);
 assert(o.color==STRONGHOLD_BUILD_HINT_RED && o.confirm_blocked && !o.confirm_accepted);
 assert(strcmp(o.reason_ru,"Вода — нельзя строить")==0);
 stronghold_build_preview_update(&s,&c,5,8,9,100,STRONGHOLD_BUILD_VALIDATION_UNAVAILABLE,&o);
 assert(o.color==STRONGHOLD_BUILD_HINT_YELLOW && o.confirm_blocked);
 c.context=STRONGHOLD_PAD_CONTEXT_SQUAD;
 stronghold_build_preview_update(&s,&c,6,8,9,100,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 assert(!o.visible && !o.confirm_accepted && !s.initialized);
}
static void test_frame_log(void) {
 StrongholdBuildPreviewState s; StrongholdBuildPreviewOutput o; StrongholdPadCommandOutput c=build();
 char log[320]; stronghold_build_preview_init(&s);
 stronghold_build_preview_update(&s,&c,987,12,19,0,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 assert(stronghold_build_preview_format_log(&o,log,sizeof(log)));
 assert(strstr(log,"frame=987")!=NULL);
 assert(strstr(log,"context=1")!=NULL);
 assert(strstr(log,"category=1")!=NULL);
 assert(strstr(log,"tile=(12,19)")!=NULL);
 assert(strstr(log,"validation=1")!=NULL);
 assert(strstr(log,"reason=Можно строить")!=NULL);
 assert(!stronghold_build_preview_format_log(&o,log,1u));
}
static void test_delta_clamp(void) {
 StrongholdBuildPreviewState s; StrongholdBuildPreviewOutput o; StrongholdPadCommandOutput c=build();
 stronghold_build_preview_init(&s);
 stronghold_build_preview_update(&s,&c,1,0,0,0,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 stronghold_build_preview_update(&s,&c,2,0,0,1000,STRONGHOLD_BUILD_VALIDATION_OK,&o);
 assert(o.stable_ms==100);
}
int main(void) {
 test_dwell_gate(); test_target_and_template_reset(); test_invalid_unavailable_and_context(); test_delta_clamp(); test_frame_log();
 puts("PASS: deterministic RTS build preview hints and 300 ms confirmation gate"); return 0;
}
