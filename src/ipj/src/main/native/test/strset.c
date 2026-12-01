#include <check.h>
#include <stdio.h>
#include <stdlib.h>

#include "strset.h"

static uint8_t allocator_buffer[1024], strset_buffer[256];

static struct ipj_allocator *allocator = NULL;
static struct ipj_strset *set = NULL;

static const char *const KEYS[] = { "hello", "foo", "fizz", "key", };
static const size_t KEY_COUNT = sizeof(KEYS) / sizeof(*KEYS);

static size_t value_count = 0;
static int *values = NULL;

static void strset_setup_empty(void) {
	set = ipj_strset_markup(
		strset_buffer,
		sizeof(strset_buffer));

	value_count = ipj_strset_capacity(set);
	values = malloc(value_count * sizeof(*values));

	allocator = ipj_allocator_markup(
		allocator_buffer,
		sizeof(allocator_buffer));
}

static void strset_setup_half(void) {
	strset_setup_empty();

	for (size_t i = 0; i < KEY_COUNT; ++i) {
		const ssize_t idx = ipj_strset_provide(
			set, allocator, KEYS[i], NULL);
		ck_assert_int_ne(idx, -1);
		values[idx] = i;
	}
}

static void strset_setup_full(void) {
	strset_setup_empty();

	for (size_t i = 0; i < value_count; ++i) {
		char key[32];
		snprintf(key, sizeof(key), "#%zx", i);

		const ssize_t idx = ipj_strset_provide(
			set, allocator, key, NULL);
		ck_assert_int_ne(idx, -1);
		values[idx] = i;
	}
}

static void strset_setup_decimated(void) {
	strset_setup_full();

	for (size_t i = 0; i < value_count; i += 2) {
		char key[32];
		sprintf(key, "#%zx", i);

		const ssize_t idx = ipj_strset_search(set, allocator, key);
		ck_assert_int_ne(idx, -1);
		ipj_strset_erase(set, allocator, idx);
	}
}

START_TEST(provide_new) {
	bool is_new = false;
	const ssize_t idx = ipj_strset_provide(
		set, allocator, "new", &is_new);
	ck_assert_int_ne(idx, -1);
	ck_assert(is_new);
} END_TEST

START_TEST(provide_existing) {
	bool is_new = true;
	const ssize_t idx = ipj_strset_provide(
		set, allocator, KEYS[0], &is_new);
	ck_assert(!is_new);
	ck_assert_int_eq(values[idx], 0);
} END_TEST

START_TEST(search_existing) {
	const ssize_t idx = ipj_strset_search(set, allocator, KEYS[1]);
	ck_assert_uint_eq(values[idx], 1);
} END_TEST

START_TEST(search_non_existing) {
	const ssize_t idx = ipj_strset_search(
		set, allocator, "non-existing");
	ck_assert_int_eq(idx, -1);
} END_TEST

START_TEST(erase) {
	const ssize_t idx1 = ipj_strset_search(set, allocator, KEYS[0]);
	ck_assert_int_ne(idx1, -1);

	ipj_strset_erase(set, allocator, idx1);

	const ssize_t idx2 = ipj_strset_search(set, allocator, KEYS[0]);
	ck_assert_int_eq(idx2, -1);
} END_TEST

START_TEST(erase_non_existing) {
	ipj_strset_erase(set, allocator, -1);

	for (size_t i = 0; i < KEY_COUNT; ++i) {
		const ssize_t idx = ipj_strset_search(set, allocator, KEYS[i]);
		ck_assert_int_ne(idx, -1);
		ck_assert_int_eq(values[idx], i);
	}
} END_TEST

START_TEST(search_in_decimated) {
	for (size_t i = 1; i < value_count; i += 2) {
		char key[32];
		sprintf(key, "#%zx", i);

		const ssize_t idx = ipj_strset_search(set, allocator, key);
		ck_assert_int_ne(idx, -1);
	}
} END_TEST

START_TEST(refill_decimated) {
	for (size_t i = 0; i < KEY_COUNT; ++i) {
		bool is_new = false;
		const ssize_t idx = ipj_strset_provide(
			set, allocator, KEYS[i], &is_new);
		ck_assert_int_ne(idx, -1);
		ck_assert(is_new);

		values[idx] = i;
	}

	for (size_t i = 0; i < KEY_COUNT; ++i) {
		const ssize_t idx = ipj_strset_search(set, allocator, KEYS[i]);
		ck_assert_int_ne(idx, -1);
		ck_assert_int_eq(values[idx], i);
	}
}

int main(void) {
	TCase *const tc_half = tcase_create("half");
	tcase_add_checked_fixture(tc_half, strset_setup_half, NULL);
	tcase_add_test(tc_half, provide_new);
	tcase_add_test(tc_half, provide_existing);
	tcase_add_test(tc_half, search_existing);
	tcase_add_test(tc_half, search_non_existing);
	tcase_add_test(tc_half, erase);
	tcase_add_test(tc_half, erase_non_existing);

	TCase *const tc_decimated = tcase_create("decimated");
	tcase_add_checked_fixture(tc_decimated, strset_setup_decimated, NULL);
	tcase_add_test(tc_decimated, search_in_decimated);
	tcase_add_test(tc_decimated, refill_decimated);

	Suite *const s = suite_create("strset");
	suite_add_tcase(s, tc_half);
	suite_add_tcase(s, tc_decimated);

	SRunner *const sr = srunner_create(s);
	srunner_run_all(sr, CK_ENV);
	const int fail_count = srunner_ntests_failed(sr);
	srunner_free(sr);

	return fail_count;
}
