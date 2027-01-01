/**
 * @file
 * @brief Unit tests for the WriteProperty service handler helpers
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2026
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <zephyr/ztest.h>
/* BACnet Stack defines - first */
#include <bacnet/bacdef.h>
/* BACnet Stack API */
#include <bacnet/bacapp.h>
#include <bacnet/bacenum.h>
#include <bacnet/bacerror.h>
#include <bacnet/bacstr.h>
#include <bacnet/basic/object/device.h>
#include <bacnet/basic/service/h_wp.h>
#include <bacnet/basic/tsm/tsm.h>
#include <bacnet/wp.h>

uint8_t Handler_Transmit_Buffer[MAX_PDU];

/* minimal Device stubs required by h_wp.c */
bool Device_Write_Property(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    (void)wp_data;
    return false;
}

bool Device_Objects_Property_List_Member(
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID object_property)
{
    (void)object_type;
    (void)object_instance;
    (void)object_property;
    return false;
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(h_wp_tests, test_WPValidateString)
#else
static void test_WPValidateString(void)
#endif
{
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_ERROR_CLASS error_class = ERROR_CLASS_OBJECT;
    BACNET_ERROR_CODE error_code = ERROR_CODE_SUCCESS;
    const char *const rejected[] = { "bad\nline",    "del\x7F",
                                     "c1\xC2\x80",   "c1\xC2\x9F",
                                     "\xED\xA0\x80", "\xF4\x90\x80\x80" };
    const char *const printable[] = { "Hello", "B\xC3\xBCro",
                                      "\xE6\xB8\xA9\xE5\xBA\xA6",
                                      "\xF0\x9F\x8C\xA1" };
    size_t i;

    /* wrong application tag */
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = 1;
    error_class = ERROR_CLASS_OBJECT;
    error_code = ERROR_CODE_SUCCESS;
    zassert_false(
        WPValidateString(&value, 32, false, &error_class, &error_code), NULL);
    zassert_equal(error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(error_code, ERROR_CODE_INVALID_DATA_TYPE, NULL);

    /* non-UTF-8 encodings are rejected with CHARACTER_SET_NOT_SUPPORTED */
    value.tag = BACNET_APPLICATION_TAG_CHARACTER_STRING;
    zassert_true(
        characterstring_init(
            &value.type.Character_String, CHARACTER_ISO8859, "Hello", 5),
        NULL);
    error_class = ERROR_CLASS_OBJECT;
    error_code = ERROR_CODE_SUCCESS;
    zassert_false(
        WPValidateString(&value, 32, false, &error_class, &error_code), NULL);
    zassert_equal(error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(error_code, ERROR_CODE_CHARACTER_SET_NOT_SUPPORTED, NULL);

    error_class = ERROR_CLASS_OBJECT;
    error_code = ERROR_CODE_SUCCESS;
    zassert_false(
        WPValidateString(&value, 32, true, &error_class, &error_code), NULL);
    zassert_equal(error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(error_code, ERROR_CODE_CHARACTER_SET_NOT_SUPPORTED, NULL);

    /* empty UTF-8 string depends on bEmptyAllowed */
    zassert_true(
        characterstring_init_ansi(&value.type.Character_String, ""), NULL);
    error_class = ERROR_CLASS_OBJECT;
    error_code = ERROR_CODE_SUCCESS;
    zassert_false(
        WPValidateString(&value, 32, false, &error_class, &error_code), NULL);
    zassert_equal(error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_true(
        WPValidateString(&value, 32, true, &error_class, &error_code), NULL);

    /* valid printable ASCII and non-ASCII UTF-8 strings pass */
    for (i = 0; i < ARRAY_SIZE(printable); i++) {
        zassert_true(
            characterstring_init_ansi(
                &value.type.Character_String, printable[i]),
            "init printable[%u]", (unsigned)i);
        zassert_true(
            WPValidateString(&value, 32, false, &error_class, &error_code),
            "printable[%u] empty=false", (unsigned)i);
        zassert_true(
            WPValidateString(&value, 32, true, &error_class, &error_code),
            "printable[%u] empty=true", (unsigned)i);
    }

    /* control characters and invalid UTF-8 fail even when empty is allowed */
    for (i = 0; i < ARRAY_SIZE(rejected); i++) {
        zassert_true(
            characterstring_init_ansi(
                &value.type.Character_String, rejected[i]),
            "init rejected[%u]", (unsigned)i);
        error_class = ERROR_CLASS_OBJECT;
        error_code = ERROR_CODE_SUCCESS;
        zassert_false(
            WPValidateString(&value, 32, false, &error_class, &error_code),
            "rejected[%u] empty=false", (unsigned)i);
        zassert_equal(error_class, ERROR_CLASS_PROPERTY, NULL);
        zassert_equal(error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);

        error_class = ERROR_CLASS_OBJECT;
        error_code = ERROR_CODE_SUCCESS;
        zassert_false(
            WPValidateString(&value, 32, true, &error_class, &error_code),
            "rejected[%u] empty=true", (unsigned)i);
        zassert_equal(error_class, ERROR_CLASS_PROPERTY, NULL);
        zassert_equal(error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    }

    /* string exceeding iMaxLen returns NO_SPACE_TO_WRITE_PROPERTY */
    zassert_true(
        characterstring_init_ansi(&value.type.Character_String, "Hello"), NULL);
    error_class = ERROR_CLASS_OBJECT;
    error_code = ERROR_CODE_SUCCESS;
    zassert_false(
        WPValidateString(&value, 4, false, &error_class, &error_code), NULL);
    zassert_equal(error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(error_code, ERROR_CODE_NO_SPACE_TO_WRITE_PROPERTY, NULL);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST_SUITE(h_wp_tests, NULL, NULL, NULL, NULL, NULL);
#else
void test_main(void)
{
    ztest_test_suite(h_wp_tests, ztest_unit_test(test_WPValidateString));
    ztest_run_test_suite(h_wp_tests);
}
#endif
