/* Exercise fades with real PCM and a deterministic SDL dummy mixer. */
#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include "../src/audio_mixer.c"

static int failures;
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "FAIL line%d: %s\n", __LINE__, #expr); failures++; } } while (0)

static struct channel *make_channel(int frames)
{
 SF_INFO info = { .samplerate = 44100, .channels = 2,
  .format = SF_FORMAT_WAV | SF_FORMAT_FLOAT };
 FILE *tmp = tmpfile();
 assert(tmp);
 SNDFILE *writer = sf_open_fd(fileno(tmp), SFM_WRITE, &info, false);
 assert(writer);
 float input[1024 * 2];
 for (unsigned i = 0; i < sizeof(input) / sizeof(*input); i++) input[i] = .5f;
 for (int remaining = frames; remaining > 0;) {
  int n = remaining > 1024 ? 1024 : remaining;
  assert(sf_writef_float(writer, input, n) == n);
  remaining -= n;
 }
 sf_close(writer);
 rewind(tmp);
 int fd = dup(fileno(tmp));
 assert(fd >= 0);
 fclose(tmp);
 struct channel *ch = xcalloc(1, sizeof(*ch));
 ch->file = sf_open_fd(fd, SFM_READ, &ch->info, true);
 assert(ch->file && init_channel(ch));
 return ch;
}

static void pump(int blocks)
{
 float output[1024 * 2];
 for (int i = 0; i < blocks; i++)
  audio_callback(NULL, (Uint8 *)output, sizeof(output));
}

int main(void)
{
 assert(SDL_Init(SDL_INIT_AUDIO) == 0);
 config.default_volume = 100;
 mixer_init();
 SDL_PauseAudioDevice(audio_device, 1);
 struct channel *ch = make_channel(5000);
 CHECK(channel_fade(ch, 100, 0, true));
 pump(20);
 CHECK(!channel_is_fading(ch));
 CHECK(!channel_is_playing(ch));
 channel_close(ch);

 ch = make_channel(5000);
 CHECK(channel_set_loop_count(ch, 0) && channel_play(ch));
 CHECK(channel_fade(ch, 1000, 0, true));
 pump(4);
 CHECK(channel_stop(ch));
 pump(20);
 CHECK(!channel_is_fading(ch));
 CHECK(!channel_is_playing(ch));
 channel_close(ch);

 for (int stop = 0; stop <= 1; stop++) {
  ch = make_channel(512);
  CHECK(channel_play(ch));
  CHECK(channel_fade(ch, 10000, 10, stop));
  pump(20);
  CHECK(!channel_is_playing(ch));
  CHECK(!channel_is_fading(ch));
  channel_close(ch);
 }

 ch = make_channel(5000);
 CHECK(channel_set_loop_count(ch, 0) && channel_play(ch));
 CHECK(channel_pause(ch));
 CHECK(channel_fade(ch, 100, 0, true));
 pump(20);
 CHECK(!channel_is_fading(ch));
 CHECK(!channel_is_paused(ch));
 CHECK(!channel_is_playing(ch));
 channel_close(ch);

 ch = make_channel(5000);
 CHECK(channel_set_loop_count(ch, 0));
 CHECK(channel_fade(ch, 0, 0, false));
 CHECK(channel_fade(ch, 100, 33, false));
 pump(20);
 CHECK(channel_is_fading(ch) && channel_get_volume(ch) == 0);
 CHECK(channel_play(ch));
 pump(100);
 CHECK(!channel_is_fading(ch) && channel_is_playing(ch));
 CHECK(channel_get_volume(ch) == 33);
 channel_close(ch);

 ch = make_channel(5000);
 CHECK(channel_set_loop_count(ch, 0) && channel_play(ch));
 CHECK(channel_fade(ch, 100, 0, true));
 pump(100);
 CHECK(!channel_is_fading(ch) && !channel_is_playing(ch));
 channel_close(ch);

 ch = make_channel(5000);
 CHECK(channel_set_loop_count(ch, 0) && channel_play(ch));
 CHECK(channel_fade(ch, 1000, 0, true));
 CHECK(channel_fade(ch, 0, 0, true));
 CHECK(!channel_is_fading(ch) && !channel_is_playing(ch));
 channel_close(ch);
 ch = make_channel(512);
 CHECK(channel_play(ch));
 int draining_voice = ch->voice;
 CHECK(refill_stream(&ch->stream.sample, ch) == STS_STREAM_CONTINUE);
 CHECK(ch->stream_ended && channel_is_playing(ch));
 CHECK(channel_fade(ch, 100, 0, true));
 CHECK(refill_stream(&ch->stream.sample, ch) == STS_STREAM_COMPLETE);
 CHECK(!channel_is_fading(ch) && !channel_is_playing(ch));
 sts_mixer_stop_voice(&mixers[ch->mixer_no].mixer, draining_voice);
 channel_close(ch);

 SDL_CloseAudioDevice(audio_device);
 SDL_Quit();
 printf("audio fade lifecycle failures=%d\n", failures);
 return failures ? 1 : 0;
}
