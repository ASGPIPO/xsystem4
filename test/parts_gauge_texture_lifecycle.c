/* Public gauge APIs must own every GL texture they allocate, including replacement. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "system4/cg.h"
#include "system4/string.h"
#include "parts.h"
#include "xsystem4.h"
#include "../src/parts/parts_internal.h"

static GLuint live[1024];
static int nr_live, generated, deleted, failures, pixel_checks;
static bool tracking;

void __real_glGenTextures(GLsizei n, GLuint *textures);
void __real_glDeleteTextures(GLsizei n, const GLuint *textures);

void __wrap_glGenTextures(GLsizei n, GLuint *textures)
{
	__real_glGenTextures(n, textures);
	if (!tracking)
		return;
	for (int i = 0; i < n; i++) {
		assert(nr_live < 1024);
		live[nr_live++] = textures[i];
		generated++;
	}
}

void __wrap_glDeleteTextures(GLsizei n, const GLuint *textures)
{
	__real_glDeleteTextures(n, textures);
	for (int i = 0; i < n; i++) {
		for (int j = 0; j < nr_live; j++) {
			if (live[j] == textures[i]) {
				live[j] = live[--nr_live];
				deleted++;
				break;
			}
		}
	}
}

static SDL_Color fixture_pixel(int id, int x, int y)
{
	return (SDL_Color){30 + id * 40 + x * 7, 50 + y * 9, 200 - id * 30,
		(x + y) % 2 ? 128 : 255};
}

struct cg *__wrap_asset_cg_load(int id)
{
	if (id != 1 && id != 2)
		return NULL;
	struct cg *cg = calloc(1, sizeof(*cg));
	assert(cg);
	cg->metrics.w = id == 1 ? 4 : 6;
	cg->metrics.h = id == 1 ? 6 : 4;
	cg->metrics.bpp = 32;
	cg->metrics.has_pixel = cg->metrics.has_alpha = true;
	SDL_Color *pixels = calloc(cg->metrics.w * cg->metrics.h, sizeof(*pixels));
	assert(pixels);
	for (int y = 0; y < cg->metrics.h; y++)
		for (int x = 0; x < cg->metrics.w; x++)
			pixels[y * cg->metrics.w + x] = fixture_pixel(id, x, y);
	cg->pixels = pixels;
	return cg;
}

struct cg *__wrap_asset_cg_load_by_name(const char *name, int *id)
{
	*id = !strcmp(name, "gauge-one") ? 1 : !strcmp(name, "gauge-two") ? 2 : -1;
	return __wrap_asset_cg_load(*id);
}

#define CHECK(c, label) do { if (!(c)) { \
	fprintf(stderr, "FAIL %s\n", label); failures++; \
} } while (0)

static bool set_image(int no, bool vertical, bool by_name, int id)
{
	if (!by_name)
		return vertical ? PE_SetVGaugeCG_by_index(no, id, 1)
			: PE_SetHGaugeCG_by_index(no, id, 1);
	struct string *name = cstr_to_string(id == 1 ? "gauge-one"
		: id == 2 ? "gauge-two" : "missing-gauge");
	bool result = vertical ? PE_SetVGaugeCG(no, name, 1) : PE_SetHGaugeCG(no, name, 1);
	free_string(name);
	return result;
}

static void check_pixels(int no, int id, bool vertical, float rate)
{
	struct parts *parts = parts_try_get(no);
	assert(parts);
	Texture *t = &parts->states[0].common.texture;
	int w = id == 1 ? 4 : 6, h = id == 1 ? 6 : 4;
	CHECK(PE_GetPartsWidth(no, 1) == w && PE_GetPartsHeight(no, 1) == h,
		"replacement updates public dimensions");
	CHECK(t->w == w && t->h == h, "render target dimensions");
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			SDL_Color expected = fixture_pixel(id, x, y);
			if (rate >= 0 && (vertical ? y < (int)(rate * h) : x >= (int)(rate * w)))
				expected.a = 0;
			SDL_Color actual = gfx_get_pixel(t, x, y);
			CHECK(!memcmp(&expected, &actual, sizeof(actual)), "gauge RGBA output");
			pixel_checks++;
		}
	}
}

static void exercise(int no, bool vertical, bool by_name, int replacements)
{
	int before = failures;
	nr_live = generated = deleted = 0;
	tracking = true;
	assert(set_image(no, vertical, by_name, 1));
	int initial_live = nr_live;
	check_pixels(no, 1, vertical, -1);
	int id = 1;
	for (int i = 0; i < replacements; i++) {
		id = i % 2 ? 1 : 2;
		assert(set_image(no, vertical, by_name, id));
		CHECK(nr_live == initial_live, "replacing an image keeps GL resource use bounded");
		check_pixels(no, id, vertical, -1);
	}
	struct parts_gauge *gauge = &parts_try_get(no)->states[0].gauge;
	Texture old_source = gauge->cg, old_target = gauge->common.texture;
	int old_count = nr_live;
	for (int missing_by_name = 0; missing_by_name < 2; missing_by_name++) {
		CHECK(!set_image(no, vertical, missing_by_name, -1), "missing image returns false");
		CHECK(gauge->cg.handle == old_source.handle
			&& gauge->common.texture.handle == old_target.handle
			&& gauge->cg_no == id && nr_live == old_count,
			"failed lookup preserves image and resources");
		check_pixels(no, id, vertical, -1);
	}
	const float rates[] = {0.5f, 0.0f, 1.0f, 0.5f};
	for (int i = 0; i < 4; i++) {
		assert(vertical ? PE_SetVGaugeRate(no, rates[i], 1, 1)
			: PE_SetHGaugeRate(no, rates[i], 1, 1));
		CHECK(gauge->rate == rates[i], "rate retained");
		check_pixels(no, id, vertical, rates[i]);
		CHECK(nr_live == old_count, "rate changes do not allocate textures");
	}
	PE_ReleaseParts(no);
	tracking = false;
	int actual_live = 0;
	for (int i = 0; i < nr_live; i++)
		actual_live += glIsTexture(live[i]) == GL_TRUE;
	CHECK(actual_live == 0 && nr_live == 0, "releasing a gauge releases every allocated GL texture");
	CHECK(glGetError() == GL_NO_ERROR, "no GL errors");
	printf("%s %s replacements=%d generated=%d deleted=%d live_after_release=%d failures=%d\n",
		vertical ? "vertical" : "horizontal", by_name ? "name" : "index",
		replacements, generated, deleted, actual_live, failures - before);
	/* Clean up objects leaked by the RED binary so cases remain independent. */
	if (nr_live)
		__real_glDeleteTextures(nr_live, live);
}

int main(void)
{
	setbuf(stdout, NULL);
	config.game_name = "Synthetic gauge ownership test";
	config.game_dir = ".";
	config.view_width = 64;
	config.view_height = 64;
	assert(PE_Init());
	while (glGetError() != GL_NO_ERROR) {}
	printf("renderer=%s video_driver=%s\n", glGetString(GL_RENDERER), SDL_GetCurrentVideoDriver());
	for (int vertical = 0; vertical < 2; vertical++) {
		for (int by_name = 0; by_name < 2; by_name++) {
			exercise(100, vertical, by_name, 0);
			exercise(100, vertical, by_name, 16);
		}
	}
	printf("pixel_checks=%d failures=%d\n", pixel_checks, failures);
	return failures != 0;
}
