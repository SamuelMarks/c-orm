/**
 * @file test_api_suites.h
 * @brief Prototypes for modular c_orm_api unit and OOM sweep test cases.
 */

#ifndef C_ORM_TEST_API_SUITES_H
#define C_ORM_TEST_API_SUITES_H

/* clang-format off */
#include <greatest.h>
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @brief Tests find_all_generic array capacity expansion and reallocation.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_find_all_generic_realloc(void);

/**
 * @brief Tests scatter_gather_generic reallocation across shards and shard
 * error handling.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_scatter_gather_realloc_and_err(void);

/**
 * @brief Tests identity map lookups, OOM error paths, and step/bind query
 * failures.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_identity_map_and_generic_deep(void);

/**
 * @brief Tests deep find_all_generic OOM and scatter-gather error paths.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_generic_and_scatter_gather_deep(void);

/**
 * @brief Tests CRUD operations with string and int64 primary keys and cascades.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_crud_string_and_int64_pks(void);

/**
 * @brief Tests batch find operations and query iterator lifecycle.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_batch_and_iterator_branches(void);

/**
 * @brief Tests deep error branches for batch insert, update, delete, and
 * iteration.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_batch_crud_deep_errors(void);

/**
 * @brief Tests missing error branches for hooks, bindings, and multi-stage
 * operations.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_crud_missing_error_branches(void);

/**
 * @brief Test error paths when c_orm_finalize_cached returns failure.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_finalize_cached_errors(void);

/**
 * @brief Test string builder append and get error branches in API functions.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_string_builder_error_branches(void);

/**
 * @brief Test direct finalize failures in batch operations and generic
 * functions.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_batch_finalize_error_branches(void);

/**
 * @brief Test deep nested relation dot path error branches.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_relation_dot_missing_branches(void);

/**
 * @brief Exhaustive coverage test for extended types, prefix DECIMAL hydration,
 * MySQL/SQLite/Postgres batch conflict SB countdowns, abstract query APIs,
 * Safe CRT countdowns, and `c_orm_load_relation_ext` OOM sweeps.
 * @return GREATEST test result.
 */
enum greatest_test_res
test_api_db2_decimal_safe_crt_and_abstract_exhaustive(void);

/**
 * @brief Closes the final remaining line and branch gaps in `src/c_orm_api.c`.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_final_zero_gaps(void);

/**
 * @brief Tests field introspection helper utilities and miscellaneous API
 * functions.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_field_helpers_and_misc(void);

/**
 * @brief Tests comprehensive deep hydration and binding across complex nested
 * entities.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_hydrate_and_bind_deep(void);

/**
 * @brief Tests model field getter, setter, and introspection helpers.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_field_helpers_and_introspection(void);

/**
 * @brief Tests hydration boundary conditions across all supported column and
 * relationship types.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_hydration_types_and_boundaries(void);

/**
 * @brief Tests API relation operation: find all and find with relations deep.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_find_all_and_find_with_relations_deep(void);

/**
 * @brief Tests API relation operation: load relation branches.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_load_relation_branches(void);

/**
 * @brief Tests API relation operation: attach detach sync error branches.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_attach_detach_sync_error_branches(void);

/**
 * @brief Shared helper `test_api_crud_relations_deep_errors`.
 */
enum greatest_test_res test_api_crud_relations_deep_errors(void);

/**
 * @brief Shared helper `test_api_relation_loading_and_sync_deep`.
 */
enum greatest_test_res test_api_relation_loading_and_sync_deep(void);

/**
 * @brief Tests API relation operation: find with relation int32 deep.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_find_with_relation_int32_deep(void);

/**
 * @brief Tests API relation operation: load relation deep errors.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_load_relation_deep_errors(void);

/**
 * @brief Tests API relation operation: find all with relation eager errors.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_find_all_with_relation_eager_errors(void);

/**
 * @brief Tests API relation operation: sync and attach detach errors.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_sync_and_attach_detach_errors(void);

/**
 * @brief Tests API relation operation: find and eager missing branches.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_find_and_eager_missing_branches(void);

/**
 * @brief Tests API relation operation: sync attach detach all errors.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_sync_attach_detach_all_errors(void);

/**
 * @brief Tests miscellaneous relation validation and schema inspection edge
 * cases.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_validation_and_relations_misc(void);

/**
 * @brief Tests validation branches for BelongsTo relationships and foreign key
 * integrity.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_belongs_to_validation_branches(void);

/**
 * @brief Tests nested transactions, savepoints, rollback, and soft delete
 * mechanisms.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_transactions_savepoints_and_softdelete(void);

/**
 * @brief Tests database driver edge cases and custom driver callback hooks.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_driver_edge_cases(void);

/**
 * @brief Tests transactions, rollback behavior, and simulated error injections.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_transactions_and_error_injection(void);

/**
 * @brief Unit test for test_c_orm_validate.
 * @return GREATEST test result.
 */
void test_c_orm_validate(void);

/**
 * @brief Unit test for test_c_orm_find_by_id_int32.
 * @return GREATEST test result.
 */
void test_c_orm_find_by_id_int32(void);

/**
 * @brief Unit test for test_c_orm_find_by_composite_key.
 * @return GREATEST test result.
 */
void test_c_orm_find_by_composite_key(void);

/**
 * @brief Unit test for test_c_orm_update_by_composite_key.
 * @return GREATEST test result.
 */
void test_c_orm_update_by_composite_key(void);

/**
 * @brief Unit test for test_c_orm_delete_by_composite_key.
 * @return GREATEST test result.
 */
void test_c_orm_delete_by_composite_key(void);

/**
 * @brief Unit test for test_c_orm_find_all.
 * @return GREATEST test result.
 */
void test_c_orm_find_all(void);

/**
 * @brief Unit test for test_c_orm_insert.
 * @return GREATEST test result.
 */
void test_c_orm_insert(void);

/**
 * @brief Unit test for test_c_orm_save.
 * @return GREATEST test result.
 */
void test_c_orm_save(void);

/**
 * @brief Unit test for test_c_orm_update.
 * @return GREATEST test result.
 */
void test_c_orm_update(void);

/**
 * @brief Unit test for test_c_orm_delete.
 * @return GREATEST test result.
 */
void test_c_orm_delete(void);

/**
 * @brief Unit test for test_c_orm_delete_by_id_int32.
 * @return GREATEST test result.
 */
void test_c_orm_delete_by_id_int32(void);

/**
 * @brief Unit test for test_c_orm_delete_by_id_string.
 * @return GREATEST test result.
 */
void test_c_orm_delete_by_id_string(void);

/**
 * @brief Unit test for test_c_orm_update_partial.
 * @return GREATEST test result.
 */
void test_c_orm_update_partial(void);

/**
 * @brief Unit test for test_c_orm_exists_int32.
 * @return GREATEST test result.
 */
void test_c_orm_exists_int32(void);

/**
 * @brief Unit test for test_c_orm_exists_string.
 * @return GREATEST test result.
 */
void test_c_orm_exists_string(void);

/**
 * @brief Unit test for test_c_orm_find_all_paginated.
 * @return GREATEST test result.
 */
void test_c_orm_find_all_paginated(void);

/**
 * @brief Unit test for test_c_orm_delete_all.
 * @return GREATEST test result.
 */
void test_c_orm_delete_all(void);

/**
 * @brief Unit test for test_c_orm_find_by_id_string.
 * @return GREATEST test result.
 */
void test_c_orm_find_by_id_string(void);

/**
 * @brief Unit test for test_c_orm_find_for_update_by_id_string.
 * @return GREATEST test result.
 */
void test_c_orm_find_for_update_by_id_string(void);

/**
 * @brief Unit test for test_c_orm_find_for_update_by_id_int32.
 * @return GREATEST test result.
 */
void test_c_orm_find_for_update_by_id_int32(void);

/**
 * @brief Unit test for test_c_orm_find_one_by_string.
 * @return GREATEST test result.
 */
void test_c_orm_find_one_by_string(void);

/**
 * @brief Unit test for test_c_orm_hydrate_all.
 * @return GREATEST test result.
 */
void test_c_orm_hydrate_all(void);

/**
 * @brief Unit test for test_c_orm_hydrate_row_from.
 * @return GREATEST test result.
 */
void test_c_orm_hydrate_row_from(void);

/**
 * @brief Unit test for test_c_orm_hydrate_row.
 * @return GREATEST test result.
 */
void test_c_orm_hydrate_row(void);

/**
 * @brief Unit test for test_c_orm_hydrate_cache_row.
 * @return GREATEST test result.
 */
void test_c_orm_hydrate_cache_row(void);

/**
 * @brief Unit test for test_c_orm_execute_raw.
 * @return GREATEST test result.
 */
void test_c_orm_execute_raw(void);

/**
 * @brief Unit test for test_c_orm_transaction_begin.
 * @return GREATEST test result.
 */
void test_c_orm_transaction_begin(void);

/**
 * @brief Unit test for test_c_orm_transaction_commit.
 * @return GREATEST test result.
 */
void test_c_orm_transaction_commit(void);

/**
 * @brief Unit test for test_c_orm_transaction_rollback.
 * @return GREATEST test result.
 */
void test_c_orm_transaction_rollback(void);

/**
 * @brief Unit test for test_c_orm_savepoint_create.
 * @return GREATEST test result.
 */
void test_c_orm_savepoint_create(void);

/**
 * @brief Unit test for test_c_orm_savepoint_rollback.
 * @return GREATEST test result.
 */
void test_c_orm_savepoint_rollback(void);

/**
 * @brief Unit test for test_c_orm_savepoint_release.
 * @return GREATEST test result.
 */
void test_c_orm_savepoint_release(void);

/**
 * @brief Unit test for test_c_orm_get_field_value.
 * @return GREATEST test result.
 */
void test_c_orm_get_field_value(void);

/**
 * @brief Unit test for test_c_orm_set_field_value.
 * @return GREATEST test result.
 */
void test_c_orm_set_field_value(void);

/**
 * @brief Unit test for test_c_orm_hydrate_abstract_all.
 * @return GREATEST test result.
 */
void test_c_orm_hydrate_abstract_all(void);

/**
 * @brief Unit test for test_c_orm_find_all_abstract.
 * @return GREATEST test result.
 */
void test_c_orm_find_all_abstract(void);

/**
 * @brief Unit test for test_c_orm_abstract_free.
 * @return GREATEST test result.
 */
void test_c_orm_abstract_free(void);

/**
 * @brief Unit test for test_c_orm_to_json.
 * @return GREATEST test result.
 */
void test_c_orm_to_json(void);

/**
 * @brief Unit test for test_c_orm_from_json.
 * @return GREATEST test result.
 */
void test_c_orm_from_json(void);

/**
 * @brief Unit test for test_c_orm_to_dict.
 * @return GREATEST test result.
 */
void test_c_orm_to_dict(void);

/**
 * @brief Unit test for test_c_orm_from_dict.
 * @return GREATEST test result.
 */
void test_c_orm_from_dict(void);

/**
 * @brief Unit test for test_c_orm_abstract_to_json.
 * @return GREATEST test result.
 */
void test_c_orm_abstract_to_json(void);

/**
 * @brief Unit test for test_c_orm_abstract_from_json.
 * @return GREATEST test result.
 */
void test_c_orm_abstract_from_json(void);

/**
 * @brief Unit test for test_c_orm_deep_free.
 * @return GREATEST test result.
 */
void test_c_orm_deep_free(void);

/**
 * @brief Helper to execute full API test suite across mock runner cycles.
 */
enum greatest_test_res run_all_api(void);

/**
 * @brief Unit test for test_hydrate_set_null_field.
 * @return GREATEST test result.
 */
enum greatest_test_res test_hydrate_set_null_field(void);

/**
 * @brief Unit test for test_identity_map_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_identity_map_coverage(void);

/**
 * @brief Unit test for test_meta_free_helper.
 * @return GREATEST test result.
 */
enum greatest_test_res test_meta_free_helper(void);

/**
 * @brief Unit test for test_batch_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_batch_coverage(void);

/**
 * @brief Unit test for test_shard_and_misc_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_shard_and_misc_coverage(void);

/**
 * @brief Unit test for test_relations_extended_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_relations_extended_coverage(void);

/**
 * @brief Unit test for test_escape_string_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_escape_string_coverage(void);

/**
 * @brief Unit test for test_validation_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_validation_coverage(void);

/**
 * @brief Unit test for test_find_for_update_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_find_for_update_coverage(void);

/**
 * @brief Unit test for test_free_relations_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_free_relations_coverage(void);

/**
 * @brief Unit test for test_relation_meta_builder_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_relation_meta_builder_coverage(void);

/**
 * @brief Unit test for test_prefix_column_hydration_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_prefix_column_hydration_coverage(void);

/**
 * @brief Unit test for test_point_polygon_secure_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_point_polygon_secure_coverage(void);

/**
 * @brief Unit test for test_hydrate_and_free_columns_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_hydrate_and_free_columns_coverage(void);

/**
 * @brief Unit test for test_api_null_and_error_params.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_null_and_error_params(void);

/**
 * @brief Unit test for test_api_deep_branches.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_deep_branches(void);

/**
 * @brief Unit test for test_attach_detach_sync_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_attach_detach_sync_coverage(void);

/**
 * @brief Unit test for test_bind_row_extended_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_bind_row_extended_coverage(void);

/**
 * @brief Unit test for test_crud_relations_and_hooks_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_crud_relations_and_hooks_coverage(void);

/**
 * @brief Unit test for test_api_helpers_full_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_helpers_full_coverage(void);

/**
 * @brief Comprehensive branch and OOM test suite for reflection, JSON/dict
 * serialization, routed hydration, N+1 batch resolution, timestamp &
 * soft-delete hooks, and MySQL string escaping.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_reflection_hooks_and_n_plus_one(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_TEST_API_SUITES_H */
