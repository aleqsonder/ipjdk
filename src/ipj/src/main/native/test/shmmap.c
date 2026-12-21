#include <check.h>
#include <stdint.h>
#include <string.h>

#include "shmmap.h"

#define SHM_NAME "ipj-test-shmmap"
#define SHM_SIZE 256

static struct ipj_shm *shm;

static void setup(void) {
	bool is_new = false;
	shm = ipj_shm_open(SHM_NAME, SHM_SIZE, &is_new);
	ck_assert_ptr_nonnull(shm);
}

static void teardown(void) {
	ipj_shm_close(shm);
	shm = NULL;
}

START_TEST(open_new_is_new) {
	bool is_new = false;
	struct ipj_shm *const other = ipj_shm_open(SHM_NAME "-fresh", SHM_SIZE, &is_new);
	ck_assert_ptr_nonnull(other);
	ck_assert(is_new);
	ipj_shm_close(other);
} END_TEST

START_TEST(open_existing_is_not_new) {
	bool is_new = true;
	struct ipj_shm *const second = ipj_shm_open(SHM_NAME, SHM_SIZE, &is_new);
	ck_assert_ptr_nonnull(second);
	ck_assert(!is_new);
	ipj_shm_close(second);
} END_TEST

START_TEST(data_is_nonnull) {
	ck_assert_ptr_nonnull(ipj_shm_data(shm));
} END_TEST

START_TEST(data_is_writable_at_bounds) {
	uint8_t *const data = ipj_shm_data(shm);
	ck_assert_ptr_nonnull(data);

	memset(data, 0xCD, SHM_SIZE);
	ck_assert_uint_eq(data[0], 0xCD);
	ck_assert_uint_eq(data[SHM_SIZE - 1], 0xCD);
} END_TEST

START_TEST(data_shared_between_handles) {
	uint8_t *const first = ipj_shm_data(shm);
	ck_assert_ptr_nonnull(first);
	first[0] = 0x7E;

	struct ipj_shm *const second = ipj_shm_open(SHM_NAME, SHM_SIZE, NULL);
	ck_assert_ptr_nonnull(second);

	const uint8_t *const view = ipj_shm_data(second);
	ck_assert_ptr_nonnull(view);
	ck_assert_uint_eq(view[0], 0x7E);

	ipj_shm_close(second);
} END_TEST

START_TEST(open_with_null_is_new) {
	struct ipj_shm *const other = ipj_shm_open(SHM_NAME "-nullable", SHM_SIZE, NULL);
	ck_assert_ptr_nonnull(other);
	ipj_shm_close(other);
} END_TEST

START_TEST(close_null_is_noop) {
	ipj_shm_close(NULL);
} END_TEST

START_TEST(reopen_after_close_is_new) {
	ipj_shm_close(shm);
	shm = NULL;

	bool is_new = false;
	shm = ipj_shm_open(SHM_NAME, SHM_SIZE, &is_new);
	ck_assert_ptr_nonnull(shm);
	ck_assert(is_new);
} END_TEST

int main(void) {
	TCase *const tc = tcase_create("main");
	tcase_add_checked_fixture(tc, setup, teardown);
	tcase_add_test(tc, open_new_is_new);
	tcase_add_test(tc, open_existing_is_not_new);
	tcase_add_test(tc, data_is_nonnull);
	tcase_add_test(tc, data_is_writable_at_bounds);
	tcase_add_test(tc, data_shared_between_handles);
	tcase_add_test(tc, open_with_null_is_new);
	tcase_add_test(tc, close_null_is_noop);
	tcase_add_test(tc, reopen_after_close_is_new);

	Suite *const s = suite_create("shmmap");
	suite_add_tcase(s, tc);

	SRunner *const sr = srunner_create(s);
	srunner_run_all(sr, CK_ENV);
	const int fail_count = srunner_ntests_failed(sr);
	srunner_free(sr);

	return fail_count;
}
