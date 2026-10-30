/* Generic construction-process alpha compositing regression.
 *
 * The construction canvas must start transparent, DrawCutCG must composite
 * as straight-alpha source-over (writing alpha), and text/fill/rect ops must
 * keep painted pixels visible on a transparent canvas.  Black plates are the
 * failure symptom: opaque canvas base or destination-alpha-preserving blends
 * turn semi-transparent skins and unpainted margins into black.
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "system4/ain.h"
#include "system4/cg.h"
#include "system4/string.h"
#include "system4/utfsjis.h"
#include "asset_manager.h"
#include "parts.h"
#include "xsystem4.h"
#include "vm.h"
#include "vm/heap.h"
#include "vm/page.h"
#include "../src/parts/parts_internal.h"

/* Synthetic CGs (4x4):
 *  "Skin"  rgba(60,120,200,128), texel (0,0) fully transparent.
 *  "Plate" rgba(200,100,50,255) opaque.
 */
static const int SKIN_W = 4, SKIN_H = 4;

bool __real_asset_exists_by_name(enum asset_type, const char *, int *);
struct cg *__real_asset_cg_load_by_name(const char *, int *);

bool __wrap_asset_exists_by_name(enum asset_type type, const char *name, int *id)
{
	if (type == ASSET_CG && (name[0] == 'S' || name[0] == 'P'))
		return true;
	return __real_asset_exists_by_name(type, name, id);
}

struct cg *__wrap_asset_cg_load_by_name(const char *name, int *id)
{
	if (name[0] != 'S' && name[0] != 'P')
		return __real_asset_cg_load_by_name(name, id);
	bool skin = name[0] == 'S';
	struct cg *cg = calloc(1, sizeof(*cg));
	cg->metrics.w = SKIN_W;
	cg->metrics.h = SKIN_H;
	cg->metrics.bpp = 32;
	unsigned char *px = calloc(SKIN_W * SKIN_H, 4);
	for (int i = 0; i < SKIN_W * SKIN_H; i++) {
		if (skin) {
			px[i*4+0] = 60; px[i*4+1] = 120; px[i*4+2] = 200;
			px[i*4+3] = i == 0 ? 0 : 128;
		} else {
			px[i*4+0] = 200; px[i*4+1] = 100; px[i*4+2] = 50;
			px[i*4+3] = 255;
		}
	}
	cg->pixels = px;
	return cg;
}

static struct string *skin_name(void)
{
	return cstr_to_string("Skin");
}
static int fresh_parts(void)
{
	int no = PE_GetFreeNumber();
	parts_get(no);
	return no;
}

static Texture *build_texture(int no)
{
	struct parts *p = parts_try_get(no);
	assert(p);
	return &p->states[0].common.texture;
}

static int check(SDL_Color c, int r, int g, int b, int a, int tol)
{
	return abs(c.r - r) > tol || abs(c.g - g) > tol ||
	       abs(c.b - b) > tol || abs(c.a - a) > tol;
}

static int count_alpha_above(Texture *t, int threshold)
{
	int n = 0;
	for (int y = 0; y < t->h; y++)
		for (int x = 0; x < t->w; x++)
			if (gfx_get_pixel(t, x, y).a > threshold)
				n++;
	return n;
}

/* Create + DrawCutCG of a semi-transparent skin covering the whole canvas. */
static int draw_cut(void)
{
	int no = fresh_parts();
	struct string *skin = skin_name();
	assert(PE_AddCreateToPartsConstructionProcess(no, 4, 4, 1));
	assert(PE_AddDrawCutCGToPartsConstructionProcess(no, skin, 0, 0, 4, 4,
				0, 0, SKIN_W, SKIN_H, 1, 1));
	assert(PE_BuildPartsConstructionProcess(no, 1));
	Texture *t = build_texture(no);
	SDL_Color c0 = gfx_get_pixel(t, 1, 0);
	SDL_Color c1 = gfx_get_pixel(t, 0, 0);
	printf("draw_cut covered=%u/%u/%u/%u (want 60/120/200/128) "
	       "transparent-texel=%u/%u/%u/%u (want 0/0/0/0)\n",
	       c0.r, c0.g, c0.b, c0.a, c1.r, c1.g, c1.b, c1.a);
	int failures = check(c0, 60, 120, 200, 128, 1) + check(c1, 0, 0, 0, 0, 1);
	free_string(skin);
	return failures;
}

/* Create + DrawCutCG covering only part of the canvas: margins must show the
 * scene through instead of a black plate. */
static int uncovered(void)
{
	int no = fresh_parts();
	struct string *skin = skin_name();
	assert(PE_AddCreateToPartsConstructionProcess(no, 8, 4, 1));
	assert(PE_AddDrawCutCGToPartsConstructionProcess(no, skin, 2, 0, 4, 4,
				0, 0, SKIN_W, SKIN_H, 1, 1));
	assert(PE_BuildPartsConstructionProcess(no, 1));
	Texture *t = build_texture(no);
	SDL_Color margin = gfx_get_pixel(t, 0, 0);
	SDL_Color covered = gfx_get_pixel(t, 3, 0);
	printf("uncovered margin=%u/%u/%u/%u (want 0/0/0/0) "
	       "covered=%u/%u/%u/%u (want 60/120/200/128)\n",
	       margin.r, margin.g, margin.b, margin.a,
	       covered.r, covered.g, covered.b, covered.a);
	int failures = check(margin, 0, 0, 0, 0, 1) +
		       check(covered, 60, 120, 200, 128, 1);
	free_string(skin);
	return failures;
}

/* Text over a translucent skin must raise the stored alpha above the skin's
 * own alpha; text over nothing must still be visible. */
static int draw_text_common(int with_skin, int outline)
{
	int no = fresh_parts();
	assert(PE_AddCreateToPartsConstructionProcess(no, 32, 32, 1));
	if (with_skin) {
		struct string *skin = skin_name();
		assert(PE_AddDrawCutCGToPartsConstructionProcess(no, skin, 0, 0,
					32, 32, 0, 0, SKIN_W, SKIN_H, 1, 1));
		free_string(skin);
	}
	struct string *text = cstr_to_string("MI");
	assert(PE_AddDrawTextToPartsConstructionProcess(no, 2, 4, text,
				0, 20, 255, 255, 255, 0.0f,
				255, 255, 255, outline ? 1.0f : 0.0f, -4, 0, 1));
	assert(PE_BuildPartsConstructionProcess(no, 1));
	Texture *t = build_texture(no);
	int solid = count_alpha_above(t, with_skin ? 200 : 250);
	int base = with_skin ? 128 : 0;
	printf("text skin=%d solid-px=%d (want >=8) base-alpha=%d\n",
	       with_skin, solid, base);
	int dark_edges = 0;
	if (!with_skin) {
		for (int y = 0; y < t->h; y++)
			for (int x = 0; x < t->w; x++) {
				SDL_Color c = gfx_get_pixel(t, x, y);
				if (c.a && (c.r < 253 || c.g < 253 || c.b < 253))
					dark_edges++;
			}
	}
	printf("text dark edges=%d (want 0)\n", dark_edges);
	free_string(text);
	return solid < 8 || dark_edges;
}

/* Fill must paint solid color including alpha on a transparent canvas. */
static int fill(void)
{
	int no = fresh_parts();
	assert(PE_AddCreateToPartsConstructionProcess(no, 8, 8, 1));
	assert(PE_AddFillToPartsConstructionProcess(no, 2, 2, 4, 4, 10, 20, 30, 1));
	assert(PE_BuildPartsConstructionProcess(no, 1));
	Texture *t = build_texture(no);
	SDL_Color inside = gfx_get_pixel(t, 3, 3);
	SDL_Color outside = gfx_get_pixel(t, 0, 0);
	printf("fill inside=%u/%u/%u/%u (want 10/20/30/255) "
	       "outside=%u/%u/%u/%u (want 0/0/0/0)\n",
	       inside.r, inside.g, inside.b, inside.a,
	       outside.r, outside.g, outside.b, outside.a);
	int failures = check(inside, 10, 20, 30, 255, 1) +
		       check(outside, 0, 0, 0, 0, 1);
	return failures;
}

/* FillAlphaColor over a translucent skin must accumulate alpha
 * (128 over 128 -> 192) instead of preserving the destination alpha. */
static int fill_alpha(void)
{
	int no = fresh_parts();
	struct string *skin = skin_name();
	assert(PE_AddCreateToPartsConstructionProcess(no, 8, 8, 1));
	assert(PE_AddDrawCutCGToPartsConstructionProcess(no, skin, 0, 0, 8, 8,
				0, 0, SKIN_W, SKIN_H, 1, 1));
	assert(PE_AddFillAlphaColorToPartsConstructionProcess(no, 0, 0, 8, 8,
				0, 0, 255, 128, 1));
	assert(PE_BuildPartsConstructionProcess(no, 1));
	Texture *t = build_texture(no);
	SDL_Color c = gfx_get_pixel(t, 4, 4);
	printf("fill_alpha=%u/%u/%u/%u (want 20/40/237/192)\n",
	       c.r, c.g, c.b, c.a);
	int failures = check(c, 20, 40, 237, 192, 2);
	free_string(skin);
	return failures;
}

/* DrawRect border pixels must be opaque on a transparent canvas; the
 * interior must stay transparent. */
static int rect(void)
{
	int no = fresh_parts();
	assert(PE_AddCreateToPartsConstructionProcess(no, 8, 8, 1));
	assert(PE_AddDrawRectToPartsConstructionProcess(no, 2, 2, 4, 4,
				255, 255, 255, 1));
	assert(PE_BuildPartsConstructionProcess(no, 1));
	Texture *t = build_texture(no);
	SDL_Color border = gfx_get_pixel(t, 2, 2);
	SDL_Color interior = gfx_get_pixel(t, 4, 4);
	printf("rect border=%u/%u/%u/%u (want 255/255/255/255) "
	       "interior=%u/%u/%u/%u (want 0/0/0/0)\n",
	       border.r, border.g, border.b, border.a,
	       interior.r, interior.g, interior.b, interior.a);
	int failures = check(border, 255, 255, 255, 255, 1) +
		       check(interior, 0, 0, 0, 0, 1);
	return failures;
}

/* CopyCutCG replaces including alpha; margins follow the canvas base. */
static int copy_cut(void)
{
	int no = fresh_parts();
	struct string *skin = skin_name();
	assert(PE_AddCreateToPartsConstructionProcess(no, 8, 8, 1));
	assert(PE_AddCopyCutCGToPartsConstructionProcess(no, skin, 2, 2, 4, 4,
				0, 0, SKIN_W, SKIN_H, 1, 1));
	assert(PE_BuildPartsConstructionProcess(no, 1));
	Texture *t = build_texture(no);
	SDL_Color margin = gfx_get_pixel(t, 0, 0);
	SDL_Color replaced = gfx_get_pixel(t, 3, 3);
	printf("copy_cut margin=%u/%u/%u/%u (want 0/0/0/0) "
	       "replaced=%u/%u/%u/%u (want 60/120/200/128)\n",
	       margin.r, margin.g, margin.b, margin.a,
	       replaced.r, replaced.g, replaced.b, replaced.a);
	int failures = check(margin, 0, 0, 0, 0, 1) +
		       check(replaced, 60, 120, 200, 128, 1);
	free_string(skin);
	return failures;
}

/* Pixel-only canvases stay opaque: unchanged darkened blend on black. */
static int pixel_only(void)
{
	int no = fresh_parts();
	struct string *skin = skin_name();
	assert(PE_AddCreatePixelOnlyToPartsConstructionProcess(no, 8, 8, 1));
	assert(PE_AddDrawCutCGToPartsConstructionProcess(no, skin, 2, 2, 4, 4,
				0, 0, SKIN_W, SKIN_H, 1, 1));
	assert(PE_BuildPartsConstructionProcess(no, 1));
	Texture *t = build_texture(no);
	SDL_Color covered = gfx_get_pixel(t, 3, 3);
	SDL_Color margin = gfx_get_pixel(t, 0, 0);
	printf("pixel_only covered=%u/%u/%u/%u (want 30/60/100/255) "
	       "margin=%u/%u/%u/%u (want 0/0/0/255)\n",
	       covered.r, covered.g, covered.b, covered.a,
	       margin.r, margin.g, margin.b, margin.a);
	int failures = check(covered, 30, 60, 100, 255, 2) +
		       check(margin, 0, 0, 0, 255, 1);
	free_string(skin);
	return failures;
}

int main(int argc, char **argv)
{
	assert(argc == 2);
	setbuf(stdout, NULL);
	sjis_set_encoding(SJIS_ENCODING_CP936);
	int error;
	ain = ain_open("/root/rance03/Rance03.ain", &error);
	assert(ain);
	config.game_dir = "/root/rance03";
	config.ain_filename = "Rance03.ain";
	config.game_name = "Construction alpha regression";
	config.view_width = 320;
	config.view_height = 240;
	config.font_paths[0] = "/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf";
	config.font_paths[1] = config.font_paths[0];
	heap_init();
	asset_manager_init();
	PE_enable_multi_controller();
	assert(PE_Init());

	int failures;
	if (!strcmp(argv[1], "draw_cut"))
		failures = draw_cut();
	else if (!strcmp(argv[1], "uncovered"))
		failures = uncovered();
	else if (!strcmp(argv[1], "text_skin"))
		failures = draw_text_common(1, 0);
	else if (!strcmp(argv[1], "text_bare"))
		failures = draw_text_common(0, 0);
	else if (!strcmp(argv[1], "text_outline"))
		failures = draw_text_common(0, 1);
	else if (!strcmp(argv[1], "fill"))
		failures = fill();
	else if (!strcmp(argv[1], "fill_alpha"))
		failures = fill_alpha();
	else if (!strcmp(argv[1], "rect"))
		failures = rect();
	else if (!strcmp(argv[1], "copy_cut"))
		failures = copy_cut();
	else if (!strcmp(argv[1], "pixel_only"))
		failures = pixel_only();
	else
		return 2;
	printf(failures ? "FAIL %s\n" : "PASS %s\n", argv[1]);
	return failures ? 1 : 0;
}
