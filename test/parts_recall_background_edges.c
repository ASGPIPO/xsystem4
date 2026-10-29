/* Check saved fonts, controller ordering, and the selected animation frame. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "system4/ain.h"
#include "system4/instructions.h"
#include "system4/string.h"
#include "system4/utfsjis.h"
#include "asset_manager.h"
#include "parts.h"
#include "scene.h"
#include "cJSON.h"
#include "vm/heap.h"
#include "vm/page.h"
#include "xsystem4.h"
#include "../src/parts/parts_internal.h"
#include "../src/hll/hll.h"
extern struct static_library lib_PartsEngine;
static void *bound(const char *name) {
    for (int i=0;lib_PartsEngine.functions[i].name;i++)
        if(!strcmp(lib_PartsEngine.functions[i].name,name))
            return lib_PartsEngine.functions[i].fun;
    return NULL;
}
int main(int argc,char **argv) {
    setbuf(stdout,NULL);
    sjis_set_encoding(SJIS_ENCODING_CP936);
    int error;
    ain=ain_open("/root/rance03/Rance03.ain",&error);assert(ain);
    initialize_instructions(ain->version);heap_init();
    config.game_dir="/root/rance03";config.ain_filename="Rance03.ain";
    config.game_name="Recall review probes";
    config.view_width=1024;config.view_height=768;
    asset_manager_init();((void (*)(void))bound("_PreLink"))();assert(PE_Init());
    if(argc>1&&!strcmp(argv[1],"fonts")) {
        assert(PE_SetNumeralLinkedCGNumberWidthWidthList_by_index(
            50,2739,17,17,17,17,17,17,17,17,17,17,0,0,1));
        assert(PE_SetNumeralNumber(50,123,1));
    } else if(argc>1&&!strcmp(argv[1],"animation")) {
        assert(PE_SetLoopCG_by_index(60,2739,2,100,1));
        PE_Update(100,true);
        struct parts_animation *anim=&parts_try_get(60)->states[0].anim;
        printf("SNAPSHOT current_frame=%u actual=%u expected=%u\n",
            anim->current_frame,anim->common.texture.handle,anim->frames[1].handle);
        assert(anim->current_frame==1 && anim->common.texture.handle==anim->frames[1].handle);
    } else {
        PE_SetZ(10,100);
        assert(PE_AddController(0)==1);
        PE_SetZ(20,1);
    }
    struct page *snapshot=NULL;assert(PE_SaveBackScene(&snapshot));
    parts_release_all();PE_SetPos(900,0,0);
    assert(PE_LoadBackScene(&snapshot));PE_UpdateComponent(0);
    struct parts *p;
    PARTS_LIST_FOREACH(p) {
        if(p->is_back_scene)
            printf("BACKGROUND original=%d id=%d sprite.z=%d sprite.z2=%d font_no=%d foreground_fonts=%d\n",
                p->back_scene_original_no,p->no,p->sp.z,p->sp.z2,
                p->states[0].type==PARTS_NUMERAL?p->states[0].num.font_no:-2,
                parts_nr_numeral_fonts);
    }
    if(argc>1&&!strcmp(argv[1],"animation")) {
        int no=parts_back_scene_number(60);
        struct parts_animation *anim=&parts_try_get(no)->states[0].anim;
        printf("RELOADED current_frame=%u actual=%u frame0=%u frame1=%u\n",
            anim->current_frame,anim->common.texture.handle,
            anim->frames[0].handle,anim->frames[1].handle);
        PE_Update(500,true);
        printf("AFTER UPDATE current_frame=%u actual=%u frame0=%u frame1=%u\n",
            anim->current_frame,anim->common.texture.handle,
            anim->frames[0].handle,anim->frames[1].handle);
        return anim->common.texture.handle==anim->frames[anim->current_frame].handle?0:1;
    }
    if(argc>1&&!strcmp(argv[1],"fonts")) {
        puts("CALL scene_to_json(false)");
        cJSON *json=scene_to_json(false);
        assert(json);cJSON_Delete(json);puts("PASS scene_to_json");
        return 0;
    }
    struct parts *bottom=parts_try_get(parts_back_scene_number(10));
    struct parts *top=parts_try_get(parts_back_scene_number(20));
    assert(bottom && top);
    assert(bottom->sp.z < top->sp.z
        || (bottom->sp.z == top->sp.z && bottom->sp.z2 < top->sp.z2));
    puts("PASS snapshot preserves controller-first sprite ordering");
    return 0;
}
