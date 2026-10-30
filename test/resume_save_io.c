/* Exercise the real RSM serializer with deterministic stream I/O failures. */
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/resume.c"

struct io_case {
	const char *name;
	bool fail_open, fail_write, fail_close;
	int expected;
};

static const struct io_case *current;
static int writes, closes, frees;
static size_t bytes_written;
static enum savefile_error write_result;

static ssize_t cookie_write(void *cookie, const char *buffer, size_t size)
{
	(void)cookie;
	(void)buffer;
	writes++;
	if (current->fail_write) {
		errno = ENOSPC;
		return 0;
	}
	bytes_written += size;
	return size;
}

static int cookie_close(void *cookie)
{
	(void)cookie;
	closes++;
	if (current->fail_close) {
		errno = EIO;
		return -1;
	}
	return 0;
}

FILE *__wrap_file_open_utf8(const char *path, const char *mode)
{
	(void)path;
	if (strcmp(mode, "wb"))
		abort();
	if (current->fail_open) {
		errno = EACCES;
		return NULL;
	}
	cookie_io_functions_t functions = {
		.write = cookie_write,
		.close = cookie_close,
	};
	FILE *stream = fopencookie(NULL, "w", functions);
	if (!stream || setvbuf(stream, NULL, _IONBF, 0))
		abort();
	return stream;
}

enum savefile_error __real_rsave_write(struct rsave *, FILE *, bool, int);
enum savefile_error __wrap_rsave_write(struct rsave *save, FILE *stream,
		bool encrypt, int compression_level)
{
	write_result = __real_rsave_write(save, stream, encrypt, compression_level);
	return write_result;
}

void __real_rsave_free(struct rsave *);
void __wrap_rsave_free(struct rsave *save)
{
	frees++;
	__real_rsave_free(save);
}

int main(void)
{
	struct ain_function main_function = { .name = "main" };
	struct ain fixture = {
		.version = 6,
		.nr_functions = 1,
		.functions = &main_function,
	};
	ain = &fixture;
	call_stack_ptr = 1;
	call_stack[0] = (struct function_call) {
		.fno = 0, .page_slot = -1, .struct_page = -1,
	};
	stack_ptr = 2;
	config.save_dir = "/unused-rsm-io-fixture";
	static const struct io_case cases[] = {
		{ .name = "open failure", .fail_open = true, .expected = 0 },
		{ .name = "write failure", .fail_write = true, .expected = 0 },
		{ .name = "close failure", .fail_close = true, .expected = 0 },
		{ .name = "write and close failure", .fail_write = true,
			.fail_close = true, .expected = 0 },
		{ .name = "success", .expected = 1 },
	};
	int failures = 0;
	for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); i++) {
		current = &cases[i];
		writes = closes = frees = 0;
		bytes_written = 0;
		write_result = SAVEFILE_SUCCESS;
		int result = save_rsave_image("io-fixture", "slot.rsm");
		bool passed = result == current->expected && frees == 1
			&& closes == !current->fail_open;
		if (!current->fail_open)
			passed = passed && writes > 0
				&& (write_result == SAVEFILE_SUCCESS) == !current->fail_write;
		if (!current->fail_open && !current->fail_write)
			passed = passed && bytes_written > 0;
		printf("%s %s result=%d expected=%d write_status=%d writes=%d closes=%d frees=%d bytes=%zu\n",
			passed ? "PASS" : "FAIL", current->name, result,
			current->expected, write_result, writes, closes, frees, bytes_written);
		failures += !passed;
	}
	printf("RSM I/O cases=5 failures=%d\n", failures);
	return failures ? 1 : 0;
}
