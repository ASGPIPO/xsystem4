#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "gfx/gfx.h"
#include "xsystem4.h"

static void rgba(SDL_Color c)
{
        printf("[%u,%u,%u,%u]", c.r, c.g, c.b, c.a);
}

int main(void)
{
        const uint8_t coverage[4] = {0, 64, 128, 255};
        const uint8_t alphas[4] = {0, 73, 128, 255};
        uint8_t pixels[16 * 4];
        for (int y = 0; y < 4; y++)
                for (int x = 0; x < 16; x++)
                        pixels[y * 16 + x] = coverage[x / 4];
        config.game_name = "Synthetic glyph alpha comparison";
        config.game_dir = "/root/play_D/preview85_fix_85/review-followup";
        config.view_width = 320;
        config.view_height = 240;
        gfx_init();
        /* glewInit may set GL_INVALID_ENUM in a core context. */
        while (glGetError() != GL_NO_ERROR) {}
        Texture glyph = {0};
        gfx_init_texture_rmap(&glyph, 16, 4, pixels);
        printf("{\"renderer\":\"%s\",\"version\":\"%s\",\"samples\":[",
               glGetString(GL_RENDERER), glGetString(GL_VERSION));
        int count = 0;
        int failures = 0;
        for (int a = 0; a < 4; a++) {
                for (int copy = 0; copy < 2; copy++) {
                        Texture layer = {0}, scene = {0};
                        gfx_init_texture_rgba(&layer, 16, 4,
                                             (SDL_Color){20, 40, 80, alphas[a]});
                        gfx_init_texture_rgba(&scene, 16, 4,
                                             (SDL_Color){240, 220, 160, 255});
                        gfx_draw_glyph(&layer, 0, 0, &glyph,
                                       (SDL_Color){200, 100, 50, 255},
                                       1.0f, 0.0f, !copy);
                        gfx_copy_stretch_blend_amap(&scene, 0, 0, 16, 4,
                                                   &layer, 0, 0, 16, 4);
                        for (int c = 0; c < 4; c++) {
                                if (count++) putchar(',');
                                printf("{\"mode\":\"%s\",\"dst_alpha\":%u,\"coverage\":%u,\"layer\":",
                                       copy ? "copy" : "blended", alphas[a], coverage[c]);
                                SDL_Color pixel = gfx_get_pixel(&layer, c * 4 + 1, 1);
                                if (!copy && pixel.a != alphas[a]) failures++;
                                rgba(pixel);
                                printf(",\"scene\":");
                                rgba(gfx_get_pixel(&scene, c * 4 + 1, 1));
                                putchar('}');
                        }
                        gfx_delete_texture(&scene);
                        gfx_delete_texture(&layer);
                }
        }
        gfx_delete_texture(&glyph);
        GLenum err = glGetError();
        printf("],\"gl_error\":%u}\n", err);
        fprintf(stderr, "legacy blended glyph alpha failures=%d\n", failures);
        return failures || err != GL_NO_ERROR;
}
