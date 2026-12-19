/**
 * @file test_oom_bridge.h
 * @defgroup test_oom_bridge Greatest OOM Allocator Bridge
 * @brief Bridges c-orm dynamic memory hooks and error enums onto greatest.h OOM
 * fault-injection, leak/double-free tracking, LIFO DEFER cleanup, and enum
 * formatters.
 */

#ifndef C_ORM_TEST_OOM_BRIDGE_H
#define C_ORM_TEST_OOM_BRIDGE_H

/* clang-format off */
#include <stddef.h>
#include "greatest.h"
#include "c_orm_meta.h"
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @brief Tracked malloc callback bridging `c_orm_malloc_fn_t` to `TRACK_ALLOC`.
 * @param size Number of bytes requested.
 * @param out_ptr Output pointer receiving allocated block or NULL on OOM.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on injected/system OOM.
 */
NO_DISCARD c_orm_error_t c_orm_greatest_oom_malloc(size_t size, void **out_ptr);

/**
 * @brief Tracked realloc callback bridging `c_orm_realloc_fn_t` to
 * `TRACK_REALLOC`.
 * @param ptr Existing tracked pointer (or NULL).
 * @param size Requested resized byte count.
 * @param out_ptr Output pointer receiving resized block or NULL on OOM.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM/invalid pointer.
 */
NO_DISCARD c_orm_error_t c_orm_greatest_oom_realloc(void *ptr, size_t size,
                                                    void **out_ptr);

/**
 * @brief Tracked free callback bridging `c_orm_free_fn_t` to `TRACK_FREE`.
 *
 * Invalid or duplicate deallocations automatically increment
 * `greatest_info.oom.invalid_frees` and fail `ASSERT_NO_LEAKS()` and
 * `ASSERT_OOM_SWEEP()`.
 *
 * @param ptr Tracked pointer to release (NULL is a safe no-op).
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on untracked/double free.
 */
NO_DISCARD c_orm_error_t c_orm_greatest_oom_free(void *ptr);

/**
 * @brief Resets `greatest` OOM state and binds `c-orm` allocators to the
 * tracked `greatest` OOM bridge.
 * @return GREATEST_ERR_SUCCESS on success, or GREATEST_ERR_FAILURE if allocator
 * hooks are disabled.
 */
NO_DISCARD greatest_err_t c_orm_greatest_oom_install(void);

/**
 * @brief LIFO `DEFER`-compatible callback restoring default `c-orm` system
 * allocators and resetting `greatest` OOM rules.
 * @param udata Unused user closure pointer (may be NULL).
 * @return GREATEST_ERR_SUCCESS on success, or GREATEST_ERR_FAILURE on error.
 */
NO_DISCARD greatest_err_t c_orm_greatest_oom_restore_cb(void *udata);

/**
 * @brief Translates a `c_orm_error_t` status from an OOM sweep target into
 * `greatest_err_t` for `ASSERT_OOM_SWEEP` and `RUN_OOM_TEST`.
 * @param err Result code returned by the `c-orm` operation under test.
 * @return GREATEST_ERR_SUCCESS for C_ORM_OK, GREATEST_ERR_OUT_OF_MEMORY for
 * C_ORM_ERROR_MEMORY, or GREATEST_ERR_FAILURE otherwise.
 */
NO_DISCARD greatest_err_t c_orm_to_greatest_oom_err(c_orm_error_t err);

/**
 * @brief `greatest_enum_str_fun`-compatible formatter resolving `c_orm_error_t`
 * constants to human-readable enum names in `ASSERT_ENUM_EQ` /
 * `EXPECT_ENUM_EQ`.
 * @param value Integer representation of `c_orm_error_t`.
 * @param out_str Output pointer receiving static null-terminated enum string.
 * @return GREATEST_ERR_SUCCESS on success, or GREATEST_ERR_NULL_ARG if
 * `out_str` is NULL.
 */
NO_DISCARD greatest_err_t c_orm_err_enum_str(int value, const char **out_str);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_TEST_OOM_BRIDGE_H */
