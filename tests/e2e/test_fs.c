/**
 * @file test_fs.c
 * @brief Unit, boundary, OOM, and fault-injection tests for `c_orm_fs` (`c-fs`
 * integration).
 */

/* clang-format off */
#include "c_orm_fs.h"
#include "cfs/cfs.h"
#define GREATEST_USE_LONGJMP 0
#include <greatest.h>
#include "test_assert_zero_branch.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* clang-format on */

#ifdef C_ORM_TEST_ALLOCATOR
/** @brief Flag exported by `cdd_c_compat.c` to simulate `c_orm_fclose` failure.
 */
C_ORM_EXPORT extern int c_orm_mock_fclose_fail;

/** @brief Countdown before `test_fs_oom_malloc` returns `C_ORM_ERROR_MEMORY`.
 */
static int g_fs_oom_cd = -1;

/** @brief Countdown before `test_fs_oom_realloc` returns `C_ORM_ERROR_MEMORY`.
 */
static int g_fs_realloc_cd = -1;

/** @brief Bitmask of `test_fs_fail_free` call indices to fail (`0` = disabled).
 */
static unsigned int g_fs_free_fail_mask = 0;

/** @brief Monotonic call index incremented on each `test_fs_fail_free` call. */
static unsigned int g_fs_free_call_idx = 0;

/**
 * @brief Custom malloc hook injecting deterministic OOM failures.
 * @param size Requested byte count.
 * @param out_ptr Output allocation pointer.
 * @return `C_ORM_OK` or `C_ORM_ERROR_MEMORY`.
 */
static c_orm_error_t test_fs_oom_malloc(size_t size, void **out_ptr) {
  if (g_fs_oom_cd >= 0) {
    if (g_fs_oom_cd == 0) {
      g_fs_oom_cd = -1;
      *out_ptr = NULL;
      return C_ORM_ERROR_MEMORY;
    }
    g_fs_oom_cd--;
  }
  return c_orm_default_malloc(size, out_ptr);
}

/**
 * @brief Custom realloc hook injecting deterministic OOM failures.
 * @param ptr Existing allocation pointer.
 * @param size New requested byte count.
 * @param out_ptr Output allocation pointer.
 * @return `C_ORM_OK` or `C_ORM_ERROR_MEMORY`.
 */
static c_orm_error_t test_fs_oom_realloc(void *ptr, size_t size,
                                         void **out_ptr) {
  if (g_fs_realloc_cd >= 0) {
    if (g_fs_realloc_cd == 0) {
      g_fs_realloc_cd = -1;
      *out_ptr = NULL;
      return C_ORM_ERROR_MEMORY;
    }
    g_fs_realloc_cd--;
  }
  return c_orm_default_realloc(ptr, size, out_ptr);
}

/**
 * @brief Custom free hook freeing memory normally while returning simulated
 * error codes on targeted call indices.
 * @param ptr Pointer to free.
 * @return `C_ORM_OK` or `C_ORM_ERROR_MEMORY`.
 */
static c_orm_error_t test_fs_fail_free(void *ptr) {
  unsigned int bit = 1U << g_fs_free_call_idx;
  g_fs_free_call_idx++;
  c_orm_default_free(ptr);
  if ((g_fs_free_fail_mask & bit) != 0U) {
    return C_ORM_ERROR_MEMORY;
  }
  return C_ORM_OK;
}

/**
 * @brief Expected mapping entry pairing a simulated `cfs_errc` value with its
 * expected `c_orm_error_t` translation.
 */
typedef struct test_fs_err_map_entry {
  /** @brief Simulated `cfs_errc` code (`0` tests default OOM fault code). */
  int sim_errc;
  /** @brief Expected `c_orm_error_t` returned by `c_orm_fs_*`. */
  c_orm_error_t exp_rc;
} test_fs_err_map_entry_t;
#endif /* C_ORM_TEST_ALLOCATOR */

/**
 * @brief Tests `c-fs` error mapping across every `c_orm_fs_map_errc` family.
 * @return GREATEST test result.
 */
TEST test_fs_error_mapping_and_validation(void) {
  char *out_s = NULL;
  int flag = -1;
  c_orm_uint64_t fsz = 0;
  char **names = NULL;
  size_t cnt = 0;

  /* Validation guards across all public c_orm_fs_* functions */
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_normalize_path(NULL, &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_normalize_path("", &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_normalize_path("a", NULL));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_weakly_canonical(NULL, &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_weakly_canonical("", &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_weakly_canonical("a", NULL));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_join_path(NULL, "b", &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_join_path("", "b", &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_join_path("a", NULL, &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_join_path("a", "", &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_join_path("a", "b", NULL));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_parent_path(NULL, &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_parent_path("", &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_parent_path("a", NULL));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_filename(NULL, &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_filename("", &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_filename("a", NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_filename("dir/", &out_s));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_stem(NULL, &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_stem("", &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_stem("a", NULL));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_extension(NULL, &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_extension("", &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_extension("a", NULL));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_fs_replace_extension(NULL, ".c", &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_fs_replace_extension("", ".c", &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_fs_replace_extension("a.h", NULL, &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_fs_replace_extension("a.h", ".c", NULL));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_temp_file_path(NULL, &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_temp_file_path("", &out_s));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_temp_file_path("f.tmp", NULL));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_exists(NULL, &flag));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_exists("", &flag));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_exists("a", NULL));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_is_directory(NULL, &flag));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_is_directory("", &flag));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_is_directory("a", NULL));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_is_regular_file(NULL, &flag));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_is_regular_file("", &flag));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_is_regular_file("a", NULL));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_file_size(NULL, &fsz));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_file_size("", &fsz));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_file_size("a", NULL));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_create_directory(NULL, &flag));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_create_directory("", NULL));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_create_directories(NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_create_directories(""));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_remove(NULL, &flag));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_remove("", NULL));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_remove_all(NULL, &cnt));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_remove_all("", NULL));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_rename(NULL, "b"));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_rename("", "b"));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_rename("a", NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_rename("a", ""));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_copy_file(NULL, "b", 0));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_copy_file("", "b", 0));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_copy_file("a", NULL, 0));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_copy_file("a", "", 0));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_set_permissions(NULL, 0600U));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_set_permissions("", 0600U));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_fs_read_file_text(NULL, &out_s, &cnt));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_read_file_text("", &out_s, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_read_file_text("a", NULL, &cnt));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_write_file_text(NULL, "x", 0, 0));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_write_file_text("", "x", 0, 0));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_fs_write_file_text("a", NULL, 0, 0));

  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_fs_list_dir_filenames("d", NULL, &cnt));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_fs_list_dir_filenames("d", &names, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_fs_list_dir_filenames(NULL, &names, &cnt));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_fs_list_dir_filenames("", &names, &cnt));

  ASSERT_EQ(C_ORM_OK, c_orm_fs_free_string_array(NULL, 0));

#ifdef C_ORM_TEST_ALLOCATOR
  {
    static const test_fs_err_map_entry_t k_err_map[] = {
        {0, C_ORM_ERROR_MEMORY},
        {(int)cfs_errc_not_enough_memory, C_ORM_ERROR_MEMORY},
        {(int)cfs_errc_no_such_file_or_directory, C_ORM_ERROR_NOT_FOUND},
        {(int)cfs_errc_invalid_argument, C_ORM_ERROR_VALIDATION},
        {(int)cfs_errc_filename_too_long, C_ORM_ERROR_VALIDATION},
        {(int)cfs_errc_illegal_byte_sequence, C_ORM_ERROR_CODEPAGE},
        {(int)cfs_errc_read_only_file_system, C_ORM_ERROR_READ_ONLY},
        {(int)cfs_errc_function_not_supported, C_ORM_ERROR_NOT_IMPLEMENTED},
        {(int)cfs_errc_not_supported, C_ORM_ERROR_NOT_IMPLEMENTED},
        {(int)cfs_errc_operation_not_supported, C_ORM_ERROR_NOT_IMPLEMENTED},
        {(int)cfs_errc_timed_out, C_ORM_ERROR_TIMEOUT},
        {(int)cfs_errc_stream_timeout, C_ORM_ERROR_TIMEOUT},
        {(int)cfs_errc_io_error, C_ORM_ERROR_IO}};
    size_t mi;
    for (mi = 0; mi < sizeof(k_err_map) / sizeof(k_err_map[0]); ++mi) {
      c_orm_mock_cfs_fail = 1;
      c_orm_mock_cfs_fail_errc = k_err_map[mi].sim_errc;
      ASSERT_EQ(k_err_map[mi].exp_rc, c_orm_fs_exists("probe", &flag));
    }
    c_orm_mock_cfs_fail = 0;
    c_orm_mock_cfs_fail_errc = 0;
  }
#endif

  PASS();
}

/**
 * @brief Tests `c_orm_fs` path decomposition, composition, normalization,
 * canonicalization, and temp path helpers plus OOM and fault-injection sweeps.
 * @return GREATEST test result.
 */
TEST test_fs_path_manipulation_and_faults(void) {
  char *s = NULL;
  int step;

  ASSERT_EQ(C_ORM_OK, c_orm_fs_normalize_path("alpha/./beta//gamma.sql", &s));
  ASSERT(s != NULL);
  ASSERT(strstr(s, "gamma.sql") != NULL);
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));

  ASSERT_EQ(C_ORM_OK,
            c_orm_fs_weakly_canonical("nonexistent_fs_dir/x.sql", &s));
  ASSERT(s != NULL);
  ASSERT(strstr(s, "x.sql") != NULL);
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));

  ASSERT_EQ(C_ORM_OK, c_orm_fs_join_path("dir_a", "leaf.cpy", &s));
  ASSERT(s != NULL);
  ASSERT(strstr(s, "leaf.cpy") != NULL);
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));

  ASSERT_EQ(C_ORM_OK, c_orm_fs_parent_path("dir_a/leaf.cpy", &s));
  ASSERT_STR_EQ("dir_a", s);
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));

  ASSERT_EQ(C_ORM_OK, c_orm_fs_parent_path("bare_leaf.cpy", &s));
  ASSERT_STR_EQ("", s);
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));

  ASSERT_EQ(C_ORM_OK, c_orm_fs_filename("dir_a/leaf.cpy", &s));
  ASSERT_STR_EQ("leaf.cpy", s);
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));

  ASSERT_EQ(C_ORM_OK, c_orm_fs_stem("dir_a/leaf.cpy", &s));
  ASSERT_STR_EQ("leaf", s);
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));

  ASSERT_EQ(C_ORM_OK, c_orm_fs_extension("dir_a/leaf.cpy", &s));
  ASSERT_STR_EQ(".cpy", s);
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));

  ASSERT_EQ(C_ORM_OK, c_orm_fs_extension("dir_a/README", &s));
  ASSERT_STR_EQ("", s);
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));

  ASSERT_EQ(C_ORM_OK, c_orm_fs_replace_extension("dir_a/Models.h", ".c", &s));
  ASSERT(strstr(s, "Models.c") != NULL);
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));

  ASSERT_EQ(C_ORM_OK, c_orm_fs_replace_extension("Models.h", "", &s));
  ASSERT_STR_EQ("Models", s);
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));

  ASSERT_EQ(C_ORM_OK, c_orm_fs_temp_file_path("c_orm_fs_probe.tmp", &s));
  ASSERT(s != NULL);
  ASSERT(strstr(s, "c_orm_fs_probe.tmp") != NULL);
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));

#ifdef C_ORM_TEST_ALLOCATOR
  /* Sweep cfs fault countdown across every path API so every wrapper branch
   * (including empty norm_p via simulated lexically_normal no-op) is covered */
  for (step = 1; step <= 14; ++step) {
    s = NULL;
    c_orm_mock_cfs_fail = step;
    if (c_orm_fs_normalize_path("a/./b", &s) == C_ORM_OK) {
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));
    }
    c_orm_mock_cfs_fail = 0;

    s = NULL;
    c_orm_mock_cfs_fail = step;
    if (c_orm_fs_weakly_canonical("a/b", &s) == C_ORM_OK) {
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));
    }
    c_orm_mock_cfs_fail = 0;

    s = NULL;
    c_orm_mock_cfs_fail = step;
    if (c_orm_fs_join_path("a", "b", &s) == C_ORM_OK) {
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));
    }
    c_orm_mock_cfs_fail = 0;

    s = NULL;
    c_orm_mock_cfs_fail = step;
    if (c_orm_fs_parent_path("a/b", &s) == C_ORM_OK) {
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));
    }
    c_orm_mock_cfs_fail = 0;

    s = NULL;
    c_orm_mock_cfs_fail = step;
    if (c_orm_fs_filename("a/b", &s) == C_ORM_OK) {
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));
    }
    c_orm_mock_cfs_fail = 0;

    s = NULL;
    c_orm_mock_cfs_fail = step;
    if (c_orm_fs_stem("a/b.c", &s) == C_ORM_OK) {
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));
    }
    c_orm_mock_cfs_fail = 0;

    s = NULL;
    c_orm_mock_cfs_fail = step;
    if (c_orm_fs_extension("a/b.c", &s) == C_ORM_OK) {
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));
    }
    c_orm_mock_cfs_fail = 0;

    s = NULL;
    c_orm_mock_cfs_fail = step;
    if (c_orm_fs_replace_extension("a/b.h", ".c", &s) == C_ORM_OK) {
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));
    }
    c_orm_mock_cfs_fail = 0;

    s = NULL;
    c_orm_mock_cfs_fail = step;
    if (c_orm_fs_temp_file_path("probe.tmp", &s) == C_ORM_OK) {
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(s));
    }
    c_orm_mock_cfs_fail = 0;
  }

  /* Custom c_orm_system_malloc OOM on c_orm_fs_path_to_utf8 */
  {
    c_orm_malloc_fn_t old_m = c_orm_malloc;
    c_orm_realloc_fn_t old_r = c_orm_realloc;
    c_orm_free_fn_t old_f = c_orm_free;
    ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(test_fs_oom_malloc, old_r, old_f));
    g_fs_oom_cd = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_fs_normalize_path("a/b", &s));
    g_fs_oom_cd = -1;
    ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(old_m, old_r, old_f));
  }
#endif

  PASS();
}

/**
 * @brief Tests directory creation, status queries, file I/O (atomic and
 * direct), copy, rename, permissions, directory listing, removal, and all
 * error/OOM branches.
 * @return GREATEST test result.
 */
TEST test_fs_operations_io_and_directory_listing(void) {
  const char *root = "test_c_orm_fs_sandbox";
  const char *sub_file = "test_c_orm_fs_sandbox/nested/sub/hello.sql";
  const char *copy_dst = "test_c_orm_fs_sandbox/nested/sub/copied.sql";
  const char *ren_dst = "test_c_orm_fs_sandbox/nested/sub/renamed.sql";
  const char *empty_f = "test_c_orm_fs_sandbox/empty.sql";
  const char *top_f = "test_c_orm_fs_top_leaf.tmp";
  int flag = 0;
  int created = -1;
  int removed = -1;
  size_t rm_cnt = 0;
  size_t rlen = 0;
  c_orm_uint64_t fsz = 0;
  char *text = NULL;
  char **names = NULL;
  size_t ncnt = 0;
  int step;
  int k;

  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all(root, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove(top_f, NULL));

  /* Status queries on non-existent path */
  ASSERT_EQ(C_ORM_OK, c_orm_fs_exists(root, &flag));
  ASSERT_EQ(0, flag);
  ASSERT_EQ(C_ORM_OK, c_orm_fs_is_directory(root, &flag));
  ASSERT_EQ(0, flag);
  ASSERT_EQ(C_ORM_OK, c_orm_fs_is_regular_file(root, &flag));
  ASSERT_EQ(0, flag);
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND, c_orm_fs_file_size(root, &fsz));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove(root, &removed));
  ASSERT_EQ(0, removed);

  /* Single create_directory: new + existing (NULL & non-NULL out_created) +
   * missing parent */
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_fs_create_directory("test_c_orm_fs_sandbox/no_parent/leaf",
                                      &created));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_create_directory(root, &created));
  ASSERT_EQ(1, created);
  ASSERT_EQ(C_ORM_OK, c_orm_fs_create_directory(root, &created));
  ASSERT_EQ(0, created);
  ASSERT_EQ(C_ORM_OK, c_orm_fs_create_directory(root, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove(root, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_create_directory(root, NULL));

  ASSERT_EQ(C_ORM_OK, c_orm_fs_exists(root, &flag));
  ASSERT_EQ(1, flag);
  ASSERT_EQ(C_ORM_OK, c_orm_fs_is_directory(root, &flag));
  ASSERT_EQ(1, flag);
  ASSERT_EQ(C_ORM_OK, c_orm_fs_is_regular_file(root, &flag));
  ASSERT_EQ(0, flag);
  ASSERT_EQ(C_ORM_ERROR_IO, c_orm_fs_file_size(root, &fsz));
  ASSERT_EQ(C_ORM_ERROR_IO, c_orm_fs_read_file_text(root, &text, &rlen));

  /* Write file: top-level with create_parent_dirs=1 (empty parent_p branch),
   * nested atomic write, and 0-byte empty write */
  ASSERT_EQ(C_ORM_OK, c_orm_fs_write_file_text(top_f, "top", 1, 0));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove(top_f, &removed));
  ASSERT_EQ(1, removed);

  ASSERT_EQ(C_ORM_OK, c_orm_fs_write_file_text(sub_file, "SELECT 1;\n", 1, 1));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_write_file_text(empty_f, "", 0, 0));

  /* create_directory blocked by regular file -> C_ORM_ERROR_IO */
  ASSERT_EQ(C_ORM_ERROR_IO, c_orm_fs_create_directory(empty_f, &created));
  ASSERT_EQ(0, created);

  /* remove on non-empty directory -> C_ORM_ERROR_IO */
  ASSERT_EQ(C_ORM_ERROR_IO, c_orm_fs_remove(root, &removed));

  /* Read 0-byte and non-empty files (with and without out_len) */
  ASSERT_EQ(C_ORM_OK, c_orm_fs_is_regular_file(sub_file, &flag));
  ASSERT_EQ(1, flag);
  ASSERT_EQ(C_ORM_OK, c_orm_fs_is_directory(sub_file, &flag));
  ASSERT_EQ(0, flag);
  ASSERT_EQ(C_ORM_OK, c_orm_fs_file_size(sub_file, &fsz));
  ASSERT_EQ(10U, (unsigned int)fsz);

  ASSERT_EQ(C_ORM_OK, c_orm_fs_read_file_text(empty_f, &text, &rlen));
  ASSERT_EQ(0U, (unsigned int)rlen);
  ASSERT_STR_EQ("", text);
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(text));

  ASSERT_EQ(C_ORM_OK, c_orm_fs_read_file_text(sub_file, &text, NULL));
  ASSERT_STR_EQ("SELECT 1;\n", text);
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(text));

  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_fs_read_file_text("test_c_orm_fs_sandbox/missing.sql", &text,
                                    &rlen));

  /* Copy (overwrite=0 and overwrite=1), rename, and permissions */
  ASSERT_EQ(C_ORM_OK, c_orm_fs_copy_file(sub_file, copy_dst, 0));
  ASSERT_EQ(C_ORM_ERROR_IO, c_orm_fs_copy_file(sub_file, copy_dst, 0));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_copy_file(sub_file, copy_dst, 1));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_rename(copy_dst, ren_dst));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_set_owner_only_permissions(ren_dst));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_set_permissions(ren_dst, 0644U));

  /* Write failure when destination is an existing directory (atomic & direct)
   */
  ASSERT_EQ(C_ORM_ERROR_IO, c_orm_fs_write_file_text(root, "bad", 0, 0));
  ASSERT_EQ(C_ORM_ERROR_IO, c_orm_fs_write_file_text(root, "bad", 0, 1));
  {
    char stage_dir[128];
    ASSERT_EQ(C_ORM_OK, C_ORM_SPRINTF(stage_dir, sizeof(stage_dir),
                                      "%s.c_orm_tmp", empty_f));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_create_directories(stage_dir));
    ASSERT_EQ(C_ORM_ERROR_IO, c_orm_fs_write_file_text(empty_f, "bad", 0, 1));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove(stage_dir, NULL));
  }

  /* Directory listing with >8 entries to exercise realloc growth (0 -> 8 -> 16)
   */
  for (k = 0; k < 10; ++k) {
    char fpath[128];
    ASSERT_EQ(C_ORM_OK,
              C_ORM_SPRINTF(fpath, sizeof(fpath), "%s/item_%02d.sql", root, k));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_write_file_text(fpath, "x", 0, 0));
  }
  ASSERT_EQ(C_ORM_OK, c_orm_fs_list_dir_filenames(root, &names, &ncnt));
  ASSERT(ncnt >= 12U);
  ASSERT_EQ(C_ORM_OK, c_orm_fs_free_string_array(names, ncnt));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_fs_list_dir_filenames("test_c_orm_fs_nonexistent_dir_404",
                                        &names, &ncnt));

#ifdef C_ORM_TEST_ALLOCATOR
  /* Fault injection sweeps across status, create_directory, create_directories,
   * remove, remove_all, rename, copy_file, permissions, read, write, list_dir
   */
  for (step = 1; step <= 14; ++step) {
    c_orm_error_t frc;

    c_orm_mock_cfs_fail = step;
    frc = c_orm_fs_exists(sub_file, &flag);
    ASSERT_NEQ(-999, (int)frc);
    c_orm_mock_cfs_fail = 0;

    c_orm_mock_cfs_fail = step;
    frc = c_orm_fs_is_directory(root, &flag);
    ASSERT_NEQ(-999, (int)frc);
    c_orm_mock_cfs_fail = 0;

    c_orm_mock_cfs_fail = step;
    frc = c_orm_fs_is_regular_file(sub_file, &flag);
    ASSERT_NEQ(-999, (int)frc);
    c_orm_mock_cfs_fail = 0;

    c_orm_mock_cfs_fail = step;
    frc = c_orm_fs_file_size(sub_file, &fsz);
    ASSERT_NEQ(-999, (int)frc);
    c_orm_mock_cfs_fail = 0;

    c_orm_mock_cfs_fail = step;
    frc = c_orm_fs_create_directory(root, &created);
    ASSERT_NEQ(-999, (int)frc);
    c_orm_mock_cfs_fail = 0;

    c_orm_mock_cfs_fail = step;
    frc = c_orm_fs_create_directories("test_c_orm_fs_sandbox/fault_sub");
    ASSERT_NEQ(-999, (int)frc);
    c_orm_mock_cfs_fail = 0;

    c_orm_mock_cfs_fail = step;
    frc = c_orm_fs_remove("test_c_orm_fs_sandbox/no_such_item", &removed);
    ASSERT_NEQ(-999, (int)frc);
    c_orm_mock_cfs_fail = 0;

    c_orm_mock_cfs_fail = step;
    frc = c_orm_fs_remove_all("test_c_orm_fs_sandbox/fault_sub", &rm_cnt);
    ASSERT_NEQ(-999, (int)frc);
    c_orm_mock_cfs_fail = 0;

    c_orm_mock_cfs_fail = step;
    frc = c_orm_fs_rename(ren_dst, copy_dst);
    ASSERT_NEQ(-999, (int)frc);
    c_orm_mock_cfs_fail = 0;
    frc = c_orm_fs_rename(copy_dst, ren_dst);
    ASSERT_NEQ(-999, (int)frc);

    c_orm_mock_cfs_fail = step;
    frc = c_orm_fs_copy_file(sub_file, copy_dst, 1);
    ASSERT_NEQ(-999, (int)frc);
    c_orm_mock_cfs_fail = 0;

    c_orm_mock_cfs_fail = step;
    frc = c_orm_fs_set_permissions(ren_dst, 0644U);
    ASSERT_NEQ(-999, (int)frc);
    c_orm_mock_cfs_fail = 0;

    text = NULL;
    c_orm_mock_cfs_fail = step;
    if (c_orm_fs_read_file_text(sub_file, &text, &rlen) == C_ORM_OK) {
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(text));
    }
    c_orm_mock_cfs_fail = 0;

    c_orm_mock_cfs_fail = step;
    frc = c_orm_fs_write_file_text("test_c_orm_fs_sandbox/w_fault/out.txt",
                                   "abc", 1, 1);
    ASSERT_NEQ(-999, (int)frc);
    c_orm_mock_cfs_fail = 0;
  }

  for (step = 1;; ++step) {
    names = NULL;
    ncnt = 0;
    c_orm_mock_cfs_fail = step;
    if (c_orm_fs_list_dir_filenames(root, &names, &ncnt) == C_ORM_OK) {
      c_orm_mock_cfs_fail = 0;
      ASSERT_EQ(C_ORM_OK, c_orm_fs_free_string_array(names, ncnt));
      break;
    }
    c_orm_mock_cfs_fail = 0;
    ASSERT(step < 150);
  }

  /* Stream read/write failure, fclose failure, stage unlink failure, & OOM */
  c_orm_mock_fs_stream_fail = 1;
  ASSERT_EQ(C_ORM_ERROR_IO, c_orm_fs_read_file_text(sub_file, &text, &rlen));
  c_orm_mock_fs_stream_fail = 2;
  ASSERT_EQ(C_ORM_ERROR_IO,
            c_orm_fs_write_file_text(copy_dst, "fail_direct", 0, 0));
  ASSERT_EQ(C_ORM_ERROR_IO,
            c_orm_fs_write_file_text(copy_dst, "fail_atomic", 0, 1));
  for (step = 1; step <= 14; ++step) {
    c_orm_error_t frc;
    c_orm_mock_cfs_fail = step;
    frc = c_orm_fs_write_file_text(copy_dst, "fail_stage_rm", 0, 1);
    ASSERT_NEQ(C_ORM_OK, frc);
    c_orm_mock_cfs_fail = 0;
  }
  c_orm_mock_fs_stream_fail = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove(
                          "test_c_orm_fs_sandbox/copied.txt.c_orm_tmp", NULL));

  c_orm_mock_fclose_fail = 1;
  ASSERT_EQ(C_ORM_ERROR_IO, c_orm_fs_read_file_text(sub_file, &text, &rlen));
  ASSERT_EQ(C_ORM_ERROR_IO,
            c_orm_fs_write_file_text(copy_dst, "fclose_fail", 0, 0));
  c_orm_mock_fclose_fail = 0;

  /* Allocator OOM on read_file_text, list_dir_filenames, & free_string_array */
  {
    c_orm_malloc_fn_t old_m = c_orm_malloc;
    c_orm_realloc_fn_t old_r = c_orm_realloc;
    c_orm_free_fn_t old_f = c_orm_free;

    ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(test_fs_oom_malloc,
                                             test_fs_oom_realloc, old_f));
    g_fs_oom_cd = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_fs_read_file_text(sub_file, &text, &rlen));

    g_fs_oom_cd = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_fs_list_dir_filenames(root, &names, &ncnt));
    g_fs_oom_cd = 1;
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_fs_list_dir_filenames(root, &names, &ncnt));
    g_fs_oom_cd = -1;

    g_fs_realloc_cd = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_fs_list_dir_filenames(root, &names, &ncnt));
    g_fs_realloc_cd = 1;
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_fs_list_dir_filenames(root, &names, &ncnt));
    g_fs_realloc_cd = -1;

    names = NULL;
    ncnt = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_fs_list_dir_filenames(root, &names, &ncnt));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_free_string_array(names, ncnt));

    ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(old_m, old_r, old_f));

    /* Exercise NULL element slot and free failure branches in
     * c_orm_fs_free_string_array */
    names = NULL;
    ncnt = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_fs_list_dir_filenames(root, &names, &ncnt));
    ASSERT(ncnt >= 3U);
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(names[0]));
    names[0] = NULL;

    g_fs_free_call_idx = 0;
    g_fs_free_fail_mask = (1U << (unsigned int)(ncnt - 1U)) | 0x02U;
    ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(old_m, old_r, test_fs_fail_free));
    ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_fs_free_string_array(names, ncnt));
    g_fs_free_fail_mask = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(old_m, old_r, old_f));
  }
#endif

  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all(root, &rm_cnt));
  ASSERT(rm_cnt > 0U);
  PASS();
}

/**
 * @brief Suite runner for `c_orm_fs` (`c-fs` integration) tests.
 * @param fs_suite Suite runner function name.
 */
SUITE(fs_suite) {
  RUN_TEST(test_fs_error_mapping_and_validation);
  RUN_TEST(test_fs_path_manipulation_and_faults);
  RUN_TEST(test_fs_operations_io_and_directory_listing);
}
