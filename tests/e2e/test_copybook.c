/**
 * @file test_copybook.c
 * @brief COBOL Copybook fixed/free/DCLGEN parser, wire vectors, ODO, codegen,
 * and parser OOM tests.
 */

/* clang-format off */
#include "test_copybook_common.h"
/* clang-format on */

static const c_orm_column_meta_t TestAcctWire_cols[] = {
    C_ORM_DEFINE_COLUMN_EX("acct_id", C_ORM_TYPE_INT32,
                           offsetof(struct TestAcctWire, acct_id), true, false,
                           NULL, false, false, 9, 0, 0, 0),
    C_ORM_COL_CHAR_FIXED(TestAcctWire, acct_name, 10, 37, false),
    C_ORM_COL_DECIMAL(TestAcctWire, acct_bal, 9, 2, false),
    C_ORM_COL_DECIMAL(TestAcctWire, acct_limit, 9, 2, false),
    C_ORM_COL_CHAR_FIXED(TestAcctWire, acct_status, 1, 37, false),
    C_ORM_DEFINE_COLUMN_EX("acct_month", C_ORM_TYPE_INT32,
                           offsetof(struct TestAcctWire, acct_month), false,
                           false, NULL, false, false, 2, 0, 0, 0)};

static const c_orm_table_meta_t TestAcctWire_meta = {
    "ACCT_REC",
    TestAcctWire_cols,
    6,
    sizeof(struct TestAcctWire),
    "SELECT * FROM ACCT_REC",
    "SELECT * FROM ACCT_REC WHERE acct_id = ?",
    "INSERT INTO ACCT_REC VALUES (?, ?, ?, ?, ?, ?)",
    "UPDATE ACCT_REC SET acct_name = ?, acct_bal = ?, acct_limit = ?, "
    "acct_status = ?, acct_month = ? WHERE acct_id = ?",
    "DELETE FROM ACCT_REC WHERE acct_id = ?",
    NULL,
    false,
    false,
    0,
    0,
    {0},
    NULL,
    0};
static const c_orm_column_meta_t TestComplexWire_cols[] = {
    C_ORM_DEFINE_COLUMN_EX("cust_seq", C_ORM_TYPE_INT64,
                           offsetof(struct TestComplexWire, cust_seq), true,
                           false, NULL, false, false, 18, 0, 0, 0),
    C_ORM_DEFINE_COLUMN_EX("cust_rate", C_ORM_TYPE_FLOAT,
                           offsetof(struct TestComplexWire, cust_rate), false,
                           false, NULL, false, false, 0, 0, 0, 0),
    C_ORM_DEFINE_COLUMN_EX("cust_score", C_ORM_TYPE_DOUBLE,
                           offsetof(struct TestComplexWire, cust_score), false,
                           false, NULL, false, false, 0, 0, 0, 0),
    C_ORM_DEFINE_COLUMN_EX("cust_note", C_ORM_TYPE_STRING,
                           offsetof(struct TestComplexWire, cust_note), false,
                           false, NULL, false, false, 20, 0, 0, 0),
    C_ORM_DEFINE_COLUMN_EX("cust_gnote", C_ORM_TYPE_VARGRAPHIC,
                           offsetof(struct TestComplexWire, cust_gnote), false,
                           false, NULL, false, false, 8, 0, 0, 1200),
    C_ORM_DEFINE_COLUMN_EX("cust_kanji", C_ORM_TYPE_GRAPHIC,
                           offsetof(struct TestComplexWire, cust_kanji), false,
                           false, NULL, false, false, 4, 0, 0, 1200),
    C_ORM_DEFINE_COLUMN_EX("cust_raw", C_ORM_TYPE_BINARY_FIXED,
                           offsetof(struct TestComplexWire, cust_raw), false,
                           false, NULL, false, false, 0, 0, 4, 65535),
    C_ORM_COL_DECIMAL(TestComplexWire, cust_bwz, 5, 0, false),
    C_ORM_DEFINE_COLUMN_EX("item_cnt", C_ORM_TYPE_INT32,
                           offsetof(struct TestComplexWire, item_cnt), false,
                           false, NULL, false, false, 4, 0, 0, 0),
    C_ORM_DEFINE_COLUMN_EX("item_amt", C_ORM_TYPE_ARRAY,
                           offsetof(struct TestComplexWire, item_amt), false,
                           false, NULL, false, false, 7, 2, 0, 0)};

static const c_orm_table_meta_t TestComplexWire_meta = {
    "CUSTOMER_LEDGER",
    TestComplexWire_cols,
    10,
    sizeof(struct TestComplexWire),
    "SELECT * FROM CUSTOMER_LEDGER",
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    false,
    false,
    0,
    0,
    {0},
    NULL,
    0};

int test_cpy_g_cpy_oom_countdown = -1;

/**
 * @brief Deterministic OOM-injecting `malloc` callback for Copybook tests.
 * @param size Allocation size in bytes.
 * @param out_ptr Output pointer.
 * @return C_ORM_OK or C_ORM_ERROR_MEMORY.
 */
c_orm_error_t test_cpy_cpy_oom_malloc(size_t size, void **out_ptr) {
  if (test_cpy_g_cpy_oom_countdown == 0) {
    test_cpy_g_cpy_oom_countdown--;
    *out_ptr = NULL;
    return C_ORM_ERROR_MEMORY;
  }
  test_cpy_g_cpy_oom_countdown--;
  return c_orm_default_malloc(size, out_ptr);
}

/**
 * @brief Deterministic OOM-injecting `realloc` callback for Copybook tests.
 * @param ptr Existing allocation or NULL.
 * @param size Requested new size in bytes.
 * @param out_ptr Output pointer.
 * @return C_ORM_OK or C_ORM_ERROR_MEMORY.
 */
c_orm_error_t test_cpy_cpy_oom_realloc(void *ptr, size_t size, void **out_ptr) {
  if (test_cpy_g_cpy_oom_countdown == 0) {
    test_cpy_g_cpy_oom_countdown--;
    *out_ptr = NULL;
    return C_ORM_ERROR_MEMORY;
  }
  test_cpy_g_cpy_oom_countdown--;
  return c_orm_default_realloc(ptr, size, out_ptr);
}

/**
 * @brief Matching `free` callback for Copybook OOM tests.
 * @param ptr Pointer to release.
 * @return C_ORM_OK.
 */
c_orm_error_t test_cpy_cpy_oom_free(void *ptr) {
  c_orm_default_free(ptr);
  return C_ORM_OK;
}

/**
 * @brief Writes a UTF-8 string to `path` for CLI and file-based parser tests.
 * @param path Destination file path.
 * @param text File contents to write.
 * @return C_ORM_OK on success, or C_ORM_ERROR_IO on failure.
 */
c_orm_error_t test_cpy_cpy_test_write_file(const char *path, const char *text) {
  FILE *fp = NULL;
  c_orm_error_t rc = C_ORM_FOPEN(&fp, path, "wb");
  if (rc != C_ORM_OK) {
    return rc;
  }
  fputs(text, fp);
  fclose(fp);
  return C_ORM_OK;
}

/**
 * @brief Reads an entire file at `path` into a heap string.
 * @param path Source file path.
 * @param out_str Output heap string (caller frees via `c_orm_system_free`).
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t cpy_test_read_file(const char *path, char **out_str) {
  FILE *fp = NULL;
  long sz;
  char *buf = NULL;
  size_t n;
  c_orm_error_t rc = C_ORM_FOPEN(&fp, path, "rb");
  if (rc != C_ORM_OK) {
    return rc;
  }
  fseek(fp, 0, SEEK_END);
  sz = ftell(fp);
  fseek(fp, 0, SEEK_SET);
  if (sz < 0) {
    fclose(fp);
    return C_ORM_ERROR_IO;
  }
  rc = c_orm_system_malloc((size_t)sz + 1, (void **)&buf);
  if (rc != C_ORM_OK) {
    fclose(fp);
    return rc;
  }
  n = fread(buf, 1, (size_t)sz, fp);
  fclose(fp);
  buf[n] = '\0';
  *out_str = buf;
  return C_ORM_OK;
}

/**
 * @brief Concatenates an array of C90-safe short line strings into `out_buf`
 * (avoiding >509-byte string literals under strict ISO C90 `-pedantic`).
 * @param lines Array of null-terminated line strings.
 * @param count Number of lines in `lines`.
 * @param out_buf Destination buffer.
 * @param out_cap Capacity of `out_buf` in bytes.
 * @return C_ORM_OK on success, or C_ORM_ERROR_OVERFLOW if `out_buf` is full.
 */
c_orm_error_t test_cpy_cpy_join_lines(const char *const *lines, size_t count,
                                      char *out_buf, size_t out_cap) {
  size_t i;
  size_t pos = 0;
  out_buf[0] = '\0';
  for (i = 0; i < count; ++i) {
    size_t l = strlen(lines[i]);
    if (pos + l + 1 > out_cap) {
      return C_ORM_ERROR_OVERFLOW;
    }
    memcpy(out_buf + pos, lines[i], l);
    pos += l;
    out_buf[pos] = '\0';
  }
  return C_ORM_OK;
}

/**
 * @brief Tests fixed-format 80-column COBOL Copybook parsing including sequence
 * areas, `*`/`/`/`D` indicators, `-` literal continuations, cols 73-80
 * identification area, `REPLACING`, nested groups, `77`, `66 RENAMES`, `88`,
 * `REDEFINES`, `OCCURS`, and `DCLGEN` `EXEC SQL DECLARE` + `49`-level fields.
 * @return GREATEST test result.
 */
TEST test_copybook_parse_fixed_and_dclgen(void) {
  static const char *fixed_lines[] = {
      "000100* ENTERPRISE MAINFRAME ACCOUNT COPYBOOK                           "
      "ACCT0001\n",
      "000200/ PAGE EJECT COMMENT                                              "
      "ACCT0002\n",
      "000300D     DISPLAY 'DEBUG LINE IGNORED'                                "
      "ACCT0003\n",
      "000400      EXEC SQL DECLARE PROD.ACCT_MASTER TABLE                     "
      "ACCT0004\n",
      "000500      ( ACCT_ID INTEGER NOT NULL PRIMARY KEY,                     "
      "ACCT0005\n",
      "000600        ACCT_BAL DECIMAL(9, 2) NOT NULL,                          "
      "ACCT0006\n",
      "000700        RAW_TOKEN CHAR(8) FOR BIT DATA NOT NULL                   "
      "ACCT0007\n",
      "000800      ) END-EXEC.                                                 "
      "ACCT0008\n",
      "000900 77  STANDALONE-VER PIC 9(4) VALUE 12.                            "
      "ACCT0009\n",
      "001000 01  :PFX:-MASTER-REC.                                            "
      "ACCT0010\n",
      "001100     05 :PFX:-ID           PIC S9(9) USAGE COMP.                  "
      "ACCT0011\n",
      "001200     05 :PFX:-HOLDER.                                             "
      "ACCT0012\n",
      "001300        49 :PFX:-HOLDER-LEN  PIC S9(4) USAGE COMP.                "
      "ACCT0013\n",
      "001400        49 :PFX:-HOLDER-TEXT PIC X(30).                           "
      "ACCT0014\n",
      "001500     05 :PFX:-BAL          PIC S9(7)V99 USAGE COMP-3.             "
      "ACCT0015\n",
      "001600     05 :PFX:-STATUS       PIC X(1) VALUE 'A'.                    "
      "ACCT0016\n",
      "001700        88 :PFX:-ACTIVE    VALUE 'A'.                             "
      "ACCT0017\n",
      "001800        88 :PFX:-CLOSED    VALUE 'C', 'X'.                        "
      "ACCT0018\n",
      "001900     05 :PFX:-REGION-CODE  PIC 99 VALUE 01.                       "
      "ACCT0019\n",
      "002000        88 :PFX:-VALID-REG VALUE 01 THRU 12.                      "
      "ACCT0020\n",
      "002100     05 :PFX:-RAW-TOKEN    PIC X(8) VALUE X'0102030405060708'.    "
      "ACCT0021\n",
      "002300     05 :PFX:-TOKEN-RED REDEFINES :PFX:-RAW-TOKEN.                "
      "ACCT0023\n",
      "002400        10 :PFX:-TOK-HI    PIC S9(9) COMP.                        "
      "ACCT0024\n",
      "002500        10 :PFX:-TOK-LO    PIC S9(9) COMP.                        "
      "ACCT0025\n",
      "002600     05 :PFX:-NOTE         PIC X(12) VALUE 'HELLO                 "
      "ACCT0026\n",
      "002700-       'WORLD'.                                                  "
      "ACCT0027\n",
      "002800     05 FILLER             PIC X(3) VALUE SPACES.                 "
      "ACCT0028\n",
      "002900     05 :PFX:-TAGS         PIC X(4) OCCURS 3 TIMES.               "
      "ACCT0029\n",
      "003000 66  :PFX:-HDR-SPAN RENAMES :PFX:-ID THRU :PFX:-BAL.              "
      "ACCT0030\n"};
  char fixed_cpy[3072];
  c_orm_cobol_replace_pair_t rep;
  c_orm_cobol_record_t *rec = NULL;
  const c_orm_cobol_field_t *f_id = NULL;
  const c_orm_cobol_field_t *f_holder = NULL;
  const c_orm_cobol_field_t *f_bal = NULL;
  const c_orm_cobol_field_t *f_raw = NULL;
  const c_orm_cobol_field_t *f_red = NULL;
  const c_orm_cobol_field_t *f_span = NULL;
  const c_orm_cobol_field_t *f_ver = NULL;
  c_orm_error_t rc;

  rc = test_cpy_cpy_join_lines(fixed_lines,
                               sizeof(fixed_lines) / sizeof(fixed_lines[0]),
                               fixed_cpy, sizeof(fixed_cpy));
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");

  rep.from_text = "==:PFX:==";
  rep.to_text = "==ACCT==";

  rc = c_orm_copybook_parse_string(fixed_cpy, C_ORM_COBOL_FORMAT_AUTO, &rep, 1,
                                   &rec);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT(rec != NULL);
  ASSERT_STR_EQ("ACCT-MASTER-REC", rec->record_name);
  ASSERT_STR_EQ("Acct_master_rec", rec->c_struct_name);
  ASSERT_STR_EQ("ACCT_MASTER", rec->sql_table_name);
  ASSERT_EQ_FMT(1, rec->has_exec_sql_declare, "%d");
  ASSERT_STR_EQ("PROD", rec->sql_schema_name);
  ASSERT_EQ_FMT(1, (int)rec->num_standalone_fields, "%d");

  rc = c_orm_copybook_find_field(rec, "STANDALONE-VER", &f_ver);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(77, f_ver->level, "%d");

  rc = c_orm_copybook_find_field(rec, "ACCT-ID", &f_id);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(0, (int)f_id->byte_offset, "%d");
  ASSERT_EQ_FMT(4, (int)f_id->element_byte_size, "%d");
  ASSERT_EQ_FMT(1, f_id->sql_is_pk, "%d");
  ASSERT_EQ_FMT(1, f_id->sql_not_null, "%d");

  rc = c_orm_copybook_find_field(rec, "ACCT-HOLDER", &f_holder);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(1, f_holder->is_dclgen_varchar, "%d");
  ASSERT_EQ_FMT(30, (int)f_holder->dclgen_max_chars, "%d");
  ASSERT_EQ_FMT(32, (int)f_holder->total_byte_size, "%d");

  rc = c_orm_copybook_find_field(rec, "ACCT-BAL", &f_bal);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(36, (int)f_bal->byte_offset, "%d");
  ASSERT_EQ_FMT(5, (int)f_bal->element_byte_size, "%d");
  ASSERT_EQ_FMT(9, (int)f_bal->total_digits, "%d");
  ASSERT_EQ_FMT(2, (int)f_bal->frac_digits, "%d");

  rc = c_orm_copybook_find_field(rec, "ACCT-RAW-TOKEN", &f_raw);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(1, f_raw->sql_for_bit_data, "%d");
  ASSERT_EQ_FMT(8, (int)f_raw->total_byte_size, "%d");

  rc = c_orm_copybook_find_field(rec, "ACCT-TOKEN-RED", &f_red);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT(f_red->redefines_target == f_raw);
  ASSERT_EQ_FMT((int)f_raw->byte_offset, (int)f_red->byte_offset, "%d");
  ASSERT_EQ_FMT(8, (int)f_red->total_byte_size, "%d");

  rc = c_orm_copybook_find_field(rec, "ACCT-HDR-SPAN", &f_span);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(66, f_span->level, "%d");
  ASSERT_EQ_FMT(0, (int)f_span->byte_offset, "%d");
  ASSERT_EQ_FMT(41, (int)f_span->total_byte_size, "%d");

  /* 4 (ID) + 32 (HOLDER) + 5 (BAL) + 1 (STATUS) + 2 (REG) + 8 (RAW/RED) + 12
   * (NOTE) + 3 (FILLER) + 12 (TAGS[3]) = 79 bytes */
  ASSERT_EQ_FMT(79, (int)rec->total_byte_size, "%d");

  rc = c_orm_copybook_record_free(rec);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  PASS();
}

/**
 * @brief Tests free-format COBOL parsing with inline `REPLACING ==:TAG:== BY
 * ==LOAN==.`, scaling `P`, edited pictures, `SYNCHRONIZED`, and secondary `01`
 * records.
 * @return GREATEST test result.
 */
TEST test_copybook_parse_free_and_clauses(void) {
  static const char *free_lines[] = {
      ">>SOURCE FORMAT FREE\n",
      "REPLACING ==:TAG:== BY ==LOAN==.\n",
      "01 :TAG:-REC. *> inline comment\n",
      "   05 :TAG:-FLAG PIC X VALUE 'Y' JUSTIFIED RIGHT.\n",
      "   05 :TAG:-SYNC PIC S9(4) COMP SYNCHRONIZED.\n",
      "   05 :TAG:-SCALED PIC 999PP.\n",
      "   05 :TAG:-SMALL  PIC VP99.\n",
      "   05 :TAG:-EDITED PIC $$$,$$9.99.\n",
      "01 :TAG:-TRAILER.\n",
      "   05 :TAG:-CNT PIC 9(5).\n"};
  char free_cpy[1024];
  c_orm_cobol_record_t *rec = NULL;
  const c_orm_cobol_field_t *f_sync = NULL;
  const c_orm_cobol_field_t *f_scaled = NULL;
  const c_orm_cobol_field_t *f_small = NULL;
  const c_orm_cobol_field_t *f_edited = NULL;
  c_orm_error_t rc;

  rc = test_cpy_cpy_join_lines(free_lines,
                               sizeof(free_lines) / sizeof(free_lines[0]),
                               free_cpy, sizeof(free_cpy));
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");

  rc = c_orm_copybook_parse_string(free_cpy, C_ORM_COBOL_FORMAT_AUTO, NULL, 0,
                                   &rec);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_STR_EQ("LOAN-REC", rec->record_name);
  ASSERT_EQ_FMT(1, (int)rec->num_secondary_records, "%d");
  ASSERT_STR_EQ("LOAN-TRAILER", rec->secondary_records[0].record_name);

  rc = c_orm_copybook_find_field(rec, "LOAN-SYNC", &f_sync);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  /* Synchronized 2-byte COMP after 1-byte X aligns to offset 2 */
  ASSERT_EQ_FMT(2, (int)f_sync->byte_offset, "%d");

  rc = c_orm_copybook_find_field(rec, "LOAN-SCALED", &f_scaled);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(2, (int)f_scaled->scale_p, "%d");

  rc = c_orm_copybook_find_field(rec, "LOAN-SMALL", &f_small);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(2, (int)f_small->frac_digits, "%d");
  ASSERT_EQ_FMT(-1, (int)f_small->scale_p, "%d");

  rc = c_orm_copybook_find_field(rec, "LOAN-EDITED", &f_edited);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT((int)C_ORM_COBOL_PIC_NUMERIC_EDITED,
                (int)f_edited->pic_category, "%d");
  ASSERT_EQ_FMT(10, (int)f_edited->display_length, "%d");

  rc = c_orm_copybook_record_free(rec);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  PASS();
}

/**
 * @brief Verifies byte-for-byte IBM037 EBCDIC + big-endian `COMP` + `COMP-3` +
 * `SIGN LEADING SEPARATE` mainframe wire serialization and level-88 condition
 * checks against known z/OS COBOL byte vectors.
 * @return GREATEST test result.
 */
TEST test_copybook_wire_ebcdic_comp3_vectors(void) {
  static const char *wire_lines[] = {
      ">>SOURCE FORMAT FREE\n",
      "01 ACCT-REC.\n",
      "   05 ACCT-ID     PIC S9(9) USAGE COMP.\n",
      "   05 ACCT-NAME   PIC X(10).\n",
      "   05 ACCT-BAL    PIC S9(7)V99 USAGE COMP-3.\n",
      "   05 ACCT-LIMIT  PIC S9(7)V99 SIGN LEADING SEPARATE.\n",
      "   05 ACCT-STATUS PIC X(1).\n",
      "      88 ACTIVE-ACCT VALUE 'A'.\n",
      "      88 FROZEN-ACCT VALUE 'F'.\n",
      "      88 CLOSED-ACCT VALUE 'C'.\n",
      "   05 ACCT-MONTH  PIC 99.\n",
      "      88 VALID-MONTH VALUE 1 THRU 12.\n"};
  char wire_cpy[1024];

  /* Expected 32-byte IBM037 mainframe record:
   * [0..3]   ACCT-ID = 42 -> 0x00 0x00 0x00 0x2A
   * [4..13]  ACCT-NAME = "ALICE" + 5 EBCDIC spaces -> C1 D3 C9 C3 C5 40..40
   * [14..18] ACCT-BAL = -12345.67 -> 00 12 34 56 7D
   * [19..28] ACCT-LIMIT = +50000.25 -> '+' (0x4E) "005000025" (F0 F0 F5..)
   * [29]     ACCT-STATUS = 'A' -> 0xC1
   * [30..31] ACCT-MONTH = 11 -> F1 F1
   */
  static const unsigned char expected_ibm037[32] = {
      0x00, 0x00, 0x00, 0x2A, 0xC1, 0xD3, 0xC9, 0xC3, 0xC5, 0x40, 0x40,
      0x40, 0x40, 0x40, 0x00, 0x12, 0x34, 0x56, 0x7D, 0x4E, 0xF0, 0xF0,
      0xF5, 0xF0, 0xF0, 0xF0, 0xF0, 0xF2, 0xF5, 0xC1, 0xF1, 0xF1};

  c_orm_cobol_record_t *rec = NULL;
  TestAcctWire src;
  TestAcctWire dst;
  cdd_c_abstract_struct_t abs;
  unsigned char wire[64];
  unsigned char wire_abs[64];
  size_t packed_len = 0;
  char bal_str[32];
  char lim_str[32];
  int matched = 0;
  c_orm_error_t rc;

  rc = test_cpy_cpy_join_lines(wire_lines,
                               sizeof(wire_lines) / sizeof(wire_lines[0]),
                               wire_cpy, sizeof(wire_cpy));
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");

  rc = c_orm_copybook_parse_string(wire_cpy, C_ORM_COBOL_FORMAT_FREE, NULL, 0,
                                   &rec);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(32, (int)rec->total_byte_size, "%d");

  memset(&src, 0, sizeof(src));
  src.acct_id = 42;
  rc = C_ORM_STRCPY(src.acct_name, sizeof(src.acct_name), "ALICE");
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  rc = c_orm_decimal_from_str("-12345.67", &src.acct_bal);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  rc = c_orm_decimal_from_str("50000.25", &src.acct_limit);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  rc = C_ORM_STRCPY(src.acct_status, sizeof(src.acct_status), "A");
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  src.acct_month = 11;

  rc =
      c_orm_copybook_pack_struct(rec, &TestAcctWire_meta, &src, C_ORM_CP_IBM037,
                                 1, wire, sizeof(wire), &packed_len);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(32, (int)packed_len, "%d");
  ASSERT_EQ_FMT(0, memcmp(wire, expected_ibm037, 32), "%d");

  memset(&dst, 0, sizeof(dst));
  rc = c_orm_copybook_unpack_struct(rec, &TestAcctWire_meta, wire, packed_len,
                                    C_ORM_CP_IBM037, 1, &dst);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(42, (int)dst.acct_id, "%d");
  ASSERT_STR_EQ("ALICE", dst.acct_name);
  rc = c_orm_decimal_to_str(&dst.acct_bal, bal_str, sizeof(bal_str), NULL);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_STR_EQ("-12345.67", bal_str);
  rc = c_orm_decimal_to_str(&dst.acct_limit, lim_str, sizeof(lim_str), NULL);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_STR_EQ("50000.25", lim_str);
  ASSERT_STR_EQ("A", dst.acct_status);
  ASSERT_EQ_FMT(11, (int)dst.acct_month, "%d");

  /* Abstract struct round-trip on identical IBM037 wire bytes */
  rc = cdd_c_abstract_struct_init(&abs);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  rc = c_orm_copybook_unpack_abstract(rec, wire, packed_len, C_ORM_CP_IBM037, 1,
                                      &abs);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  rc = c_orm_copybook_pack_abstract(rec, &abs, C_ORM_CP_IBM037, 1, wire_abs,
                                    sizeof(wire_abs), &packed_len);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(0, memcmp(wire_abs, expected_ibm037, 32), "%d");
  cdd_c_abstract_struct_free(&abs);

  /* Level-88 condition checks and domain validation */
  rc = c_orm_copybook_validate_88(rec, &TestAcctWire_meta, &dst);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  rc = c_orm_copybook_check_condition(rec, &TestAcctWire_meta, &dst,
                                      "ACTIVE-ACCT", &matched);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(1, matched, "%d");
  rc = c_orm_copybook_check_condition(rec, &TestAcctWire_meta, &dst,
                                      "CLOSED-ACCT", &matched);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(0, matched, "%d");
  rc = c_orm_copybook_check_condition(rec, &TestAcctWire_meta, &dst,
                                      "NO-SUCH-COND", &matched);
  ASSERT_EQ_FMT(C_ORM_ERROR_NOT_FOUND, rc, "%d");

  /* Invalid status or month fails validate_88 */
  dst.acct_status[0] = 'Z';
  rc = c_orm_copybook_validate_88(rec, &TestAcctWire_meta, &dst);
  ASSERT_EQ_FMT(C_ORM_ERROR_VALIDATION, rc, "%d");
  dst.acct_status[0] = 'F';
  dst.acct_month = 13;
  rc = c_orm_copybook_validate_88(rec, &TestAcctWire_meta, &dst);
  ASSERT_EQ_FMT(C_ORM_ERROR_VALIDATION, rc, "%d");

  rc = c_orm_copybook_record_free(rec);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  PASS();
}

/**
 * @brief Tests complex wire marshaling across DCLGEN `49`-level `VARCHAR` &
 * `VARGRAPHIC`, `COMP-1`, `COMP-2`, `COMP-5`, `GRAPHIC`, `FOR BIT DATA`, `BLANK
 * WHEN ZERO`, and `OCCURS DEPENDING ON`.
 * @return GREATEST test result.
 */
TEST test_copybook_wire_complex_odo_and_dclgen(void) {
  static char c_mut_s0[] = "MAINFRAME WIRE";
  static char c_mut_s1[] = "DB2UTF16";
  static char c_mut_s2[] = "ABCD";

  static const char *complex_lines[] = {
      ">>SOURCE FORMAT FREE\n",
      "EXEC SQL DECLARE CUSTOMER_LEDGER TABLE (\n",
      "  CUST_SEQ BIGINT NOT NULL PRIMARY KEY,\n",
      "  CUST_RAW CHAR(4) FOR BIT DATA NOT NULL\n",
      ") END-EXEC.\n",
      "01 CUSTOMER-LEDGER.\n",
      "   05 CUST-SEQ   PIC S9(18) USAGE COMP-5.\n",
      "   05 CUST-RATE  USAGE COMP-1.\n",
      "   05 CUST-SCORE USAGE COMP-2.\n",
      "   05 CUST-NOTE.\n",
      "      49 CUST-NOTE-LEN  PIC S9(4) USAGE COMP.\n",
      "      49 CUST-NOTE-TEXT PIC X(20).\n",
      "   05 CUST-GNOTE.\n",
      "      49 CUST-GNOTE-LEN  PIC S9(4) USAGE COMP.\n",
      "      49 CUST-GNOTE-TEXT PIC G(8) USAGE DISPLAY-1.\n",
      "   05 CUST-KANJI PIC G(4) USAGE DISPLAY-1.\n",
      "   05 CUST-RAW   PIC X(4).\n",
      "   05 CUST-BWZ   PIC 9(5) BLANK WHEN ZERO.\n",
      "   05 ITEM-CNT   PIC S9(4) USAGE COMP.\n",
      "   05 ITEM-AMT   PIC S9(5)V99 USAGE COMP-3\n",
      "      OCCURS 1 TO 5 TIMES DEPENDING ON ITEM-CNT.\n"};
  char complex_cpy[2048];

  c_orm_cobol_record_t *rec = NULL;
  TestComplexWire src;
  TestComplexWire dst;
  c_orm_decimal_t items_in[3];
  unsigned char wire[256];
  size_t wire_len = 0;
  char dec_buf[32];
  int is_z = 0;
  c_orm_error_t rc;

  rc = test_cpy_cpy_join_lines(complex_lines,
                               sizeof(complex_lines) / sizeof(complex_lines[0]),
                               complex_cpy, sizeof(complex_cpy));
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");

  rc = c_orm_copybook_parse_string(complex_cpy, C_ORM_COBOL_FORMAT_FREE, NULL,
                                   0, &rec);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");

  memset(&src, 0, sizeof(src));
  src.cust_seq =
      (c_orm_int64_t)98765 * (c_orm_int64_t)100000 + (c_orm_int64_t)43210;
  src.cust_rate = 3.5f;
  src.cust_score = -42.125;
  src.cust_note = c_mut_s0;
  src.cust_gnote = c_mut_s1;
  src.cust_kanji = c_mut_s2;
  src.cust_raw[0] = 0xDE;
  src.cust_raw[1] = 0xAD;
  src.cust_raw[2] = 0xBE;
  src.cust_raw[3] = 0xEF;
  rc = c_orm_decimal_zero(0, &src.cust_bwz);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  src.item_cnt = 3;
  rc = c_orm_decimal_from_str("10.50", &items_in[0]);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  rc = c_orm_decimal_from_str("-250.75", &items_in[1]);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  rc = c_orm_decimal_from_str("999.99", &items_in[2]);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  src.item_amt.data = items_in;
  src.item_amt.length = 3;
  src.item_amt.capacity = 3;

  rc = c_orm_copybook_pack_struct(rec, &TestComplexWire_meta, &src,
                                  C_ORM_CP_IBM037, 1, wire, sizeof(wire),
                                  &wire_len);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  /* Max size includes 5 * 4 = 20 ODO bytes; active ODO count=3 trims 2 * 4 = 8
   * trailing bytes! */
  ASSERT_EQ_FMT((int)(rec->total_byte_size - 8), (int)wire_len, "%d");

  memset(&dst, 0, sizeof(dst));
  rc = c_orm_copybook_unpack_struct(rec, &TestComplexWire_meta, wire, wire_len,
                                    C_ORM_CP_IBM037, 1, &dst);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ(src.cust_seq, dst.cust_seq);
  ASSERT(dst.cust_rate > 3.49f);
  ASSERT(dst.cust_rate < 3.51f);
  ASSERT(dst.cust_score < -42.12);
  ASSERT(dst.cust_score > -42.13);
  ASSERT_STR_EQ("MAINFRAME WIRE", dst.cust_note);
  ASSERT_STR_EQ("DB2UTF16", dst.cust_gnote);
  ASSERT_STR_EQ("ABCD", dst.cust_kanji);
  ASSERT_EQ_FMT(0xDE, (int)dst.cust_raw[0], "%d");
  ASSERT_EQ_FMT(0xEF, (int)dst.cust_raw[3], "%d");
  rc = c_orm_decimal_is_zero(&dst.cust_bwz, &is_z);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(1, is_z, "%d");
  ASSERT_EQ_FMT(3, (int)dst.item_cnt, "%d");
  ASSERT_EQ_FMT(3, (int)dst.item_amt.length, "%d");

  rc = c_orm_decimal_to_str(&((c_orm_decimal_t *)dst.item_amt.data)[1], dec_buf,
                            sizeof(dec_buf), NULL);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_STR_EQ("-250.75", dec_buf);

  /* ODO out-of-range triggers C_ORM_ERROR_VALIDATION */
  src.item_cnt = 9;
  rc = c_orm_copybook_pack_struct(rec, &TestComplexWire_meta, &src,
                                  C_ORM_CP_IBM037, 1, wire, sizeof(wire),
                                  &wire_len);
  ASSERT_EQ_FMT(C_ORM_ERROR_VALIDATION, rc, "%d");

  ASSERT_EQ(C_ORM_OK, c_orm_system_free(dst.cust_note));
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(dst.cust_gnote));
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(dst.cust_kanji));
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(dst.item_amt.data));
  rc = c_orm_copybook_record_free(rec);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  PASS();
}

/**
 * @brief Tests bidirectional Copybook <-> SQL DDL / DCLGEN / C89 codegen and
 * CLI subcommands (`cpy2c`, `cpy2sql`, `sql2cpy`, `sql2c` on `.cpy`).
 * @return GREATEST test result.
 */
TEST test_copybook_bidirectional_codegen_and_cli(void) {
  static char c_mut_s3[] = "c-orm-cli";
  static char c_mut_s4[] = "cpy2c";
  static char c_mut_s5[] = "test_tmp_ledger.cpy";
  static char c_mut_s6[] = "test_cpy_out";
  static char c_mut_s7[] = "--format";
  static char c_mut_s8[] = "fixed";
  static char c_mut_s9[] = "--replacing";
  static char c_mut_s10[] = ":TAG:=GL";
  static char c_mut_s11[] = "c-orm-cli";
  static char c_mut_s12[] = "cpy2sql";
  static char c_mut_s13[] = "test_tmp_ledger.cpy";
  static char c_mut_s14[] = "test_tmp_out.sql";
  static char c_mut_s15[] = "--dialect";
  static char c_mut_s16[] = "db2";
  static char c_mut_s17[] = "--replacing";
  static char c_mut_s18[] = ":TAG:=GL";
  static char c_mut_s19[] = "c-orm-cli";
  static char c_mut_s20[] = "sql2cpy";
  static char c_mut_s21[] = "test_tmp_out.sql";
  static char c_mut_s22[] = "test_tmp_out.cpy";
  static char c_mut_s23[] = "--dclgen";
  static char c_mut_s24[] = "--format";
  static char c_mut_s25[] = "fixed";

  static const char *cpy_in_lines[] = {
      "000100 01  :TAG:-LEDGER.                                                "
      "00010000\n",
      "000200     05 :TAG:-ID      PIC S9(9) COMP.                             "
      "00020000\n",
      "000300     05 :TAG:-CODE    PIC X(8).                                   "
      "00030000\n",
      "000400     05 :TAG:-BAL     PIC S9(11)V99 COMP-3.                       "
      "00040000\n",
      "000500     05 :TAG:-STATUS  PIC X(1).                                   "
      "00050000\n",
      "000600        88 :TAG:-OPEN VALUE 'O', 'P'.                             "
      "00060000\n"};
  char cpy_in[1024];

  c_orm_cobol_replace_pair_t rep;
  c_orm_cobol_record_t *rec = NULL;
  c_orm_cobol_record_t *reparsed = NULL;
  char *db2_ddl = NULL;
  char *sqlite_ddl = NULL;
  char *dclgen_cpy = NULL;
  char *free_cpy = NULL;
  char *gen_h = NULL;
  char *gen_c = NULL;
  struct sql_table_t *tbls = NULL;
  size_t n_tbls = 0;
  c_orm_db_t *mem_db = NULL;
  c_orm_error_t rc;

  rc = test_cpy_cpy_join_lines(cpy_in_lines,
                               sizeof(cpy_in_lines) / sizeof(cpy_in_lines[0]),
                               cpy_in, sizeof(cpy_in));
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");

  rep.from_text = ":TAG:";
  rep.to_text = "GL";

  rc = c_orm_copybook_parse_string(cpy_in, C_ORM_COBOL_FORMAT_FIXED, &rep, 1,
                                   &rec);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");

  /* 1. Copybook -> Db2 DDL & SQLite DDL -> re-parse with parse_sql_ddl */
  rc = c_orm_copybook_emit_sql_ddl(rec, C_TO_SQL_DIALECT_DB2, &db2_ddl);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT(strstr(db2_ddl, "DECIMAL(13, 2)") != NULL);
  ASSERT(strstr(db2_ddl, "CHECK (GL_STATUS = 'O' OR GL_STATUS = 'P')") != NULL);

  rc = parse_sql_ddl(db2_ddl, &tbls, &n_tbls);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(1, (int)n_tbls, "%d");
  sql_table_free(&tbls[0]);
  c_orm_system_free(tbls);
  tbls = NULL;

  rc = c_orm_copybook_emit_sql_ddl(rec, C_TO_SQL_DIALECT_SQLITE, &sqlite_ddl);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  rc = c_orm_sqlite_connect(":memory:", &mem_db);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  rc = c_orm_execute_raw(mem_db, sqlite_ddl);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  rc = mem_db->vtable->disconnect(mem_db);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");

  /* 2. SQL DDL -> Fixed-format IBM Db2 DCLGEN & Free-format Copybook ->
   * re-parse */
  rc = c_orm_sql_to_copybook_emit(db2_ddl, C_ORM_COBOL_FORMAT_FIXED, 1,
                                  &dclgen_cpy);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT(strstr(dclgen_cpy, "EXEC SQL DECLARE GL_LEDGER TABLE") != NULL);
  ASSERT(strstr(dclgen_cpy, "01  DCLGL-LEDGER.") != NULL);
  ASSERT(strstr(dclgen_cpy, "01  IND-GL-LEDGER.") != NULL);

  rc = c_orm_copybook_parse_string(dclgen_cpy, C_ORM_COBOL_FORMAT_FIXED, NULL,
                                   0, &reparsed);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(1, reparsed->has_exec_sql_declare, "%d");
  rc = c_orm_copybook_record_free(reparsed);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  reparsed = NULL;

  rc = c_orm_meta_to_copybook_emit(&TestComplexWire_meta,
                                   C_ORM_COBOL_FORMAT_FREE, 1, &free_cpy);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  rc = c_orm_copybook_parse_string(free_cpy, C_ORM_COBOL_FORMAT_FREE, NULL, 0,
                                   &reparsed);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  rc = c_orm_copybook_record_free(reparsed);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");

  /* 3. CLI cpy2c, cpy2sql, sql2cpy, and sql2c (.cpy auto-detect) */
  rc = test_cpy_cpy_test_write_file("test_tmp_ledger.cpy", cpy_in);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");

  {
    char *argv_cpy2c[] = {c_mut_s3, c_mut_s4, c_mut_s5, c_mut_s6,
                          c_mut_s7, c_mut_s8, c_mut_s9, c_mut_s10};
    rc = c_orm_cli_run(8, argv_cpy2c);
    ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  }

  rc = cpy_test_read_file("test_cpy_out/Models.h", &gen_h);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  rc = cpy_test_read_file("test_cpy_out/Models.c", &gen_c);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT(strstr(gen_h, "struct Gl_ledger {") != NULL);
  ASSERT(strstr(gen_h, "Gl_ledger_is_gl_open") != NULL);
  ASSERT(strstr(gen_c, "const c_orm_table_meta_t Gl_ledger_meta") != NULL);

  {
    char *argv_cpy2sql[] = {c_mut_s11, c_mut_s12, c_mut_s13, c_mut_s14,
                            c_mut_s15, c_mut_s16, c_mut_s17, c_mut_s18};
    rc = c_orm_cli_run(8, argv_cpy2sql);
    ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  }
  {
    char *argv_sql2cpy[] = {c_mut_s19, c_mut_s20, c_mut_s21, c_mut_s22,
                            c_mut_s23, c_mut_s24, c_mut_s25};
    rc = c_orm_cli_run(7, argv_sql2cpy);
    ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  }
  /* Auto-detect .cpy via c_orm_codegen_generate */
  rc = c_orm_codegen_generate("test_tmp_out.cpy", "test_cpy_out");
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");

  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_tmp_ledger.cpy", NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_tmp_out.sql", NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_tmp_out.cpy", NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_cpy_out", NULL));

  c_orm_system_free(gen_h);
  c_orm_system_free(gen_c);
  c_orm_system_free(db2_ddl);
  c_orm_system_free(sqlite_ddl);
  c_orm_system_free(dclgen_cpy);
  c_orm_system_free(free_cpy);
  rc = c_orm_copybook_record_free(rec);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  PASS();
}

/**
 * @brief Tests malformed COBOL Copybook syntax rejection, null guards, and
 * deterministic OOM fault injection across parser and codegen paths.
 * @return GREATEST test result.
 */
TEST test_copybook_errors_and_oom(void) {
  static const char *bad_cases[] = {
      "",
      "00 BAD-LEVEL PIC X(4).",
      "50 BAD-LEVEL PIC X(4).",
      "88 ORPHAN-COND VALUE 'A'.",
      "01 REC.\n 05 FLD PIC X(2).\n 88 BAD-COND.",
      "01 REC.\n 05 FLD PIC ().",
      "01 REC.\n 05 FLD PIC 9(0).",
      "01 REC.\n 05 FLD PIC 9(40).",
      "01 REC.\n 05 A PIC X(4).\n 05 B REDEFINES NO-SUCH PIC X(4).",
      "01 REC.\n 05 A PIC X(4) OCCURS 1 TO 5 DEPENDING ON NO-SUCH.",
      "01 REC.\n 05 A PIC X(4).\n 66 R RENAMES NO-SUCH.",
      "01 REC.\n 05 A PIC X(4) VALUE 'UNCLOSED.",
      "01 REC.\n 05 A PIC X(2) VALUE X'0G'.",
      "EXEC SQL DECLARE T TABLE (ID INT)",
      ">>SOURCE FORMAT BOGUS\n01 REC.\n 05 A PIC X."};

  c_orm_cobol_record_t *rec = NULL;
  size_t i;
  int step;
  c_orm_error_t rc;

  /* Null argument guards */
  ASSERT_EQ_FMT(
      C_ORM_ERROR_NULL_POINTER,
      c_orm_copybook_parse_string(NULL, C_ORM_COBOL_FORMAT_AUTO, NULL, 0, &rec),
      "%d");
  ASSERT_EQ_FMT(
      C_ORM_ERROR_NULL_POINTER,
      c_orm_copybook_parse_file(NULL, C_ORM_COBOL_FORMAT_AUTO, NULL, 0, &rec),
      "%d");
  ASSERT_EQ_FMT(C_ORM_ERROR_IO,
                c_orm_copybook_parse_file("nonexistent_copybook_404.cpy",
                                          C_ORM_COBOL_FORMAT_AUTO, NULL, 0,
                                          &rec),
                "%d");

  for (i = 0; i < sizeof(bad_cases) / sizeof(bad_cases[0]); ++i) {
    rec = NULL;
    rc = c_orm_copybook_parse_string(bad_cases[i], C_ORM_COBOL_FORMAT_FREE,
                                     NULL, 0, &rec);
    ASSERT_EQ_FMT(C_ORM_ERROR_COPYBOOK_SYNTAX, rc, "%d");
    ASSERT(rec == NULL);
  }

  /* Deterministic OOM sweep across Copybook parser + SQL emitter */
  rc = c_orm_set_allocators(test_cpy_cpy_oom_malloc, test_cpy_cpy_oom_realloc,
                            test_cpy_cpy_oom_free);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");

  for (step = 0;; ++step) {
    char *ddl = NULL;
    rec = NULL;
    test_cpy_g_cpy_oom_countdown = step;
    rc = c_orm_copybook_parse_string("01 OOM-REC.\n"
                                     "   05 OOM-ID PIC S9(9) COMP.\n"
                                     "   05 OOM-BAL PIC S9(7)V99 COMP-3.\n"
                                     "   05 OOM-ST PIC X(1).\n"
                                     "      88 OOM-OK VALUE 'Y'.\n",
                                     C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rec);
    if (rc == C_ORM_OK) {
      rc = c_orm_copybook_emit_sql_ddl(rec, C_TO_SQL_DIALECT_DB2, &ddl);
      if (rc == C_ORM_OK) {
        c_orm_system_free(ddl);
        c_orm_copybook_record_free(rec);
        break;
      }
      c_orm_copybook_record_free(rec);
    }
    ASSERT_EQ_FMT(C_ORM_ERROR_MEMORY, rc, "%d");
    ASSERT(step < 150);
  }

  test_cpy_g_cpy_oom_countdown = -1;
  rc = c_orm_reset_allocators();
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  PASS();
}

/**
 * @brief Exhaustively exercises COBOL Copybook format detection, inline/API
 * `REPLACING`, `EXEC SQL` variations, all `PIC`/`USAGE`/`OCCURS`/`RENAMES`/
 * `88`/`77`/elementary-`01` clauses, syntax error branches, Safe CRT failures,
 * and OOM fault-injection sweeps across `c_orm_copybook.c`.
 */
TEST test_copybook_parser_exhaustive_and_oom(void) {
  static const char *const extra_bad_free[] = {
      "",
      ". .",
      "01 EMPTY-REC.",
      "99 BAD-LVL PIC X.",
      "05 ORPHAN-FLD PIC X.",
      "88 ORPHAN-COND VALUE 'A'.",
      "01",
      "01 PIC X(2).",
      "66 PIC X(2).",
      "77 PIC X(2).",
      "01 R.\n 05 A PIC.",
      "01 R.\n 05 A PIC .",
      "01 R.\n 05 A PIC",
      "9999999 BAD-BIG PIC X.",
      "01 R.\n 05 ( ).",
      "01 R.\n 05 A PIC X VALUE ALL .",
      "01 R.\n 05 G1.\n 10 G2.\n 15 BAD.",
      "01 R.\n 05 BAD-SYNC PIC X COMP SYNC.",
      "01 R.\n 05 G1.\n 10 BAD-REDEF REDEFINES NOPE PIC X.",
      "01 R.\n 05 A PIC (3)X.",
      "01 R.\n 05 A PIC X(0).",
      "01 R.\n 05 A PIC X(99999).",
      "01 R.\n 05 A PIC X().",
      "01 R.\n 05 A PIC X(2.",
      "01 R.\n 05 A PIC S(2)9.",
      "01 R.\n 05 A PIC V(2)9.",
      "01 R.\n 05 A PIC CR(2).",
      "01 R.\n 05 A PIC 9S9.",
      "01 R.\n 05 A PIC SX.",
      "01 R.\n 05 A PIC SA.",
      "01 R.\n 05 A PIC VX.",
      "01 R.\n 05 A PIC VA.",
      "01 R.\n 05 A PIC 9V9V9.",
      "01 R.\n 05 A PIC V.",
      "01 R.\n 05 A PIC P.",
      "01 R.\n 05 A PIC GX.",
      "01 R.\n 05 A PIC XG.",
      "01 R.\n 05 A PIC S$99.",
      "01 R.\n 05 A PIC 9(39).",
      "01 R.\n 05 A PIC Q.",
      "01 R.\n 05 A PIC X(2) X'0'.",
      "01 R.\n 05 A PIC X(2) X''.",
      "01 R.\n 05 A PIC X(2) X'0/'.",
      "01 R.\n 05 A PIC X(2) X'0:'.",
      "01 R.\n 05 A PIC X(2) X'G0'.",
      "01 R.\n 05 A PIC C.",
      "01 R.\n 05 A PIC D.",
      "01 R.\n 05 A PIC DA.",
      "01 R.\n 05 A PIC X(2A).",
      "01 R.\n 05 A PIC X(1)V.",
      "01 R.\n 05 A PIC A(1)V.",
      "01 R.\n 05 A PIC G(1)V.",
      "01 R.\n 05 A PIC X OCCURS /2.",
      "01 R.\n 05 A PIC X OCCURS 0 TO 0.",
      "01 R.\n 05 A PIC X.\n 66 RN RENAMES A THRU MISSING.",
      "01 R.\n 66 RN RENAMES A",
      "01 R.\n 05 A PIC X .:",
      "01 R.\n 05 A PIC X ./",
      "01 R.\n 05 A.:",
      "01 R.\n 05 X",
      "01 R.\n 05 A PIC X(2) X'0A.",
      "01 R.\n 05 A PIC X(2) 'UNCLOSED",
      "REPLACING ==UNCLOSED",
      "REPLACING ==A== NOPE ==B==\n01 R.\n 05 A PIC X.",
      "REPLACING ==A== BY NOPE\n01 R.\n 05 A PIC X.",
      "REPLACING ==A== BY ==UNCLOSED",
      "EXEC SQL DECLARE S.T TABLE (ID INT) END-EXEC\nEXEC SQL SELECT 1",
      "01 R.\n 66 RN BAD.",
      "01 R.\n 66 RN RENAMES.",
      "01 R.\n 66 RN RENAMES A THRU.",
      "01 R.\n 66 RN RENAMES A THRU B EXTRA.",
      "01 R.\n 05 B PIC X.\n 05 A PIC X.\n 66 RN RENAMES A THROUGH B.",
      "01 R.\n 05 A PIC X.\n 88.",
      "01 R.\n 05 A PIC X.\n 88 C BAD.",
      "01 R.\n 05 A PIC X.\n 88 C VALUE.",
      "01 R.\n 05 A PIC X.\n 88 C VALUE ALL",
      "01 R.\n 05 A PIC X.\n 88 C VALUE .",
      "01 R.\n 05 A PIC X.\n 88 C VALUE BADWORD.",
      "01 R.\n 05 A PIC X.\n 88 C VALUE 'A' THRU",
      "01 R.\n 05 A PIC X.\n 88 C VALUE 'A' THRU BADWORD.",
      "01 R.\n 05 A PIC X.\n 88 C VALUE 'A'",
      "01 R.\n 05 A 'STR' PIC X.",
      "01 R.\n 05 A REDEFINES.",
      "01 R.\n 05 B PIC X.\n 05 A REDEFINES B REDEFINES B PIC X.",
      "01 R.\n 05 FILLER PIC X.\n 05 A REDEFINES FILLER PIC X.",
      "01 R.\n 05 A PIC X PIC X.",
      "01 R.\n 05 A PIC S9 SIGN.",
      "01 R.\n 05 A PIC S9 SIGN IS.",
      "01 R.\n 05 A PIC S9 SIGN IS MIDDLE.",
      "01 R.\n 05 A PIC 9 BLANK.",
      "01 R.\n 05 A PIC 9 BLANK WHEN SPACES.",
      "01 R.\n 05 A PIC X VALUE",
      "01 R.\n 05 A PIC X VALUE 'A' VALUE 'B'.",
      "01 R.\n 05 A PIC X VALUE BADWORD.",
      "01 R.\n 05 A PIC X OCCURS.",
      "01 R.\n 05 A PIC X OCCURS ABC.",
      "01 R.\n 05 A PIC X OCCURS 0.",
      "01 R.\n 05 A PIC X OCCURS 1 TO.",
      "01 R.\n 05 A PIC X OCCURS 5 TO 2.",
      "01 R.\n 05 A PIC X OCCURS 1 TO ABC.",
      "01 R.\n 05 A PIC X OCCURS 2 DEPENDING.",
      "01 R.\n 05 N PIC X.\n 05 A PIC X OCCURS 1 TO 2 DEPENDING ON N.",
      "01 R.\n 05 A PIC X UNKNOWN-CLAUSE.",
      "01 R.\n 05 A PIC X",
      "01 R.\n 05 GRP PIC X.\n 10 CH PIC X.",
      "01 R.\n 05 ELEM-NO-PIC.",
      "01 R.\n 05 A PIC X COMP.",
      "01 R.\n 05 A PIC 9(19) COMP.",
      "01 R.\n 05 A PIC X COMP-3.",
      "77 BAD-77.",
      "77 BAD-77 PIC X COMP.",
      "01 R.\n 05 A PIC X.\n01 SEC-BAD.\n 05 B.",
      "01 R.\n 05 A PIC X.\n01 SEC-BAD2.\n 05 B PIC X COMP."};

  static const char *const rich_lines[] = {
      "\r\n\t  *> Leading comment and CRLF\r\n",
      "REPLACING ==:P:== BY ==acct== ==:Z:== BY ==10== .\n",
      "EXEC SQL INCLUDE SQLCA END-EXEC.\n",
      "EXEC SQL DECLARE \"PROD\".\"ACCOUNTS\" TABLE (\n",
      "  ID INTEGER NOT NULL,\n",
      "  INT_V CHAR(3),\n",
      "  GRP_C1 SMALLINT DEFAULT 0,\n",
      "  RAW_TOK CHAR(4) FOR BIT DATA,\n",
      "  UNM INT,\n",
      "  CONSTRAINT UQ_RAW UNIQUE (RAW_TOK),\n",
      "  CONSTRAINT PK_ACCTS PRIMARY KEY (ID)\n",
      ") END-EXEC.\n",
      "EXEC SQL DECLARE IGNORED_SECOND TABLE (X INT) END-EXEC\n",
      "77 ws-standalone pic s9(4) computational value -1.\n",
      "   88 ws-neg values are -9 thru -1, zero, zeros, zeroes.\n",
      "77 ws-second-77 pic x(2) values are \"ok\".\n",
      "01 :P:-rec.\n",
      "   05 :P:-id is pic is s9(9) usage is comp-4 sync left value +0.\n",
      "   05 :P:-xxx pic 9.\n",
      "   05 executing pic x.\n",
      "   05 exec-1 pic x.\n",
      "   05 exec_1 pic x.\n",
      "   05 -lead pic x.\n",
      "   05 exec pic x(2) value x\"0a\".\n",
      "   05 1st-col picture x(2) justified right value all 'a''b'; .\n",
      "   05 int pic a(3), just value space.\n",
      "   05 raw-tok pic x(4) value x'0aF91b2C'.\n",
      "   05 nat-auto pic n(2) value spaces.\n",
      "   05 nat-exp pic g(2) usage display-1.\n",
      "   05 nat-kw pic g(2) usage national.\n",
      "   05 nat-disp usage display pic g(2).\n",
      "   05 disp-exp pic x(2) usage display value low-value.\n",
      "   05 disp-lv pic x(2) value low-values.\n",
      "   05 disp-hv1 pic x(2) value high-value.\n",
      "   05 disp-hv2 pic x(2) value high-values.\n",
      "   05 bin-u pic 9(4) binary sync right.\n",
      "   05 c5-u pic s9(10) computational-5 sync.\n",
      "   05 f1-u comp-1 sync.\n",
      "   05 f1-b computational-1.\n",
      "   05 f2-u comp-2 sync.\n",
      "   05 f2-b computational-2.\n",
      "   05 c4-full pic s9(4) computational-4.\n",
      "   05 x-fld pic x.\n",
      "   05 grp-sync sync.\n",
      "      10 gs-1 pic x.\n",
      "   05 arr2 pic x occurs 2 indexed ix2 ascending arr2.\n",
      "   05 arr3 pic x occurs 2 indexed .\n",
      "   05 arr4 pic x occurs 2 ascending .\n",
      "   05 p3-a pic s9(5)v99 computational-3 value .5.\n",
      "   05 p3-b pic s9(5)v99 packed-decimal.\n",
      "   05 p-post pic 9v9p.\n",
      "   05 al-mix pic a(2)9(2).\n",
      "   05 s-tr pic s9(3) sign is trailing separate character.\n",
      "   05 s-ld pic s9(3) sign leading.\n",
      "   05 bwz1 pic 9(3) blank when zero.\n",
      "   05 bwz2 pic 9(3) blank zeros.\n",
      "   05 bwz3 pic 9(3) blank when zeroes.\n",
      "   05 ed-cr pic $**,**9.99cr.\n",
      "   05 ed-db pic +++,++9.99db.\n",
      "   05 ed-zz pic z(2)x.\n",
      "   05 g49-a.\n",
      "      49 g49-a1 pic 9(4) comp.\n",
      "      10 g49-a2 pic x(2).\n",
      "   05 g49-b.\n",
      "      49 g49-b1 pic x(2).\n",
      "      49 g49-b2 pic x(2).\n",
      "   05 g49-c.\n",
      "      49 g49-c1 pic 9v9 comp.\n",
      "      49 g49-c2 pic x(2).\n",
      "   05 g49-d.\n",
      "      49 g49-d1 pic 9(6) comp.\n",
      "      49 g49-d2 pic x(2).\n",
      "   05 g49-e.\n",
      "      49 g49-e1 pic s9(4) comp.\n",
      "      49 g49-e2 pic 9(2).\n",
      "   05 st-all pic x(2).\n",
      "      88 st-all-x value all 'X'.\n",
      "   05 ed-al pic xx/xx/00b*-\n",
      "      *> inline comment\n",
      "      .\n",
      "   05 sync-disp pic x(2) synchronized.\n",
      "   05 filler pic x(1).\n",
      "   05 pic x(2).\n",
      "   05 small-base pic x(2).\n",
      "   05 big-redef redefines small-base pic x(6).\n",
      "   05 grp-comp usage comp.\n",
      "      10 grp-c1 pic s9(4).\n",
      "      10 grp-c2 pic s9(8) sync.\n",
      "   05 vg-fld.\n",
      "      49 vg-len pic s9(4) comp-5.\n",
      "      49 vg-txt pic g(:Z:).\n",
      "   05 arr-cnt pic 9(2) comp.\n",
      "   05 arr-el pic x(2) occurs 1 to 3 depending arr-cnt\n",
      "      ascending key is arr-el descending key arr-el indexed by ix1.\n",
      "   05 st-fl pic x(2).\n",
      "      88 st-ok value 'AA' through 'ZZ' '00'.\n",
      "   66 rn-single renames small-base.\n",
      "   66 rn-span renames small-base through big-redef.\n",
      "01 solo-elem pic x(5).\n",
      "01 solo-f1 comp-1.\n",
      "01 solo-f2 comp-2.\n"};
  char rich_free[4096];

  const char *fixed_edge = "      * space-prefixed fixed comment\r\n"
                           "      / space-prefixed page eject\r\n"
                           "000100D debug line\r\n"
                           "000110d lowercase debug line\r\n"
                           "000120 >>SOURCE FORMAT FREE\r\n"
                           "01 FX-REC.\r\n"
                           ">>SOURCE FORMAT FIXED\r\n"
                           "short\r\n"
                           "000200     05 FX-STR PIC X(12) VALUE 'HELLO ''     "
                           "                         9999\r\n"
                           "000210-    'WORLD'.                                "
                           "                         9999\r\n"
                           "000220     05 FX-NUM PIC 9\r\n"
                           "000230-    (4) VALUE 12.\r\n"
                           "000235       \r\n"
                           "000240-      \r\n";

  const char *fixed_bad_ind = "000100X    01 BAD-IND.\n";
  const char *rep_non_pseudo = "REPLACING OTHER\n";
  const char *exec_Quoted_Fail =
      "EXEC SQL DECLARE \"S\".\"T\" TABLE (INVALID SYNTAX @@@) END-EXEC.\n"
      "01 R.\n 05 A PIC X.\n";
  const char *exec_String_Esc =
      "01 R.\n 05 A PIC X(6) VALUE 'A''B'.\n"
      "EXEC SQL DECLARE S.T TABLE (A CHAR(6) PRIMARY KEY) END-EXEC.\n";

  c_orm_cobol_record_t *rec = NULL;
  const c_orm_cobol_field_t *f = NULL;
  c_orm_cobol_replace_pair_t reps[2];
  FILE *tmp_fp = NULL;
  size_t i;
  int step;
  c_orm_error_t rc;

  /* 1. Null / bad arguments on find_field, record_free, replacements */
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(NULL), "%d");
  ASSERT_EQ_FMT(C_ORM_ERROR_NULL_POINTER,
                c_orm_copybook_find_field(NULL, "A", &f), "%d");
  ASSERT_EQ_FMT(C_ORM_ERROR_NULL_POINTER,
                c_orm_copybook_parse_string("01 R.\n05 A PIC X.",
                                            C_ORM_COBOL_FORMAT_FREE, NULL, 1,
                                            &rec),
                "%d");
  reps[0].from_text = NULL;
  reps[0].to_text = "X";
  ASSERT_EQ_FMT(C_ORM_ERROR_NULL_POINTER,
                c_orm_copybook_parse_string("01 R.\n05 A PIC X.",
                                            C_ORM_COBOL_FORMAT_FREE, reps, 1,
                                            &rec),
                "%d");
  reps[0].from_text = "X";
  reps[0].to_text = NULL;
  ASSERT_EQ_FMT(C_ORM_ERROR_NULL_POINTER,
                c_orm_copybook_parse_string("01 R.\n05 A PIC X.",
                                            C_ORM_COBOL_FORMAT_FREE, reps, 1,
                                            &rec),
                "%d");

  /* 2. Rich free-format + EXEC SQL + REPLACING + 77 + secondary 01 */
  ASSERT_EQ_FMT(C_ORM_OK,
                test_cpy_cpy_join_lines(
                    rich_lines, sizeof(rich_lines) / sizeof(rich_lines[0]),
                    rich_free, sizeof(rich_free)),
                "%d");
  reps[0].from_text = "";
  reps[0].to_text = "IGNORED";
  reps[1].from_text = " \t == \t :UNUSED: \t == \t ";
  reps[1].to_text = " \t == \t VAL \t == \t ";
  rc = c_orm_copybook_parse_string(rich_free, C_ORM_COBOL_FORMAT_AUTO, reps, 2,
                                   &rec);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT(rec != NULL);
  ASSERT_STR_EQ("PROD", rec->sql_schema_name);
  ASSERT_STR_EQ("ACCOUNTS", rec->sql_table_name);
  ASSERT_EQ_FMT(3, (int)rec->num_secondary_records, "%d");

  ASSERT_EQ_FMT(C_ORM_ERROR_NULL_POINTER,
                c_orm_copybook_find_field(rec, NULL, &f), "%d");
  ASSERT_EQ_FMT(C_ORM_ERROR_NULL_POINTER,
                c_orm_copybook_find_field(rec, "ID", NULL), "%d");
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_find_field(rec, "ws_standalone", &f),
                "%d");
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_find_field(rec, "grp_c1", &f), "%d");
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_find_field(rec, "f_1st_col", &f),
                "%d");
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_find_field(rec, "int_v", &f), "%d");
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_find_field(rec, "ACCT_ID", &f), "%d");
  ASSERT_EQ_FMT(1, f->sql_is_pk, "%d");
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_find_field(rec, "VG-FLD", &f), "%d");
  ASSERT_EQ_FMT(1, f->is_dclgen_varchar, "%d");
  ASSERT_EQ_FMT(1, f->is_dclgen_vargraphic, "%d");
  ASSERT_EQ_FMT(C_ORM_ERROR_NOT_FOUND,
                c_orm_copybook_find_field(rec, "~bad", &f), "%d");
  ASSERT_EQ_FMT(C_ORM_ERROR_NOT_FOUND,
                c_orm_copybook_find_field(rec, "ACCT", &f), "%d");
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");

  /* Pseudotext edge forms (==   ==, ==AB, long needle > src_len) */
  {
    c_orm_cobol_replace_pair_t edge_reps[3];
    edge_reps[0].from_text = "==   ==";
    edge_reps[0].to_text = "X";
    edge_reps[1].from_text = "==AB";
    edge_reps[1].to_text = "Y";
    edge_reps[2].from_text = "VERY_LONG_NEEDLE_EXCEEDING_COPYBOOK_LENGTH";
    edge_reps[2].to_text = "Z";
    rec = NULL;
    ASSERT_EQ_FMT(C_ORM_OK,
                  c_orm_copybook_parse_string("01 R.\n 05 A PIC X.",
                                              C_ORM_COBOL_FORMAT_FREE,
                                              edge_reps, 3, &rec),
                  "%d");
    ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");
  }

  /* Format detection, inline REPLACING without trailing dot, EXEC SQL edge
   * forms */
  {
    static const char *const auto_cases[] = {
        "\n01 R.\n 05 A PIC *.\n*",
        "01 R.",
        ">>SOURCE FORMAT FREE",
        ">>SOURCE FORMAT FIXED",
        "000100X",
        "      X",
        "000999 >>SOURCE FORMAT FREE\n01 R.\n 05 A PIC X.",
        "/00100     01 R.\n000200     05 A PIC X.",
        "000100     01 R.\n000200     05 A PIC X.\nshort",
        "000100     01 R.\n000200     05 A PIC X.\n000300*eof",
        "000100     01 R.\n000200     05 A PIC X(6) VALUE 'AB\n000210-      "
        "\n000220-    'CD'.\n",
        "000100     01 R.\n000200     05 A PIC X(6) VALUE 'AB\n000210-    "
        "CD'.\n",
        "000100     01 R.\n000200     05 A PIC X(6) VALUE 'AB\n000210     "
        "CD'.\n",
        "REPLACING",
        "REPLACING ==A==",
        "REPLACING ==A== BY",
        "REPLACING ==:K:== BY ==V==01 :K:-R.\n 05 A PIC X.",
        "01 R.\n 05 A PIC X. EXEC",
        "01 R.\n 05 A PIC X. EXEC SQL SELECT 1 END-EXEC",
        "EXEC SQL DECLARE TEND-EXEC\n01 R.\n 05 A PIC X.",
        "EXEC SQL DECLARE (A INT) END-EXEC\n01 R.\n 05 A PIC X.",
        "EXEC SQL DECLARE \"S\"X.\"T\"X TABLE (A INT) END-EXEC\n01 R.\n 05 A "
        "PIC X.",
        "EXEC SQL DECLARE S.T TABLE X END-EXEC\n01 R.\n 05 A PIC X.",
        "EXEC SQL DECLARE CUR CURSOR FOR SELECT 1 END-EXEC\n01 R.\n 05 A PIC "
        "X.",
        "EXEC SQL DECLARE T TABLE END-EXEC\n01 R.\n 05 A PIC X.",
        "EXEC SQL DECLARE T(A CHAR(1)) END-EXEC\n01 R.\n 05 A PIC X."};
    size_t ai;
    for (ai = 0; ai < sizeof(auto_cases) / sizeof(auto_cases[0]); ++ai) {
      rec = NULL;
      rc = c_orm_copybook_parse_string(auto_cases[ai], C_ORM_COBOL_FORMAT_AUTO,
                                       NULL, 0, &rec);
      if (rc == C_ORM_OK) {
        ASSERT_EQ(C_ORM_OK, c_orm_copybook_record_free(rec));
      }
    }
  }

  /* Empty string in AUTO format + >128-byte free-format line + fixed indicators
   */
  rec = NULL;
  ASSERT_EQ_FMT(
      C_ORM_ERROR_COPYBOOK_SYNTAX,
      c_orm_copybook_parse_string("", C_ORM_COBOL_FORMAT_AUTO, NULL, 0, &rec),
      "%d");
  rec = NULL;
  ASSERT_EQ_FMT(C_ORM_ERROR_COPYBOOK_SYNTAX,
                c_orm_copybook_parse_string(
                    "singleline", C_ORM_COBOL_FORMAT_AUTO, NULL, 0, &rec),
                "%d");
  rec = NULL;
  ASSERT_EQ_FMT(
      C_ORM_OK,
      c_orm_copybook_parse_string(
          "01 LONG-LINE-REC.                                                  "
          "                                                            "
          "   05 LL-F PIC X(2).",
          C_ORM_COBOL_FORMAT_AUTO, NULL, 0, &rec),
      "%d");
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");
  rec = NULL;
  ASSERT_EQ_FMT(
      C_ORM_OK,
      c_orm_copybook_parse_string(
          "/00100*comment\n000200     01 D-REC.\n000300     05 A PIC X.",
          C_ORM_COBOL_FORMAT_FIXED, NULL, 0, &rec),
      "%d");
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");
  rec = NULL;
  ASSERT_EQ_FMT(C_ORM_OK,
                c_orm_copybook_parse_string(
                    "000100     01 D-REC.\n000200     05 A PIC X.",
                    C_ORM_COBOL_FORMAT_AUTO, NULL, 0, &rec),
                "%d");
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");

  /* 3. Fixed-format continuation, directives, short lines, space-comments */
  rec = NULL;
  rc = c_orm_copybook_parse_string(fixed_edge, C_ORM_COBOL_FORMAT_AUTO, NULL, 0,
                                   &rec);
  ASSERT_EQ_FMT(C_ORM_OK, rc, "%d");
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");

  rec = NULL;
  ASSERT_EQ_FMT(C_ORM_ERROR_COPYBOOK_SYNTAX,
                c_orm_copybook_parse_string(
                    fixed_bad_ind, C_ORM_COBOL_FORMAT_FIXED, NULL, 0, &rec),
                "%d");
  ASSERT_EQ_FMT(C_ORM_ERROR_COPYBOOK_SYNTAX,
                c_orm_copybook_parse_string(
                    rep_non_pseudo, C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rec),
                "%d");

  rec = NULL;
  ASSERT_EQ_FMT(C_ORM_OK,
                c_orm_copybook_parse_string(
                    exec_Quoted_Fail, C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rec),
                "%d");
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");

  rec = NULL;
  ASSERT_EQ_FMT(C_ORM_OK,
                c_orm_copybook_parse_string(
                    exec_String_Esc, C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rec),
                "%d");
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");

  /* Standalone 77-only copybook */
  rec = NULL;
  ASSERT_EQ_FMT(C_ORM_OK,
                c_orm_copybook_parse_string("77 ONLY-77 PIC 9(4) COMP.",
                                            C_ORM_COBOL_FORMAT_FREE, NULL, 0,
                                            &rec),
                "%d");
  ASSERT_STR_EQ("STANDALONE-REC", rec->record_name);
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");

  /* EXEC SQL DECLARE followed by COBOL syntax error (cleanup frees sql_tbl) */
  rec = NULL;
  ASSERT_EQ_FMT(C_ORM_ERROR_COPYBOOK_SYNTAX,
                c_orm_copybook_parse_string(
                    "EXEC SQL DECLARE S.T TABLE (ID INT) END-EXEC.\n01 BAD.",
                    C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rec),
                "%d");

  /* Safe CRT failure on FILLER sprintf */
  c_orm_mock_safe_crt_countdown = 0;
  rec = NULL;
  ASSERT_NEQ(C_ORM_OK, c_orm_copybook_parse_string("01 R.\n 05 FILLER PIC X.",
                                                   C_ORM_COBOL_FORMAT_FREE,
                                                   NULL, 0, &rec));
  c_orm_mock_safe_crt_countdown = -1;

  /* 4. Table of malformed copybook syntax cases */
  for (i = 0; i < sizeof(extra_bad_free) / sizeof(extra_bad_free[0]); ++i) {
    rec = NULL;
    rc = c_orm_copybook_parse_string(extra_bad_free[i], C_ORM_COBOL_FORMAT_FREE,
                                     NULL, 0, &rec);
    ASSERT_EQ_FMT(C_ORM_ERROR_COPYBOOK_SYNTAX, rc, "%d");
  }

  /* 5. Multi-chunk file parse + OOM sweep across rich_free, fixed_edge,
   * 77-only, and c_orm_copybook_parse_file */
  ASSERT_EQ_FMT(C_ORM_ERROR_NULL_POINTER,
                c_orm_copybook_parse_file("tmp.cpy", C_ORM_COBOL_FORMAT_AUTO,
                                          NULL, 0, NULL),
                "%d");
  ASSERT_EQ_FMT(C_ORM_OK, C_ORM_FOPEN(&tmp_fp, "test_cpy_large_tmp.cpy", "wb"),
                "%d");
  fwrite(rich_free, 1, strlen(rich_free), tmp_fp);
  fclose(tmp_fp);

  ASSERT_EQ_FMT(C_ORM_OK,
                c_orm_set_allocators(test_cpy_cpy_oom_malloc,
                                     test_cpy_cpy_oom_realloc,
                                     test_cpy_cpy_oom_free),
                "%d");

  for (step = 0;; ++step) {
    rec = NULL;
    test_cpy_g_cpy_oom_countdown = step;
    rc = c_orm_copybook_parse_file("test_cpy_large_tmp.cpy",
                                   C_ORM_COBOL_FORMAT_AUTO, reps, 2, &rec);
    if (rc == C_ORM_OK) {
      c_orm_copybook_record_free(rec);
      break;
    }
    ASSERT_EQ_FMT(C_ORM_ERROR_MEMORY, rc, "%d");
    ASSERT(step < 5000);
  }

  for (step = 0;; ++step) {
    rec = NULL;
    test_cpy_g_cpy_oom_countdown = step;
    rc = c_orm_copybook_parse_string(
        "01 LONG-LINE-REC.                                                    "
        "                                                              "
        " 05 LL-F PIC X(2).",
        C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rec);
    if (rc == C_ORM_OK) {
      c_orm_copybook_record_free(rec);
      break;
    }
    ASSERT_EQ_FMT(C_ORM_ERROR_MEMORY, rc, "%d");
    ASSERT(step < 100);
  }

  for (step = 0;; ++step) {
    rec = NULL;
    test_cpy_g_cpy_oom_countdown = step;
    rc = c_orm_copybook_parse_string("77 ONLY-77 PIC 9(4) COMP.",
                                     C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rec);
    if (rc == C_ORM_OK) {
      c_orm_copybook_record_free(rec);
      break;
    }
    ASSERT_EQ_FMT(C_ORM_ERROR_MEMORY, rc, "%d");
    ASSERT(step < 100);
  }

  for (step = 0;; ++step) {
    rec = NULL;
    test_cpy_g_cpy_oom_countdown = step;
    rc = c_orm_copybook_parse_string(fixed_edge, C_ORM_COBOL_FORMAT_FIXED, NULL,
                                     0, &rec);
    if (rc == C_ORM_OK) {
      c_orm_copybook_record_free(rec);
      break;
    }
    ASSERT_EQ_FMT(C_ORM_ERROR_MEMORY, rc, "%d");
    ASSERT(step < 150);
  }

  /* Compact OOM sweeps for REPLACING, fixed-line sb growth, EXEC SQL quotes,
   * and 66/REDEFINES/ODO/implicit-FILLER/elementary-01/secondary-01 */
  {
    static const char *const oom_snippets[] = {
        "01 :X:-REC.\n 05 :X:-A PIC X.",
        ("000100     01 AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\n"
         "000200-    BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB.\n"
         "000300     05 C PIC X.\n"),
        ("000100     01 "
         "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA.\n"
         "000200     05 BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB PIC X.\n"),
        ("01 AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA PIC X VALUE "
         "'B'.\n"),
        ("01 AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA PIC X VALUE "
         "'B''C'.\n"),
        ("01 R.\n 05 PIC X.\n 05 A PIC 9.\n 05 B REDEFINES A PIC 9.\n"
         " 05 C PIC X OCCURS 1 TO 2 DEPENDING A.\n 66 RN RENAMES A THRU B.\n"
         "01 SOLO PIC X.\n01 SEC.\n 05 D PIC X.")};
    c_orm_cobol_replace_pair_t long_rep;
    size_t si;
    long_rep.from_text = ":X:";
    long_rep.to_text =
        "LLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLL";
    for (si = 0; si < sizeof(oom_snippets) / sizeof(oom_snippets[0]); ++si) {
      for (step = 0;; ++step) {
        rec = NULL;
        test_cpy_g_cpy_oom_countdown = step;
        rc = c_orm_copybook_parse_string(
            oom_snippets[si], C_ORM_COBOL_FORMAT_AUTO,
            (si == 0) ? &long_rep : NULL, (si == 0) ? 1 : 0, &rec);
        if (rc == C_ORM_OK) {
          ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");
          break;
        }
        ASSERT_EQ_FMT(C_ORM_ERROR_MEMORY, rc, "%d");
        ASSERT(step < 200);
      }
    }
  }

  for (step = 0;; ++step) {
    rec = NULL;
    test_cpy_g_cpy_oom_countdown = step;
    rc = c_orm_copybook_parse_string(
        "EXEC SQL DECLARE T TABLE (ID INT PRIMARY KEY) END-EXEC.\n"
        "01 R.\n  05 ID PIC 9(4).\n",
        C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rec);
    test_cpy_g_cpy_oom_countdown = -1;
    if (rc == C_ORM_OK) {
      ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");
      break;
    }
    ASSERT_EQ_FMT(C_ORM_ERROR_MEMORY, rc, "%d");
    ASSERT(step < 100);
  }

  test_cpy_g_cpy_oom_countdown = -1;
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_reset_allocators(), "%d");

  rec = NULL;
  ASSERT_EQ_FMT(C_ORM_ERROR_COPYBOOK_SYNTAX,
                c_orm_copybook_parse_string("'STR'.", C_ORM_COBOL_FORMAT_FREE,
                                            NULL, 0, &rec),
                "%d");

  rec = NULL;
  ASSERT_EQ_FMT(
      C_ORM_OK,
      c_orm_copybook_parse_string(
          "EXEC SQL DECLARE T TABLE (123) END-EXEC.\n01 R.\n 05 ID PIC 9.\n",
          C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rec),
      "%d");
  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");

  rec = NULL;
  c_orm_mock_string_builder_get_fail = 2;
  ASSERT_NEQ(C_ORM_OK,
             c_orm_copybook_parse_string(
                 "REPLACING ==:X:== BY ==Y==.\n01 :X:-R. 05 :X:-F PIC X.",
                 C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rec));
  c_orm_mock_string_builder_get_fail = 0;

  for (step = 0;; ++step) {
    rec = NULL;
    c_orm_mock_string_builder_append_countdown = step;
    rc = c_orm_copybook_parse_string(
        "EXEC SQL DECLARE T TABLE (ID INT) END-EXEC.\n01 R.\n 05 ID PIC 9.\n",
        C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rec);
    c_orm_mock_string_builder_append_countdown = -1;
    if (rc == C_ORM_OK) {
      ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");
      break;
    }
    ASSERT_NEQ(C_ORM_OK, rc);
    ASSERT(step < 200);
  }

  for (step = 1; step <= 4; ++step) {
    rec = NULL;
    c_orm_mock_string_builder_get_fail = step;
    rc = c_orm_copybook_parse_string("01 :P:-R. 05 :P:-F PIC X.",
                                     C_ORM_COBOL_FORMAT_FREE, reps, 1, &rec);
    c_orm_mock_string_builder_get_fail = 0;
    if (rec) {
      ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");
    }

    rec = NULL;
    c_orm_mock_string_builder_get_fail = step;
    rc = c_orm_copybook_parse_string(
        "EXEC SQL DECLARE T TABLE (ID INT) END-EXEC.\n01 R.\n 05 ID PIC 9.\n",
        C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rec);
    c_orm_mock_string_builder_get_fail = 0;
    if (rec) {
      ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");
    }

    rec = NULL;
    c_orm_mock_string_builder_get_fail = step;
    rc = c_orm_copybook_parse_string("01 R. 05 F PIC X VALUE 'A'.",
                                     C_ORM_COBOL_FORMAT_FREE, NULL, 0, &rec);
    c_orm_mock_string_builder_get_fail = 0;
    if (rec) {
      ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");
    }
  }

  rec = NULL;
  c_orm_mock_string_builder_get_fail = 1;
  ASSERT_NEQ(C_ORM_OK,
             c_orm_copybook_parse_file("test_cpy_large_tmp.cpy",
                                       C_ORM_COBOL_FORMAT_AUTO, NULL, 0, &rec));
  c_orm_mock_string_builder_get_fail = 0;

  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_cpy_large_tmp.cpy", NULL));
  PASS();
}

/**
 * @brief Suite registration for COBOL Copybook parser, wire, and codegen tests.
 * @param copybook_suite Suite runner function name.
 */
SUITE(copybook_suite) {
  RUN_TEST(test_copybook_parse_fixed_and_dclgen);
  RUN_TEST(test_copybook_parse_free_and_clauses);
  RUN_TEST(test_copybook_wire_ebcdic_comp3_vectors);
  RUN_TEST(test_copybook_wire_complex_odo_and_dclgen);
  RUN_TEST(test_copybook_bidirectional_codegen_and_cli);
  RUN_TEST(test_copybook_errors_and_oom);
  RUN_TEST(test_copybook_parser_exhaustive_and_oom);
  RUN_TEST(test_copybook_wire_exhaustive_and_oom);
  RUN_TEST(test_copybook_codegen_and_cli_exhaustive);
}
