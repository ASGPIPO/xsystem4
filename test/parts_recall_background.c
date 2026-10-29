/* Exercise the real recall HLLs without changing the foreground or its UI. */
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
#include "vm/heap.h"
#include "vm/page.h"
#include "xsystem4.h"
#include "../src/parts/parts_internal.h"
#include "../src/hll/hll.h"

extern struct static_library lib_PartsEngine;
static int failures;
#define CHECK(c, label) do { if (!(c)) { fprintf(stderr, "FAIL %s\n", label); failures++; } else puts("PASS " label); } while (0)

static void *bound(const char *name)
{
	for (int i = 0; lib_PartsEngine.functions[i].name; i++)
		if (!strcmp(lib_PartsEngine.functions[i].name, name))
			return lib_PartsEngine.functions[i].fun;
	return NULL;
}

static struct parts *saved_text(void)
{
	struct parts *p;
	PARTS_LIST_FOREACH(p) {
		struct parts_text *text = &p->states[0].text;
		if (p->no == 101 || p->states[0].type != PARTS_TEXT || !text->nr_lines)
			continue;
		struct string *s = parts_text_line_get(&text->lines[0]);
		bool match = !strcmp(s->text, "RECALL SNAPSHOT");
		free_string(s);
		if (match)
			return p;
	}
	return NULL;
}

static int count_parts(void)
{
	int count = 0;
	struct parts *p;
	PARTS_LIST_FOREACH(p)
		count++;
	return count;
}

int main(void)
{
	setbuf(stdout, NULL);
	sjis_set_encoding(SJIS_ENCODING_CP936);
	int error;
	ain = ain_open("/root/rance03/Rance03.ain", &error);
	assert(ain);
	initialize_instructions(ain->version);
	heap_init();
	config.game_dir = "/root/rance03";
	config.ain_filename = "Rance03.ain";
	config.game_name = "Recall background isolation regression";
	config.view_width = 1024;
	config.view_height = 768;
	config.font_paths[0] = "/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf";
	config.font_paths[1] = config.font_paths[0];
	asset_manager_init();
	((void (*)(void))bound("_PreLink"))();
	assert(PE_Init() && parts_multi_controller);

	PE_SetPos(100, 37, 48);
	PE_SetText(101, cstr_to_string("RECALL SNAPSHOT"), 1);
	PE_SetPos(101, 5, 6);
	PE_SetParentPartsNumber(101, 100);
	PE_SetClickable(101, true);
	PE_SetDelegateIndex(101, 77);
	PE_UpdateComponent(0);
	struct page *snapshot = NULL;
	assert(PE_SaveBackScene(&snapshot));

	PE_SetPos(100, 137, 148);
	PE_SetText(101, cstr_to_string("CURRENT FOREGROUND"), 1);
	PE_SetAlpha(101, 123);
	PE_SetShow(100, false);
	assert(PE_AddController(0) == 1);
	assert(PE_AddController(1) == 2);
	char *filename = utf2sjis("情景回顾.pactex", 0);
	struct string *file = cstr_to_string(filename);
	free(filename);
	struct string *activity = cstr_to_string("recall-ui-regression");
	assert(PE_ReadActivityFile(activity, file));
	CHECK(PE_NumofActivityParts(activity) == 10 && PE_NumofActivityEndKey(activity) == 2
			&& PE_GetActivityEndKey(activity, 0) == 2 && PE_GetActivityEndKey(activity, 1) == 27,
			"real recall template loads ten controls and right-click/Esc endkeys");
	struct string *part_name = cstr_to_string("");
	int ui_number;
	assert(PE_GetActivityParts(0, activity, &part_name, &ui_number));
	int foreground_count = count_parts();

	bool (*load)(struct page **) = bound("LoadBackScene");
	void (*clear)(void) = bound("ClearBackScene");
	void (*alpha)(int,int) = bound("SetAlphaForBackScene");
	void (*multiply)(int,int,int,int) = bound("SetMulColorForBackScene");
	void (*show)(int,bool) = bound("SetShowForBackScene");
	void (*font)(int,int,int,int,int) = bound("SetFontColorForBackScene");
	assert(load && clear && alpha && multiply && show && font);
	assert(load(&snapshot));
	CHECK(PE_get_nr_controllers() == 3 && PE_get_active_controller() == 2,
			"background load preserves active controller stack");
	CHECK(PE_IsExistActivity(activity) && PE_IsExist(ui_number),
			"background load preserves activity registry and buttons");
	CHECK(PE_IsExist(100) && PE_GetPartsX(100) == 137
			&& PE_GetPartsY(100) == 148 && !parts_try_get(100)->local.show,
			"background load preserves hidden foreground with the same IDs");
	struct parts *back = saved_text();
	CHECK(back && back->parent && back->parent->no != 100
			&& back->global.pos.x == 42 && back->global.pos.y == 54,
			"snapshot text and parent coexist with foreground IDs");
	alpha(101, 91);
	multiply(101, 11, 22, 33);
	font(101, 80, 90, 100, 1);
	show(100, false);
	PE_UpdateComponent(0);
	CHECK(PE_IsExist(101) && parts_try_get(101)->local.alpha == 123
			&& parts_try_get(101)->local.multiply_color.r == 255,
			"background styling does not modify the foreground");
	if (back) {
		CHECK(back->local.alpha == 91 && back->local.multiply_color.r == 11
				&& back->states[0].text.ts.color.r == 80 && !back->global.show,
				"background setters resolve original snapshot IDs");
	}
	show(100, true);
	alpha(424242, 0);
	CHECK(!PE_IsExist(424242), "unknown background ID does not create a foreground part");
	int first_count = count_parts();
	assert(load(&snapshot));
	CHECK(count_parts() == first_count && count_parts() == foreground_count + 2,
			"scene changes replace only the previous background");
	clear();
	CHECK(count_parts() == foreground_count && !saved_text(),
			"clear removes only the background");
	CHECK(PE_IsExist(100) && PE_IsExist(101) && PE_IsExistActivity(activity)
			&& PE_get_nr_controllers() == 3 && PE_get_active_controller() == 2,
			"clear preserves foreground UI and controller ownership");
	if (PE_IsExistActivity(activity) && PE_get_nr_controllers() == 3) {
		struct page *erased = NULL;
		assert(PE_ReleaseActivity(activity, &erased));
		PE_RemoveController(&erased, 2);
		PE_RemoveController(&erased, 1);
		CHECK(PE_get_nr_controllers() == 1 && PE_get_active_controller() == 0,
				"recall teardown removes real active controllers without stale IDs");
		if (erased) {
			delete_page_vars(erased);
			free_page(erased);
		}
	}
	assert(PE_Load(&snapshot));
	CHECK(PE_get_nr_controllers() == 1 && PE_get_active_controller() == 0
			&& PE_GetPartsX(100) == 37 && PE_GetPartsY(100) == 48,
			"ordinary full snapshot load retains its original semantics");
	parts_release_all();
	delete_page_vars(snapshot);
	free_page(snapshot);
	free_string(file);
	free_string(activity);
	free_string(part_name);
	printf("RECALL_BACKGROUND_FAILURES=%d\n", failures);
	return failures ? 1 : 0;
}
