if(_C_ORM_IS_DOS
   OR NOT TARGET c-orm-cli
   OR (WIN32 AND BUILD_SHARED_LIBS)
   OR CMAKE_CROSSCOMPILING_EMULATOR MATCHES "wine"
   OR (CMAKE_CROSSCOMPILING AND NOT CMAKE_CROSSCOMPILING_EMULATOR))
    add_custom_command(
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/Models.h" "${CMAKE_CURRENT_BINARY_DIR}/Models.c"
        COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/pregen/Models.c" "${CMAKE_CURRENT_BINARY_DIR}/Models.c"
        COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/pregen/Models.h" "${CMAKE_CURRENT_BINARY_DIR}/Models.h"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/pregen/Models.c" "${CMAKE_CURRENT_SOURCE_DIR}/pregen/Models.h"
        COMMENT "Using pre-generated C Models..."
    )
else()
    if(CMAKE_CROSSCOMPILING AND CMAKE_CROSSCOMPILING_EMULATOR)
        set(_c_orm_cli_cmd ${CMAKE_CROSSCOMPILING_EMULATOR} "$<TARGET_FILE:c-orm-cli>")
    else()
        set(_c_orm_cli_cmd "$<TARGET_FILE:c-orm-cli>")
    endif()

    add_custom_command(
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/Models.h" "${CMAKE_CURRENT_BINARY_DIR}/Models.c"
        COMMAND ${_c_orm_cli_cmd} sql2c "${CMAKE_CURRENT_SOURCE_DIR}/schema.sql" "${CMAKE_CURRENT_BINARY_DIR}"
        DEPENDS c-orm-cli "${CMAKE_CURRENT_SOURCE_DIR}/schema.sql"
        COMMENT "Generating C Models from schema.sql using c-orm-cli..."
    )
endif()

add_custom_target(generate_e2e_models
    DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/Models.h" "${CMAKE_CURRENT_BINARY_DIR}/Models.c"
)

add_library(e2e_models STATIC "${CMAKE_CURRENT_SOURCE_DIR}/pregen/Models.c")
c_orm_configure_target(e2e_models)
add_dependencies(e2e_models generate_e2e_models)
target_include_directories(e2e_models PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/pregen"
    "${CMAKE_CURRENT_BINARY_DIR}"
)
target_link_libraries(e2e_models PRIVATE c-orm)

if(C_ORM_BUILD_TESTS)
    set(_e2e_defines "")
    if(TARGET c-orm-cli)
        list(APPEND _e2e_defines C_ORM_CLI_EXECUTABLE="$<TARGET_FILE:c-orm-cli>")
    endif()

    set(_e2e_link_opts "")
    if(EMSCRIPTEN)
        list(APPEND _e2e_link_opts
            -lidbfs.js
            "SHELL:-s NODERAWFS=0"
            "SHELL:-s EXIT_RUNTIME=1"
            "SHELL:-s STACK_SIZE=5MB"
            "SHELL:-s EMULATE_FUNCTION_POINTER_CASTS=1"
        )
    endif()

    c_orm_add_executable(c_orm_e2e_tests
        GREATEST
        SOURCES
            test_fs.c
            test_arena_uuid.c
            test_decimal_cobol.c
            test_ebcdic.c
            test_ast.c
            test_cache_coverage.c
            test_cli.c
            test_cli_exec.c
            test_db_stubs.c
            test_e2e.c
            test_api_helpers.c
            test_api_collections.c
            test_api_crud.c
            test_api_exhaust_sb.c
            test_api_exhaust_types.c
            test_api_exhaust_fuzz.c
            test_api_hydration.c
            test_api_hydration_types.c
            test_api_relations.c
            test_api_transactions.c
            test_api_driver_edges.c
            test_api_tx_faults.c
            test_api_oom_sweep.c
            test_api_oom_sweep_ext.c
            test_api_batch_shard.c
            test_api_null_deep.c
            test_api_reflection_n1.c
            test_api_coverage.c
            test_generic.c
            test_abstract_struct.c
            test_abstract_struct_drivers.c
            test_cdd_c_ir.c
            test_query_projection.c
            test_c_orm_sql.c
            test_c_orm_sql_extra.c
            test_hydrate_router.c
            test_migration.c
            test_c_orm_c_to_sql.c
            test_c_orm_sql_to_c.c
            test_inline_macros.c
            test_memory_driver.c
            test_migrations.c
            test_migrations_odbc_db2.c
            test_oom_coverage.c
            test_gcc_branch_coverage.c
            test_codegen_coverage.c
            test_query_builder_coverage.c
            test_orm_gen.c
            test_query_coverage.c
            test_query_fluent_branches.c
            test_query_dml_dialects.c
            test_relations.c
            test_sqlite_driver.c
            test_string_builder.c
            test_sql_parser.c
            test_oauth2.c
            test_models_coverage.c
            test_odbc_mock.c
            test_odbc_driver.c
            test_odbc_catalog_batch.c
            test_db2_driver.c
            test_db2_dialect.c
            test_copybook.c
            test_copybook_wire_exhaust.c
            test_copybook_codegen_exhaust.c
            test_pool_optimistic.c
        LIBS
            c-orm-async
            c_cdd
            cfs
            e2e_models
            ${_c_orm_sqlite_target}
        INCLUDES
            "${PROJECT_SOURCE_DIR}/src"
            "${PROJECT_SOURCE_DIR}/tests"
            "${CMAKE_CURRENT_SOURCE_DIR}"
            "${CMAKE_CURRENT_BINARY_DIR}"
        DEFINES
            ${_e2e_defines}
        LINK_OPTIONS
            ${_e2e_link_opts}
        TEST_NAME e2e_test
    )
endif()
