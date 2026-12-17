/**
 * @file test_copybook_codegen_exhaust.c
 * @brief Exhaustive COBOL Copybook forward/reverse codegen, DDL emission, and
 * CLI branch tests.
 */

/* clang-format off */
#include "test_copybook_common.h"
/* clang-format on */

/**
 * @brief Exhaustively exercises `c_orm_copybook_codegen.c` across C89 header/
 * source emission, all 5 SQL DDL dialects, `meta_to_copybook_emit` &
 * `sql_to_copybook_emit` (fixed/free, DCLGEN/plain), Safe CRT & OOM sweeps,
 * and subprocess `c-orm-cli` invocations.
 */
enum greatest_test_res test_copybook_codegen_and_cli_exhaustive(void) {
  static const char *const cg_lines[] = {
      "EXEC SQL DECLARE PROD.CG_TBL TABLE (\n",
      "  F_BIT CHAR(4) FOR BIT DATA,\n",
      "  F_PK2 INT NOT NULL PRIMARY KEY,\n",
      "  F_VC_NULL VARCHAR(300)\n",
      ") END-EXEC.\n",
      "01 CG-REC.\n",
      "   05 FILLER PIC X(2).\n",
      "      88 IGNORED-88 VALUE 'XX'.\n",
      "   05 F-I4 PIC S9(4) COMP.\n",
      "   05 F-PK2 PIC S9(9) COMP.\n",
      "   05 F-I18 PIC S9(18) COMP-5.\n",
      "   05 F-BIG20 PIC 9(20).\n",
      "   05 F-DEC PIC S9(5)V99 COMP-3.\n",
      "   05 F-F1 COMP-1.\n",
      "   05 F-F2 COMP-2.\n",
      "   05 F-BIT PIC X(4).\n",
      "   05 F-BIT-OCC PIC X(2) OCCURS 2 TIMES.\n",
      "   05 F-I-OCC PIC S9(4) COMP OCCURS 2 TIMES.\n",
      "   05 F-GRP-OCC OCCURS 2 TIMES.\n",
      "      10 F-GO1 PIC X(2).\n",
      "   05 F-G10 PIC G(10) USAGE DISPLAY-1.\n",
      "   05 F-G300 PIC G(300) USAGE DISPLAY-1.\n",
      "   05 F-X300 PIC X(300).\n",
      "   05 F-SLS PIC S9(3) SIGN LEADING SEPARATE.\n",
      "   05 F-STS PIC S9(3) SIGN TRAILING SEPARATE.\n",
      "   05 F-SLN PIC S9(3) SIGN LEADING.\n",
      "   05 F-VC-NULL.\n",
      "      49 F-VC-NULL-L PIC S9(4) COMP.\n",
      "      49 F-VC-NULL-T PIC X(300).\n",
      "   05 F-VC-SML.\n",
      "      49 F-VC-SML-L PIC S9(4) COMP.\n",
      "      49 F-VC-SML-T PIC X(20).\n",
      "   05 F-VG-BIG.\n",
      "      49 F-VG-BIG-L PIC S9(4) COMP.\n",
      "      49 F-VG-BIG-T PIC G(300) USAGE DISPLAY-1.\n",
      "   05 F-VG-SML.\n",
      "      49 F-VG-SML-L PIC S9(4) COMP.\n",
      "      49 F-VG-SML-T PIC G(12) USAGE DISPLAY-1.\n",
      "   05 F-NORM-GRP.\n",
      "      10 NG-C1 PIC X(6).\n",
      "         88 NG-STR-COND VALUE 'A''B', 'CA' THRU 'CZ'.\n",
      "      10 NG-C2 PIC S9(4).\n",
      "         88 NG-NUM-COND VALUE 0, 10 THRU 20.\n",
      "   05 F-BASE-G.\n",
      "      10 FILLER PIC X(1).\n",
      "      10 BG-SUBG.\n",
      "         15 BG-LEAF PIC X(1).\n",
      "      10 BG-A PIC X(2).\n",
      "      10 BG-B REDEFINES BG-A PIC 9(2).\n",
      "      10 BG-VC.\n",
      "         49 BG-VCL PIC S9(4) COMP.\n",
      "         49 BG-VCT PIC X(4).\n",
      "   05 F-RED-G REDEFINES F-BASE-G.\n",
      "      10 RG-1 PIC X(10).\n",
      "   05 F-RED-EL REDEFINES F-BASE-G PIC X(10).\n",
      "   05 F-RED-VC REDEFINES F-BASE-G.\n",
      "      49 F-RED-VCL PIC S9(4) COMP.\n",
      "      49 F-RED-VCT PIC X(8).\n",
      "   66 RN-CG RENAMES F-I4.\n",
      "   05 C17 PIC X(1).\n",
      "   05 C18 PIC X(1).\n",
      "   05 C19 PIC X(1).\n",
      "   05 C20 PIC X(1).\n",
      "   05 ODO-N PIC S9(4) COMP.\n",
      "   05 ODO-EL PIC X(2) OCCURS 1 TO 3 DEPENDING ON ODO-N.\n"};
  char cg_cpy[4096];
  c_orm_cobol_record_t *rec = NULL;
  FILE *fp = NULL;
  char *ddl = NULL;
  char *cpy_out = NULL;
  int step;
  c_orm_error_t rc;

  ASSERT_EQ(C_ORM_OK, test_cpy_cpy_join_lines(
                          cg_lines, sizeof(cg_lines) / sizeof(cg_lines[0]),
                          cg_cpy, sizeof(cg_cpy)));
  ASSERT_EQ(C_ORM_OK, c_orm_copybook_parse_string(
                          cg_cpy, C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rec));
  /* Mark F_BIT_OCC as FOR BIT DATA to cover inline_fixed_len unsigned char[][]
   */
  {
    size_t fi;
    for (fi = 0; fi < rec->num_fields; ++fi) {
      if (strcmp(rec->fields[fi].c_name, "f_bit_occ") == 0) {
        rec->fields[fi].sql_for_bit_data = 1;
      }
    }
  }

  /* 1. NULL / bad path guards across all codegen functions */
  {
    c_orm_cobol_record_t no_sn = *rec;
    c_orm_table_meta_t bad_m;
    no_sn.c_struct_name = NULL;
    memset(&bad_m, 0, sizeof(bad_m));

    ASSERT_EQ(C_ORM_OK, c_orm_fopen(&fp, "test_cg_null.tmp", "w"));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_emit_c_header_body(NULL, rec));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_emit_c_header_body(fp, NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_emit_c_header_body(fp, &no_sn));

    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_emit_c_header(NULL, rec));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, c_orm_copybook_emit_c_header(fp, NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_emit_c_header(fp, &no_sn));

    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_emit_c_source(NULL, rec, "Models.h"));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_emit_c_source(fp, NULL, "Models.h"));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_emit_c_source(fp, &no_sn, "Models.h"));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_emit_c_source(fp, rec, NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fclose(fp));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_cg_null.tmp", NULL));

    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_generate_c_files(NULL, "test_cg_dir"));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_generate_c_files(&no_sn, "test_cg_dir"));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_generate_c_files(rec, NULL));
    ASSERT_EQ(C_ORM_ERROR_IO,
              c_orm_copybook_generate_c_files(rec, "/dev/null/impossible_dir"));

    /* Models.h opens OK, Models.c is a directory -> C_ORM_ERROR_IO on Models.c!
     */
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_cg_dir2", NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_create_directories("test_cg_dir2/Models.c"));
    ASSERT_EQ(C_ORM_ERROR_IO,
              c_orm_copybook_generate_c_files(rec, "test_cg_dir2"));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_cg_dir2", NULL));

    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_emit_sql_ddl(NULL, C_TO_SQL_DIALECT_DB2, &ddl));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_emit_sql_ddl(rec, C_TO_SQL_DIALECT_DB2, NULL));

    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_meta_to_copybook_emit(NULL, C_ORM_COBOL_FORMAT_FREE, 0,
                                          &cpy_out));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_meta_to_copybook_emit(&bad_m, C_ORM_COBOL_FORMAT_FREE, 0,
                                          &cpy_out));
    bad_m.name = "t";
    ASSERT_EQ(
        C_ORM_ERROR_NULL_POINTER,
        c_orm_meta_to_copybook_emit(&bad_m, C_ORM_COBOL_FORMAT_FREE, 0, NULL));

    ASSERT_EQ(
        C_ORM_ERROR_NULL_POINTER,
        c_orm_sql_to_copybook_emit(NULL, C_ORM_COBOL_FORMAT_FREE, 0, &cpy_out));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_sql_to_copybook_emit("CREATE TABLE T (ID INT);",
                                         C_ORM_COBOL_FORMAT_FREE, 0, NULL));
    ASSERT_EQ(C_ORM_ERROR_SQL,
              c_orm_sql_to_copybook_emit("-- comment only\n",
                                         C_ORM_COBOL_FORMAT_FREE, 0, &cpy_out));
    ASSERT_NEQ(C_ORM_OK, c_orm_sql_to_copybook_emit("CREATE TABLE @@@;",
                                                    C_ORM_COBOL_FORMAT_FREE, 0,
                                                    &cpy_out));
  }

  /* 2. Full C89 codegen + 5-dialect SQL DDL + edge records (77-only, ODO-first,
   * composite-PK) */
  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_cg_out", NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_create_directories("test_cg_out"));
  ASSERT_EQ(C_ORM_OK, c_orm_copybook_generate_c_files(rec, "test_cg_out"));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_cg_out/Models.h", NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_cg_out/Models.c", NULL));

  {
    static const c_to_sql_dialect_t dials[5] = {
        C_TO_SQL_DIALECT_DB2, C_TO_SQL_DIALECT_ODBC, C_TO_SQL_DIALECT_SQLITE,
        C_TO_SQL_DIALECT_POSTGRESQL, C_TO_SQL_DIALECT_MYSQL};
    size_t di;
    for (di = 0; di < 5; ++di) {
      ddl = NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_copybook_emit_sql_ddl(rec, dials[di], &ddl));
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(ddl));
    }
  }

  /* Edge records: 77-only (num_fields==0 & cols.count==0 & emitted==0),
   * ODO-first (cols.items[0].is_odo_array), composite PK (pk_count==2) */
  {
    c_orm_cobol_record_t *r77 = NULL;
    c_orm_cobol_record_t *rodo = NULL;
    c_orm_cobol_record_t *rpk2 = NULL;

    ASSERT_EQ(C_ORM_OK, c_orm_copybook_parse_string("77 S77 PIC 9(4) COMP.",
                                                    C_ORM_COBOL_FORMAT_FREE,
                                                    NULL, 0, &r77));
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_generate_c_files(r77, "test_cg_out"));
    ddl = NULL;
    ASSERT_EQ(C_ORM_OK,
              c_orm_copybook_emit_sql_ddl(r77, C_TO_SQL_DIALECT_DB2, &ddl));
    c_orm_system_free(ddl);
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_record_free(r77));

    ASSERT_EQ(C_ORM_OK,
              c_orm_copybook_parse_string(
                  "01 ODO-FIRST.\n"
                  "   05 ARR PIC X(2) OCCURS 1 TO 2 DEPENDING ON CNT.\n"
                  "   05 CNT PIC 9(2) COMP.\n",
                  C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rodo));
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_generate_c_files(rodo, "test_cg_out"));
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_record_free(rodo));

    ASSERT_EQ(C_ORM_OK, c_orm_copybook_parse_string(
                            "EXEC SQL DECLARE T2 TABLE (\n"
                            "  K1 INT NOT NULL,\n"
                            "  K2 INT NOT NULL,\n"
                            "  PRIMARY KEY (K1, K2)\n"
                            ") END-EXEC.\n"
                            "01 COMP-PK.\n"
                            "   05 K1 PIC S9(9) COMP.\n"
                            "   05 K2 PIC S9(9) COMP.\n",
                            C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rpk2));
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_generate_c_files(rpk2, "test_cg_out"));
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_record_free(rpk2));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_cg_out/Models.h", NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_cg_out/Models.c", NULL));
  }

  /* 3. meta_to_copybook_emit & sql_to_copybook_emit across ALL types, formats,
   * precision/length defaults, and dclgen=0/1 */
  {
    c_orm_column_meta_t mcols[17];
    c_orm_table_meta_t m;
    static const char *const rich_sql = "CREATE TABLE T_ONE (\n"
                                        "  C_SM SMALLINT PRIMARY KEY,\n"
                                        "  C_IN INT NOT NULL,\n"
                                        "  C_BI BIGINT DEFAULT 0,\n"
                                        "  C_FL FLOAT,\n"
                                        "  C_DB DOUBLE,\n"
                                        "  C_D0 DECIMAL,\n"
                                        "  C_DS DECIMAL(4, 4),\n"
                                        "  C_DP DECIMAL(8, 2),\n"
                                        "  C_CH CHAR,\n"
                                        "  C_CB CHAR(4) FOR BIT DATA,\n"
                                        "  C_BN BINARY,\n"
                                        "  C_B8 BINARY(8),\n"
                                        "  C_GR GRAPHIC,\n"
                                        "  C_G4 GRAPHIC(4)\n"
                                        ");\n"
                                        "CREATE TABLE T_TWO (\n"
                                        "  C_VG0 VARGRAPHIC,\n"
                                        "  C_VG1 VARGRAPHIC(20),\n"
                                        "  C_VG2 VARGRAPHIC(400),\n"
                                        "  C_DT DATE,\n"
                                        "  C_TM TIME,\n"
                                        "  C_TS TIMESTAMP,\n"
                                        "  C_VC0 TEXT,\n"
                                        "  C_VC1 VARCHAR(30),\n"
                                        "  C_VC2 VARCHAR(500)\n"
                                        ");\n";

    memset(mcols, 0, sizeof(mcols));
    mcols[0].name = "c-i32~";
    mcols[0].type = C_ORM_TYPE_INT32;
    mcols[0].is_pk = true;
    mcols[1].name = "c_i64";
    mcols[1].type = C_ORM_TYPE_INT64;
    mcols[1].is_nullable = true;
    mcols[2].name = "c_bool";
    mcols[2].type = C_ORM_TYPE_BOOL;
    mcols[3].name = "c_f32";
    mcols[3].type = C_ORM_TYPE_FLOAT;
    mcols[4].name = "c_f64";
    mcols[4].type = C_ORM_TYPE_DOUBLE;
    mcols[5].name = "c_dec_def";
    mcols[5].type = C_ORM_TYPE_DECIMAL; /* precision=0, scale=0 */
    mcols[6].name = "c_dec_eq";
    mcols[6].type = C_ORM_TYPE_DECIMAL;
    mcols[6].precision = 4;
    mcols[6].scale = 4; /* ip == 0 -> SV9(4) */
    mcols[7].name = "c_dec_ip";
    mcols[7].type = C_ORM_TYPE_DECFLOAT;
    mcols[7].precision = 8;
    mcols[7].scale = 2;
    mcols[8].name = "c_cf0";
    mcols[8].type = C_ORM_TYPE_CHAR_FIXED; /* fixed_length == 0 */
    mcols[9].name = "c_bf0";
    mcols[9].type = C_ORM_TYPE_BINARY_FIXED; /* fixed_length == 0 */
    mcols[10].name = "c_gr0";
    mcols[10].type = C_ORM_TYPE_GRAPHIC; /* precision == 0 */
    mcols[11].name = "c_vg0";
    mcols[11].type = C_ORM_TYPE_VARGRAPHIC; /* precision == 0 */
    mcols[12].name = "c_vg8";
    mcols[12].type = C_ORM_TYPE_VARGRAPHIC;
    mcols[12].precision = 8;
    mcols[13].name = "c_dt";
    mcols[13].type = C_ORM_TYPE_DATE;
    mcols[14].name = "c_tm";
    mcols[14].type = C_ORM_TYPE_TIME;
    mcols[15].name = "c_ts";
    mcols[15].type = C_ORM_TYPE_TIMESTAMP;
    mcols[16].name = "c_vc0";
    mcols[16].type = C_ORM_TYPE_STRING; /* precision == 0 */

    memset(&m, 0, sizeof(m));
    m.name = "tbl-meta_x";
    m.columns = mcols;
    m.num_columns = 17;

    for (step = 0; step < 4; ++step) {
      c_orm_cobol_format_t fmt =
          (step & 1) ? C_ORM_COBOL_FORMAT_FREE : C_ORM_COBOL_FORMAT_FIXED;
      int dcl = (step & 2) ? 1 : 0;
      cpy_out = NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_meta_to_copybook_emit(&m, fmt, dcl, &cpy_out));
      c_orm_system_free(cpy_out);

      cpy_out = NULL;
      ASSERT_EQ(C_ORM_OK,
                c_orm_sql_to_copybook_emit(rich_sql, fmt, dcl, &cpy_out));
      c_orm_system_free(cpy_out);
    }

    /* 0-column meta with emit_dclgen = 1 */
    m.num_columns = 0;
    cpy_out = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_meta_to_copybook_emit(
                            &m, C_ORM_COBOL_FORMAT_FIXED, 1, &cpy_out));
    c_orm_system_free(cpy_out);
    m.num_columns = 17;

    /* Safe CRT sweeps across generate_c_files, emit_sql_ddl, & meta_to_copybook
     */
    for (step = 0; step < 250; ++step) {
      c_orm_mock_safe_crt_countdown = step;
      c_orm_copybook_generate_c_files(rec, "test_cg_out");
      c_orm_mock_safe_crt_countdown = -1;
    }
    for (step = 0; step < 120; ++step) {
      ddl = NULL;
      c_orm_mock_safe_crt_countdown = step;
      c_orm_copybook_emit_sql_ddl(rec, C_TO_SQL_DIALECT_DB2, &ddl);
      c_orm_mock_safe_crt_countdown = -1;
      c_orm_system_free(ddl);

      ddl = NULL;
      c_orm_mock_safe_crt_countdown = step;
      c_orm_copybook_emit_sql_ddl(rec, C_TO_SQL_DIALECT_ODBC, &ddl);
      c_orm_mock_safe_crt_countdown = -1;
      c_orm_system_free(ddl);
    }
    for (step = 0; step < 130; ++step) {
      cpy_out = NULL;
      c_orm_mock_safe_crt_countdown = step;
      c_orm_meta_to_copybook_emit(&m, C_ORM_COBOL_FORMAT_FIXED, 1, &cpy_out);
      c_orm_mock_safe_crt_countdown = -1;
      c_orm_system_free(cpy_out);
    }
    for (step = 0; step < 60; ++step) {
      cpy_out = NULL;
      c_orm_mock_safe_crt_countdown = step;
      c_orm_meta_to_copybook_emit(&m, C_ORM_COBOL_FORMAT_FREE, 0, &cpy_out);
      c_orm_mock_safe_crt_countdown = -1;
      c_orm_system_free(cpy_out);
    }

    /* OOM sweeps across generate_c_files (including 1st-col DCLGEN VARCHAR),
     * emit_sql_ddl, meta_to_copybook, & sql_to_copybook */
    {
      c_orm_cobol_record_t *rvc1 = NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_copybook_parse_string(
                              "01 RVC.\n 05 VC.\n  49 VC-L PIC S9(4) COMP.\n"
                              "  49 VC-T PIC X(10).\n",
                              C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rvc1));
      ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(test_cpy_cpy_oom_malloc,
                                               test_cpy_cpy_oom_realloc,
                                               test_cpy_cpy_oom_free));
      for (step = 0;; ++step) {
        ddl = NULL;
        test_cpy_g_cpy_oom_countdown = step;
        rc = c_orm_copybook_emit_sql_ddl(rvc1, C_TO_SQL_DIALECT_DB2, &ddl);
        test_cpy_g_cpy_oom_countdown = -1;
        c_orm_system_free(ddl);
        if (rc == C_ORM_OK) {
          break;
        }
        ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
        ASSERT(step < 30);
      }
      ASSERT_EQ(C_ORM_OK, c_orm_reset_allocators());
      ASSERT_EQ(C_ORM_OK, c_orm_copybook_record_free(rvc1));
    }
    {
      c_orm_cobol_record_t *r61 = NULL;
      c_orm_cobol_record_t *rc63 = NULL;
      ASSERT_EQ(C_ORM_OK,
                c_orm_copybook_parse_string(
                    "01 AAAAAAAAAAAAAAAAAA.\n 05 BBBBBBBB PIC X(1).\n",
                    C_ORM_COBOL_FORMAT_FREE, NULL, 0, &r61));
      ASSERT_EQ(C_ORM_OK,
                c_orm_copybook_parse_string(
                    "01 AAAAAAAAAAAAAAAAAAAAA.\n 05 BBBBBBBBBB PIC X(1).\n",
                    C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rc63));
      ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(test_cpy_cpy_oom_malloc,
                                               test_cpy_cpy_oom_realloc,
                                               test_cpy_cpy_oom_free));
      for (step = 0;; ++step) {
        ddl = NULL;
        test_cpy_g_cpy_oom_countdown = step;
        rc = c_orm_copybook_emit_sql_ddl(r61, C_TO_SQL_DIALECT_DB2, &ddl);
        test_cpy_g_cpy_oom_countdown = -1;
        c_orm_system_free(ddl);
        if (rc == C_ORM_OK) {
          break;
        }
        ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
        ASSERT(step < 40);
      }
      for (step = 0;; ++step) {
        test_cpy_g_cpy_oom_countdown = step;
        rc = c_orm_copybook_generate_c_files(rc63, "test_cg_out");
        test_cpy_g_cpy_oom_countdown = -1;
        if (rc == C_ORM_OK) {
          break;
        }
        ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
        ASSERT(step < 40);
      }
      ASSERT_EQ(C_ORM_OK, c_orm_reset_allocators());
      ASSERT_EQ(C_ORM_OK, c_orm_copybook_record_free(r61));
      ASSERT_EQ(C_ORM_OK, c_orm_copybook_record_free(rc63));
    }
    ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(test_cpy_cpy_oom_malloc,
                                             test_cpy_cpy_oom_realloc,
                                             test_cpy_cpy_oom_free));
    for (step = 0;; ++step) {
      test_cpy_g_cpy_oom_countdown = step;
      rc = c_orm_copybook_generate_c_files(rec, "test_cg_out");
      test_cpy_g_cpy_oom_countdown = -1;
      if (rc == C_ORM_OK) {
        break;
      }
      ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
      ASSERT(step < 120);
    }
    for (step = 0;; ++step) {
      ddl = NULL;
      test_cpy_g_cpy_oom_countdown = step;
      rc = c_orm_copybook_emit_sql_ddl(rec, C_TO_SQL_DIALECT_DB2, &ddl);
      test_cpy_g_cpy_oom_countdown = -1;
      c_orm_system_free(ddl);
      if (rc == C_ORM_OK) {
        break;
      }
      ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
      ASSERT(step < 120);
    }
    for (step = 0;; ++step) {
      cpy_out = NULL;
      test_cpy_g_cpy_oom_countdown = step;
      rc =
          c_orm_meta_to_copybook_emit(&m, C_ORM_COBOL_FORMAT_FREE, 1, &cpy_out);
      test_cpy_g_cpy_oom_countdown = -1;
      c_orm_system_free(cpy_out);
      if (rc == C_ORM_OK) {
        break;
      }
      ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
      ASSERT(step < 80);
    }
    for (step = 0;; ++step) {
      cpy_out = NULL;
      test_cpy_g_cpy_oom_countdown = step;
      rc = c_orm_sql_to_copybook_emit(rich_sql, C_ORM_COBOL_FORMAT_FIXED, 1,
                                      &cpy_out);
      test_cpy_g_cpy_oom_countdown = -1;
      c_orm_system_free(cpy_out);
      if (rc == C_ORM_OK) {
        break;
      }
      ASSERT_NEQ(C_ORM_OK, rc);
      ASSERT(step < 300);
    }
    ASSERT_EQ(C_ORM_OK, c_orm_reset_allocators());
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_cg_out", NULL));
  }

  /* 4. Subprocess CLI tests (cpy2c, cpy2sql, sql2cpy, --db db2://, --db
   * odbc://) */
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__) && !defined(__CYGWIN__)
  {
    char cmd[1024];
    int sys_rc;

    ASSERT_EQ(C_ORM_OK, test_cpy_cpy_test_write_file(
                            "test_sub_in.cpy",
                            "01 :T:-REC.\n 05 :T:-ID PIC S9(9) COMP.\n"));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_sub_out", NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_create_directories("test_sub_out"));

    ASSERT_EQ(C_ORM_OK,
              C_ORM_SPRINTF(cmd, sizeof(cmd),
                            "\"%s\" cpy2c test_sub_in.cpy test_sub_out "
                            "--format free --replacing :T:=SUB",
                            CPY_CLI_BIN));
    sys_rc = system(cmd);
    ASSERT_EQ(0, sys_rc);

    ASSERT_EQ(C_ORM_OK,
              C_ORM_SPRINTF(cmd, sizeof(cmd),
                            "\"%s\" cpy2sql test_sub_in.cpy test_sub_out.sql "
                            "--dialect db2 --replacing :T:=SUB",
                            CPY_CLI_BIN));
    sys_rc = system(cmd);
    ASSERT_EQ(0, sys_rc);

    ASSERT_EQ(C_ORM_OK,
              C_ORM_SPRINTF(cmd, sizeof(cmd),
                            "\"%s\" sql2cpy test_sub_out.sql test_sub_rt.cpy "
                            "--dclgen --format fixed",
                            CPY_CLI_BIN));
    sys_rc = system(cmd);
    ASSERT_EQ(0, sys_rc);

    /* Subprocess --db db2:// and --db odbc:// error handling */
    ASSERT_EQ(
        C_ORM_OK,
        C_ORM_SPRINTF(cmd, sizeof(cmd),
                      "\"%s\" status --db db2://invalid --dir test_sub_out",
                      CPY_CLI_BIN));
    sys_rc = system(cmd);
    ASSERT_NEQ(0, sys_rc);

    ASSERT_EQ(
        C_ORM_OK,
        C_ORM_SPRINTF(cmd, sizeof(cmd),
                      "\"%s\" status --db odbc://invalid --dir test_sub_out",
                      CPY_CLI_BIN));
    sys_rc = system(cmd);
    ASSERT_NEQ(0, sys_rc);

    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_sub_in.cpy", NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_sub_out.sql", NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_sub_rt.cpy", NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_sub_out", NULL));
  }
#endif

  /* Final branch coverage for c_orm_copybook_codegen.c */
  {
    c_orm_cobol_record_t *rbit = NULL;
    char *tmp_out = NULL;
    c_orm_column_meta_t mcol;
    c_orm_table_meta_t mmeta;
    int ap_cd;

    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_cg_out2", NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_create_directories("test_cg_out2"));
    for (ap_cd = 0;; ++ap_cd) {
      c_orm_mock_string_builder_append_countdown = ap_cd;
      if (c_orm_copybook_generate_c_files(rec, "test_cg_out2") == C_ORM_OK) {
        c_orm_mock_string_builder_append_countdown = -1;
        break;
      }
      c_orm_mock_string_builder_append_countdown = -1;
      ASSERT(ap_cd < 500);
    }
    c_orm_mock_string_builder_get_fail = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_copybook_generate_c_files(rec, "test_cg_out2"));
    c_orm_mock_string_builder_get_fail = 0;
#ifdef C_ORM_TEST_ALLOCATOR
    {
      int ex_h = 1;
      int ex_c = 1;
      c_orm_mock_codegen_io_fail = 4;
      ASSERT_EQ(C_ORM_ERROR_IO,
                c_orm_copybook_generate_c_files(rec, "test_cg_out2"));
      c_orm_mock_codegen_io_fail = 0;
      ASSERT_EQ(C_ORM_OK, c_orm_fs_exists("test_cg_out2/Models.h", &ex_h));
      ASSERT_EQ(0, ex_h);
      ASSERT_EQ(C_ORM_OK, c_orm_fs_exists("test_cg_out2/Models.c", &ex_c));
      ASSERT_EQ(0, ex_c);

      c_orm_mock_fclose_fail = 1;
      ASSERT_EQ(C_ORM_ERROR_IO,
                c_orm_copybook_generate_c_files(rec, "test_cg_out2"));
      c_orm_mock_fclose_fail = 0;
      ASSERT_EQ(C_ORM_OK, c_orm_fs_exists("test_cg_out2/Models.h", &ex_h));
      ASSERT_EQ(0, ex_h);
    }
#endif
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_cg_out2", NULL));

    c_orm_mock_string_builder_get_fail = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_copybook_emit_sql_ddl(rec, C_TO_SQL_DIALECT_DB2,
                                                     &tmp_out));
    c_orm_mock_string_builder_get_fail = 0;

    memset(&mcol, 0, sizeof(mcol));
    memset(&mmeta, 0, sizeof(mmeta));
    mcol.name = "id";
    mcol.type = C_ORM_TYPE_INT32;
    mmeta.name = "mt";
    mmeta.columns = &mcol;
    mmeta.num_columns = 1;
    c_orm_mock_string_builder_get_fail = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_meta_to_copybook_emit(
                             &mmeta, C_ORM_COBOL_FORMAT_FREE, 0, &tmp_out));
    c_orm_mock_string_builder_get_fail = 0;

    c_orm_mock_string_builder_get_fail = 2;
    ASSERT_NEQ(C_ORM_OK, c_orm_sql_to_copybook_emit("CREATE TABLE T (ID INT);",
                                                    C_ORM_COBOL_FORMAT_FREE, 0,
                                                    &tmp_out));
    c_orm_mock_string_builder_get_fail = 0;

    ASSERT_EQ(
        C_ORM_OK,
        c_orm_copybook_parse_string(
            "EXEC SQL DECLARE BT TABLE (B CHAR(4) FOR BIT DATA) END-EXEC.\n"
            "01 BT.\n"
            "  05 B PIC X(4).\n",
            C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rbit));
    for (ap_cd = 0;; ++ap_cd) {
      c_orm_mock_safe_crt_countdown = ap_cd;
      tmp_out = NULL;
      if (c_orm_copybook_emit_sql_ddl(rbit, C_TO_SQL_DIALECT_POSTGRESQL,
                                      &tmp_out) == C_ORM_OK) {
        c_orm_mock_safe_crt_countdown = -1;
        c_orm_system_free(tmp_out);
        break;
      }
      c_orm_mock_safe_crt_countdown = -1;
      ASSERT(ap_cd < 30);
    }
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_record_free(rbit));

    /* Extra parser & codegen cleanup coverage: multi-table EXEC SQL, duplicate
     * OCCURS, directory fread error, and numeric/decimal ODO C codegen */
    {
      c_orm_cobol_record_t *rmulti = NULL;
      c_orm_cobol_record_t *rodo = NULL;
      FILE *odo_fp = NULL;
      ASSERT_EQ(C_ORM_OK,
                c_orm_copybook_parse_string(
                    "EXEC SQL DECLARE T1 TABLE (A INT); CREATE TABLE T2 (B INT)"
                    " END-EXEC.\n01 T1.\n  05 A PIC 9(4).\n",
                    C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rmulti));
      ASSERT_EQ(C_ORM_OK, c_orm_copybook_record_free(rmulti));

      ASSERT_EQ(C_ORM_ERROR_COPYBOOK_SYNTAX,
                c_orm_copybook_parse_string(
                    "01 DUP-OCC.\n  05 X PIC X OCCURS 2 OCCURS 3.\n",
                    C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rmulti));

#if !defined(_WIN32)
      ASSERT_EQ(C_ORM_ERROR_IO,
                c_orm_copybook_parse_file(".", C_ORM_COBOL_FORMAT_FREE, NULL, 0,
                                          &rmulti));
#endif

      ASSERT_EQ(C_ORM_OK,
                c_orm_copybook_parse_string(
                    "01 ODO-NUM-REC.\n"
                    "  05 N PIC 9(2) COMP.\n"
                    "  05 A-STR PIC X(4) OCCURS 1 TO 3 DEPENDING ON N.\n"
                    "  05 A-I32 PIC 9(4) OCCURS 1 TO 3 DEPENDING ON N.\n"
                    "  05 A-I64 PIC 9(12) OCCURS 1 TO 3 DEPENDING ON N.\n"
                    "  05 A-DEC PIC 9(5)V99 OCCURS 1 TO 3 DEPENDING ON N.\n"
                    "  05 A-BIG PIC 9(20) OCCURS 1 TO 3 DEPENDING ON N.\n"
                    "  05 A-C3 PIC 9(5) COMP-3 OCCURS 1 TO 3 DEPENDING ON N.\n",
                    C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rodo));
      ASSERT_EQ(C_ORM_OK, c_orm_tmpfile(&odo_fp));
      ASSERT(odo_fp != NULL);
      ASSERT_EQ(C_ORM_OK, c_orm_copybook_emit_c_header(odo_fp, rodo));
      ASSERT_EQ(C_ORM_OK,
                c_orm_copybook_emit_c_source(odo_fp, rodo, "OdoNumRec.h"));
      ASSERT_EQ(C_ORM_OK, c_orm_fclose(odo_fp));
      ASSERT_EQ(C_ORM_OK, c_orm_copybook_record_free(rodo));
    }
  }

  ASSERT_EQ(C_ORM_OK, c_orm_copybook_record_free(rec));
  PASS();
}
