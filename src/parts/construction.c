/* Copyright (C) 2019 Nunuhara Cabbage <nunuhara@haniwa.technology>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <http://gnu.org/licenses/>.
 */

#include <assert.h>
#include "system4.h"
#include "system4/cg.h"
#include "system4/string.h"
#include "gfx/font.h"

#include "xsystem4.h"
#include "asset_manager.h"
#include "parts.h"
#include "parts_internal.h"

static struct parts_construction_process *get_cproc(int parts_no, int state)
{
	return parts_get_construction_process(parts_get(parts_no), state);
}

void parts_cp_op_free(struct parts_cp_op *op)
{
	switch (op->type) {
	case PARTS_CP_CREATE:
	case PARTS_CP_CREATE_PIXEL_ONLY:
	case PARTS_CP_FILL:
	case PARTS_CP_FILL_ALPHA_COLOR:
	case PARTS_CP_FILL_AMAP:
	case PARTS_CP_FILL_WITH_ALPHA:
	case PARTS_CP_DRAW_RECT:
	case PARTS_CP_GRAY_FILTER:
		break;
	case PARTS_CP_CG:
		free_string(op->cg.name);
		break;
	case PARTS_CP_DRAW_CUT_CG:
	case PARTS_CP_COPY_CUT_CG:
	case PARTS_CP_SKIN_CUT_CG:
		free_string(op->cut_cg.cg_name);
		break;
	case PARTS_CP_DRAW_TEXT:
	case PARTS_CP_COPY_TEXT:
		free_string(op->text.text);
		break;
	}
	free(op);
}

void parts_add_cp_op(struct parts_construction_process *cproc, struct parts_cp_op *op)
{
	TAILQ_INSERT_TAIL(&cproc->ops, op, entry);
}

bool PE_ClearPartsConstructionProcess(int parts_no, int state);

bool PE_AddCreateToPartsConstructionProcess(int parts_no, int w, int h, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_CREATE;
	op->create.w = w;
	op->create.h = h;
	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddCreatePixelOnlyToPartsConstructionProcess(int parts_no, int w, int h, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_CREATE_PIXEL_ONLY;
	op->create.w = w;
	op->create.h = h;
	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddCreateCGToProcess(int parts_no, struct string *cg_name, int state)
{
	if (!parts_state_valid(--state))
		return false;

	if (!asset_exists_by_name(ASSET_CG, cg_name->text, NULL)) {
		WARNING("Invalid CG name: %s", display_sjis0(cg_name->text));
		return false;
	}

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_CG;
	op->cg.name = string_ref(cg_name);
	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddFillToPartsConstructionProcess(int parts_no, int x, int y, int w, int h, int r, int g, int b, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_FILL;
	op->fill = (struct parts_cp_fill) {
		.x = x, .y = y, .w = w, .h = h,
		.r = r, .g = g, .b = b, .a = 255
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddFillAlphaColorToPartsConstructionProcess(int parts_no, int x, int y, int w, int h, int r, int g, int b, int a, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_FILL_ALPHA_COLOR;
	op->fill = (struct parts_cp_fill) {
		.x = x, .y = y, .w = w, .h = h,
		.r = r, .g = g, .b = b, .a = a
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddFillAMapToPartsConstructionProcess(int parts_no, int x, int y, int w, int h, int a, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_FILL_AMAP;
	op->fill = (struct parts_cp_fill) {
		.x = x, .y = y, .w = w, .h = h,
		.r = 0, .g = 0, .b = 0, .a = a
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddFillWithAlphaToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		int r, int g, int b, int a, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_FILL_WITH_ALPHA;
	op->fill = (struct parts_cp_fill) {
		.x = x, .y = y, .w = w, .h = h,
		.r = r, .g = g, .b = b, .a = a
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddFillGradationHorizonToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		int top_r, int top_g, int top_b, int bot_r, int bot_g, int bot_b, int state);

bool PE_AddDrawRectToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		int r, int g, int b, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_DRAW_RECT;
	op->fill = (struct parts_cp_fill) {
		.x = x, .y = y, .w = w, .h = h,
		.r = r, .g = g, .b = b, .a = 255
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddDrawCutCGToPartsConstructionProcess(int parts_no, struct string *cg_name,
		int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, int interp_type, int state)
{
	if (!parts_state_valid(--state))
		return false;

	if (!asset_exists_by_name(ASSET_CG, cg_name->text, NULL)) {
		WARNING("Invalid CG name: %s", display_sjis0(cg_name->text));
		return false;
	}

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_DRAW_CUT_CG;
	op->cut_cg = (struct parts_cp_cut_cg) {
		.cg_name = string_ref(cg_name),
		.dx = dx, .dy = dy, .dw = dw, .dh = dh,
		.sx = sx, .sy = sy, .sw = sw, .sh = sh,
		.interp_type = interp_type
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddCopyCutCGToPartsConstructionProcess(int parts_no, struct string *cg_name,
		int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, int interp_type, int state)
{
	if (!parts_state_valid(--state))
		return false;

	if (!asset_exists_by_name(ASSET_CG, cg_name->text, NULL)) {
		WARNING("Invalid CG name: %s", display_sjis0(cg_name->text));
		return false;
	}

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_COPY_CUT_CG;
	op->cut_cg = (struct parts_cp_cut_cg) {
		.cg_name = string_ref(cg_name),
		.dx = dx, .dy = dy, .dw = dw, .dh = dh,
		.sx = sx, .sy = sy, .sw = sw, .sh = sh,
		.interp_type = interp_type
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddGrayFilterToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		bool full_size, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_GRAY_FILTER;
	op->filter = (struct parts_cp_filter) {
		.x = x, .y = y, .w = w, .h = h,
		.full_size = full_size
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddAddFilterToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		int r, int g, int b, bool full_size, int state);
bool PE_AddMulFilterToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		int r, int g, int b, bool full_size, int state);
bool PE_AddDrawLineToPartsConstructionProcess(int parts_no, int x1, int y1, int x2, int y2,
		int r, int g, int b, int a, int state);

static bool add_text_to_cproc(int parts_no, int x, int y, struct string *text,
		int type, int size, int r, int g, int b, float bold_weight,
		int edge_r, int edge_g, int edge_b, float edge_weight,
		int char_space, int line_space, int state, enum parts_cp_op_type op_type)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = op_type;
	op->text = (struct parts_cp_text) {
		.text = string_dup(text),
		.x = x,
		.y = y,
		.line_space = line_space,
		.style = {
			.face = type,
			.size = size,
			.bold_width = bold_weight,
			.weight = 0,
			.edge_left = edge_weight,
			.edge_up = edge_weight,
			.edge_right = edge_weight,
			.edge_down = edge_weight,
			.color = { r, g, b, 255 },
			.edge_color = { edge_r, edge_g, edge_b, 255 },
			.scale_x = 1.0f,
			.space_scale_x = 1.0f,
			.font_spacing = char_space
		}
	};

	parts_add_cp_op(get_cproc(parts_no, state), op);
	return true;

}


bool PE_AddDrawTextToPartsConstructionProcess(int parts_no, int x, int y, struct string *text,
		int type, int size, int r, int g, int b, float bold_weight,
		int edge_r, int edge_g, int edge_b, float edge_weight,
		int char_space, int line_space, int state)
{
	return add_text_to_cproc(parts_no, x, y, text, type, size, r, g, b, bold_weight,
			edge_r, edge_g, edge_b, edge_weight, char_space, line_space, state,
			PARTS_CP_DRAW_TEXT);
}

bool PE_AddCopyTextToPartsConstructionProcess(int parts_no, int x, int y, struct string *text,
		int type, int size, int r, int g, int b, float bold_weight,
		int edge_r, int edge_g, int edge_b, float edge_weight,
		int char_space, int line_space, int state)
{
	return add_text_to_cproc(parts_no, x, y, text, type, size, r, g, b, bold_weight,
			edge_r, edge_g, edge_b, edge_weight, char_space, line_space, state,
			PARTS_CP_COPY_TEXT);
}

static bool build_create(struct parts *parts, struct parts_construction_process *cproc,
		struct parts_cp_create *op)
{
	gfx_delete_texture(&cproc->common.texture);
	// The canvas is a layer to paint on: unpainted areas must stay
	// transparent so the parts/scene behind shows through (e.g. skin CGs
	// smaller than the canvas, or semi-transparent skin texels).
	gfx_init_texture_rgba(&cproc->common.texture, op->w, op->h, (SDL_Color){0,0,0,0});
	if (!cproc->common.texture.handle)
		return false;
	parts_set_dims(parts, &cproc->common, op->w, op->h);
	return true;
}

static bool build_create_pixel_only(struct parts *parts, struct parts_construction_process *cproc,
		struct parts_cp_create *op)
{
	gfx_delete_texture(&cproc->common.texture);
	gfx_init_texture_rgb(&cproc->common.texture, op->w, op->h, (SDL_Color){0,0,0,255});
	if (!cproc->common.texture.handle)
		return false;
	parts_set_dims(parts, &cproc->common, op->w, op->h);
	return true;
}

static bool build_cg(struct parts *parts, struct parts_construction_process *cproc, struct parts_cp_cg *op)
{
	struct cg *cg = asset_cg_load_by_name(op->name->text, NULL);
	if (!cg)
		return false;
	gfx_delete_texture(&cproc->common.texture);
	gfx_init_texture_with_cg(&cproc->common.texture, cg);
	parts_set_dims(parts, &cproc->common, cg->metrics.w, cg->metrics.h);
	cg_free(cg);
	return true;
}

static bool build_fill(struct parts_construction_process *cproc, struct parts_cp_fill *op)
{
	if (!cproc->common.texture.handle)
		return false;
	gfx_fill_with_alpha(&cproc->common.texture, op->x, op->y, op->w, op->h,
			op->r, op->g, op->b, 255);
	return true;
}

static bool build_texture_over(Texture *dst, Texture *src, Rectangle dst_rect,
		Rectangle src_rect, bool premultiplied);

static bool build_fill_alpha_color(struct parts_construction_process *cproc, struct parts_cp_fill *op)
{
	if (!cproc->common.texture.handle)
		return false;
	Texture color = {0};
	gfx_init_texture_rgba(&color, 1, 1, (SDL_Color){op->r, op->g, op->b, op->a});
	bool ok = build_texture_over(&cproc->common.texture, &color,
			(Rectangle){op->x, op->y, op->w, op->h}, (Rectangle){0, 0, 1, 1}, false);
	gfx_delete_texture(&color);
	return ok;
}

static bool build_fill_amap(struct parts_construction_process *cproc, struct parts_cp_fill *op)
{
	if (!cproc->common.texture.handle)
		return false;
	gfx_fill_amap(&cproc->common.texture, op->x, op->y, op->w, op->h, op->a);
	return true;
}

static bool build_fill_with_alpha(struct parts_construction_process *cproc, struct parts_cp_fill *op)
{
	if (!cproc->common.texture.handle)
		return false;
	gfx_fill_with_alpha(&cproc->common.texture, op->x, op->y, op->w, op->h, op->r, op->g, op->b, op->a);
	return true;
}

static bool build_draw_rect(struct parts_construction_process *cproc, struct parts_cp_fill *op)
{
	if (!cproc->common.texture.handle)
		return false;
	int x2 = op->x + op->w - 1;
	int y2 = op->y + op->h - 1;
	gfx_fill_with_alpha(&cproc->common.texture, op->x, op->y, op->w, 1, op->r, op->g, op->b, 255);
	gfx_fill_with_alpha(&cproc->common.texture, op->x, op->y, 1, op->h, op->r, op->g, op->b, 255);
	gfx_fill_with_alpha(&cproc->common.texture, x2, op->y, 1, op->h, op->r, op->g, op->b, 255);
	gfx_fill_with_alpha(&cproc->common.texture, op->x, y2, op->w, 1, op->r, op->g, op->b, 255);
	return true;
}

static bool build_draw_cut_cg(struct parts_construction_process *cproc, struct parts_cp_cut_cg *op)
{
	if (!cproc->common.texture.handle)
		return false;
	return parts_build_cut_cg_over(&cproc->common.texture, op);
}

// Straight-alpha source-over for skin/background CGs layered on a parts
// canvas: Ao = As + Ad*(1-As), Co = (Cs*As + Cd*Ad*(1-As))/Ao.  Unlike
// gfx_copy_stretch_blend_amap this writes the resulting alpha so translucent
// skins stay translucent over a transparent canvas instead of turning into
// black plates.  The op stays in the construction list so rebuilding and XPE
// loading reproduce the same pixels.
static bool build_texture_over(Texture *dst, Texture *src, Rectangle dst_rect,
		Rectangle src_rect, bool premultiplied)
{
	if (!dst->handle || !src->handle)
		return false;
	if (dst_rect.w <= 0 || dst_rect.h <= 0)
		return true;
	Texture background = {0};
	gfx_init_texture_blank(&background, dst->w, dst->h);
	if (!background.handle)
		return false;
	gfx_copy_with_alpha_map(&background, 0, 0, dst, 0, 0, dst->w, dst->h);

	static Shader shader;
	if (!shader.program)
		gfx_load_shader(&shader, "shaders/render.v.glsl", "shaders/parts_vscrollbar_over.f.glsl");
	mat4 world = WORLD_TRANSFORM(dst_rect.w, dst_rect.h, dst_rect.x, dst_rect.y);
	mat4 view = WV_TRANSFORM(dst->w, dst->h);
	struct gfx_render_job job = {
		.shader = &shader, .shape = GFX_RECTANGLE, .texture = src->handle,
		.world_transform = world[0], .view_transform = view[0]
	};
	GLuint fbo = gfx_set_framebuffer(GL_DRAW_FRAMEBUFFER, dst, 0, 0, dst->w, dst->h);
	gfx_prepare_job(&job);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, background.handle);
	glUniform1i(glGetUniformLocation(shader.program, "background"), 1);
	glUniform4f(glGetUniformLocation(shader.program, "source_rect"),
			(float)src_rect.x/src->w, (float)src_rect.y/src->h,
			(float)src_rect.w/src->w, (float)src_rect.h/src->h);
	glUniform1i(glGetUniformLocation(shader.program, "premultiplied_source"), premultiplied);
	glActiveTexture(GL_TEXTURE0);
	GLint equation[2], blend[4];
	glGetIntegerv(GL_BLEND_EQUATION_RGB, &equation[0]);
	glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &equation[1]);
	glGetIntegerv(GL_BLEND_SRC_RGB, &blend[0]);
	glGetIntegerv(GL_BLEND_DST_RGB, &blend[1]);
	glGetIntegerv(GL_BLEND_SRC_ALPHA, &blend[2]);
	glGetIntegerv(GL_BLEND_DST_ALPHA, &blend[3]);
	glBlendEquation(GL_FUNC_ADD);
	glBlendFuncSeparate(GL_ONE, GL_ZERO, GL_ONE, GL_ZERO);
	gfx_run_job(&job);
	glBlendFuncSeparate(blend[0], blend[1], blend[2], blend[3]);
	glBlendEquationSeparate(equation[0], equation[1]);
	gfx_reset_framebuffer(GL_DRAW_FRAMEBUFFER, fbo);
	gfx_delete_texture(&background);
	return true;
}

bool parts_build_cut_cg_over(Texture *dst, struct parts_cp_cut_cg *op)
{
	if (!dst->handle)
		return false;
	if (op->dw <= 0 || op->dh <= 0)
		return true;
	struct cg *cg = asset_cg_load_by_name(op->cg_name->text, NULL);
	if (!cg)
		return false;
	Texture src = {0};
	gfx_init_texture_with_cg(&src, cg);
	cg_free(cg);
	bool ok = build_texture_over(dst, &src,
			(Rectangle){op->dx, op->dy, op->dw, op->dh},
			(Rectangle){op->sx, op->sy, op->sw, op->sh}, false);
	gfx_delete_texture(&src);
	return ok;
}

static bool build_copy_cut_cg(struct parts_construction_process *cproc, struct parts_cp_cut_cg *op)
{
	if (!cproc->common.texture.handle)
		return false;

	struct cg *cg = asset_cg_load_by_name(op->cg_name->text, NULL);
	assert(cg);

	Texture src;
	gfx_init_texture_with_cg(&src, cg);
	cg_free(cg);

	gfx_copy_stretch_with_alpha_map(&cproc->common.texture, op->dx, op->dy, op->dw, op->dh,
			&src, op->sx, op->sy, op->sw, op->sh);
	gfx_delete_texture(&src);
	return true;
}

static int cproc_text_line_advance(struct parts_cp_text *op)
{
	// Match CASCharSpriteProperty's cell height, including odd sizes and
	// overlapping bold/outline strokes. Single-line rendering is unchanged.
	int size = ((int)op->style.size + 1) & ~1;
	int stroke = (int)ceilf(fmaxf(op->style.bold_width,
			fmaxf(op->style.edge_up, op->style.edge_down)));
	return size + 2 * stroke + op->line_space;
}

static int render_cproc_text(Texture *dst, struct parts_cp_text *op, bool blend);

static bool build_draw_text(struct parts_construction_process *cproc, struct parts_cp_text *op)
{
	if (!cproc->common.texture.handle)
		return false;
	Texture *dst = &cproc->common.texture;
	Texture text = {0};
	gfx_init_texture_rgba(&text, dst->w, dst->h, (SDL_Color){0, 0, 0, 0});
	if (!text.handle)
		return false;
	// Glyph OVER produces premultiplied RGB on this transparent layer,
	// including overlapping glyphs and outline/core passes.
	render_cproc_text(&text, op, true);
	bool ok = build_texture_over(dst, &text,
			(Rectangle){0, 0, dst->w, dst->h},
			(Rectangle){0, 0, text.w, text.h}, true);
	gfx_delete_texture(&text);
	return ok;
}

// Renders a text op, honouring '\n' line breaks and the line_space gap between
// lines. Multi-line strings (e.g. Rance03's backlog CreateLog) must be laid
// out per line, matching PARTS_TextParts_CalcSize's per-line height metric;
// otherwise the whole string is flattened into a single line.
static int render_cproc_text(Texture *dst, struct parts_cp_text *op, bool blend)
{
	int line_h = (int)ceilf(text_style_height(&op->style));
	int y = op->y;
	struct string *dup = string_dup(op->text);
	char *p = dup->text;
	while (p) {
		char *nl = strchr(p, '\n'); // 0x0A never occurs inside SJIS multibyte chars
		if (nl)
			*nl = '\0';
		if (blend)
			gfx_render_text_over(dst, op->x, y, p, &op->style);
		else
			gfx_render_text(dst, op->x, y, p, &op->style, false);
		if (!nl)
			break;
		p = nl + 1;
		y += cproc_text_line_advance(op);
	}
	free_string(dup);
	return y + line_h - op->y;
}

static bool build_copy_text(struct parts_construction_process *cproc, struct parts_cp_text *op)
{
	if (!cproc->common.texture.handle)
		return false;
	int line_h = (int)ceilf(text_style_height(&op->style));
	int y = op->y;
	struct string *dup = string_dup(op->text);
	char *p = dup->text;
	while (p) {
		char *nl = strchr(p, '\n');
		if (nl)
			*nl = '\0';
		int w = (int)ceilf(gfx_size_text(&op->style, p));
		gfx_fill_with_alpha(&cproc->common.texture, op->x, y, w, line_h,
				op->style.edge_color.r, op->style.edge_color.g, op->style.edge_color.b, 0);
		gfx_render_text(&cproc->common.texture, op->x, y, p, &op->style, false);
		if (!nl)
			break;
		p = nl + 1;
		y += cproc_text_line_advance(op);
	}
	free_string(dup);
	return true;
}

static bool build_gray_filter(struct parts_construction_process *cproc, struct parts_cp_filter *op)
{
	if (!cproc->common.texture.handle)
		return false;
	int x = op->x, y = op->y, w = op->w, h = op->h;
	if (op->full_size) {
		x = 0; y = 0;
		w = cproc->common.texture.w;
		h = cproc->common.texture.h;
	}

	gfx_copy_grayscale(&cproc->common.texture, x, y, &cproc->common.texture, x, y, w, h);
	return true;
}

bool parts_build_construction_process(struct parts *parts,
		struct parts_construction_process *cproc)
{
	struct parts_cp_op *op;
	TAILQ_FOREACH(op, &cproc->ops, entry) {
		switch (op->type) {
		case PARTS_CP_CREATE:
			if (!build_create(parts, cproc, &op->create))
				return false;
			break;
		case PARTS_CP_CREATE_PIXEL_ONLY:
			if (!build_create_pixel_only(parts, cproc, &op->create))
				return false;
			break;
		case PARTS_CP_CG:
			if (!build_cg(parts, cproc, &op->cg))
				return false;
			break;
		case PARTS_CP_FILL:
			if (!build_fill(cproc, &op->fill))
				return false;
			break;
		case PARTS_CP_FILL_ALPHA_COLOR:
			if (!build_fill_alpha_color(cproc, &op->fill))
				return false;
			break;
		case PARTS_CP_FILL_AMAP:
			if (!build_fill_amap(cproc, &op->fill))
				return false;
			break;
		case PARTS_CP_FILL_WITH_ALPHA:
			if (!build_fill_with_alpha(cproc, &op->fill))
				return false;
			break;
		case PARTS_CP_DRAW_RECT:
			if (!build_draw_rect(cproc, &op->fill))
				return false;
			break;
		case PARTS_CP_DRAW_CUT_CG:
			if (!build_draw_cut_cg(cproc, &op->cut_cg))
				return false;
			break;
		case PARTS_CP_SKIN_CUT_CG:
			if (!parts_build_cut_cg_over(&cproc->common.texture, &op->cut_cg))
				return false;
			break;
		case PARTS_CP_COPY_CUT_CG:
			if (!build_copy_cut_cg(cproc, &op->cut_cg))
				return false;
			break;
		case PARTS_CP_DRAW_TEXT:
			if (!build_draw_text(cproc, &op->text))
				return false;
			break;
		case PARTS_CP_COPY_TEXT:
			if (!build_copy_text(cproc, &op->text))
				return false;
			break;
		case PARTS_CP_GRAY_FILTER:
			if (!build_gray_filter(cproc, &op->filter))
				return false;
			break;
		}
	}
	parts_dirty(parts);
	return true;
}

bool PE_BuildPartsConstructionProcess(int parts_no, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	struct parts_construction_process *cproc = parts_get_construction_process(parts, state);
	return parts_build_construction_process(parts, cproc);
}

bool parts_clear_construction_process(struct parts_construction_process *cproc)
{
	while (!TAILQ_EMPTY(&cproc->ops)) {
		struct parts_cp_op *op = TAILQ_FIRST(&cproc->ops);
		TAILQ_REMOVE(&cproc->ops, op, entry);
		parts_cp_op_free(op);
	}
	return true;
}

bool PE_ClearPartsConstructionProcess(int parts_no, int state)
{
	if (!parts_state_valid(--state))
		return false;
	struct parts *parts = parts_get(parts_no);
	struct parts_construction_process *cproc = parts_get_construction_process(parts, state);
	return parts_clear_construction_process(cproc);
}

bool PE_SetPartsConstructionSurfaceArea(int parts_no, int x, int y, int w, int h, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	struct parts_construction_process *cproc = parts_get_construction_process(parts, state);
	parts_set_surface_area(parts, &cproc->common, x, y, w, h);
	return true;
}
