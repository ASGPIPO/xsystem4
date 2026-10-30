/* Synthetic public Parts Save/LoadBackScene lifecycle; no game/asset input. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "scene.h"
#include "system4.h"
#include "system4/hashtable.h"
#include "asset_manager.h"
#include "parts.h"
#include "vm/page.h"
#include "xsystem4.h"
#include "parts_internal.h"
#include "iarray.h"

enum { FOREGROUND = 900001, SOURCE_BASE = 100, PAGE_PARTS = 13, CYCLES = 256 };
static struct hash_table *observed_table;
static struct parts *foreground;
struct counts { size_t slots, live, empty; };

static void require(bool ok, const char *label)
{
    if (!ok) { fprintf(stderr, "INVARIANT_FAILURE %s\n", label); exit(2); }
}

struct ht_slot *__real_ht_put_int(struct hash_table *, int, void *);
struct ht_slot *__wrap_ht_put_int(struct hash_table *table, int key, void *dflt)
{
    if (key == FOREGROUND) {
        require(!observed_table || observed_table == table, "one Parts table");
        observed_table = table;
    }
    return __real_ht_put_int(table, key, dflt);
}

/* Abort instead of silently supplying assets if the synthetic route reaches one. */
static _Noreturn void asset_forbidden(void)
{
    fputs("INVARIANT_FAILURE unexpected asset access\n", stderr); exit(2);
}
struct archive_data *__wrap_asset_get(enum asset_type type, int no)
{ (void)type; (void)no; asset_forbidden(); }
struct archive_data *__wrap_asset_get_by_name(enum asset_type type, const char *name, int *id)
{ (void)type; (void)name; (void)id; asset_forbidden(); }
struct cg *__wrap_asset_cg_load(int no)
{ (void)no; asset_forbidden(); }
struct cg *__wrap_asset_cg_load_by_name(const char *name, int *id)
{ (void)name; (void)id; asset_forbidden(); }

static void count_slot(struct ht_slot *slot, void *data)
{
    struct counts *c = data;
    c->slots++;
    if (slot->value) c->live++; else c->empty++;
}
static struct counts count_table(void)
{
    struct counts c = {0};
    require(observed_table != NULL, "Parts table captured through real ht_put_int");
    ht_foreach(observed_table, count_slot, &c);
    return c;
}
static struct counts snapshot(const char *phase, int cycle, size_t expected_backgrounds)
{
    struct counts c = count_table();
    size_t live_parts = 0, backgrounds = 0;
    struct parts *p;
    PARTS_LIST_FOREACH(p) {
        live_parts++;
        backgrounds += p->is_back_scene;
        for (int state = 0; state < PARTS_NR_STATES; state++)
            require(p->states[state].common.texture.handle == 0, "no Parts texture in rectangle-only fixture");
    }
    require(backgrounds == expected_backgrounds, "exact live background count");
    require(live_parts == expected_backgrounds + 1 && c.live == live_parts, "list/hash agree; foreground retained");
    require(parts_try_get(FOREGROUND) == foreground, "foreground object identity retained");
    require(!foreground->is_back_scene && foreground->local.pos.x == 17
        && foreground->local.pos.y == 23 && foreground->states[0].common.w == 3
        && foreground->states[0].common.h == 5 && !foreground->want_save_back_scene
        && foreground->controller_no == 0, "foreground values unchanged");
    printf("ROW phase=%s cycle=%d slots=%zu live=%zu empty=%zu backgrounds=%zu slot_payload_bytes=%zu foreground_ok=1\n",
        phase, cycle, c.slots, c.live, c.empty, backgrounds, c.slots * sizeof(struct ht_slot));
    return c;
}
static int serialized_parts(struct page *page)
{
    struct iarray_reader r;
    require(page && page->type == ARRAY_PAGE && page->a_type == AIN_ARRAY_INT,
        "real SaveBackScene returns int array");
    require(iarray_init_reader(&r, page, "XPE"), "real XPE header");
    require(iarray_read(&r) == 7, "exact current save version");
    require(iarray_read(&r) == 0, "no numeral fonts");
    require(iarray_read(&r) == 0 && iarray_read(&r) == 1, "single original controller");
    int n = iarray_read(&r);
    require(r.error == 0, "valid synthetic save header");
    return n;
}
static int repeated_background_cycles(void)
{
    setbuf(stdout, NULL);
    config.game_name = "Synthetic Parts slot lifecycle";
    config.game_dir = ".";
    config.view_width = config.view_height = 64;
    require(PE_Init(), "real PE_Init");
    PE_SetPos(FOREGROUND, 17, 23);
    require(PE_SetPartsRectangleDetectionSize(FOREGROUND, 3, 5, 1), "foreground rectangle");
    PE_SetWantSaveBackScene(FOREGROUND, false);
    foreground = parts_try_get(FOREGROUND);
    struct page *empty_scene = NULL, *scene = NULL;
    require(PE_SaveBackScene(&empty_scene), "save empty synthetic scene");
    require(serialized_parts(empty_scene) == 0, "foreground excluded from empty scene");
    for (int i = 0; i < PAGE_PARTS; i++) {
        PE_SetPos(SOURCE_BASE + i, i, i + 1);
        require(PE_SetPartsRectangleDetectionSize(SOURCE_BASE + i, 10 + i, 20 + i, 1), "synthetic source rectangle");
    }
    require(PE_SaveBackScene(&scene), "save rectangle-only synthetic scene");
    require(serialized_parts(scene) == PAGE_PARTS, "13 serialized synthetic Parts");
    size_t scene_bytes = scene->nr_vars * sizeof(scene->values[0]);
    void *original_scene = malloc(scene_bytes);
    require(original_scene != NULL, "scene immutability copy");
    memcpy(original_scene, scene->values, scene_bytes);
    for (int i = 0; i < PAGE_PARTS; i++) PE_ReleaseParts(SOURCE_BASE + i);
    struct counts base = snapshot("baseline", 0, 0);
    for (int i = 1; i <= 3; i++) {
        require(PE_LoadBackScene(&empty_scene), "real empty LoadBackScene");
        PE_ClearBackScene();
        require(snapshot("empty-control", i, 0).slots == base.slots, "empty control does not grow slots");
    }
    for (int cycle = 1; cycle <= CYCLES; cycle++) {
        require(PE_LoadBackScene(&scene), "real LoadBackScene");
        require(!memcmp(original_scene, scene->values, scene_bytes), "source page values unchanged");
        for (int i = 0; i < PAGE_PARTS; i++) {
            int no = parts_back_scene_number(SOURCE_BASE + i);
            require(no >= 0 && PE_IsExist(no), "all source IDs remapped to real live backgrounds");
        }
        snapshot("loaded", cycle, PAGE_PARTS);
        PE_ClearBackScene();
        snapshot("cleared", cycle, 0);
        PE_ClearBackScene();
        snapshot("cleared-again", cycle, 0);
    }
    struct counts final = snapshot("final", CYCLES, 0);
    bool bounded = final.slots == base.slots;
    PE_ReleaseParts(FOREGROUND);
    struct counts released = count_table();
    require(TAILQ_EMPTY(&parts_list) && released.live == 0 && released.slots == 0 && released.empty == 0,
        "all actual Parts released with no retained slots");
    delete_page_vars(scene); free_page(scene);
    delete_page_vars(empty_scene); free_page(empty_scene);
    free(original_scene);
    printf("SUMMARY cycles=%d page_parts=%d baseline_slots=%zu final_slots=%zu delta_slots=%zu slot_size=%zu invariant_failures=0 bounded=%d\n",
        CYCLES, PAGE_PARTS, base.slots, final.slots, final.slots - base.slots,
        sizeof(struct ht_slot), bounded);
    /* Same bounded-slot regression as the separately preserved original RED. */
    return bounded ? 0 : 1;
}


/* Diagnostic-only reading of this locked libsys4 version's private headers.
 * memcpy avoids aliasing a real table as a different C struct. The companion
 * integer-table test asserts these header offsets against hashtable.c itself. */
static size_t bucket_count(void)
{
    size_t n;
    memcpy(&n, observed_table, sizeof(n));
    require(n == 1024, "actual Parts table has 1024 buckets");
    return n;
}
static unsigned diagnostic_bucket(int key)
{
    unsigned x = (unsigned)key;
    x = ((x >> 16) ^ x) * 0x45d9f3b;
    x = ((x >> 16) ^ x) * 0x45d9f3b;
    return ((x >> 16) ^ x) & (bucket_count() - 1);
}
static void *bucket_pointer(int key)
{
    void *p;
    memcpy(&p, (unsigned char *)observed_table + sizeof(size_t)
        + sizeof(void *) * diagnostic_bucket(key), sizeof(p));
    return p;
}
static size_t bucket_slots(int key)
{
    size_t n = 0;
    void *p = bucket_pointer(key);
    if (p) memcpy(&n, p, sizeof(n));
    return n;
}
static void exact_table(size_t expected)
{
    struct counts c = count_table();
    size_t listed = 0;
    struct parts *p;
    PARTS_LIST_FOREACH(p) {
        listed++;
        require(parts_try_get(p->no) == p, "each list node resolves to itself");
    }
    require(c.slots == expected && c.live == expected && c.empty == 0
        && listed == expected, "exact list and hash live count; no vacant slots");
}
static void empty_after_teardown(void)
{
    PE_ReleaseAllParts();
    PE_ReleaseAllParts();
    PE_ClearBackScene();
    PE_ClearBackScene();
    PE_ReleaseParts(987654321);
    PE_UpdateComponent(0);
    scene_render();
    exact_table(0);
    for (int i = 0; i < 1024; i++) {
        void *p;
        memcpy(&p, (unsigned char *)observed_table + sizeof(size_t)
            + sizeof(void *) * i, sizeof(p));
        require(p == NULL, "full teardown leaves no allocated hash buckets");
    }
}
static void rectangle(int no, int x)
{
    PE_SetPos(no, x, x + 1);
    PE_SetAlpha(no, 101 + x);
    PE_SetDelegateIndex(no, 700 + x);
    require(PE_SetPartsRectangleDetectionSize(no, 3 + x, 5 + x, 1), "real rectangle setter");
}
static void free_array(struct page *p)
{
    if (p) { delete_page_vars(p); free_page(p); }
}
static bool same_int_page(struct page *a, struct page *b)
{
    if (!a || !b || a->type != b->type || a->a_type != b->a_type || a->nr_vars != b->nr_vars)
        return false;
    for (int i = 0; i < a->nr_vars; i++)
        if (a->values[i].i != b->values[i].i) return false;
    return true;
}
static void collisions_and_misses(void)
{
    const int ids[] = {1, 3258, 3271, 4361, 4634};
    const int order[] = {2, 0, 1, 4, 3}; /* middle, first, last, moved survivor, final */
    struct parts *saved[5];
    bool live[5] = {true, true, true, true, true};
    rectangle(FOREGROUND, 17);
    foreground = parts_try_get(FOREGROUND);
    PE_SetWantSaveBackScene(FOREGROUND, false);
    for (int i = 0; i < 5; i++) {
        require(diagnostic_bucket(ids[i]) == 935, "five actual same-bucket integer IDs");
        rectangle(ids[i], i);
        saved[i] = parts_try_get(ids[i]);
    }
    exact_table(6);
    require(bucket_slots(ids[0]) == 5, "real Parts collision bucket has five slots");
    for (int step = 0; step < 5; step++) {
        int removed = order[step];
        PE_ReleaseParts(ids[removed]);
        PE_ReleaseParts(ids[removed]);
        live[removed] = false;
        require(!PE_IsExist(ids[removed]) && !parts_try_get(ids[removed]), "released ID absent");
        require(bucket_slots(ids[0]) == (size_t)(4 - step), "collision bucket shrinks by one");
        for (int i = 0; i < 5; i++) if (live[i]) {
            struct parts *p = parts_try_get(ids[i]);
            require(p == saved[i] && p->local.pos.x == i && p->local.pos.y == i + 1
                && p->local.alpha == 101 + i && p->delegate_index == 700 + i
                && p->controller_no == 0 && p->states[0].common.w == 3 + i,
                "all collision survivors keep identity and fields");
            PE_SetZ(ids[i], step + 3); /* lookup/update after slot relocation */
            require(p->local.z == step + 3, "moved slot remains writable by integer ID");
        }
        exact_table(5 - step);
    }
    require(bucket_pointer(ids[0]) == NULL, "last collision deletion frees and nulls bucket");
    for (int i = 0; i < 128; i++) {
        int missing = 500000 + i;
        require(parts_try_get(missing) == NULL && !PE_IsExist(missing), "missing noncreating lookup");
        require(PE_GetDelegateIndex(missing) == -1, "missing public delegate lookup");
        require(!PE_SetPartsRectangleDetectionSize(missing, 2, 3, 1), "missing noncreating setter");
        PE_ReleaseParts(missing);
        PE_ReleaseParts(missing);
    }
    exact_table(1);
    PE_SetPos(ids[0], 8, 9); /* intentional lazy recreation */
    struct parts *rebuilt = parts_try_get(ids[0]);
    require(rebuilt && rebuilt->local.pos.x == 8 && rebuilt->local.pos.y == 9
        && rebuilt->local.alpha == 255 && rebuilt->delegate_index == -1
        && rebuilt->want_save && rebuilt->want_save_back_scene
        && rebuilt->states[0].type == PARTS_UNINITIALIZED,
        "lazy creation retains default state after same-ID recreation");
    empty_after_teardown();
    puts("PASS collisions keys=5 delete_middle_first_last=1 survivor_lookup_update=1 missing_ids=128 lazy_recreate=1 full_release=1");
}
static void background_and_normal_save(void)
{
    struct page *scene = NULL, *saved = NULL, *current = NULL;
    rectangle(200, 4);
    rectangle(201, 5);
    PE_SetParentPartsNumber(201, 200);
    PE_UpdateComponent(0);
    require(PE_SaveBackScene(&scene), "save synthetic parent-child scene");
    empty_after_teardown();
    require(PE_LoadBackScene(&scene), "load real synthetic background");
    int old_parent = parts_back_scene_number(200);
    int old_child = parts_back_scene_number(201);
    require(old_parent >= 0 && old_child >= 0 && parts_try_get(old_child)->parent == parts_try_get(old_parent),
        "background parent relationship remapped");
    int collision = 300000;
    while (diagnostic_bucket(collision) != diagnostic_bucket(old_parent) || PE_IsExist(collision)) collision++;
    int child_no = collision + 1;
    while (PE_IsExist(child_no)) child_no++;
    rectangle(collision, 9);
    rectangle(child_no, 10);
    PE_SetParentPartsNumber(child_no, collision);
    PE_SetWantSaveBackScene(collision, false);
    PE_SetWantSaveBackScene(child_no, false);
    PE_SetShow(collision, false);
    PE_UpdateComponent(0);
    struct parts *parent = parts_try_get(collision), *child = parts_try_get(child_no);
    require(child->parent == parent && TAILQ_FIRST(&parent->children) == child, "foreground parent-child bound");
    require(bucket_slots(collision) >= 2, "foreground and loaded background really collide");
    require(PE_Save(&saved), "normal save while background present");
    for (int phase = 0; phase < 3; phase++) {
        if (phase == 0) require(PE_LoadBackScene(&scene), "replace colliding background");
        else PE_ClearBackScene();
        require(!PE_IsExist(old_parent) && !PE_IsExist(old_child), "old background IDs released");
        PE_UpdateComponent(0);
        require(parts_try_get(collision) == parent && parts_try_get(child_no) == child
            && child->parent == parent && TAILQ_FIRST(&parent->children) == child
            && TAILQ_NEXT(child, child_list_entry) == NULL && !parent->local.show
            && parent->local.pos.x == 9 && parent->local.pos.y == 10
            && parent->local.alpha == 110 && parent->delegate_index == 709
            && parent->controller_no == 0 && parent->want_save && !parent->want_save_back_scene,
            "replacement/clear preserves all foreground identity and selected state");
        require(PE_Save(&current) && same_int_page(saved, current), "normal save integers unchanged by background lifecycle");
        exact_table(phase == 0 ? 4 : 2);
    }
    require(bucket_slots(collision) == 1, "colliding background slot gone; foreground slot retained");
    require(PE_Load(&saved), "ordinary load of original-ID synthetic foreground page");
    PE_UpdateComponent(0);
    parent = parts_try_get(collision); child = parts_try_get(child_no);
    require(parent && child && child->parent == parent && TAILQ_FIRST(&parent->children) == child
        && parent->delegate_index == 709 && parent->local.alpha == 110 && !parent->local.show,
        "ordinary load restores original IDs parent state and delegate");
    require(PE_Save(&current) && same_int_page(saved, current), "ordinary save/load/save integer round trip");
    exact_table(2);
    free_array(scene); free_array(saved); free_array(current);
    empty_after_teardown();
    puts("PASS background_collision_replace=1 clear_twice=1 foreground_identity_fields_parent_saved_page=1 ordinary_load_roundtrip=1");
}
static bool contains_int(struct page *p, int value)
{
    for (int i = 0; p && i < p->nr_vars; i++) if (p->values[i].i == value) return true;
    return false;
}
static void selective_controllers(void)
{
    rectangle(1, 1); rectangle(3258, 2);
    struct parts *normal = parts_try_get(1);
    require(PE_AddController(0) == 1, "add real top controller");
    rectangle(3271, 3); rectangle(4361, 4);
    PE_set_active_controller(PE_get_system_controller());
    rectangle(4634, 5);
    struct parts *system = parts_try_get(4634);
    PE_set_active_controller(1);
    require(bucket_slots(1) == 5, "controller groups share actual collision bucket");
    struct page *removed = NULL;
    PE_RemoveController(&removed, 1);
    require(removed && removed->nr_vars == 2 && contains_int(removed, 703) && contains_int(removed, 704)
        && !PE_IsExist(3271) && !PE_IsExist(4361) && parts_try_get(1) == normal
        && parts_try_get(4634) == system && PE_get_nr_controllers() == 1 && PE_get_active_controller() == 0,
        "RemoveController returns delegates and preserves other groups");
    exact_table(3);
    struct page *without_system = NULL;
    PE_ReleaseAllWithoutSystem(&without_system);
    require(without_system && without_system->nr_vars == 2 && contains_int(without_system, 1)
        && contains_int(without_system, 3258) && !PE_IsExist(1) && !PE_IsExist(3258)
        && parts_try_get(4634) == system && system->delegate_index == 705
        && system->controller_no == PE_get_system_controller()
        && PE_get_nr_controllers() == 1 && PE_get_active_controller() == 0,
        "ReleaseAllWithoutSystem returns Parts IDs and preserves system overlay");
    exact_table(1);
    require(bucket_slots(4634) == 1, "selective teardown compacts same bucket to system survivor");
    free_array(removed); free_array(without_system);
    empty_after_teardown();
    puts("PASS controller_same_bucket=1 removed_delegate_ids=1 without_system_parts_ids=1 overlay_identity=1 repeated_full_release=1");
}
int main(void)
{
    int result = repeated_background_cycles();
    require(result == 0, "256 real background cycles have bounded slots");
    collisions_and_misses();
    background_and_normal_save();
    selective_controllers();
    puts("PASS all_parts_slot_lifecycle_cases=1");
    return 0;
}
