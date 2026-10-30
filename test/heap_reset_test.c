/* Native reset contract test; no game AIN, VM execution, or graphics. */
#define VM_PRIVATE
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "system4/string.h"
#include "vm/heap.h"
#include "vm/page.h"
#include "../src/hll/Sys43VM.c"

static struct ain_variable node_members[] = {
	{ .name = "next", .type = { .data = AIN_REF_STRUCT, .struc = 0 } },
};
static struct ain_struct structures[] = {
	{ .name = "Node", .nr_members = 1, .members = node_members },
};
static struct ain_variable globals[] = {
	{ .name = "padding", .type = { .data = AIN_ARRAY_STRING, .rank = 1 } },
	{ .name = "node", .type = { .data = AIN_REF_STRUCT, .struc = 0 } },
};
static struct ain program = {
	.version = 6, .minor_version = 1,
	.nr_structures = 1, .structures = structures,
	.nr_globals = 2, .globals = globals,
};
struct ain *ain = &program;
size_t instr_ptr;

/* Unexpected VM errors terminate the fixture; heap/page behavior is real. */
_Noreturn void _vm_error(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	abort();
}

/* No synthetic constructor/destructor may enter the bytecode interpreter. */
void vm_call(int fno, int struct_page)
{
	_vm_error("unexpected vm_call(%d, %d)\n", fno, struct_page);
}

static int failures;
#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); \
		failures++; \
	} \
} while (0)

static void check_empty_heap(void)
{
	CHECK(heap_free_ptr == 1);
	CHECK(heap_next_seq == 1);
	CHECK(!heap_index_valid(-1));
	CHECK(!heap_index_valid((int)heap_size));
	for (size_t i = 0; i < heap_size; i++) {
		CHECK(!heap_index_valid(i));
		CHECK(heap_get_seq(i) == 0);
		CHECK(heap_free_stack[i] == (int)i);
	}
	CHECK(Sys43VM_GetActualNumofPage() == 0);
	CHECK(Sys43VM_GetActualMemorySize() == 0);
}

static void check_reset_cycle(int generation)
{
	/* Derive a fully untouched slot for the old pointer-sized memset. */
	size_t old_clear_bytes = heap_size * sizeof(struct vm_pointer *);
	size_t first_untouched = (old_clear_bytes + sizeof(*heap) - 1) / sizeof(*heap);
	union vm_value dim = { .i = first_untouched + 2 };
	int root = heap_alloc_page(alloc_page(GLOBAL_PAGE, 0, 2));
	struct page *root_page = heap_get_page(root);
	root_page->values[0].i = heap_alloc_page(alloc_array(1, &dim, AIN_ARRAY_STRING, 0, false));
	int node = alloc_struct(0);
	struct page *old_node_page = heap_get_page(node);
	root_page->values[1].i = node;
	CHECK(old_node_page->values[0].i == -1);
	heap_ref(node);
	old_node_page->values[0].i = node;
	uint32_t old_seq = heap_get_seq(node);
	CHECK((size_t)node * sizeof(*heap) >= old_clear_bytes);
	CHECK(heap[node].ref == 2);
	CHECK(old_seq != 0);
	CHECK(Sys43VM_GetActualNumofPage() == 3);

	/* Same root release primitive used by vm_free; the cycle retains one ref. */
	exit_unref(root);
	CHECK(!heap_index_valid(root));
	CHECK(heap[node].ref == 1);
	CHECK(heap_get_seq(node) == old_seq);
	CHECK(Sys43VM_GetActualNumofPage() == 1);
	CHECK(Sys43VM_GetActualMemorySize() == (int)(sizeof(struct page) + sizeof(union vm_value)));

	heap_init();
	printf("generation=%d capacity=%zu pointer=%zu element=%zu old_clear_bytes=%zu node=%d old_seq=%u reset_valid=%d reset_seq=%u pages=%d bytes=%d\n",
	       generation, heap_size, sizeof(void *), sizeof(*heap), old_clear_bytes,
	       node, old_seq, heap_index_valid(node), heap_get_seq(node),
	       Sys43VM_GetActualNumofPage(), Sys43VM_GetActualMemorySize());
	CHECK(heap_free_ptr == 1);
	CHECK(heap_next_seq == 1);
	CHECK(heap_free_stack[node] == node);
	CHECK(!heap_index_valid(node));
	CHECK(heap_get_seq(node) == 0);
	CHECK(Sys43VM_GetActualNumofPage() == 0);
	CHECK(Sys43VM_GetActualMemorySize() == 0);

	/* Ordinary allocations overwrite payloads, including the old Node slot. */
	for (int i = 1; i <= node; i++) {
		int slot = heap_alloc_page(NULL);
		CHECK(slot == i);
		CHECK(heap_index_valid(slot));
		CHECK(heap_get_seq(slot) == (uint32_t)i);
		CHECK(heap_get_page(slot) == NULL);
	}
	int fresh_node = alloc_struct(0);
	CHECK(heap_get_page(fresh_node)->values[0].i == -1);
	int text = heap_alloc_string(make_string("fresh", 5));
	CHECK(string_index_valid(text));
	CHECK(!strcmp(heap_get_string(text)->text, "fresh"));
	CHECK(Sys43VM_GetActualNumofPage() == node + 1);
	for (int i = 1; i <= text; i++)
		exit_unref(i);
	CHECK(Sys43VM_GetActualNumofPage() == 0);
	CHECK(Sys43VM_GetActualMemorySize() == 0);

	/* Test cleanup only: the reset fix does not reclaim this leaked cycle page. */
	free_page(old_node_page);
	heap_init();
	check_empty_heap();
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	heap_init();
	check_empty_heap();
	puts("initial initialization: empty heap and observers");
	check_reset_cycle(1);
	check_reset_cycle(2);
	heap_grow(heap_size + 4096);
	heap_init();
	check_empty_heap();
	check_reset_cycle(3);
	if (failures) {
		fprintf(stderr, "FAIL: %d reset contract checks\n", failures);
		return 1;
	}
	puts("PASS: initial init, cycle root release, reset observers, repeated/grown reset, fresh page/string allocation");
	return 0;
}
