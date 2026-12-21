#include <check.h>
#include <stdio.h>
#include <string.h>

#include "shared-allocator.h"

#define SHM_NAME "ipj-test-shared-allocator"
#define NAMED_UNIT_COUNT 4
#define ARENA_SIZE 1024

static struct ipj_shared_allocator sa;

static void setup(void) {
	const int rc = ipj_shared_allocator_open(
		&sa, SHM_NAME, NAMED_UNIT_COUNT, ARENA_SIZE);
	ck_assert_int_eq(rc, 0);
}

static void teardown(void) {
	ipj_shared_allocator_close(&sa);
}

START_TEST(reopen_keeps_named_data) {
	bool is_new = false;
	size_t size = sizeof(int);
	int *const first = ipj_shared_provide(&sa, "persist", &size, &is_new);
	ck_assert_ptr_nonnull(first);
	ck_assert(is_new);

	*first = 4242;

	/* second handle to the same segment; the first one stays open */
	struct ipj_shared_allocator sa2;
	const int rc = ipj_shared_allocator_open(
		&sa2, SHM_NAME, NAMED_UNIT_COUNT, ARENA_SIZE);
	ck_assert_int_eq(rc, 0);

	is_new = true;
	size = sizeof(int);
	const int *const second = ipj_shared_provide(&sa2, "persist", &size, &is_new);
	ck_assert_ptr_nonnull(second);
	ck_assert(!is_new);
	ck_assert_uint_eq(size, sizeof(int));
	ck_assert_int_eq(*second, 4242);

	ipj_shared_allocator_close(&sa2);
} END_TEST

START_TEST(alloc_zero_returns_null) {
	void *const mem = ipj_shared_alloc(&sa, 0);
	ck_assert_ptr_null(mem);
} END_TEST

START_TEST(alloc_returns_writable_memory) {
	const size_t size = 16;
	unsigned char *const mem = ipj_shared_alloc(&sa, size);
	ck_assert_ptr_nonnull(mem);

	memset(mem, 0xAB, size);
	ck_assert_uint_eq(mem[0], 0xAB);
	ck_assert_uint_eq(mem[size - 1], 0xAB);

	ipj_shared_release(&sa, mem);
} END_TEST

START_TEST(alloc_too_much_returns_null) {
	void *const mem = ipj_shared_alloc(&sa, ARENA_SIZE * 2);
	ck_assert_ptr_null(mem);
} END_TEST

START_TEST(alloc_exhausts_arena) {
	size_t count = 0;
	while (ipj_shared_alloc(&sa, 64))
		++count;

	ck_assert_int_gt(count, 0);
	ck_assert_int_lt(count, ARENA_SIZE / 64);
} END_TEST

START_TEST(release_null_is_noop) {
	ipj_shared_release(&sa, NULL);
} END_TEST

START_TEST(release_anonymous) {
	void *const mem = ipj_shared_alloc(&sa, 32);
	ck_assert_ptr_nonnull(mem);

	ipj_shared_release(&sa, mem);
} END_TEST

START_TEST(provide_null_size_returns_null) {
	void *const mem = ipj_shared_provide(&sa, "x", NULL, NULL);
	ck_assert_ptr_null(mem);
} END_TEST

START_TEST(provide_zero_size_returns_null) {
	size_t size = 0;
	void *const mem = ipj_shared_provide(&sa, "x", &size, NULL);
	ck_assert_ptr_null(mem);
} END_TEST

START_TEST(provide_without_name_is_anonymous) {
	size_t size = 32;
	void *const mem = ipj_shared_provide(&sa, NULL, &size, NULL);
	ck_assert_ptr_nonnull(mem);
	ck_assert_uint_eq(size, 32);

	ipj_shared_release(&sa, mem);
} END_TEST

START_TEST(provide_new_named) {
	bool is_new = false;
	size_t size = 24;
	void *const mem = ipj_shared_provide(&sa, "new", &size, &is_new);
	ck_assert_ptr_nonnull(mem);
	ck_assert(is_new);
	ck_assert_uint_eq(size, 24);
} END_TEST

START_TEST(provide_new_without_is_new_out) {
	size_t size = 8;
	void *const mem = ipj_shared_provide(&sa, "nullable", &size, NULL);
	ck_assert_ptr_nonnull(mem);
	ck_assert_uint_eq(size, 8);
} END_TEST

START_TEST(provide_existing_named_returns_stored_size) {
	size_t size = 16;
	unsigned char *const first = ipj_shared_provide(&sa, "same", &size, NULL);
	ck_assert_ptr_nonnull(first);
	memset(first, 0x5A, size);

	bool is_new = true;
	size = 8;
	unsigned char *const second = ipj_shared_provide(&sa, "same", &size, &is_new);
	ck_assert_ptr_nonnull(second);
	ck_assert(!is_new);
	ck_assert_ptr_eq(first, second);
	ck_assert_uint_eq(size, 16);
	ck_assert_uint_eq(second[0], 0x5A);
	ck_assert_uint_eq(second[15], 0x5A);
} END_TEST

START_TEST(provide_distinct_names_are_independent) {
	size_t size_a = 4, size_b = 4;
	unsigned char *const pa = ipj_shared_provide(&sa, "a", &size_a, NULL);
	unsigned char *const pb = ipj_shared_provide(&sa, "b", &size_b, NULL);
	ck_assert_ptr_nonnull(pa);
	ck_assert_ptr_nonnull(pb);
	ck_assert_ptr_ne(pa, pb);

	memset(pa, 0x11, size_a);
	memset(pb, 0x22, size_b);
	ck_assert_uint_eq(pa[0], 0x11);
	ck_assert_uint_eq(pb[0], 0x22);
} END_TEST

START_TEST(provide_released_name_is_new_again) {
	bool is_new = false;
	size_t size = 8;
	void *const first = ipj_shared_provide(&sa, "rel", &size, &is_new);
	ck_assert_ptr_nonnull(first);
	ck_assert(is_new);

	ipj_shared_release(&sa, first);

	is_new = false;
	size = 8;
	void *const second = ipj_shared_provide(&sa, "rel", &size, &is_new);
	ck_assert_ptr_nonnull(second);
	ck_assert(is_new);
} END_TEST

START_TEST(provide_rolls_back_name_on_oom) {
	bool is_new = false;
	size_t size = ARENA_SIZE * 2;
	void *const big = ipj_shared_provide(&sa, "big", &size, &is_new);
	ck_assert_ptr_null(big);

	is_new = false;
	size = 8;
	void *const small = ipj_shared_provide(&sa, "big", &size, &is_new);
	ck_assert_ptr_nonnull(small);
	ck_assert(is_new);
	ck_assert_uint_eq(size, 8);
} END_TEST

START_TEST(provide_named_table_full_returns_null) {
	char name[16];
	for (size_t i = 0; i < NAMED_UNIT_COUNT; ++i) {
		snprintf(name, sizeof(name), "n%zu", i);
		size_t size = 8;
		void *const mem = ipj_shared_provide(&sa, name, &size, NULL);
		ck_assert_ptr_nonnull(mem);
	}

	size_t size = 8;
	void *const overflow = ipj_shared_provide(&sa, "overflow", &size, NULL);
	ck_assert_ptr_null(overflow);
} END_TEST

START_TEST(addref_null_is_noop) {
	ipj_shared_addref(&sa, NULL);
} END_TEST

START_TEST(addref_anonymous_balanced_release) {
	void *const mem = ipj_shared_alloc(&sa, 32);
	ck_assert_ptr_nonnull(mem);

	ipj_shared_addref(&sa, mem);
	ipj_shared_release(&sa, mem);
	ipj_shared_release(&sa, mem);
} END_TEST

START_TEST(addref_named_keeps_name_until_last_release) {
	bool is_new = false;
	size_t size = 8;
	void *const first = ipj_shared_provide(&sa, "ref", &size, &is_new);
	ck_assert_ptr_nonnull(first);
	ck_assert(is_new);

	ipj_shared_addref(&sa, first);
	ipj_shared_release(&sa, first);

	/* one reference is still held, so the name must still resolve */
	is_new = true;
	size = 8;
	void *const second = ipj_shared_provide(&sa, "ref", &size, &is_new);
	ck_assert_ptr_nonnull(second);
	ck_assert(!is_new);
	ck_assert_ptr_eq(first, second);

	ipj_shared_release(&sa, second);
	ipj_shared_release(&sa, first);
} END_TEST

START_TEST(addref_named_freed_after_matching_releases) {
	bool is_new = false;
	size_t size = 8;
	void *const mem = ipj_shared_provide(&sa, "ref2", &size, &is_new);
	ck_assert_ptr_nonnull(mem);
	ck_assert(is_new);

	ipj_shared_addref(&sa, mem);
	ipj_shared_release(&sa, mem);
	ipj_shared_release(&sa, mem);

	is_new = false;
	size = 8;
	void *const again = ipj_shared_provide(&sa, "ref2", &size, &is_new);
	ck_assert_ptr_nonnull(again);
	ck_assert(is_new);

	ipj_shared_release(&sa, again);
} END_TEST

int main(void) {
	TCase *const tc = tcase_create("main");
	tcase_add_checked_fixture(tc, setup, teardown);
	tcase_add_test(tc, reopen_keeps_named_data);
	tcase_add_test(tc, alloc_zero_returns_null);
	tcase_add_test(tc, alloc_returns_writable_memory);
	tcase_add_test(tc, alloc_too_much_returns_null);
	tcase_add_test(tc, alloc_exhausts_arena);
	tcase_add_test(tc, release_null_is_noop);
	tcase_add_test(tc, release_anonymous);
	tcase_add_test(tc, provide_null_size_returns_null);
	tcase_add_test(tc, provide_zero_size_returns_null);
	tcase_add_test(tc, provide_without_name_is_anonymous);
	tcase_add_test(tc, provide_new_named);
	tcase_add_test(tc, provide_new_without_is_new_out);
	tcase_add_test(tc, provide_existing_named_returns_stored_size);
	tcase_add_test(tc, provide_distinct_names_are_independent);
	tcase_add_test(tc, provide_released_name_is_new_again);
	tcase_add_test(tc, provide_rolls_back_name_on_oom);
	tcase_add_test(tc, provide_named_table_full_returns_null);
	tcase_add_test(tc, addref_null_is_noop);
	tcase_add_test(tc, addref_anonymous_balanced_release);
	tcase_add_test(tc, addref_named_keeps_name_until_last_release);
	tcase_add_test(tc, addref_named_freed_after_matching_releases);

	Suite *const s = suite_create("shared-allocator");
	suite_add_tcase(s, tc);

	SRunner *const sr = srunner_create(s);
	srunner_run_all(sr, CK_ENV);
	const int fail_count = srunner_ntests_failed(sr);
	srunner_free(sr);

	return fail_count;
}

