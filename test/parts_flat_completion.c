/* Buff casts must disappear after natural FLAT completion, and replay cleanly. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "system4/ain.h"
#include "system4/afa.h"
#include "system4/instructions.h"
#include "system4/string.h"
#include "system4/utfsjis.h"
#include "asset_manager.h"
#include "parts.h"
#include "vm/heap.h"
#include "vm.h"
#include "xsystem4.h"
#include "../src/parts/parts_internal.h"
#include "../src/parts/flat.c"

static int failures;
static int visible_pixels(int number)
{
	Texture target = {0};
	gfx_init_texture_rgba(&target, 1024, 768, (SDL_Color){0, 0, 0, 0});
	GLuint fb = gfx_set_framebuffer(GL_FRAMEBUFFER, &target, 0, 0, 1024, 768);
	glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ZERO);
	parts_render(parts_try_get(number));
	gfx_reset_framebuffer(GL_FRAMEBUFFER, fb);
	unsigned char *pixels = gfx_get_pixels(&target);
	assert(pixels && glGetError() == GL_NO_ERROR);
	int count = 0;
	for (int i = 0; i < 1024 * 768; i++)
		if (pixels[4*i] || pixels[4*i+1] || pixels[4*i+2])
			count++;
	free(pixels);
	gfx_delete_texture(&target);
	return count;
}

static void script_controls(void)
{
	struct string *empty = cstr_to_string("");
	struct flat_script_key key = {.frame_index = 3, .is_stop = true};
	struct flat_timeline timeline = {
		.type = FLAT_TIMELINE_SCRIPT, .begin_frame = 0, .frame_count = 4,
		.name = empty, .library_name = empty, .script = {.count = 1, .keys = &key}
	};
	struct flat flat = {.hdr = {.fps = 30}, .nr_timelines = 1, .timelines = &timeline};
	struct parts_flat playback = {.flat = &flat, .end_frame = 3, .fps_rate = 1.0f};
	struct flat_layer_state *state = flat_layer_state_new(1);
	playback.root_state = state;
	for (int i = 0; i < 20; i++)
		parts_flat_update(&playback, 34);
	assert(state->current_frame == 3 && state->stopped);
	flat_layer_state_free(state);
	key.is_stop = false;
	key.has_jump = true;
	key.jump_frame = 0;
	state = flat_layer_state_new(1);
	playback.root_state = state;
	int loops = 0;
	for (int i = 0; i < 20; i++) {
		int previous = state->current_frame;
		parts_flat_update(&playback, 34);
		if (state->current_frame < previous)
			loops++;
	}
	assert(loops > 1 && !state->stopped);
	flat_layer_state_free(state);
	free_string(empty);
	puts("PASS explicit STOP holds its frame and JUMP keeps looping");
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
	config.game_name = "Buff FLAT completion regression";
	config.view_width = 1024;
	config.view_height = 768;
	asset_manager_init();
	assert(PE_Init());
	const char *effects[] = {"物理攻击上升", "物理防御上升", "魔法攻击上升", "魔法防御上升"};
	for (unsigned i = 0; i < 4; i++) {
		char utf[256];
		snprintf(utf, sizeof(utf), "战斗特效/战斗特效／%s", effects[i]);
		char *encoded = utf2sjis(utf, 0);
		struct string *name = cstr_to_string(encoded);
		free(encoded);
		int number = 81000 + i;
		assert(PE_SetPartsFlatAndStop(number, name, 1));
		free_string(name);
		PE_SetPos(number, 512, 384);
		PE_SetShow(number, true);
		PE_UpdateComponent(0);
		assert(PE_BackPartsFlatBeginFrame(number, 1));
		assert(PE_StartPartsFlat(number, 1));
		int peak = 0;
		for (int step = 0; step < 12; step++) {
			PE_UpdateParts(34, false, true);
			peak = max(peak, visible_pixels(number));
		}
		assert(peak > 1000);
		for (int step = 0; step < 150; step++)
			PE_UpdateParts(34, false, true);
		int residual = visible_pixels(number);
		printf("REAL_BUFF %s peak=%d residual=%d frame=%d end=%d\n", effects[i],
				peak, residual, PE_GetPartsFlatCurrentFrameNumber(number, 1),
				PE_GetPartsFlatEndFrame(number, 1));
		if (residual) {
			fprintf(stderr, "FAIL finished Buff still renders %d pixels\n", residual);
			failures++;
		}
		assert(PE_IsPartsFlatEnd(number, 1));
		PE_UpdateParts(1000, false, true);
		assert(PE_IsPartsFlatEnd(number, 1));
		assert(PE_StopPartsFlat(number, 1));
		assert(PE_GoFramePartsFlat(number, PE_GetPartsFlatEndFrame(number, 1), 1));
		PE_UpdateParts(0, false, true);
		assert(visible_pixels(number) > 1000);
		puts("PASS seeking to the completed end frame restores its still image");
		assert(PE_StartPartsFlat(number, 1));

		assert(PE_BackPartsFlatBeginFrame(number, 1));
		for (int step = 0; step < 10; step++)
			PE_UpdateParts(34, false, true);
		int replay = visible_pixels(number);
		assert(replay > 1000);
		assert(PE_StopPartsFlat(number, 1));
		PE_UpdateParts(2000, false, true);
		assert(visible_pixels(number) == replay);
		puts("PASS replay restores visible playback and explicit Stop preserves the frame");

		assert(PE_StepPartsFlatFinalFrame(number, 1));
		PE_UpdateParts(0, false, true);
		int final = visible_pixels(number);
		assert(final > 1000);
		PE_UpdateParts(2000, false, true);
		assert(visible_pixels(number) == final);
		puts("PASS explicit final-frame display remains visible while stopped");

		assert(PE_StartPartsFlat(number, 1));
		PE_UpdateParts(1000, false, true);
		if (visible_pixels(number)) {
			fprintf(stderr, "FAIL resumed natural completion retains a visible frame\n");
			failures++;
		}
		assert(PE_GoFramePartsFlat(number, 10, 1));
		PE_UpdateParts(0, false, true);
		assert(visible_pixels(number) > 1000);
		PE_ReleaseParts(number);
	}
	struct afa_archive *archive = afa_open("/root/rance03/Rance03Flat.afa", 0, &error);
	assert(archive);
	const int persistent[] = {140, 147, 149, 152, 153, 182};
	for (unsigned i = 0; i < sizeof(persistent) / sizeof(persistent[0]); i++) {
		int number = 82000 + i;
		assert(PE_SetPartsFlatAndStop(number, archive->files[persistent[i]].name, 1));
		PE_SetPos(number, 512, 384);
		PE_SetShow(number, true);
		PE_UpdateComponent(0);
		assert(PE_BackPartsFlatBeginFrame(number, 1));
		assert(PE_StartPartsFlat(number, 1));
		for (int step = 0; step < 150; step++)
			PE_UpdateParts(34, false, true);
		int count = visible_pixels(number);
		printf("PERSISTENT_UI index=%d pixels=%d\n", persistent[i], count);
		if (!count) {
			fprintf(stderr, "FAIL a persistent interface FLAT disappeared\n");
			failures++;
		}
		PE_ReleaseParts(number);
	}
	script_controls();
	printf("BUFF_FLAT_FAILURES=%d\n", failures);
	return failures ? 1 : 0;
}
