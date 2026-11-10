/* Real FreeType raster bounds and advance checks for Chinese fallback fonts. */
#include "../src/font_freetype.c"
#include "../src/text.c"
#include <assert.h>
#include <stdio.h>

struct config config = {.text_x_scale = 1.f};
bool game_rance02_mg, game_rance6_mg;
struct ink_bounds { int left, top, right, bottom; };
static struct ink_bounds ink[1000000];
static unsigned next_texture = 1;
static float outline;

void gfx_init_texture_rmap(Texture *dst, int w, int h, uint8_t *pixels)
{
 assert(next_texture < sizeof(ink)/sizeof(*ink));
 dst->w = w; dst->h = h; dst->handle = next_texture++;
 int right = 0;
 ink[dst->handle].left=w;ink[dst->handle].top=h;
 for (int y = 0; y < h; y++) for (int x = 0; x < w; x++)
  if (pixels[y*w+x]) {
   right = max(right, x+1);
   ink[dst->handle].left=min(ink[dst->handle].left,x);
   ink[dst->handle].top=min(ink[dst->handle].top,y);
   ink[dst->handle].bottom=max(ink[dst->handle].bottom,y+1);
  }
 ink[dst->handle].right = right;
}

static int check(struct font *font, const char *ch, int size, int weight)
{
 struct text_style ts = {.size=size, .face=0, .weight=weight, .scale_x=1.f, .space_scale_x=1.f};
 text_style_set_edge_width(&ts, outline);
 struct font_size *fs = font->get_size(font, size);
 uint32_t code = char_to_code(ch, font->charmap);
 struct font_ft *ft = (struct font_ft *)font;
 ft_font_set_size(ft, size);
 if (FT_Load_Char(ft->font, code, FT_LOAD_RENDER)) return 1;
 float expected = is_half_width(code) ? ft->font->glyph->advance.x/64.f : size;
 float logical = gfx_size_char_unstyled(&ts, ch);
 int failures = fabsf(logical - expected) > .01f;
 enum font_weight gw = gfx_int_to_font_weight(weight);
 struct glyph *glyph = font_get_glyph(fs, code, gw);
 if (!glyph) return 1;
 float spacing = gfx_text_advance_edges ? outline : 0.f;
 int right = ceilf(roundf(spacing-glyph->rect.x) + (ink[glyph->t[gw].handle].right + ceilf(outline))*config.text_x_scale);
 int allocated = ceilf(gfx_size_char(&ts, ch));
 failures += allocated < right;
 Rectangle bounds=gfx_char_render_bounds(&ts,ch);
 struct ink_bounds in=ink[glyph->t[gw].handle];
 if(in.right){
  int left=floorf(roundf(spacing-glyph->rect.x)+(in.left-ceilf(outline))*config.text_x_scale);
  int top=fs->y_offset-glyph->rect.y+in.top-ceilf(outline);
  int bottom=fs->y_offset-glyph->rect.y+in.bottom+ceilf(outline);
  failures += bounds.x>left || bounds.y>top || bounds.x+bounds.w<right || bounds.y+bounds.h<bottom;
 }
 failures += fabsf(glyph->advance - expected) > .01f;
 if (failures) printf("FAIL U+%04X size%d weight%d logical%.2f expected%.2f canvas%d ink%d advance%.2f\n",
   code,size,weight,logical,expected,allocated,right,glyph->advance);
 return failures;
}

int main(int argc, char **argv)
{
 if (argc < 2) return 2;
 ft_font_init();
 struct font *font = ft_font_load(argv[1]);
 if (!font) return 3;
 font_ttf[0] = font;
 sjis_set_encoding(SJIS_ENCODING_CP936);
 const int sizes[] = {14, 17, 24, 28, 32};
 const int weights[] = {FW_NORMAL, FW_BOLD, FW_HEAVY};
 int failures=0, tested=0;
 for (unsigned i=0;i<sizeof(sizes)/sizeof(*sizes);i++)
  for (unsigned j=0;j<sizeof(weights)/sizeof(*weights);j++)
   for (int c=32;c<127;c++) { char ch[]={c,0}; failures+=check(font,ch,sizes[i],weights[j]);tested++; }
 /* All GBK double-byte sequences, including Chinese, fullwidth digits and punctuation. */
 for (int lead=0x81;lead<=0xfe;lead++) for (int trail=0x40;trail<=0xfe;trail++) {
  if (trail==0x7f) continue;
  char ch[]={lead,trail,0};
  int cp; sjis_char2unicode(ch,&cp);
  if (!cp || cp==0xfffd) continue;
  for (unsigned j=0;j<sizeof(weights)/sizeof(*weights);j++) {
   failures+=check(font,ch,24,weights[j]);tested++;
  }
 }
 const float scales[] = {.9375f, 1.f, 1.25f};
 const float edges[] = {.1f, .5f, 1.5f, 2.f};
 for (unsigned i=0;i<sizeof(scales)/sizeof(*scales);i++)
  for (unsigned j=0;j<sizeof(edges)/sizeof(*edges);j++)
   for (int e=0;e<=1;e++) {
    config.text_x_scale=scales[i];outline=edges[j];gfx_text_advance_edges=e;
    for (int w=0;w<3;w++) for (int c=32;c<127;c++) {
     char ch[]={c,0};failures+=check(font,ch,24,weights[w]);tested++;
    }
    char chinese[]={0xd6,0xd0,0};
    for (int w=0;w<3;w++) { failures+=check(font,chinese,24,weights[w]);tested++; }
   }
 printf("checked=%d failures=%d font=%s\n",tested,failures,argv[1]);
 return failures ? 1 : 0;
}
