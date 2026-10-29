/* Rance03's recall arrows bind message 16 (KeyPress), not KeyTrigger. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "system4/ain.h"
#include "system4/instructions.h"
#include "asset_manager.h"
#include "input.h"
#include "parts.h"
#include "vm/heap.h"
#include "vm.h"
#include "xsystem4.h"
#include "../src/parts/parts_internal.h"

static bool pressed;
static Point pointer = {15, 15};

bool __wrap_key_is_down(enum sact_keycode code)
{
	return code == VK_LBUTTON && pressed;
}

void __wrap_mouse_get_pos(int *x, int *y)
{
	*x = pointer.x;
	*y = pointer.y;
}

static int counts[21];

static void collect(void)
{
	memset(counts, 0, sizeof(counts));
	int type;
	while ((type = PE_GetMessageType())) {
		assert(PE_GetMessagePartsNumber() == 100);
		assert(type > 0 && type < 21);
		counts[type]++;
		if (type >= 14 && type <= 17) {
			assert(PE_GetMessageVariableCount() == 1);
			assert(PE_GetMessageVariableInt(0) == VK_LBUTTON);
			assert(PE_GetMessageDelegateIndex() == 42);
		}
		PE_PopMessage();
	}
}

int main(void)
{
	setbuf(stdout, NULL);
	int error;
	ain = ain_open("/root/rance03/Rance03.ain", &error);
	assert(ain);
	initialize_instructions(ain->version);
	heap_init();
	config.game_dir = "/root/rance03";
	config.ain_filename = "Rance03.ain";
	config.game_name = "Recall key press callback regression";
	config.view_width = 1024;
	config.view_height = 768;
	asset_manager_init();
	PE_enable_multi_controller();
	assert(PE_Init());
	PE_SetPos(100, 0, 0);
	assert(PE_SetPartsRectangleDetectionSize(100, 40, 30, 1));
	PE_SetClickable(100, true);
	PE_SetDelegateIndex(100, 42);
	PE_UpdateComponent(0);
	struct parts *button = parts_try_get(100);
	Rectangle box = button->states[0].common.hitbox;
	assert(box.w == 40 && box.h == 30);
	pointer = (Point){box.x + box.w / 2, box.y + box.h / 2};
	parts_began_click = true;
	PE_UpdateInputState(16);
	collect();

	pressed = true;
	PE_UpdateInputState(16);
	collect();
	assert(counts[14] == 1 && counts[15] == 0);
	if (counts[16] != 1) {
		fprintf(stderr, "FAIL recall KeyPress: expected message 16 once, got %d\n", counts[16]);
		return 1;
	}
	puts("PASS first press emits distinct KeyTrigger and KeyPress callbacks");

	PE_UpdateInputState(16);
	collect();
	assert(counts[14] == 0 && counts[15] == 1 && counts[16] == 0);
	puts("PASS held input keeps the existing KeyDown callback");

	pressed = false;
	PE_UpdateInputState(16);
	collect();
	assert(counts[5] == 1 && counts[17] == 1 && counts[16] == 0);
	puts("PASS release keeps click and KeyUp without a duplicate KeyPress");

	pointer = (Point){200, 200};
	pressed = true;
	PE_UpdateInputState(16);
	collect();
	assert(counts[14] == 0 && counts[16] == 0);
	puts("PASS a press outside the part does not invoke its callback");
	return 0;
}
