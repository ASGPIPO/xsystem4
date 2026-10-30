/* Synthetic vertical scrollbar arithmetic through real Parts APIs and input. */
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "system4/cg.h"
#include "system4/string.h"
#include "asset_manager.h"
#include "input.h"
#include "parts.h"
#include "xsystem4.h"
#include "../src/parts/parts_internal.h"

enum { BAR = 700001, DELEGATE = 42 };
static bool pressed;
static Point pointer;
static unsigned key_reads, pointer_reads, skin_metrics, skin_loads;
static void require(bool ok, const char *why)
{
	if (!ok) { fprintf(stderr, "FAIL %s\n", why); exit(2); }
}
bool __wrap_key_is_down(enum sact_keycode key)
{ key_reads++; return key == VK_LBUTTON && pressed; }
void __wrap_mouse_get_pos(int *x, int *y)
{ pointer_reads++; *x = pointer.x; *y = pointer.y; }
bool __wrap_audio_play_sound(int no)
{ require(no == -1, "only disabled default UI sounds"); return false; }
static void synthetic_name(const char *name)
{ require(name && !strncmp(name, "bounds/", 7), "only synthetic skin names allowed"); }
bool __wrap_asset_exists_by_name(enum asset_type type, const char *name, int *id)
{
	(void)type; synthetic_name(name); if (id) *id = 1; return true;
}
bool __wrap_asset_cg_get_metrics_by_name(const char *name, struct cg_metrics *m)
{
	synthetic_name(name); skin_metrics++;
	memset(m, 0, sizeof(*m)); m->w = m->h = 2; m->bpp = 32; return true;
}
struct cg *__wrap_asset_cg_load_by_name(const char *name, int *id)
{
	synthetic_name(name); skin_loads++; if (id) *id = 1;
	struct cg *cg = calloc(1, sizeof(*cg)); require(cg != NULL, "synthetic cg allocation");
	cg->metrics.w = cg->metrics.h = 2; cg->metrics.bpp = 32;
	cg->pixels = malloc(16); require(cg->pixels != NULL, "synthetic pixels allocation");
	memset(cg->pixels, 255, 16); return cg;
}
static _Noreturn void forbidden_asset(void)
{ fputs("FAIL unexpected game asset access\n", stderr); exit(2); }
struct archive_data *__wrap_asset_get(enum asset_type type, int no)
{ (void)type; (void)no; forbidden_asset(); }
struct archive_data *__wrap_asset_get_by_name(enum asset_type type, const char *name, int *id)
{ (void)type; (void)name; (void)id; forbidden_asset(); }
struct cg *__wrap_asset_cg_load(int no)
{ (void)no; forbidden_asset(); }
static void messages(int expected_pos, unsigned expected_scrolls)
{
	unsigned scrolls = 0, count = 0;
	while (PE_GetMessageType()) {
		require(++count < 100, "bounded actual message queue");
		if (PE_GetMessageType() == PARTS_MSG_SCROLL) {
			scrolls++;
			require(PE_GetMessagePartsNumber() == BAR
				&& PE_GetMessageDelegateIndex() == DELEGATE
				&& PE_GetMessageVariableCount() == 2
				&& PE_GetMessageVariableInt(0) == expected_pos
				&& PE_GetMessageVariableInt(1) == PE_GetVScrollbarTotalSize(BAR),
				"actual scroll message identity and values");
		}
		PE_PopMessage();
	}
	require(scrolls == expected_scrolls, "exact actual scroll notification count");
}
static void create(int total, int view, int pos, int move)
{
	PE_EndInput(); PE_ReleaseMessage(); PE_ReleaseParts(BAR);
	struct string *name = cstr_to_string("bounds/");
	require(PE_CreateVScrollbar(BAR, name, 20, 100, 10, 10, total, view, pos, move),
		"public create accepts test parameters");
	free_string(name);
	PE_SetPos(BAR, 20, 30); PE_SetDelegateIndex(BAR, DELEGATE); PE_UpdateComponent(0);
	PE_ReleaseMessage();
}
static void rate(float value, int expected)
{
	PE_SetVScrollbarScrollRate(BAR, value);
	require(PE_GetVScrollbarScrollPos(BAR) == expected, "public rate maps to expected position");
	messages(expected, 1); /* Explicit setters retain notification even at the same position. */
}
static void click(bool down, int expected, unsigned scrolls)
{
	struct parts *p = parts_try_get(BAR);
	require(p && p->vscrollbar, "real live scrollbar before input");
	pointer = (Point){p->global.pos.x + p->states[0].common.origin_offset.x + 10,
		p->global.pos.y + p->states[0].common.origin_offset.y + (down ? 99 : 0)};
	require(PE_IsCursorIn(BAR, pointer.x, pointer.y, 1), "injected pointer hits actual default hitbox");
	PE_BeginInput();
	pressed = false; PE_UpdateInputState(16); messages(PE_GetVScrollbarScrollPos(BAR), 0);
	unsigned reads = key_reads;
	pressed = true; PE_UpdateInputState(16);
	require(PE_GetVScrollbarScrollPos(BAR) == expected, "public input update reaches correct button endpoint");
	messages(expected, scrolls);
	PE_UpdateInputState(16); messages(expected, 0); /* Holding a button does not repeat. */
	pressed = false; PE_UpdateInputState(16); messages(expected, 0);
	PE_EndInput();
	require(key_reads == reads + 3 && key_reads == pointer_reads, "real input polling used for every transition");
}
static void endpoint_red(void)
{
	create(INT_MAX, 1, 0, 1); rate(1.0f, INT_MAX - 1);
	puts("PASS endpoint total=INT_MAX view=1 rate=1");
}
static void down_red(void)
{
	create(100, 10, 1, INT_MAX); click(true, 90, 1);
	puts("PASS down pos=1 move=INT_MAX endpoint=90");
}
static void ordinary_rounding(float value, int total)
{
	create(total, 1, 0, 1);
	PE_SetVScrollbarScrollRate(BAR, value);
	int observed = PE_GetVScrollbarScrollPos(BAR);
	printf("ROUNDING_CASE total=%d view=1 rate=%a observed=%d expected=4\n", total, (double)value, observed);
	require(observed == 4, "legacy ordinary float multiply and roundf must keep position4");
	messages(4, 1);
}
static void rounding_neighbors(void)
{
	ordinary_rounding(0.35f, 11);
	rate(nextafterf(0.35f, 0.0f), 3); rate(0.35f, 4); rate(nextafterf(0.35f, 1.0f), 4);
	ordinary_rounding(0.7f, 6);
	rate(nextafterf(0.7f, 0.0f), 3); rate(0.7f, 4); rate(nextafterf(0.7f, 1.0f), 4);
	create(2, 1, 0, 1);
	rate(nextafterf(0.5f, 0.0f), 0); rate(0.5f, 1); rate(nextafterf(0.5f, 1.0f), 1);
	puts("PASS legacy ordinary half-way rates and adjacent binary32 values");
}
static void suite(void)
{
	create(100, 10, 0, 1);
	rate(0.0f, 0); rate(1.0f, 90); rate(0.5f, 45); rate(-2.0f, 0); rate(2.0f, 90);
	const float invalid[] = { NAN, INFINITY, -INFINITY };
	for (unsigned i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
		PE_SetVScrollbarScrollRate(BAR, invalid[i]);
		require(PE_GetVScrollbarScrollPos(BAR) == 90, "nonfinite rate leaves position unchanged");
		messages(90, 0);
	}
	create(100, 1, 0, 1); rate(0.5f, 50);
	puts("PASS ordinary rates clamped/nonfinite and half-up rounding");
	rounding_neighbors();
	endpoint_red(); rate(0.0f, 0); rate(0.5f, 1073741824);
	create(INT_MAX, 0, 0, 1); rate(1.0f, INT_MAX); rate(0.5f, 1073741824);
	puts("PASS maximum int ranges and midpoint positions");
	const int empty[][2] = {{0,0}, {1,INT_MAX}, {INT_MAX,INT_MAX}, {-1,-1}, {INT_MIN,INT_MAX}};
	for (unsigned i = 0; i < sizeof(empty) / sizeof(empty[0]); i++) {
		create(empty[i][0], empty[i][1], INT_MAX, INT_MAX);
		require(PE_GetVScrollbarTotalSize(BAR) == (empty[i][0] < 0 ? 0 : empty[i][0])
			&& PE_GetVScrollbarViewSize(BAR) == (empty[i][1] < 0 ? 0 : empty[i][1]),
			"create clamps negative range parameters");
		rate(0.0f, 0); rate(1.0f, 0); rate(0.5f, 0); click(true, 0, 0); click(false, 0, 0);
	}
	puts("PASS zero/full/negative range creation and button endpoints");
	create(100, -1, INT_MAX, -1);
	require(PE_GetVScrollbarScrollPos(BAR) == 100 && PE_GetVScrollbarMoveSizeByButton(BAR) == 0,
		"negative view/move clamped and initial position bounded");
	PE_SetVScrollbarTotalSize(BAR, INT_MIN); messages(0, 1);
	require(PE_GetVScrollbarTotalSize(BAR) == 0, "negative total setter clamped");
	PE_SetVScrollbarTotalSize(BAR, INT_MAX); messages(0, 0);
	PE_SetVScrollbarViewSize(BAR, INT_MAX); messages(0, 0); rate(1.0f, 0);
	PE_SetVScrollbarViewSize(BAR, INT_MIN); messages(0, 0);
	require(PE_GetVScrollbarViewSize(BAR) == 0, "negative view setter clamped");
	rate(1.0f, INT_MAX);
	PE_SetVScrollbarViewSize(BAR, INT_MAX); messages(0, 1);
	require(PE_GetVScrollbarScrollPos(BAR) == 0, "view change bounds existing position");
	puts("PASS total/view setters preserve nonnegative bounded positions");
	create(100, 10, 1, 10); click(true, 11, 1); click(false, 1, 1); click(false, 0, 1); click(false, 0, 0);
	down_red(); click(true, 90, 0); click(false, 0, 1); click(false, 0, 0);
	PE_SetVScrollbarMoveSizeByButton(BAR, 0); click(true, 0, 0);
	PE_SetVScrollbarMoveSizeByButton(BAR, INT_MIN);
	require(PE_GetVScrollbarMoveSizeByButton(BAR) == 0, "negative move setter clamped");
	PE_SetVScrollbarMoveSizeByButton(BAR, INT_MAX); click(true, 90, 1);
	puts("PASS up/down normal/maximum/zero moves and exactly-once messages");
	PE_ReleaseParts(BAR); PE_ReleaseMessage();
	PE_SetVScrollbarScrollRate(BAR, 1.0f); PE_SetVScrollbarScrollRate(-1, 1.0f);
	require(!PE_IsExist(BAR) && !PE_IsExist(-1), "missing rate setter does not create Parts");
	messages(0, 0);
	puts("PASS missing scrollbar setter is inert");
}
int main(int argc, char **argv)
{
	require(argc == 2, "test mode required"); setbuf(stdout, NULL);
	config.game_name = "Synthetic vertical scrollbar bounds"; config.game_dir = ".";
	config.view_width = config.view_height = 160;
	PE_enable_multi_controller(); require(PE_Init(), "real Parts initialization");
	if (!strcmp(argv[1], "endpoint")) endpoint_red();
	else if (!strcmp(argv[1], "down")) down_red();
	else if (!strcmp(argv[1], "round35")) ordinary_rounding(0.35f, 11);
	else if (!strcmp(argv[1], "round7")) ordinary_rounding(0.7f, 6);
	else { require(!strcmp(argv[1], "suite"), "known mode"); suite(); }
	PE_EndInput(); PE_ReleaseMessage(); PE_ReleaseAllParts();
	require(skin_metrics > 0 && skin_loads > 0 && key_reads == pointer_reads,
		"synthetic skin and real input metadata observed");
	printf("PASS completed mode=%s skin_metrics=%u skin_loads=%u input_polls=%u\n",
		argv[1], skin_metrics, skin_loads, key_reads);
	return 0;
}
