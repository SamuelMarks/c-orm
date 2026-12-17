/**
 * @file test_copybook_wire_exhaust.c
 * @brief Exhaustive COBOL Copybook binary wire pack/unpack, Level-88, and OOM
 * fault-injection tests.
 */

/* clang-format off */
#include "test_copybook_common.h"
/* clang-format on */

/**
 * @brief Exhaustive C89 host struct covering nullable pointers, heap strings/
 * blobs, fixed buffers, booleans, floats, decimals, and ODO arrays.
 */
typedef struct TestWireExhaust {
  /** @brief Nullable int32 pointer. */
  int32_t *p_i32;
  /** @brief Nullable int64 pointer. */
  c_orm_int64_t *p_i64;
  /** @brief Nullable bool pointer. */
  unsigned char *p_b;
  /** @brief Non-null bool byte. */
  unsigned char b_val;
  /** @brief Nullable float pointer. */
  float *p_f32;
  /** @brief Nullable double pointer. */
  double *p_f64;
  /** @brief Nullable decimal pointer. */
  c_orm_decimal_t *p_dec;
  /** @brief Heap string pointer (`C_ORM_TYPE_STRING`). */
  char *s_heap;
  /** @brief Heap string via `CHAR_FIXED` with `fixed_length == 0`. */
  char *s_cf0;
  /** @brief Fixed char buffer (`CHAR_FIXED` with `fixed_length == 4`). */
  char s_cf4[5];
  /** @brief Heap blob (`C_ORM_TYPE_BLOB`). */
  c_orm_blob_t bl_heap;
  /** @brief Heap blob via `BINARY_FIXED` with `fixed_length == 0`. */
  c_orm_blob_t bl_bf0;
  /** @brief Fixed binary buffer (`BINARY_FIXED` with `fixed_length == 4`). */
  unsigned char bl_bf4[4];
  /** @brief Non-null int32 scalar. */
  int32_t v_i32;
  /** @brief Non-null int64 scalar. */
  c_orm_int64_t v_i64;
  /** @brief Non-null float scalar. */
  float v_f32;
  /** @brief Non-null double scalar. */
  double v_f64;
  /** @brief Non-null decimal scalar. */
  c_orm_decimal_t v_dec;
  /** @brief ODO count (`0..3`). */
  int32_t odo_cnt;
  /** @brief ODO array of `int32_t`. */
  c_orm_cobol_odo_array_t arr_i32;
  /** @brief ODO array of `c_orm_int64_t`. */
  c_orm_cobol_odo_array_t arr_i64;
  /** @brief ODO array of `c_orm_decimal_t` (fractional non-COMP-3). */
  c_orm_cobol_odo_array_t arr_dec_z;
  /** @brief ODO array of `c_orm_decimal_t` (>18 digits). */
  c_orm_cobol_odo_array_t arr_dec_big;
  /** @brief ODO array of `char *`. */
  c_orm_cobol_odo_array_t arr_str;
  /** @brief Indexed OCCURS element 1. */
  int32_t idx_1;
  /** @brief Indexed OCCURS element 2. */
  int32_t idx_2;
  /** @brief Unknown-type placeholder. */
  int32_t unk_val;
} TestWireExhaust;

/**
 * @brief Exhaustively exercises `c_orm_copybook_wire.c` across nullable/heap
 * column types, cross-type coercions, `FILLER`, `REDEFINES`, `66`, `OCCURS`/
 * `ODO` arrays, `COMP-1`/`COMP-2`/`GRAPHIC`/`VARGRAPHIC` endianness, abstract
 * structs, level-`88` evaluation, Safe CRT errors, and OOM sweeps.
 */
enum greatest_test_res test_copybook_wire_exhaustive_and_oom(void) {
  static char c_mut_s26[] = "HELLO";
  static char c_mut_s27[] = "G";
  static char c_mut_s28[] = "25";
  static char c_mut_s29[] = "TOOLONG_FOR_BIT";
  static unsigned char c_mut_s30[] = "123456";
  static char c_mut_s31[] = "TOO_LONG_GRAPHIC";
  static char c_mut_s32[] = "\xFF\xFF";
  static char c_mut_s33[] = "TOO_LONG_VG";
  static char c_mut_s34[] = "\xFF";
  static char c_mut_s35[] = "TOO_LONG_VC";
  static char c_mut_s36[] = "\xFF";
  static char c_mut_s37[] = "HI";
  static char c_mut_s38[] = "42";
  static char c_mut_s39[] = "BC  ";
  static char c_mut_s40[] = "3";
  static char c_mut_s41[] = "B";
  static char c_mut_s42[] = "DZZZ";
  static char c_mut_s43[] = "OK";
  static char c_mut_s44[] = "NOT_A_NUM";
  static char c_mut_s45[] = "42";
  static char c_mut_s46[] = "AB";
  static char c_mut_s47[] = "BAD";
  static char c_mut_s48[] = "   ";
  static char c_mut_s49[] = "BAD";
  static unsigned char c_mut_s50[] = "XY";
  static char c_mut_s51[] = "5";
  static char c_mut_s52[] = "5";
  static char c_mut_s53[] = "BAD";
  static char c_mut_s54[] = "999999.99";
  static char c_mut_s55[] = "BAD";
  static char c_mut_s56[] = "99999999999999999999";
  static char c_mut_s57[] = "Y";
  static char c_mut_s58[] = "X";
  static char c_mut_s59[] = "x";
  static char c_mut_s60[] = "X";
  static char c_mut_s61[] = "MISSING_ODO";
  static char c_mut_s62[] = "CNT";
  static char c_mut_s63[] = "cnt";
  static char c_mut_s64[] = "CNT";
  static char c_mut_s65[] = "CNT";
  static char c_mut_s66[] = "G";
  static char c_mut_s67[] = "g";
  static char c_mut_s68[] = "G";

  static const char *const wire_lines[] = {
      "EXEC SQL DECLARE T TABLE (\n",
      "  F_BIT CHAR(4) FOR BIT DATA,\n",
      "  F_BLOB CHAR(4) FOR BIT DATA\n",
      ") END-EXEC.\n",
      "01 W-REC.\n",
      "   05 FILLER PIC X(2) VALUE LOW-VALUES.\n",
      "   05 FILLER PIC X(2) VALUE HIGH-VALUES.\n",
      "   05 FILLER PIC X(2) VALUE 'XY'.\n",
      "   05 FILLER PIC 9(2) VALUE ZEROS.\n",
      "   05 FILLER PIC X(2).\n",
      "   05 P-I32 PIC S9(4) COMP VALUE 12.\n",
      "   05 P-I64 PIC S9(12) COMP.\n",
      "   05 P-B PIC 9.\n",
      "   05 B-VAL PIC X.\n",
      "   05 P-F32 COMP-1.\n",
      "   05 P-F64 COMP-2.\n",
      "   05 P-DEC PIC S9(4)V99 COMP VALUE 12.34.\n",
      "   05 S-HEAP.\n",
      "      49 S-HEAP-LEN PIC S9(4) COMP-5.\n",
      "      49 S-HEAP-TXT PIC X(8).\n",
      "   05 S-CF0.\n",
      "      49 S-CF0-LEN PIC S9(4) COMP-5.\n",
      "      49 S-CF0-TXT PIC G(4) USAGE DISPLAY-1.\n",
      "   05 S-CF4 PIC X(4) VALUE 'DEF4'.\n",
      "   05 F-BIT PIC X(4).\n",
      "   05 F-BLOB PIC X(4).\n",
      "   05 V-GR PIC G(4) USAGE DISPLAY-1 VALUE 'AB'.\n",
      "   05 V-BWZ PIC 9(4) BLANK WHEN ZERO.\n",
      "   05 V-UNSIGNED PIC 9(4) COMP.\n",
      "   05 V-LONGDEC PIC 9(20).\n",
      "   05 BASE-GRP.\n",
      "      10 BG-X PIC X(4).\n",
      "   05 REDEF-GRP REDEFINES BASE-GRP.\n",
      "      10 RG-Y PIC X(4).\n",
      "   66 RN-W RENAMES P-I32.\n",
      "   05 GRP-OCC OCCURS 2 TIMES.\n",
      "      10 GO-A PIC 9(2).\n",
      "   05 IDX PIC 9(2) OCCURS 2 TIMES.\n",
      "   05 SCALAR-OCC PIC 9(2) OCCURS 2 TIMES.\n",
      "   05 COND-GRP.\n",
      "      10 C-STR PIC X(4).\n",
      "         88 C-STR-RNG VALUE 'BA' THRU 'DZ' 'OK'.\n",
      "      10 C-NUM PIC S9(3).\n",
      "         88 C-NUM-EX VALUE 42, 100 THRU 'BAD', 1 THRU 5.\n",
      "      10 C-UNMAPPED PIC X(2).\n",
      "         88 C-UNM-OK VALUE 'AA'.\n",
      "   05 ARR-I32 PIC S9(4) COMP OCCURS 2 TIMES.\n",
      "   05 ARR-I64 PIC S9(12) COMP OCCURS 2 TIMES.\n",
      "   05 ARR-DEC-Z PIC S9(3)V99 OCCURS 2 TIMES.\n",
      "   05 ARR-DEC-BIG PIC 9(19) OCCURS 2 TIMES.\n",
      "   05 ODO-CNT PIC S9(4) COMP.\n",
      "   05 ARR-STR PIC X(3) OCCURS 0 TO 2 DEPENDING ON ODO-CNT.\n"};
  char wire_cpy[4096];
  c_orm_cobol_record_t *rec = NULL;
  unsigned char raw[512];
  size_t raw_len = 0;
  int step;
  c_orm_error_t rc;

  ASSERT_EQ_FMT(C_ORM_OK,
                test_cpy_cpy_join_lines(
                    wire_lines, sizeof(wire_lines) / sizeof(wire_lines[0]),
                    wire_cpy, sizeof(wire_cpy)),
                "%d");
  ASSERT_EQ_FMT(C_ORM_OK,
                c_orm_copybook_parse_string(wire_cpy, C_ORM_COBOL_FORMAT_FREE,
                                            NULL, 0, &rec),
                "%d");

  /* 1. NULL argument guards across all 6 public wire functions */
  {
    c_orm_table_meta_t dummy_m;
    TestWireExhaust dummy_s;
    cdd_c_abstract_struct_t dummy_a;
    int mflag = 0;
    memset(&dummy_m, 0, sizeof(dummy_m));
    memset(&dummy_s, 0, sizeof(dummy_s));
    memset(&dummy_a, 0, sizeof(dummy_a));

    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_pack_struct(NULL, &dummy_m, &dummy_s,
                                         C_ORM_CP_UTF8, 0, raw, sizeof(raw),
                                         NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_pack_struct(rec, NULL, &dummy_s, C_ORM_CP_UTF8, 0,
                                         raw, sizeof(raw), NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_pack_struct(rec, &dummy_m, NULL, C_ORM_CP_UTF8, 0,
                                         raw, sizeof(raw), NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_pack_struct(rec, &dummy_m, &dummy_s, C_ORM_CP_UTF8,
                                         0, NULL, sizeof(raw), NULL));

    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_pack_abstract(NULL, &dummy_a, C_ORM_CP_UTF8, 0,
                                           raw, sizeof(raw), NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_pack_abstract(rec, NULL, C_ORM_CP_UTF8, 0, raw,
                                           sizeof(raw), NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_pack_abstract(rec, &dummy_a, C_ORM_CP_UTF8, 0,
                                           NULL, sizeof(raw), NULL));

    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_unpack_struct(NULL, &dummy_m, raw, sizeof(raw),
                                           C_ORM_CP_UTF8, 0, &dummy_s));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_unpack_struct(rec, NULL, raw, sizeof(raw),
                                           C_ORM_CP_UTF8, 0, &dummy_s));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_unpack_struct(rec, &dummy_m, NULL, sizeof(raw),
                                           C_ORM_CP_UTF8, 0, &dummy_s));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_unpack_struct(rec, &dummy_m, raw, sizeof(raw),
                                           C_ORM_CP_UTF8, 0, NULL));

    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_unpack_abstract(NULL, raw, sizeof(raw),
                                             C_ORM_CP_UTF8, 0, &dummy_a));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_unpack_abstract(rec, NULL, sizeof(raw),
                                             C_ORM_CP_UTF8, 0, &dummy_a));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_unpack_abstract(rec, raw, sizeof(raw),
                                             C_ORM_CP_UTF8, 0, NULL));

    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_validate_88(NULL, &dummy_m, &dummy_s));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_validate_88(rec, NULL, &dummy_s));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_validate_88(rec, &dummy_m, NULL));

    ASSERT_EQ(
        C_ORM_ERROR_NULL_POINTER,
        c_orm_copybook_check_condition(NULL, &dummy_m, &dummy_s, "X", &mflag));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_check_condition(rec, NULL, &dummy_s, "X", &mflag));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_copybook_check_condition(rec, &dummy_m, NULL, "X", &mflag));
    ASSERT_EQ(
        C_ORM_ERROR_NULL_POINTER,
        c_orm_copybook_check_condition(rec, &dummy_m, &dummy_s, NULL, &mflag));
    ASSERT_EQ(
        C_ORM_ERROR_NULL_POINTER,
        c_orm_copybook_check_condition(rec, &dummy_m, &dummy_s, "X", NULL));

    /* Empty meta (columns == NULL) pack & unpack with odo_cnt == 0 */
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_pack_struct(rec, &dummy_m, &dummy_s,
                                                   C_ORM_CP_IBM037, 0, raw,
                                                   sizeof(raw), NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_unpack_struct(
                            rec, &dummy_m, raw, rec->total_byte_size,
                            C_ORM_CP_IBM037, 0, &dummy_s));
  }

  /* 2. Full nullable + heap + ODO array + native/BE pack & unpack round-trips
   */
  {
    int32_t v32 = 42;
    c_orm_int64_t v64 = ((c_orm_int64_t)12345 * 1000000) + 678901;
    unsigned char vb0 = 0;
    unsigned char vb1 = 1;
    float vf = 2.5f;
    double vd = -8.25;
    c_orm_decimal_t vdec;
    int32_t i32_elems[2] = {-5, 99};
    c_orm_int64_t i64_elems[2];
    c_orm_decimal_t decz_elems[2];
    c_orm_decimal_t decb_elems[2];
    const char *str_elems[2] = {"A1", NULL};
    unsigned char b4_bytes[4] = {0x01, 0x00, 0xFE, 0x7F};
    TestWireExhaust src_s;
    TestWireExhaust dst_s;
    c_orm_column_meta_t cols[26];
    c_orm_table_meta_t meta;
    size_t k;

    i64_elems[0] = (c_orm_int64_t)10000 * 1000000;
    i64_elems[1] = -((c_orm_int64_t)20000 * 1000000);

    c_orm_decimal_from_str("-34.56", &vdec);
    c_orm_decimal_from_str("12.34", &decz_elems[0]);
    c_orm_decimal_from_str("-5.60", &decz_elems[1]);
    c_orm_decimal_from_str("1234567890123456789", &decb_elems[0]);
    c_orm_decimal_from_str("9876543210987654321", &decb_elems[1]);

    memset(cols, 0, sizeof(cols));
    /* col 0 intentionally has NULL name to cover wire_ident_eq(!a) */
    cols[0].name = NULL;
    cols[0].type = (c_orm_type_t)99;
    cols[0].offset = offsetof(TestWireExhaust, unk_val);
    cols[1].name = "~unmatched";
    cols[1].type = (c_orm_type_t)99;
    cols[1].offset = offsetof(TestWireExhaust, unk_val);
    cols[2].name = "P-I32";
    cols[2].type = C_ORM_TYPE_INT32;
    cols[2].is_nullable = true;
    cols[2].offset = offsetof(TestWireExhaust, p_i32);
    cols[3].name = "p_i64";
    cols[3].type = C_ORM_TYPE_INT64;
    cols[3].is_nullable = true;
    cols[3].offset = offsetof(TestWireExhaust, p_i64);
    cols[4].name = "p_b";
    cols[4].type = C_ORM_TYPE_BOOL;
    cols[4].is_nullable = true;
    cols[4].offset = offsetof(TestWireExhaust, p_b);
    cols[5].name = "b_val";
    cols[5].type = C_ORM_TYPE_BOOL;
    cols[5].offset = offsetof(TestWireExhaust, b_val);
    cols[6].name = "p_f32";
    cols[6].type = C_ORM_TYPE_FLOAT;
    cols[6].is_nullable = true;
    cols[6].offset = offsetof(TestWireExhaust, p_f32);
    cols[7].name = "p_f64";
    cols[7].type = C_ORM_TYPE_DOUBLE;
    cols[7].is_nullable = true;
    cols[7].offset = offsetof(TestWireExhaust, p_f64);
    cols[8].name = "p_dec";
    cols[8].type = C_ORM_TYPE_DECIMAL;
    cols[8].is_nullable = true;
    cols[8].offset = offsetof(TestWireExhaust, p_dec);
    cols[9].name = "s_heap";
    cols[9].type = C_ORM_TYPE_STRING;
    cols[9].offset = offsetof(TestWireExhaust, s_heap);
    cols[10].name = "s_cf0";
    cols[10].type = C_ORM_TYPE_CHAR_FIXED;
    cols[10].fixed_length = 0;
    cols[10].offset = offsetof(TestWireExhaust, s_cf0);
    cols[11].name = "s_cf4";
    cols[11].type = C_ORM_TYPE_CHAR_FIXED;
    cols[11].fixed_length = 4;
    cols[11].offset = offsetof(TestWireExhaust, s_cf4);
    cols[12].name = "f_bit";
    cols[12].type = C_ORM_TYPE_BINARY_FIXED;
    cols[12].fixed_length = 0;
    cols[12].offset = offsetof(TestWireExhaust, bl_bf0);
    cols[13].name = "f_blob";
    cols[13].type = C_ORM_TYPE_BLOB;
    cols[13].offset = offsetof(TestWireExhaust, bl_heap);
    cols[14].name = "v_gr";
    cols[14].type = C_ORM_TYPE_STRING;
    cols[14].offset = offsetof(TestWireExhaust, s_cf0);
    cols[15].name = "v_bwz";
    cols[15].type = C_ORM_TYPE_INT32;
    cols[15].offset = offsetof(TestWireExhaust, v_i32);
    cols[16].name = "v_unsigned";
    cols[16].type = C_ORM_TYPE_INT64;
    cols[16].offset = offsetof(TestWireExhaust, v_i64);
    cols[17].name = "rg_y";
    cols[17].type = C_ORM_TYPE_CHAR_FIXED;
    cols[17].fixed_length = 4;
    cols[17].offset = offsetof(TestWireExhaust, s_cf4);
    cols[18].name = "idx_1";
    cols[18].type = C_ORM_TYPE_INT32;
    cols[18].offset = offsetof(TestWireExhaust, idx_1);
    cols[19].name = "idx_2";
    cols[19].type = C_ORM_TYPE_INT32;
    cols[19].offset = offsetof(TestWireExhaust, idx_2);
    cols[20].name = "scalar_occ";
    cols[20].type = C_ORM_TYPE_INT32;
    cols[20].offset = offsetof(TestWireExhaust, v_i32);
    cols[21].name = "odo_cnt";
    cols[21].type = C_ORM_TYPE_INT32;
    cols[21].offset = offsetof(TestWireExhaust, odo_cnt);
    cols[22].name = "arr_i32";
    cols[22].type = C_ORM_TYPE_ARRAY;
    cols[22].offset = offsetof(TestWireExhaust, arr_i32);
    cols[23].name = "arr_i64";
    cols[23].type = C_ORM_TYPE_ARRAY;
    cols[23].offset = offsetof(TestWireExhaust, arr_i64);
    cols[24].name = "arr_dec_z";
    cols[24].type = C_ORM_TYPE_ARRAY;
    cols[24].offset = offsetof(TestWireExhaust, arr_dec_z);
    cols[25].name = "arr_str";
    cols[25].type = C_ORM_TYPE_ARRAY;
    cols[25].offset = offsetof(TestWireExhaust, arr_str);

    memset(&meta, 0, sizeof(meta));
    meta.name = "W_REC";
    meta.columns = cols;
    meta.num_columns = 26;
    meta.struct_size = sizeof(TestWireExhaust);

    /* 2a. Pack with ALL nullable pointers == NULL and odo_cnt == 0 */
    memset(&src_s, 0, sizeof(src_s));
    ASSERT_EQ(C_ORM_OK,
              c_orm_copybook_pack_struct(rec, &meta, &src_s, C_ORM_CP_UTF8, 0,
                                         raw, sizeof(raw), &raw_len));
    memset(&dst_s, 0, sizeof(dst_s));
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_unpack_struct(rec, &meta, raw, raw_len,
                                                     C_ORM_CP_UTF8, 0, &dst_s));

    /* 2b. Pack with ALL nullable pointers populated, odo_cnt == 2, native & BE
     */
    src_s.p_i32 = &v32;
    src_s.p_i64 = &v64;
    src_s.p_b = &vb1;
    src_s.b_val = 1;
    src_s.p_f32 = &vf;
    src_s.p_f64 = &vd;
    src_s.p_dec = &vdec;
    src_s.s_heap = c_mut_s26;
    src_s.s_cf0 = c_mut_s27;
    memcpy(src_s.s_cf4, "REDF", 5);
    src_s.bl_bf0.data = b4_bytes;
    src_s.bl_bf0.size = 4;
    src_s.bl_heap.data = b4_bytes;
    src_s.bl_heap.size = 4;
    src_s.v_i32 = 15;
    src_s.v_i64 = 77;
    src_s.idx_1 = 11;
    src_s.idx_2 = 22;
    src_s.odo_cnt = 2;
    src_s.arr_i32.data = i32_elems;
    src_s.arr_i32.length = 2;
    src_s.arr_i64.data = i64_elems;
    src_s.arr_i64.length = 2;
    src_s.arr_dec_z.data = decz_elems;
    src_s.arr_dec_z.length = 2;
    src_s.arr_str.data = (void *)str_elems;
    src_s.arr_str.length = 2;

    for (step = 0; step <= 1; ++step) {
      ASSERT_EQ(C_ORM_OK,
                c_orm_copybook_pack_struct(rec, &meta, &src_s, C_ORM_CP_UTF8,
                                           step, raw, sizeof(raw), &raw_len));
      /* Unpack TWICE into dst_s so both hp==NULL and hp!=NULL (overwrite/free)
       * paths execute! */
      ASSERT_EQ(C_ORM_OK,
                c_orm_copybook_unpack_struct(rec, &meta, raw, raw_len,
                                             C_ORM_CP_UTF8, step, &dst_s));
      ASSERT_EQ(C_ORM_OK,
                c_orm_copybook_unpack_struct(rec, &meta, raw, raw_len,
                                             C_ORM_CP_UTF8, step, &dst_s));
      for (k = 0; k < dst_s.arr_str.length; ++k) {
        ASSERT_EQ(C_ORM_OK,
                  c_orm_system_free(((char **)dst_s.arr_str.data)[k]));
        ((char **)dst_s.arr_str.data)[k] = NULL;
      }
    }

    /* Also exercise vb0 == 0 and b_val == 0 */
    src_s.p_b = &vb0;
    src_s.b_val = 0;
    ASSERT_EQ(C_ORM_OK,
              c_orm_copybook_pack_struct(rec, &meta, &src_s, C_ORM_CP_UTF8, 0,
                                         raw, sizeof(raw), &raw_len));
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_unpack_struct(rec, &meta, raw, raw_len,
                                                     C_ORM_CP_UTF8, 0, &dst_s));
    for (k = 0; k < dst_s.arr_str.length; ++k) {
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(((char **)dst_s.arr_str.data)[k]));
      ((char **)dst_s.arr_str.data)[k] = NULL;
    }

    /* Unsigned COMP negative overflow */
    src_s.v_i64 = -1;
    ASSERT_EQ(C_ORM_ERROR_DECIMAL_OVERFLOW,
              c_orm_copybook_pack_struct(rec, &meta, &src_s, C_ORM_CP_UTF8, 0,
                                         raw, sizeof(raw), &raw_len));
    src_s.v_i64 = 77;

    /* ODO out of range (< min or > max) */
    src_s.odo_cnt = -1;
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_copybook_pack_struct(rec, &meta, &src_s, C_ORM_CP_UTF8, 0,
                                         raw, sizeof(raw), &raw_len));
    src_s.odo_cnt = 99;
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_copybook_pack_struct(rec, &meta, &src_s, C_ORM_CP_UTF8, 0,
                                         raw, sizeof(raw), &raw_len));
    src_s.odo_cnt = 1;

    /* Safe CRT sweeps across pack_struct and unpack_struct */
    ASSERT_EQ(C_ORM_OK,
              c_orm_copybook_pack_struct(rec, &meta, &src_s, C_ORM_CP_UTF8, 0,
                                         raw, sizeof(raw), &raw_len));
    for (step = 0; step < 6; ++step) {
      c_orm_mock_safe_crt_countdown = step;
      rc = c_orm_copybook_pack_struct(rec, &meta, &src_s, C_ORM_CP_UTF8, 0, raw,
                                      sizeof(raw), &raw_len);
      ASSERT_NEQ((c_orm_error_t)-999, rc);
      c_orm_mock_safe_crt_countdown = -1;
    }
    for (step = 0; step < 6; ++step) {
      c_orm_mock_safe_crt_countdown = step;
      rc = c_orm_copybook_unpack_struct(rec, &meta, raw, raw_len, C_ORM_CP_UTF8,
                                        0, &dst_s);
      ASSERT_NEQ((c_orm_error_t)-999, rc);
      c_orm_mock_safe_crt_countdown = -1;
    }
    ASSERT(dst_s.arr_str.data == NULL);
    ASSERT_EQ(C_ORM_OK,
              c_orm_copybook_pack_struct(rec, &meta, &src_s, C_ORM_CP_UTF8, 0,
                                         raw, sizeof(raw), &raw_len));
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_unpack_struct(rec, &meta, raw, raw_len,
                                                     C_ORM_CP_UTF8, 0, &dst_s));
    /* Re-unpack over populated arr_str to verify inner string cleanup */
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_unpack_struct(rec, &meta, raw, raw_len,
                                                     C_ORM_CP_UTF8, 0, &dst_s));

    /* Cleanup dst_s heap pointers */
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(dst_s.p_i32));
    c_orm_system_free(dst_s.p_i64);
    c_orm_system_free(dst_s.p_b);
    c_orm_system_free(dst_s.p_f32);
    c_orm_system_free(dst_s.p_f64);
    c_orm_system_free(dst_s.p_dec);
    c_orm_system_free(dst_s.s_heap);
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(dst_s.s_cf0));
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(dst_s.bl_bf0.data));
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(dst_s.bl_heap.data));
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(dst_s.arr_i32.data));
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(dst_s.arr_i64.data));
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(dst_s.arr_dec_z.data));
    ASSERT(dst_s.arr_str.data != NULL);
    for (k = 0; k < dst_s.arr_str.length; ++k) {
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(((char **)dst_s.arr_str.data)[k]));
    }
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(dst_s.arr_str.data));
  }

  /* 3. Cross-type coercions, truncation/codepage errors, and >18-digit ODO */
  {
    static const char *const coerce_cpy =
        "EXEC SQL DECLARE TC TABLE (B4 CHAR(4) FOR BIT DATA) END-EXEC.\n"
        "01 C-REC.\n"
        "   05 C-P3 PIC S9(5)V99 COMP-3.\n"
        "   05 C-I4 PIC S9(4) COMP.\n"
        "   05 C-F1 COMP-1.\n"
        "   05 C-F2 COMP-2.\n"
        "   05 C-X6 PIC X(6).\n"
        "   05 C-G2 PIC G(2) USAGE DISPLAY-1.\n"
        "   05 B4 PIC X(4).\n"
        "   05 VG.\n"
        "      49 VG-L PIC S9(4) COMP.\n"
        "      49 VG-T PIC G(2) USAGE DISPLAY-1.\n"
        "   05 VC.\n"
        "      49 VC-L PIC S9(4) COMP.\n"
        "      49 VC-T PIC X(3).\n"
        "   05 BIG-ARR PIC 9(19) OCCURS 1 TIMES.\n";
    c_orm_cobol_record_t *crec = NULL;
    c_orm_column_meta_t ccols[10];
    c_orm_table_meta_t cmeta;
    TestWireExhaust cs;
    c_orm_decimal_t big_one;
    unsigned char craw[128];
    size_t clen = 0;

    ASSERT_EQ(C_ORM_OK,
              c_orm_copybook_parse_string(coerce_cpy, C_ORM_COBOL_FORMAT_FREE,
                                          NULL, 0, &crec));
    c_orm_decimal_from_str("1234567890123456789", &big_one);

    /* Pack DOUBLE->"C-P3", STRING->"C-I4", INT->"C-F1", DECIMAL->"C-F2",
     * DECIMAL->"C-X6", STRING->"B4", >18-digit ODO->"BIG-ARR" */
    memset(ccols, 0, sizeof(ccols));
    memset(&cs, 0, sizeof(cs));
    cs.v_f64 = 12.5;
    cs.s_heap = c_mut_s28;
    cs.v_i32 = 7;
    c_orm_decimal_from_str("3.25", &cs.v_dec);
    memcpy(cs.s_cf4, "ABCD", 5);
    cs.arr_dec_big.data = &big_one;
    cs.arr_dec_big.length = 1;

    ccols[0].name = "c_p3";
    ccols[0].type = C_ORM_TYPE_DOUBLE;
    ccols[0].offset = offsetof(TestWireExhaust, v_f64);
    ccols[1].name = "c_i4";
    ccols[1].type = C_ORM_TYPE_STRING;
    ccols[1].offset = offsetof(TestWireExhaust, s_heap);
    ccols[2].name = "c_f1";
    ccols[2].type = C_ORM_TYPE_INT32;
    ccols[2].offset = offsetof(TestWireExhaust, v_i32);
    ccols[3].name = "c_f2";
    ccols[3].type = C_ORM_TYPE_DECIMAL;
    ccols[3].offset = offsetof(TestWireExhaust, v_dec);
    ccols[4].name = "c_x6";
    ccols[4].type = C_ORM_TYPE_DECIMAL;
    ccols[4].offset = offsetof(TestWireExhaust, v_dec);
    ccols[5].name = "b4";
    ccols[5].type = C_ORM_TYPE_STRING;
    ccols[5].offset = offsetof(TestWireExhaust, s_heap);
    ccols[6].name = "big_arr";
    ccols[6].type = C_ORM_TYPE_ARRAY;
    ccols[6].offset = offsetof(TestWireExhaust, arr_dec_big);

    memset(&cmeta, 0, sizeof(cmeta));
    cmeta.name = "C_REC";
    cmeta.columns = ccols;
    cmeta.num_columns = 7;
    cmeta.struct_size = sizeof(cs);

    ASSERT_EQ(C_ORM_OK,
              c_orm_copybook_pack_struct(crec, &cmeta, &cs, C_ORM_CP_UTF8, 1,
                                         craw, sizeof(craw), &clen));

    /* Also pack DECIMAL->COMP-1, INT->COMP-2, INT->C-X6 */
    ccols[2].type = C_ORM_TYPE_DECIMAL;
    ccols[2].offset = offsetof(TestWireExhaust, v_dec);
    ccols[3].type = C_ORM_TYPE_INT32;
    ccols[3].offset = offsetof(TestWireExhaust, v_i32);
    ccols[4].type = C_ORM_TYPE_INT32;
    ccols[4].offset = offsetof(TestWireExhaust, v_i32);
    ASSERT_EQ(C_ORM_OK,
              c_orm_copybook_pack_struct(crec, &cmeta, &cs, C_ORM_CP_UTF8, 1,
                                         craw, sizeof(craw), &clen));

    /* Safe CRT fail on DOUBLE->decimal & INT->C-X6 sprintf */
    c_orm_mock_safe_crt_countdown = 0;
    ASSERT_NEQ(C_ORM_OK,
               c_orm_copybook_pack_struct(crec, &cmeta, &cs, C_ORM_CP_UTF8, 1,
                                          craw, sizeof(craw), &clen));
    c_orm_mock_safe_crt_countdown = 1;
    ASSERT_NEQ(C_ORM_OK,
               c_orm_copybook_pack_struct(crec, &cmeta, &cs, C_ORM_CP_UTF8, 1,
                                          craw, sizeof(craw), &clen));
    c_orm_mock_safe_crt_countdown = -1;
    ASSERT_EQ(C_ORM_OK,
              c_orm_copybook_pack_struct(crec, &cmeta, &cs, C_ORM_CP_UTF8, 1,
                                         craw, sizeof(craw), &clen));

    /* Unpack cross-type coercions:
     * DECIMAL(C-P3) -> INT32 / INT64 / CHAR_FIXED(2) / STRING
     * INT(C-I4) -> FLOAT / DOUBLE / DECIMAL / CHAR_FIXED(4) / STRING / BOOL
     * STRING(C-X6) -> DECIMAL / BINARY_FIXED(4) / BLOB / BOOL('Y','1','T','N')
     */
    memset(&cs, 0, sizeof(cs));
    ccols[0].type = C_ORM_TYPE_INT32;
    ccols[0].offset = offsetof(TestWireExhaust, v_i32);
    ccols[1].type = C_ORM_TYPE_FLOAT;
    ccols[1].offset = offsetof(TestWireExhaust, v_f32);
    ccols[4].type = C_ORM_TYPE_DECIMAL;
    ccols[4].offset = offsetof(TestWireExhaust, v_dec);
    ccols[5].type = C_ORM_TYPE_BINARY_FIXED;
    ccols[5].fixed_length = 4;
    ccols[5].offset = offsetof(TestWireExhaust, bl_bf4);
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_unpack_struct(crec, &cmeta, craw, clen,
                                                     C_ORM_CP_UTF8, 1, &cs));
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(cs.arr_dec_big.data));
    cs.arr_dec_big.data = NULL;

    ccols[0].type = C_ORM_TYPE_INT64;
    ccols[0].offset = offsetof(TestWireExhaust, v_i64);
    ccols[1].type = C_ORM_TYPE_DOUBLE;
    ccols[1].offset = offsetof(TestWireExhaust, v_f64);
    ccols[4].type = C_ORM_TYPE_BINARY_FIXED;
    ccols[4].fixed_length = 2;
    ccols[4].offset = offsetof(TestWireExhaust, bl_bf4);
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_unpack_struct(crec, &cmeta, craw, clen,
                                                     C_ORM_CP_UTF8, 1, &cs));
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(cs.arr_dec_big.data));
    cs.arr_dec_big.data = NULL;

    ccols[0].type = C_ORM_TYPE_CHAR_FIXED;
    ccols[0].fixed_length = 2;
    ccols[0].offset = offsetof(TestWireExhaust, s_cf4);
    ccols[1].type = C_ORM_TYPE_DECIMAL;
    ccols[1].offset = offsetof(TestWireExhaust, v_dec);
    ccols[4].type = C_ORM_TYPE_BLOB;
    ccols[4].offset = offsetof(TestWireExhaust, bl_heap);
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_unpack_struct(crec, &cmeta, craw, clen,
                                                     C_ORM_CP_UTF8, 1, &cs));
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(cs.bl_heap.data));
    cs.bl_heap.data = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(cs.arr_dec_big.data));
    cs.arr_dec_big.data = NULL;

    ccols[0].type = C_ORM_TYPE_STRING;
    ccols[0].offset = offsetof(TestWireExhaust, s_heap);
    ccols[1].type = C_ORM_TYPE_CHAR_FIXED;
    ccols[1].fixed_length = 4;
    ccols[1].offset = offsetof(TestWireExhaust, s_cf4);
    ccols[4].type = C_ORM_TYPE_BOOL;
    ccols[4].offset = offsetof(TestWireExhaust, b_val);
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_unpack_struct(crec, &cmeta, craw, clen,
                                                     C_ORM_CP_UTF8, 1, &cs));
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(cs.s_heap));
    cs.s_heap = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(cs.arr_dec_big.data));
    cs.arr_dec_big.data = NULL;

    ccols[1].type = C_ORM_TYPE_STRING;
    ccols[1].offset = offsetof(TestWireExhaust, s_heap);
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_unpack_struct(crec, &cmeta, craw, clen,
                                                     C_ORM_CP_UTF8, 1, &cs));
    c_orm_mock_safe_crt_countdown = 0;
    ASSERT_NEQ(C_ORM_OK, c_orm_copybook_unpack_struct(crec, &cmeta, craw, clen,
                                                      C_ORM_CP_UTF8, 1, &cs));
    c_orm_mock_safe_crt_countdown = -1;
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(cs.s_heap));
    cs.s_heap = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(cs.arr_dec_big.data));
    cs.arr_dec_big.data = NULL;

    ccols[1].type = C_ORM_TYPE_CHAR_FIXED;
    ccols[1].fixed_length = 4;
    ccols[1].offset = offsetof(TestWireExhaust, s_cf4);
    c_orm_mock_safe_crt_countdown = 0;
    ASSERT_NEQ(C_ORM_OK, c_orm_copybook_unpack_struct(crec, &cmeta, craw, clen,
                                                      C_ORM_CP_UTF8, 1, &cs));
    c_orm_mock_safe_crt_countdown = -1;
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(cs.arr_dec_big.data));
    cs.arr_dec_big.data = NULL;

    /* Truncation & invalid codepage / BCD / DCLGEN length errors */
    ccols[0].type = C_ORM_TYPE_DOUBLE;
    ccols[0].offset = offsetof(TestWireExhaust, v_f64);
    ccols[1].type = C_ORM_TYPE_INT32;
    ccols[1].offset = offsetof(TestWireExhaust, v_i32);
    ccols[4].type = C_ORM_TYPE_INT32;
    ccols[4].offset = offsetof(TestWireExhaust, v_i32);
    ccols[5].name = "b4";
    ccols[5].type = C_ORM_TYPE_STRING;
    ccols[5].offset = offsetof(TestWireExhaust, s_heap);
    cs.s_heap = c_mut_s29;
    ASSERT_EQ(C_ORM_ERROR_TRUNCATION,
              c_orm_copybook_pack_struct(crec, &cmeta, &cs, C_ORM_CP_UTF8, 1,
                                         craw, sizeof(craw), &clen));
    cs.bl_heap.data = c_mut_s30;
    cs.bl_heap.size = 6;
    ccols[5].type = C_ORM_TYPE_BLOB;
    ccols[5].offset = offsetof(TestWireExhaust, bl_heap);
    ASSERT_EQ(C_ORM_ERROR_TRUNCATION,
              c_orm_copybook_pack_struct(crec, &cmeta, &cs, C_ORM_CP_UTF8, 1,
                                         craw, sizeof(craw), &clen));

    ccols[5].name = "c_g2";
    ccols[5].type = C_ORM_TYPE_STRING;
    ccols[5].offset = offsetof(TestWireExhaust, s_heap);
    cs.s_heap = c_mut_s31;
    ASSERT_EQ(C_ORM_ERROR_TRUNCATION,
              c_orm_copybook_pack_struct(crec, &cmeta, &cs, C_ORM_CP_UTF8, 1,
                                         craw, sizeof(craw), &clen));
    cs.s_heap = c_mut_s32;
    ASSERT_EQ(C_ORM_ERROR_CODEPAGE,
              c_orm_copybook_pack_struct(crec, &cmeta, &cs, C_ORM_CP_UTF8, 1,
                                         craw, sizeof(craw), &clen));

    ccols[5].name = "vg";
    cs.s_heap = c_mut_s33;
    ASSERT_EQ(C_ORM_ERROR_TRUNCATION,
              c_orm_copybook_pack_struct(crec, &cmeta, &cs, C_ORM_CP_UTF8, 1,
                                         craw, sizeof(craw), &clen));
    cs.s_heap = c_mut_s34;
    ASSERT_EQ(C_ORM_ERROR_CODEPAGE,
              c_orm_copybook_pack_struct(crec, &cmeta, &cs, C_ORM_CP_UTF8, 1,
                                         craw, sizeof(craw), &clen));

    ccols[5].name = "vc";
    cs.s_heap = c_mut_s35;
    ASSERT_EQ(C_ORM_ERROR_TRUNCATION,
              c_orm_copybook_pack_struct(crec, &cmeta, &cs, C_ORM_CP_IBM037, 1,
                                         craw, sizeof(craw), &clen));
    cs.s_heap = c_mut_s36;
    ASSERT_EQ(C_ORM_ERROR_CODEPAGE,
              c_orm_copybook_pack_struct(crec, &cmeta, &cs, C_ORM_CP_IBM037, 1,
                                         craw, sizeof(craw), &clen));
    cs.s_heap = NULL;

    /* Corrupt DCLGEN VG length to negative and > max in craw */
    ASSERT_EQ(C_ORM_OK,
              c_orm_copybook_pack_struct(crec, &cmeta, &cs, C_ORM_CP_UTF8, 1,
                                         craw, sizeof(craw), &clen));
    /* Corrupt UTF-16 in C-G2 (offset 24: 4+2+4+8+6 = 24) to lone surrogate
     * 0xD800 */
    craw[24] = 0xD8;
    craw[25] = 0x00;
    ASSERT_EQ(C_ORM_ERROR_CODEPAGE,
              c_orm_copybook_unpack_struct(crec, &cmeta, craw, clen,
                                           C_ORM_CP_UTF8, 1, &cs));
    craw[24] = 0x00;
    craw[25] = 0x20;
    /* Corrupt VG-L (offset 32: 24 + 4 + 4 = 32) to 99 */
    craw[32] = 0x00;
    craw[33] = 99;
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_copybook_unpack_struct(crec, &cmeta, craw, clen,
                                           C_ORM_CP_UTF8, 1, &cs));
    craw[32] = 0xFF;
    craw[33] = 0xFF;
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_copybook_unpack_struct(crec, &cmeta, craw, clen,
                                           C_ORM_CP_UTF8, 1, &cs));

    ASSERT_EQ(C_ORM_OK, c_orm_copybook_record_free(crec));
  }

  /* 4. Abstract struct pack & unpack + OOM sweeps */
  {
    cdd_c_abstract_struct_t abs_in;
    cdd_c_abstract_struct_t abs_out;
    cdd_c_variant_t v;
    unsigned char bdata[2] = {0xAA, 0xBB};

    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_init(&abs_in));
    v.type = CDD_C_VARIANT_TYPE_INT;
    v.value.i_val = 1;
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&abs_in, "odo_cnt", &v));
    v.type = CDD_C_VARIANT_TYPE_FLOAT;
    v.value.f_val = 1.5;
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&abs_in, "p_f32", &v));
    v.type = CDD_C_VARIANT_TYPE_DECIMAL;
    c_orm_decimal_from_str("9.99", &v.value.d_val);
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&abs_in, "p_dec", &v));

    /* Invalid c_orm_decimal_t (precision=0) in COMP-1, COMP-2, BWZ, PIC X */
    {
      static const char *const bad_dec_targets[4] = {"p_f32", "p_f64", "v_bwz",
                                                     "s_cf4"};
      size_t bi;
      for (bi = 0; bi < 4; ++bi) {
        cdd_c_abstract_struct_t bad_abs;
        cdd_c_variant_t bv;
        ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_init(&bad_abs));
        bv.type = CDD_C_VARIANT_TYPE_INT;
        bv.value.i_val = 1;
        ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&bad_abs, "odo_cnt", &bv));
        memset(&bv, 0, sizeof(bv));
        bv.type = CDD_C_VARIANT_TYPE_DECIMAL;
        bv.value.d_val.precision = 0;
        ASSERT_EQ(C_ORM_OK,
                  cdd_c_abstract_set(&bad_abs, bad_dec_targets[bi], &bv));
        ASSERT_EQ(C_ORM_ERROR_VALIDATION,
                  c_orm_copybook_pack_abstract(rec, &bad_abs, C_ORM_CP_UTF8, 1,
                                               raw, sizeof(raw), NULL));
        ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_free(&bad_abs));
      }
    }
    v.type = CDD_C_VARIANT_TYPE_STRING;
    v.value.s_val = c_mut_s37;
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&abs_in, "s_heap", &v));
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&abs_in, "rg_y", &v));
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&abs_in, "arr_str", &v));
    v.value.s_val = NULL;
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&abs_in, "s_cf0", &v));
    v.type = CDD_C_VARIANT_TYPE_BLOB;
    v.value.b_val.data = bdata;
    v.value.b_val.size = 2;
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&abs_in, "f_bit", &v));
    v.value.b_val.data = NULL;
    v.value.b_val.size = 0;
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&abs_in, "f_blob", &v));
    v.type = CDD_C_VARIANT_TYPE_NULL;
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&abs_in, "p_i64", &v));
    v.type = CDD_C_VARIANT_TYPE_INT;
    v.value.i_val = 7;
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&abs_in, "idx_1", &v));

    ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
              c_orm_copybook_pack_abstract(rec, &abs_in, C_ORM_CP_UTF8, 1, raw,
                                           4, NULL));
    ASSERT_EQ(C_ORM_OK,
              c_orm_copybook_pack_abstract(rec, &abs_in, C_ORM_CP_UTF8, 1, raw,
                                           sizeof(raw), &raw_len));

    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_init(&abs_out));
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_unpack_abstract(
                            rec, raw, raw_len, C_ORM_CP_UTF8, 1, &abs_out));
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_free(&abs_out));

    /* OOM sweep on unpack_abstract */
    ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(test_cpy_cpy_oom_malloc,
                                             test_cpy_cpy_oom_realloc,
                                             test_cpy_cpy_oom_free));
    for (step = 0;; ++step) {
      memset(&abs_out, 0, sizeof(abs_out));
      test_cpy_g_cpy_oom_countdown = step;
      rc = c_orm_copybook_unpack_abstract(rec, raw, raw_len, C_ORM_CP_UTF8, 1,
                                          &abs_out);
      test_cpy_g_cpy_oom_countdown = -1;
      cdd_c_abstract_struct_free(&abs_out);
      if (rc == C_ORM_OK) {
        break;
      }
      ASSERT_NEQ(C_ORM_OK, rc);
      ASSERT(step < 150);
    }
    ASSERT_EQ(C_ORM_OK, c_orm_reset_allocators());
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_free(&abs_in));
  }

  /* 5. Level-88 condition validation & check_condition edge cases */
  {
    TestWireExhaust cond_s;
    c_orm_column_meta_t cond_cols[2];
    c_orm_table_meta_t cond_m;
    int matched = 0;

    memset(&cond_s, 0, sizeof(cond_s));
    memset(cond_cols, 0, sizeof(cond_cols));
    cond_cols[0].name = "c_str";
    cond_cols[0].type = C_ORM_TYPE_STRING;
    cond_cols[0].is_nullable = true;
    cond_cols[0].offset = offsetof(TestWireExhaust, s_heap);
    cond_cols[1].name = "c_num";
    cond_cols[1].type = C_ORM_TYPE_STRING;
    cond_cols[1].offset = offsetof(TestWireExhaust, s_cf0);

    memset(&cond_m, 0, sizeof(cond_m));
    cond_m.name = "W_REC";
    cond_m.columns = cond_cols;
    cond_m.num_columns = 2;
    cond_m.struct_size = sizeof(cond_s);

    /* Nullable empty C-STR + valid exact C-NUM "42" */
    cond_s.s_heap = NULL;
    cond_s.s_cf0 = c_mut_s38;
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_validate_88(rec, &cond_m, &cond_s));

    /* String range 'BA' THRU 'DZ' with trailing spaces & shorter/longer strings
     */
    cond_s.s_heap = c_mut_s39;
    cond_s.s_cf0 = c_mut_s40;
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_validate_88(rec, &cond_m, &cond_s));
    cond_s.s_heap = c_mut_s41;
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_copybook_validate_88(rec, &cond_m, &cond_s));
    cond_s.s_heap = c_mut_s42;
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_copybook_validate_88(rec, &cond_m, &cond_s));
    cond_s.s_heap = c_mut_s43;
    cond_s.s_cf0 = c_mut_s44;
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_copybook_validate_88(rec, &cond_m, &cond_s));

    /* check_condition: c_name match, unmapped field error, not found */
    cond_s.s_cf0 = c_mut_s45;
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_check_condition(rec, &cond_m, &cond_s,
                                                       "c_num_ex", &matched));
    ASSERT_EQ(1, matched);
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_copybook_check_condition(rec, &cond_m, &cond_s, "c_unm_ok",
                                             &matched));
    ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
              c_orm_copybook_check_condition(rec, &cond_m, &cond_s, "NO_SUCH",
                                             &matched));
  }

  /* 6. Remaining edge cases + pack_struct/unpack_struct OOM sweeps */
  {
    static const char *const edge_w_lines[] = {
        "EXEC SQL DECLARE TE TABLE (FB CHAR(2) FOR BIT DATA) END-EXEC.\n",
        "01 E-REC.\n",
        "   05 FILLER PIC 9(2).\n",
        "   05 SP-FLD PIC X(3).\n",
        "      88 VOID VALUE '   '.\n",
        "   05 INT PIC X(4).\n",
        "      88 INT-OK VALUE 'AB  '.\n",
        "      88 NUM88 VALUE 5.\n",
        "   05 E-F1 COMP-1.\n",
        "   05 E-P3 PIC S9(3)V99 COMP-3.\n",
        "   05 E-C2 PIC S9(2)V99 COMP.\n",
        "   05 E-Z4 PIC 9(4).\n",
        "      88 BADLOW VALUE 'BAD' 10 THRU 20.\n",
        "   05 E-BIG20 PIC 9(20).\n",
        "   05 E-G2 PIC G(2) USAGE DISPLAY-1.\n",
        "   05 E-VG.\n",
        "      49 E-VGL PIC S9(4) COMP.\n",
        "      49 E-VGT PIC G(2) USAGE DISPLAY-1.\n",
        "   05 E-VC.\n",
        "      49 E-VCL PIC S9(4) COMP.\n",
        "      49 E-VCT PIC X(4).\n",
        "   05 FB PIC X(2).\n",
        "   05 E-BASE PIC X(2).\n",
        "   05 E-RED REDEFINES E-BASE PIC X(2).\n",
        "   05 E-CNT PIC 9(2) COMP.\n",
        "   05 E-ARR PIC X(2) OCCURS 1 TO 2 DEPENDING ON E-CNT.\n",
        "   05 E-RODO REDEFINES E-ARR PIC X(2)\n",
        "      OCCURS 1 TO 2 DEPENDING ON E-CNT.\n",
        "   05 E-GRP.\n",
        "      10 E-SUB PIC S9(2) COMP.\n"};
    char edge_w_cpy[2048];
    c_orm_cobol_record_t *erec = NULL;
    c_orm_column_meta_t ecols[14];
    c_orm_table_meta_t emeta;
    TestWireExhaust es;
    TestWireExhaust ed;
    cdd_c_abstract_struct_t empty_abs;
    unsigned char eraw[128];
    size_t elen = 0;
    const char *one_str[1] = {"A"};
    int mflag = 0;
    size_t k;

    ASSERT_EQ(C_ORM_OK,
              test_cpy_cpy_join_lines(
                  edge_w_lines, sizeof(edge_w_lines) / sizeof(edge_w_lines[0]),
                  edge_w_cpy, sizeof(edge_w_cpy)));
    ASSERT_EQ(C_ORM_OK,
              c_orm_copybook_parse_string(edge_w_cpy, C_ORM_COBOL_FORMAT_FREE,
                                          NULL, 0, &erec));

    /* Empty abstract struct (kvs == NULL) & out_record_len == NULL */
    memset(&empty_abs, 0, sizeof(empty_abs));
    {
      cdd_c_abstract_struct_t a2;
      cdd_c_variant_t vi;
      /* With kvs == NULL: odo_cnt defaults to 0 < min_occurs(1) -> VALIDATION!
       */
      ASSERT_EQ(C_ORM_ERROR_VALIDATION,
                c_orm_copybook_pack_abstract(erec, &empty_abs, C_ORM_CP_UTF8, 1,
                                             eraw, sizeof(eraw), NULL));
      ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_init(&a2));
      vi.type = CDD_C_VARIANT_TYPE_INT;
      vi.value.i_val = 1;
      ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&a2, "E-CNT", &vi));
      vi.type = CDD_C_VARIANT_TYPE_STRING;
      vi.value.s_val = c_mut_s46;
      ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&a2, "INT", &vi));
      ASSERT_EQ(C_ORM_OK,
                c_orm_copybook_pack_abstract(erec, &a2, C_ORM_CP_UTF8, 1, eraw,
                                             sizeof(eraw), NULL));
      /* Safe CRT failure on pack_abstract & unpack_abstract OCCURS (while eraw
       * has E-CNT=1!) */
      c_orm_mock_safe_crt_countdown = 0;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_copybook_pack_abstract(erec, &a2, C_ORM_CP_UTF8, 1, eraw,
                                              sizeof(eraw), NULL));
      c_orm_mock_safe_crt_countdown = -1;

      ASSERT_EQ(C_ORM_OK,
                c_orm_copybook_pack_abstract(erec, &a2, C_ORM_CP_UTF8, 1, eraw,
                                             sizeof(eraw), NULL));
      {
        cdd_c_abstract_struct_t a3;
        memset(&a3, 0, sizeof(a3));
        c_orm_mock_safe_crt_countdown = 0;
        ASSERT_NEQ(C_ORM_OK,
                   c_orm_copybook_unpack_abstract(erec, eraw, sizeof(eraw),
                                                  C_ORM_CP_UTF8, 1, &a3));
        c_orm_mock_safe_crt_countdown = -1;
        cdd_c_abstract_struct_free(&a3);
      }

      /* Invalid string in E-C2 via pack_abstract -> L1125-1126 */
      vi.value.s_val = c_mut_s47;
      ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&a2, "e_c2", &vi));
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_copybook_pack_abstract(erec, &a2, C_ORM_CP_UTF8, 1, eraw,
                                              sizeof(eraw), NULL));
      ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_free(&a2));
    }

    /* Invalid string -> COMP/COMP-3/zoned/nested-group & rescale overflow */
    memset(ecols, 0, sizeof(ecols));
    memset(&es, 0, sizeof(es));
    es.odo_cnt = 2;
    es.arr_str.data = (void *)one_str;
    es.arr_str.length = 1; /* length(1) < occ_count(2) covers L1008[2]! */
    ecols[0].name = "e_cnt";
    ecols[0].type = C_ORM_TYPE_INT32;
    ecols[0].offset = offsetof(TestWireExhaust, odo_cnt);
    ecols[1].name = "e_arr";
    ecols[1].type = C_ORM_TYPE_ARRAY;
    ecols[1].offset = offsetof(TestWireExhaust, arr_str);
    ecols[2].name = "INT"; /* cobol_name match when c_name is int_v */
    ecols[2].type = C_ORM_TYPE_STRING;
    ecols[2].offset = offsetof(TestWireExhaust, s_heap);
    ecols[3].name = "e_base";
    ecols[3].type = (c_orm_type_t)99; /* unknown type 99 read & write! */
    ecols[3].offset = offsetof(TestWireExhaust, unk_val);
    ecols[4].name = "e_red"; /* both base & redef mapped -> L933[2]! */
    ecols[4].type = C_ORM_TYPE_CHAR_FIXED;
    ecols[4].fixed_length = 2;
    ecols[4].offset = offsetof(TestWireExhaust, s_cf4);

    memset(&emeta, 0, sizeof(emeta));
    emeta.name = "E_REC";
    emeta.columns = ecols;
    emeta.num_columns = 5;
    emeta.struct_size = sizeof(es);

    es.s_heap = c_mut_s48; /* all spaces for wire_cobol_str_cmp */
    ecols[2].name = "sp_fld";
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_check_condition(erec, &emeta, &es,
                                                       "void_v", &mflag));
    ecols[2].name = "INT";
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_check_condition(erec, &emeta, &es,
                                                       "INT-OK", &mflag));
    /* Invalid numeric string in ODO field e_cnt -> L853[1] */
    ecols[0].type = C_ORM_TYPE_STRING;
    ecols[0].offset = offsetof(TestWireExhaust, s_heap);
    es.s_heap = c_mut_s49;
    ASSERT_EQ(C_ORM_ERROR_DECIMAL_SYNTAX,
              c_orm_copybook_pack_struct(erec, &emeta, &es, C_ORM_CP_UTF8, 1,
                                         eraw, sizeof(eraw), &elen));
    ecols[0].type = C_ORM_TYPE_INT32;
    ecols[0].offset = offsetof(TestWireExhaust, odo_cnt);
    /* BLOB into non-FOR-BIT-DATA INT -> L675[2] */
    es.bl_heap.data = c_mut_s50;
    es.bl_heap.size = 2;
    ecols[2].type = C_ORM_TYPE_BLOB;
    ecols[2].offset = offsetof(TestWireExhaust, bl_heap);
    ASSERT_EQ(C_ORM_OK,
              c_orm_copybook_pack_struct(erec, &emeta, &es, C_ORM_CP_UTF8, 1,
                                         eraw, sizeof(eraw), &elen));
    ecols[2].type = C_ORM_TYPE_STRING;
    ecols[2].offset = offsetof(TestWireExhaust, s_heap);
    es.s_heap = c_mut_s51;
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_check_condition(erec, &emeta, &es,
                                                       "NUM88", &mflag));
    ASSERT_EQ(1, mflag);
    /* Non-nullable empty CPY_VAL_EMPTY on validate_88 -> L2054[2] */
    es.s_heap = NULL;
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_copybook_validate_88(erec, &emeta, &es));
    /* BADLOW ('BAD' skipped, 5 < 10 -> cmp_lo < 0 at L2001[1]) */
    ecols[2].name = "e_z4";
    es.s_heap = c_mut_s52;
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_copybook_validate_88(erec, &emeta, &es));
    ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
              c_orm_copybook_check_condition(erec, &emeta, &es, "VO~", &mflag));
    /* Invalid c_orm_decimal_t (precision=0) in validate_88 on E-Z4 */
    memset(&es.v_dec, 0, sizeof(es.v_dec));
    ecols[2].type = C_ORM_TYPE_DECIMAL;
    ecols[2].offset = offsetof(TestWireExhaust, v_dec);
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_copybook_validate_88(erec, &emeta, &es));
    ecols[2].type = C_ORM_TYPE_STRING;
    ecols[2].offset = offsetof(TestWireExhaust, s_heap);

    /* Pack failures on E-P3, E-C2 (syntax & rescale overflow), E-Z4, E-SUB */
    es.s_heap = c_mut_s53;
    ecols[2].name = "e_p3";
    ASSERT_NEQ(C_ORM_OK,
               c_orm_copybook_pack_struct(erec, &emeta, &es, C_ORM_CP_UTF8, 1,
                                          eraw, sizeof(eraw), &elen));
    ecols[2].name = "e_c2";
    ASSERT_NEQ(C_ORM_OK,
               c_orm_copybook_pack_struct(erec, &emeta, &es, C_ORM_CP_UTF8, 1,
                                          eraw, sizeof(eraw), &elen));
    es.s_heap = c_mut_s54;
    ASSERT_NEQ(C_ORM_OK,
               c_orm_copybook_pack_struct(erec, &emeta, &es, C_ORM_CP_UTF8, 1,
                                          eraw, sizeof(eraw), &elen));
    es.s_heap = c_mut_s55;
    ecols[2].name = "e_z4";
    ASSERT_NEQ(C_ORM_OK,
               c_orm_copybook_pack_struct(erec, &emeta, &es, C_ORM_CP_UTF8, 1,
                                          eraw, sizeof(eraw), &elen));
    ecols[2].name = "e_sub";
    ASSERT_NEQ(C_ORM_OK,
               c_orm_copybook_pack_struct(erec, &emeta, &es, C_ORM_CP_UTF8, 1,
                                          eraw, sizeof(eraw), &elen));

    /* Valid pack of E-BIG20 = 99999999999999999999 (> INT64_MAX), INT = "Y" */
    ecols[2].name = "e_big20";
    es.s_heap = c_mut_s56;
    ecols[5].name = "INT";
    ecols[5].type = C_ORM_TYPE_STRING;
    ecols[5].offset = offsetof(TestWireExhaust, s_cf0);
    es.s_cf0 = c_mut_s57;
    ecols[6].name = "e_g2";
    ecols[6].type = C_ORM_TYPE_STRING;
    ecols[6].offset = offsetof(TestWireExhaust, s_cf0);
    ecols[7].name = "e_vg";
    ecols[7].type = C_ORM_TYPE_STRING;
    ecols[7].offset = offsetof(TestWireExhaust, s_cf0);
    ecols[8].name = "e_vc";
    ecols[8].type = C_ORM_TYPE_STRING;
    ecols[8].offset = offsetof(TestWireExhaust, s_cf0);
    ecols[9].name = "fb";
    ecols[9].type = C_ORM_TYPE_STRING;
    ecols[9].offset = offsetof(TestWireExhaust, s_cf0);
    emeta.num_columns = 10;
    ASSERT_EQ(C_ORM_OK,
              c_orm_copybook_pack_struct(erec, &emeta, &es, C_ORM_CP_UTF8, 1,
                                         eraw, sizeof(eraw), &elen));

    /* OOM sweep on pack_struct (hits DISPLAY_1 & VARGRAPHIC u16 mallocs!) */
    ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(test_cpy_cpy_oom_malloc,
                                             test_cpy_cpy_oom_realloc,
                                             test_cpy_cpy_oom_free));
    for (step = 0;; ++step) {
      test_cpy_g_cpy_oom_countdown = step;
      rc = c_orm_copybook_pack_struct(erec, &emeta, &es, C_ORM_CP_UTF8, 1, eraw,
                                      sizeof(eraw), &elen);
      test_cpy_g_cpy_oom_countdown = -1;
      if (rc == C_ORM_OK) {
        break;
      }
      ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
      ASSERT(step < 40);
    }
    ASSERT_EQ(C_ORM_OK, c_orm_reset_allocators());

    /* Unpack 20-digit decimal into INT32 & INT64 -> DECIMAL_OVERFLOW */
    memset(&ed, 0, sizeof(ed));
    ecols[2].type = C_ORM_TYPE_INT32;
    ecols[2].offset = offsetof(TestWireExhaust, v_i32);
    ASSERT_EQ(C_ORM_ERROR_DECIMAL_OVERFLOW,
              c_orm_copybook_unpack_struct(erec, &emeta, eraw, elen,
                                           C_ORM_CP_UTF8, 1, &ed));
    ecols[2].type = C_ORM_TYPE_INT64;
    ecols[2].offset = offsetof(TestWireExhaust, v_i64);
    ASSERT_EQ(C_ORM_ERROR_DECIMAL_OVERFLOW,
              c_orm_copybook_unpack_struct(erec, &emeta, eraw, elen,
                                           C_ORM_CP_UTF8, 1, &ed));

    /* Unpack non-numeric INT="Y" into DECIMAL -> DECIMAL_SYNTAX */
    ecols[2].type = C_ORM_TYPE_DECIMAL;
    ecols[2].offset = offsetof(TestWireExhaust, v_dec);
    ecols[5].type = C_ORM_TYPE_DECIMAL;
    ecols[5].offset = offsetof(TestWireExhaust, v_dec);
    ASSERT_EQ(C_ORM_ERROR_DECIMAL_SYNTAX,
              c_orm_copybook_unpack_struct(erec, &emeta, eraw, elen,
                                           C_ORM_CP_UTF8, 1, &ed));

    /* Unpack BOOL variants ('Y', COMP-3 decimal) & short BINARY_FIXED(4) */
    ecols[5].type = C_ORM_TYPE_BOOL;
    ecols[5].offset = offsetof(TestWireExhaust, b_val);
    ecols[9].type = C_ORM_TYPE_BINARY_FIXED;
    ecols[9].fixed_length = 4; /* 2 < 4! */
    ecols[9].offset = offsetof(TestWireExhaust, bl_bf4);
    ecols[10].name = "e_p3";
    ecols[10].type = C_ORM_TYPE_BOOL;
    ecols[10].offset = offsetof(TestWireExhaust, b_val);
    ecols[11].name = "e_red";
    ecols[11].type = C_ORM_TYPE_BINARY_FIXED;
    ecols[11].fixed_length = 4; /* 2 < 4 on STRING! */
    ecols[11].offset = offsetof(TestWireExhaust, bl_bf4);
    emeta.num_columns = 12;
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_unpack_struct(erec, &emeta, eraw, elen,
                                                     C_ORM_CP_UTF8, 1, &ed));
    for (k = 0; k < ed.arr_str.length; ++k) {
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(((char **)ed.arr_str.data)[k]));
    }
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(ed.arr_str.data));
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(ed.s_cf0));

    /* Unpack COMP-1 (FLOAT variant) into INT64, CHAR_FIXED, STRING,
     * BINARY_FIXED, BLOB, plus STRING(4)->BINARY_FIXED(1) */
    {
      c_orm_column_meta_t fcols[3];
      c_orm_table_meta_t fmeta;
      static const c_orm_type_t ftypes[5] = {
          C_ORM_TYPE_INT64, C_ORM_TYPE_CHAR_FIXED, C_ORM_TYPE_STRING,
          C_ORM_TYPE_BINARY_FIXED, C_ORM_TYPE_BLOB};
      size_t fi;
      memset(fcols, 0, sizeof(fcols));
      memset(&fmeta, 0, sizeof(fmeta));
      fmeta.name = "E_REC";
      fmeta.columns = fcols;
      fmeta.num_columns = 3;
      fmeta.struct_size = sizeof(ed);
      fcols[1].name = "INT";
      fcols[1].type = C_ORM_TYPE_BINARY_FIXED;
      fcols[1].fixed_length = 1; /* sl(1) >= fixed_length(1) -> L1642[1]! */
      fcols[1].offset = offsetof(TestWireExhaust, bl_bf4);
      fcols[2].name = "e_cnt";
      fcols[2].type = C_ORM_TYPE_INT32;
      fcols[2].offset = offsetof(TestWireExhaust, odo_cnt);
      for (fi = 0; fi < 5; ++fi) {
        memset(&ed, 0, sizeof(ed));
        fcols[0].name = "e_f1";
        fcols[0].type = ftypes[fi];
        fcols[0].fixed_length = (ftypes[fi] == C_ORM_TYPE_CHAR_FIXED ||
                                 ftypes[fi] == C_ORM_TYPE_BINARY_FIXED)
                                    ? 2
                                    : 0;
        fcols[0].offset =
            (ftypes[fi] == C_ORM_TYPE_INT64)
                ? offsetof(TestWireExhaust, v_i64)
                : ((ftypes[fi] == C_ORM_TYPE_CHAR_FIXED)
                       ? offsetof(TestWireExhaust, s_cf4)
                       : ((ftypes[fi] == C_ORM_TYPE_STRING)
                              ? offsetof(TestWireExhaust, s_heap)
                              : ((ftypes[fi] == C_ORM_TYPE_BLOB)
                                     ? offsetof(TestWireExhaust, bl_heap)
                                     : offsetof(TestWireExhaust, bl_bf4))));
        ASSERT_EQ(C_ORM_OK,
                  c_orm_copybook_unpack_struct(erec, &fmeta, eraw, elen,
                                               C_ORM_CP_UTF8, 1, &ed));
        ASSERT_EQ(C_ORM_OK, c_orm_system_free(ed.s_heap));
        ASSERT_EQ(C_ORM_OK, c_orm_system_free(ed.bl_heap.data));
      }
    }

    /* Corrupt zoned E-Z4 (offset 2+3+4+4+3+2 = 18) and E-VGT (18+4+20+4+2 = 48)
     */
    eraw[18] = 0xFF;
    memset(&ed, 0, sizeof(ed));
    ASSERT_NEQ(C_ORM_OK, c_orm_copybook_unpack_struct(erec, &emeta, eraw, elen,
                                                      C_ORM_CP_UTF8, 1, &ed));
    eraw[18] = '0';

    /* Signed negative zoned integer E-Z4 ('000J' = -1) */
    erec->fields[6].is_signed = 1;
    eraw[21] = 'J';
    memset(&ed, 0, sizeof(ed));
    ASSERT_EQ(C_ORM_OK, c_orm_copybook_unpack_struct(erec, &emeta, eraw, elen,
                                                     C_ORM_CP_UTF8, 1, &ed));
    for (k = 0; k < ed.arr_str.length; ++k) {
      c_orm_system_free(((char **)ed.arr_str.data)[k]);
    }
    c_orm_system_free(ed.arr_str.data);
    c_orm_system_free(ed.s_cf0);
    erec->fields[6].is_signed = 0;
    eraw[21] = '0';

    /* Corrupt INT (offset 5, PIC X), E-G2 (offset 42, DISPLAY-1), E-VCT (offset
     * 54, VARCHAR) */
    eraw[5] = 0xFF;
    memset(&ed, 0, sizeof(ed));
    ASSERT_EQ(C_ORM_ERROR_CODEPAGE,
              c_orm_copybook_unpack_struct(erec, &emeta, eraw, elen,
                                           C_ORM_CP_UTF8, 1, &ed));
    eraw[5] = 'Y';

    eraw[42] = 0xD8;
    eraw[43] = 0x00;
    memset(&ed, 0, sizeof(ed));
    ASSERT_EQ(C_ORM_ERROR_CODEPAGE,
              c_orm_copybook_unpack_struct(erec, &emeta, eraw, elen,
                                           C_ORM_CP_UTF8, 1, &ed));
    eraw[42] = 0x00;
    eraw[43] = 'Y';

    eraw[54] = 0xFF;
    memset(&ed, 0, sizeof(ed));
    ASSERT_EQ(C_ORM_ERROR_CODEPAGE,
              c_orm_copybook_unpack_struct(erec, &emeta, eraw, elen,
                                           C_ORM_CP_UTF8, 1, &ed));
    eraw[54] = 'Y';

    /* Bad COMP element_byte_size (3) on E-C2 & DCLGEN E-VCL, plus frac_digits >
     * 38 into CHAR_FIXED and STRING */
    {
      c_orm_cobol_field_t *ec2_f = &erec->fields[5];
      c_orm_cobol_field_t *evc_f = &erec->fields[10];
      c_orm_column_meta_t dcols[2];
      c_orm_table_meta_t dmeta;
      ASSERT_STR_EQ("E-C2", ec2_f->cobol_name);
      ASSERT_STR_EQ("E-VC", evc_f->cobol_name);

      ec2_f->element_byte_size = 3;
      memset(&ed, 0, sizeof(ed));
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_copybook_unpack_struct(erec, &emeta, eraw, sizeof(eraw),
                                              C_ORM_CP_UTF8, 1, &ed));
      ec2_f->element_byte_size = 2;

      evc_f->children[0].element_byte_size = 3;
      memset(&ed, 0, sizeof(ed));
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_copybook_unpack_struct(erec, &emeta, eraw, sizeof(eraw),
                                              C_ORM_CP_UTF8, 1, &ed));
      evc_f->children[0].element_byte_size = 2;

      memset(dcols, 0, sizeof(dcols));
      memset(&dmeta, 0, sizeof(dmeta));
      dmeta.name = "E_REC";
      dmeta.columns = dcols;
      dmeta.num_columns = 2;
      dmeta.struct_size = sizeof(ed);
      dcols[0].name = "e_cnt";
      dcols[0].type = C_ORM_TYPE_INT32;
      dcols[0].offset = offsetof(TestWireExhaust, odo_cnt);
      dcols[1].name = "e_c2";
      dcols[1].type = C_ORM_TYPE_CHAR_FIXED;
      dcols[1].fixed_length = 4;
      dcols[1].offset = offsetof(TestWireExhaust, s_cf4);

      ec2_f->frac_digits = 40;
      memset(&ed, 0, sizeof(ed));
      ASSERT_EQ(C_ORM_ERROR_VALIDATION,
                c_orm_copybook_unpack_struct(erec, &dmeta, eraw, elen,
                                             C_ORM_CP_UTF8, 1, &ed));
      dcols[1].type = C_ORM_TYPE_STRING;
      dcols[1].fixed_length = 0;
      dcols[1].offset = offsetof(TestWireExhaust, s_heap);
      memset(&ed, 0, sizeof(ed));
      ASSERT_EQ(C_ORM_ERROR_VALIDATION,
                c_orm_copybook_unpack_struct(erec, &dmeta, eraw, elen,
                                             C_ORM_CP_UTF8, 1, &ed));
      ec2_f->frac_digits = 2;
    }

    eraw[48] = 0xD8;
    eraw[49] = 0x00;
    memset(&ed, 0, sizeof(ed));
    ASSERT_EQ(C_ORM_ERROR_CODEPAGE,
              c_orm_copybook_unpack_struct(erec, &emeta, eraw, elen,
                                           C_ORM_CP_UTF8, 1, &ed));
    eraw[48] = 0x00;
    eraw[49] = 'Y';

    /* OOM sweep across full nullable + heap + ODO unpack_struct */
    {
      c_orm_column_meta_t ocols[12];
      c_orm_table_meta_t ometa;
      memset(ocols, 0, sizeof(ocols));
      ocols[0].name = "e_cnt";
      ocols[0].type = C_ORM_TYPE_INT32;
      ocols[0].is_nullable = true;
      ocols[0].offset = offsetof(TestWireExhaust, p_i32);
      ocols[1].name = "e_c2";
      ocols[1].type = C_ORM_TYPE_DECIMAL;
      ocols[1].is_nullable = true;
      ocols[1].offset = offsetof(TestWireExhaust, p_dec);
      ocols[2].name = "e_z4";
      ocols[2].type = C_ORM_TYPE_INT64;
      ocols[2].is_nullable = true;
      ocols[2].offset = offsetof(TestWireExhaust, p_i64);
      ocols[3].name = "INT";
      ocols[3].type = C_ORM_TYPE_BOOL;
      ocols[3].is_nullable = true;
      ocols[3].offset = offsetof(TestWireExhaust, p_b);
      ocols[4].name = "e_p3";
      ocols[4].type = C_ORM_TYPE_FLOAT;
      ocols[4].is_nullable = true;
      ocols[4].offset = offsetof(TestWireExhaust, p_f32);
      ocols[5].name = "e_sub";
      ocols[5].type = C_ORM_TYPE_DOUBLE;
      ocols[5].is_nullable = true;
      ocols[5].offset = offsetof(TestWireExhaust, p_f64);
      ocols[6].name = "e_g2";
      ocols[6].type = C_ORM_TYPE_STRING;
      ocols[6].offset = offsetof(TestWireExhaust, s_heap);
      ocols[7].name = "e_vg";
      ocols[7].type = C_ORM_TYPE_STRING;
      ocols[7].offset = offsetof(TestWireExhaust, s_cf0);
      ocols[8].name = "e_vc";
      ocols[8].type = C_ORM_TYPE_BLOB;
      ocols[8].offset = offsetof(TestWireExhaust, bl_bf0);
      ocols[9].name = "fb";
      ocols[9].type = C_ORM_TYPE_BLOB;
      ocols[9].offset = offsetof(TestWireExhaust, bl_heap);
      ocols[10].name = "e_arr";
      ocols[10].type = C_ORM_TYPE_ARRAY;
      ocols[10].offset = offsetof(TestWireExhaust, arr_str);

      memset(&ometa, 0, sizeof(ometa));
      ometa.name = "E_REC";
      ometa.columns = ocols;
      ometa.num_columns = 11;
      ometa.struct_size = sizeof(ed);

      ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(test_cpy_cpy_oom_malloc,
                                               test_cpy_cpy_oom_realloc,
                                               test_cpy_cpy_oom_free));
      for (step = 0;; ++step) {
        memset(&ed, 0, sizeof(ed));
        test_cpy_g_cpy_oom_countdown = step;
        rc = c_orm_copybook_unpack_struct(erec, &ometa, eraw, elen,
                                          C_ORM_CP_UTF8, 1, &ed);
        test_cpy_g_cpy_oom_countdown = -1;
        ASSERT_EQ(C_ORM_OK, c_orm_system_free(ed.p_i32));
        ASSERT_EQ(C_ORM_OK, c_orm_system_free(ed.p_i64));
        ASSERT_EQ(C_ORM_OK, c_orm_system_free(ed.p_b));
        ASSERT_EQ(C_ORM_OK, c_orm_system_free(ed.p_f32));
        ASSERT_EQ(C_ORM_OK, c_orm_system_free(ed.p_f64));
        ASSERT_EQ(C_ORM_OK, c_orm_system_free(ed.p_dec));
        ASSERT_EQ(C_ORM_OK, c_orm_system_free(ed.s_heap));
        ASSERT_EQ(C_ORM_OK, c_orm_system_free(ed.s_cf0));
        ASSERT_EQ(C_ORM_OK, c_orm_system_free(ed.bl_bf0.data));
        ASSERT_EQ(C_ORM_OK, c_orm_system_free(ed.bl_heap.data));
        if (ed.arr_str.data) {
          for (k = 0; k < ed.arr_str.length; ++k) {
            ASSERT_EQ(C_ORM_OK,
                      c_orm_system_free(((char **)ed.arr_str.data)[k]));
          }
          ASSERT_EQ(C_ORM_OK, c_orm_system_free(ed.arr_str.data));
        }
        if (rc == C_ORM_OK) {
          memset(&ed, 0, sizeof(ed));
          break;
        }
        ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
        ASSERT(step < 60);
      }
      ASSERT_EQ(C_ORM_OK, c_orm_reset_allocators());
    }

    /* FOR BIT DATA ODO array unpack and OOM */
    {
      c_orm_cobol_record_t *btodo_rec = NULL;
      c_orm_column_meta_t bt_cols[2];
      c_orm_table_meta_t bt_meta;
      TestWireExhaust bt_in;
      TestWireExhaust bt_out;
      unsigned char bt_raw[32];
      size_t bt_len = 0;

      ASSERT_EQ(C_ORM_OK,
                c_orm_copybook_parse_string(
                    "EXEC SQL DECLARE BTODO TABLE (BA CHAR(2) FOR BIT DATA)"
                    " END-EXEC.\n"
                    "01 BTODO.\n"
                    "  05 N PIC 9(2) COMP.\n"
                    "  05 BA PIC X(2) OCCURS 1 TO 2 DEPENDING ON N.\n",
                    C_ORM_COBOL_FORMAT_FREE, NULL, 0, &btodo_rec));
      memset(bt_cols, 0, sizeof(bt_cols));
      bt_cols[0].name = "n";
      bt_cols[0].type = C_ORM_TYPE_INT32;
      bt_cols[0].offset = offsetof(TestWireExhaust, odo_cnt);
      bt_cols[1].name = "ba";
      bt_cols[1].type = C_ORM_TYPE_ARRAY;
      bt_cols[1].offset = offsetof(TestWireExhaust, arr_str);
      memset(&bt_meta, 0, sizeof(bt_meta));
      bt_meta.name = "BTODO";
      bt_meta.columns = bt_cols;
      bt_meta.num_columns = 2;
      bt_meta.struct_size = sizeof(bt_in);

      memset(&bt_in, 0, sizeof(bt_in));
      bt_in.odo_cnt = 1;
      bt_in.arr_str.data = (void *)one_str;
      bt_in.arr_str.length = 1;
      ASSERT_EQ(C_ORM_OK, c_orm_copybook_pack_struct(
                              btodo_rec, &bt_meta, &bt_in, C_ORM_CP_UTF8, 1,
                              bt_raw, sizeof(bt_raw), &bt_len));

      ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(test_cpy_cpy_oom_malloc,
                                               test_cpy_cpy_oom_realloc,
                                               test_cpy_cpy_oom_free));
      for (step = 0;; ++step) {
        memset(&bt_out, 0, sizeof(bt_out));
        test_cpy_g_cpy_oom_countdown = step;
        rc = c_orm_copybook_unpack_struct(btodo_rec, &bt_meta, bt_raw, bt_len,
                                          C_ORM_CP_UTF8, 1, &bt_out);
        test_cpy_g_cpy_oom_countdown = -1;
        if (bt_out.arr_str.data) {
          for (k = 0; k < bt_out.arr_str.length; ++k) {
            ASSERT_EQ(C_ORM_OK,
                      c_orm_system_free(((char **)bt_out.arr_str.data)[k]));
          }
          ASSERT_EQ(C_ORM_OK, c_orm_system_free(bt_out.arr_str.data));
        }
        if (rc == C_ORM_OK) {
          break;
        }
        ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
        ASSERT(step < 20);
      }
      ASSERT_EQ(C_ORM_OK, c_orm_reset_allocators());
      ASSERT_EQ(C_ORM_OK, c_orm_copybook_record_free(btodo_rec));
    }

    /* Synthetic unresolved ODO name & nested ODO error percolation */
    {
      c_orm_cobol_field_t bad_odo_f;
      c_orm_cobol_field_t bad_grp_f;
      c_orm_cobol_record_t bad_rec;
      memset(&bad_odo_f, 0, sizeof(bad_odo_f));
      bad_odo_f.level = 5;
      bad_odo_f.cobol_name = c_mut_s58;
      bad_odo_f.c_name = c_mut_s59;
      bad_odo_f.sql_name = c_mut_s60;
      bad_odo_f.has_occurs = 1;
      bad_odo_f.min_occurs = 1;
      bad_odo_f.max_occurs = 2;
      bad_odo_f.odo_field_name = c_mut_s61;
      bad_odo_f.element_byte_size = 1;
      bad_odo_f.total_byte_size = 2;

      memset(&bad_rec, 0, sizeof(bad_rec));
      bad_rec.fields = &bad_odo_f;
      bad_rec.num_fields = 1;
      bad_rec.total_byte_size = 2;
      ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
                c_orm_copybook_pack_struct(&bad_rec, &emeta, &es, C_ORM_CP_UTF8,
                                           1, eraw, sizeof(eraw), &elen));
      ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
                c_orm_copybook_unpack_struct(&bad_rec, &emeta, eraw, 2,
                                             C_ORM_CP_UTF8, 1, &ed));

      /* Unmapped ODO target field with min_occurs > 0 returns validation error
       */
      {
        c_orm_cobol_field_t unmapped_pair[2];
        c_orm_cobol_record_t unmapped_rec;
        memset(unmapped_pair, 0, sizeof(unmapped_pair));
        unmapped_pair[0].level = 5;
        unmapped_pair[0].cobol_name = c_mut_s62;
        unmapped_pair[0].c_name = c_mut_s63;
        unmapped_pair[0].sql_name = c_mut_s64;
        unmapped_pair[0].element_byte_size = 1;
        unmapped_pair[0].total_byte_size = 1;
        unmapped_pair[1] = bad_odo_f;
        unmapped_pair[1].odo_field_name = c_mut_s65;
        unmapped_pair[1].byte_offset = 1;
        memset(&unmapped_rec, 0, sizeof(unmapped_rec));
        unmapped_rec.fields = unmapped_pair;
        unmapped_rec.num_fields = 2;
        unmapped_rec.total_byte_size = 3;
        ASSERT_EQ(C_ORM_ERROR_VALIDATION,
                  c_orm_copybook_pack_struct(&unmapped_rec, &emeta, &es,
                                             C_ORM_CP_UTF8, 1, eraw,
                                             sizeof(eraw), &elen));
      }

      /* Nested group containing bad ODO hits L940 & L1739 inside child group */
      memset(&bad_grp_f, 0, sizeof(bad_grp_f));
      bad_grp_f.level = 5;
      bad_grp_f.cobol_name = c_mut_s66;
      bad_grp_f.c_name = c_mut_s67;
      bad_grp_f.sql_name = c_mut_s68;
      bad_grp_f.children = &bad_odo_f;
      bad_grp_f.num_children = 1;
      bad_grp_f.element_byte_size = 2;
      bad_grp_f.total_byte_size = 2;
      bad_rec.fields = &bad_grp_f;
      ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
                c_orm_copybook_pack_struct(&bad_rec, &emeta, &es, C_ORM_CP_UTF8,
                                           1, eraw, sizeof(eraw), &elen));
      ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
                c_orm_copybook_unpack_struct(&bad_rec, &emeta, eraw, 2,
                                             C_ORM_CP_UTF8, 1, &ed));
    }

    ASSERT_EQ(C_ORM_OK, c_orm_copybook_record_free(erec));
  }

  ASSERT_EQ_FMT(C_ORM_OK, c_orm_copybook_record_free(rec), "%d");
  PASS();
}
