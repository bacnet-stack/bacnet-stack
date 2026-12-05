/**
 * @file
 * @brief BACnet Application encoding and decoding API testing
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2007
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zephyr/ztest.h>
#include <bacnet/bacdcode.h>
#include <bacnet/bacapp.h>
#include <bacnet/bactext.h>

static const BACNET_APPLICATION_TAG tag_list[] = {
    /* primitive tags */
    BACNET_APPLICATION_TAG_NULL, BACNET_APPLICATION_TAG_BOOLEAN,
    BACNET_APPLICATION_TAG_UNSIGNED_INT, BACNET_APPLICATION_TAG_SIGNED_INT,
    BACNET_APPLICATION_TAG_REAL, BACNET_APPLICATION_TAG_DOUBLE,
    BACNET_APPLICATION_TAG_OCTET_STRING,
    BACNET_APPLICATION_TAG_CHARACTER_STRING, BACNET_APPLICATION_TAG_BIT_STRING,
    BACNET_APPLICATION_TAG_ENUMERATED, BACNET_APPLICATION_TAG_DATE,
    BACNET_APPLICATION_TAG_TIME, BACNET_APPLICATION_TAG_OBJECT_ID,
    /* non-primitive tags */
    BACNET_APPLICATION_TAG_EMPTYLIST,
    /* BACnetWeeknday */
    /* BACNET_APPLICATION_TAG_WEEKNDAY, --> not implemented! */
    /* BACnetDateRange */
    BACNET_APPLICATION_TAG_DATERANGE,
    /* BACnetDateTime */
    BACNET_APPLICATION_TAG_DATETIME,
    /* BACnetTimeStamp */
    BACNET_APPLICATION_TAG_TIMESTAMP,
    /* Error Class, Error Code */
    /* BACNET_APPLICATION_TAG_ERROR, --> not implemented! */
    /* BACnetDeviceObjectPropertyReference */
    BACNET_APPLICATION_TAG_DEVICE_OBJECT_PROPERTY_REFERENCE,
    /* BACnetDeviceObjectReference */
    BACNET_APPLICATION_TAG_DEVICE_OBJECT_REFERENCE,
    /* BACnetObjectPropertyReference */
    BACNET_APPLICATION_TAG_OBJECT_PROPERTY_REFERENCE,
    /* BACnetSetpointReference */
    BACNET_APPLICATION_TAG_SETPOINT_REFERENCE,
    /* BACnetDestination (Recipient_List) */
    BACNET_APPLICATION_TAG_DESTINATION,
    /* BACnetRecipient */
    /* BACNET_APPLICATION_TAG_RECIPIENT, --> not implemented! */
    /* BACnetCOVSubscription */
    /* BACNET_APPLICATION_TAG_COV_SUBSCRIPTION, --> not implemented! */
    /* BACnetCalendarEntry */
    BACNET_APPLICATION_TAG_CALENDAR_ENTRY,
    /* BACnetWeeklySchedule */
    BACNET_APPLICATION_TAG_WEEKLY_SCHEDULE,
    /* BACnetSpecialEvent */
    BACNET_APPLICATION_TAG_SPECIAL_EVENT,
    /* BACnetReadAccessSpecification */
    /* BACNET_APPLICATION_TAG_READ_ACCESS_SPECIFICATION, --> not implemented! */
    /* BACnetLightingCommand */
    BACNET_APPLICATION_TAG_LIGHTING_COMMAND,
    /* BACnetHostNPort */
    BACNET_APPLICATION_TAG_HOST_N_PORT,
    /* BACnetxyColor */
    BACNET_APPLICATION_TAG_XY_COLOR,
    /* BACnetColorCommand */
    BACNET_APPLICATION_TAG_COLOR_COMMAND,
    /* BACnetBDTEntry */
    BACNET_APPLICATION_TAG_BDT_ENTRY,
    /* BACnetFDTEntry */
    BACNET_APPLICATION_TAG_FDT_ENTRY,
    /* BACnetActionList entry */
    BACNET_APPLICATION_TAG_ACTION_LIST_ENTRY,
    /* BACnetScale */
    BACNET_APPLICATION_TAG_SCALE,
    /* BACnetShedLevel */
    BACNET_APPLICATION_TAG_SHED_LEVEL,
    /* BACnetAccessRule */
    BACNET_APPLICATION_TAG_ACCESS_RULE,
    /* BACnetChannelValue */
    BACNET_APPLICATION_TAG_CHANNEL_VALUE,
    /* BACnetLogRecord */
    BACNET_APPLICATION_TAG_LOG_RECORD,
    /* BACnetTimerChangeValue */
    BACNET_APPLICATION_TAG_TIMER_VALUE,
    /* no-value - context tagged null */
    BACNET_APPLICATION_TAG_NO_VALUE
};

/**
 * @addtogroup bacnet_tests
 * @{
 */

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacapp_tests, test_bacapp_decode_application_data)
#else
static void test_bacapp_decode_application_data(void)
#endif
{
    uint8_t apdu[128] = { 0 };
    // unsigned max_apdu_len = sizeof(apdu);
    BACNET_APPLICATION_DATA_VALUE value = { 0 };

    zassert_equal(
        bacapp_decode_application_data(NULL, sizeof(apdu), &value), 0, NULL);
    zassert_equal(bacapp_decode_application_data(apdu, 0, &value), 0, NULL);
    zassert_equal(
        bacapp_decode_application_data(apdu, sizeof(apdu), NULL), 0, NULL);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacapp_tests, test_bacapp_decode_data_len)
#else
static void test_bacapp_decode_data_len(void)
#endif
{
    uint8_t apdu[3] = { 0 };
    uint32_t len_value_type = 0;
    int expected_value = 0;

    zassert_equal(
        bacapp_decode_data_len(NULL, BACNET_APPLICATION_TAG_NULL, sizeof(apdu)),
        0, NULL);
    zassert_equal(
        bacapp_decode_data_len(apdu, UINT8_MAX, sizeof(apdu)), 0, NULL);

    expected_value = INT_MAX;
    zassert_equal(
        bacapp_decode_data_len(
            apdu, BACNET_APPLICATION_TAG_UNSIGNED_INT, UINT32_MAX),
        expected_value, NULL);

    zassert_equal(
        bacapp_decode_data_len(apdu, BACNET_APPLICATION_TAG_NULL, sizeof(apdu)),
        0, NULL);
    zassert_equal(
        bacapp_decode_data_len(
            apdu, BACNET_APPLICATION_TAG_BOOLEAN, sizeof(apdu)),
        0, NULL);

    len_value_type = INT32_MAX - 1;
    expected_value = (int)len_value_type;
    zassert_equal(
        bacapp_decode_data_len(
            apdu, BACNET_APPLICATION_TAG_UNSIGNED_INT, len_value_type),
        expected_value, NULL);

    len_value_type = INT32_MAX - 2;
    expected_value = (int)len_value_type;
    zassert_equal(
        bacapp_decode_data_len(
            apdu, BACNET_APPLICATION_TAG_SIGNED_INT, len_value_type),
        expected_value, NULL);

    len_value_type = INT32_MAX - 5;
    expected_value = (int)len_value_type;
    zassert_equal(
        bacapp_decode_data_len(
            apdu, BACNET_APPLICATION_TAG_REAL, len_value_type),
        expected_value, NULL);

    len_value_type = INT32_MAX - 9;
    expected_value = (int)len_value_type;
    zassert_equal(
        bacapp_decode_data_len(
            apdu, BACNET_APPLICATION_TAG_DOUBLE, len_value_type),
        expected_value, NULL);

    len_value_type = INT32_MAX - 13;
    expected_value = (int)len_value_type;
    zassert_equal(
        bacapp_decode_data_len(
            apdu, BACNET_APPLICATION_TAG_OCTET_STRING, len_value_type),
        expected_value, NULL);

    len_value_type = INT32_MAX - 17;
    expected_value = (int)len_value_type;
    zassert_equal(
        bacapp_decode_data_len(
            apdu, BACNET_APPLICATION_TAG_CHARACTER_STRING, len_value_type),
        expected_value, NULL);

    len_value_type = INT32_MAX - 19;
    expected_value = (int)len_value_type;
    zassert_equal(
        bacapp_decode_data_len(
            apdu, BACNET_APPLICATION_TAG_BIT_STRING, len_value_type),
        expected_value, NULL);

    len_value_type = INT32_MAX - 23;
    expected_value = (int)len_value_type;
    zassert_equal(
        bacapp_decode_data_len(
            apdu, BACNET_APPLICATION_TAG_ENUMERATED, len_value_type),
        expected_value, NULL);

    len_value_type = INT32_MAX - 29;
    expected_value = (int)len_value_type;
    zassert_equal(
        bacapp_decode_data_len(
            apdu, BACNET_APPLICATION_TAG_DATE, len_value_type),
        expected_value, NULL);

    len_value_type = INT32_MAX - 31;
    expected_value = (int)len_value_type;
    zassert_equal(
        bacapp_decode_data_len(
            apdu, BACNET_APPLICATION_TAG_TIME, len_value_type),
        expected_value, NULL);

    len_value_type = INT32_MAX - 37;
    expected_value = (int)len_value_type;
    zassert_equal(
        bacapp_decode_data_len(
            apdu, BACNET_APPLICATION_TAG_OBJECT_ID, len_value_type),
        expected_value, NULL);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacapp_tests, test_bacapp_copy)
#else
static void test_bacapp_copy(void)
#endif
{
    int i = 0;

    BACNET_APPLICATION_DATA_VALUE src_value = { 0 };
    BACNET_APPLICATION_DATA_VALUE dest_value = { 0 };

    zassert_false(bacapp_copy(NULL, &src_value), NULL);
    zassert_false(bacapp_copy(&dest_value, NULL), NULL);

    memset(&src_value, 0xAA, sizeof(src_value));
    memset(&dest_value, 0, sizeof(dest_value));
    zassert_true(bacapp_copy(&dest_value, &src_value), NULL);
    zassert_equal(dest_value.tag, src_value.tag, NULL);
    zassert_equal(dest_value.next, src_value.next, NULL);

    for (i = 0; i < ARRAY_SIZE(tag_list); ++i) {
        BACNET_APPLICATION_TAG tag = tag_list[i];
        bool result;
        bool expected_result = true;

#if !defined(BACAPP_NULL)
        if (tag == BACNET_APPLICATION_TAG_NULL) {
            expected_result = false;
        }
#endif

        memset(&src_value, 0, sizeof(src_value));
        src_value.next = NULL;
        memset(&dest_value, 0xBB, sizeof(dest_value));
        dest_value.next = NULL;
        src_value.tag = tag;
        result = bacapp_copy(&dest_value, &src_value);
        zassert_equal(result, expected_result, NULL);
        result = bacapp_same_value(&dest_value, &src_value);
        if (!result) {
            printf(
                "bacapp: same-value of tag=%s[%u]\n",
                bactext_application_tag_name(tag), tag);
        }
        zassert_true(result, NULL);
        zassert_equal(dest_value.next, src_value.next, NULL);
    }
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacapp_tests, test_bacapp_value_list_init)
#else
static void test_bacapp_value_list_init(void)
#endif
{
    BACNET_APPLICATION_DATA_VALUE value[2] = { { 0 } };
    size_t max_count = 0;
    size_t count = 0;

    /* Verify NULL ptr is properly handled */
    bacapp_value_list_init(NULL, 1);

    /* Verify zero length is properly handled */
    value[0] = value[1]; /* Struct copy */
    bacapp_value_list_init(&value[0], 0);
    zassert_equal(memcmp(&value[0], &value[1], sizeof(value[1])), 0, NULL);
    /* Verify one structure is initialized correctly */
    for (max_count = 1; max_count < sizeof(value) / sizeof(value[0]);
         ++max_count) {
        memset(value, 0, sizeof(value));
        max_count = 1;
        bacapp_value_list_init(&value[0], max_count);

        for (count = 0; count < max_count; ++count) {
            zassert_equal(value[count].tag, BACNET_APPLICATION_TAG_NULL, NULL);
            zassert_equal(value[count].context_specific, 0, NULL);
            zassert_equal(value[count].context_tag, 0, NULL);
            zassert_equal(
                value[count].next,
                ((count + 1 >= max_count) ? NULL : &value[count + 1]), NULL);
        }
    }
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacapp_tests, test_bacapp_property_value_list)
#else
static void test_bacapp_property_value_list(void)
#endif
{
    BACNET_PROPERTY_VALUE value[2] = { { 0 } };
    size_t max_count = 0;
    size_t count = 0;
    int len, test_len;
    uint8_t apdu[480];
    bool status;

    /* Verify NULL ptr is properly handled */
    bacapp_property_value_list_init(NULL, 1);

    /* Verify zero length is properly handled */
    value[0] = value[1]; /* Struct copy */
    bacapp_property_value_list_init(&value[0], 0);
    zassert_equal(memcmp(&value[0], &value[1], sizeof(value[1])), 0, NULL);

    /* Verify one structure is initialized correctly */
    for (max_count = 1; max_count < ARRAY_SIZE(value); ++max_count) {
        memset(value, 0, sizeof(value));
        max_count = 1;
        bacapp_property_value_list_init(&value[0], max_count);

        for (count = 0; count < max_count; ++count) {
            zassert_equal(
                value[count].propertyIdentifier, MAX_BACNET_PROPERTY_ID, NULL);
            zassert_equal(
                value[count].propertyArrayIndex, BACNET_ARRAY_ALL, NULL);
            zassert_equal(value[count].priority, BACNET_NO_PRIORITY, NULL);
            zassert_equal(
                value[count].next,
                ((count + 1 >= max_count) ? NULL : &value[count + 1]), NULL);
        }
    }
    bacapp_property_value_list_link(value, ARRAY_SIZE(value));
    value[0].propertyIdentifier = 1;
    value[0].propertyArrayIndex = 1;
    value[0].priority = 1;
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_UNSIGNED_INT, "1", &value[0].value);
    zassert_true(status, NULL);
    test_len = bacapp_property_value_encode(NULL, &value[0]);
    zassert_true(test_len > 0, NULL);
    len = bacapp_property_value_encode(apdu, &value[0]);
    zassert_true(len > 0, NULL);
    test_len = bacapp_property_value_decode(apdu, sizeof(apdu), &value[1]);
    zassert_equal(len, test_len, "len=%d test_len=%d", len, test_len);
    test_len = bacapp_property_value_decode(apdu, sizeof(apdu), NULL);
    zassert_equal(len, test_len, "len=%d test_len=%d", len, test_len);
    while (len) {
        len--;
        test_len = bacapp_property_value_decode(apdu, len, &value[1]);
        if (test_len != BACNET_STATUS_ERROR) {
            /* shorter packet leaves off the OPTIONAL priority */
            zassert_equal(len, test_len, "len=%d test_len=%d", len, test_len);
            zassert_equal(
                value[1].priority, BACNET_NO_PRIORITY, "priority=%u",
                (unsigned)value[1].priority);
        } else {
            zassert_equal(
                test_len, BACNET_STATUS_ERROR, "len=%d test_len=%d", len,
                test_len);
            test_len = bacapp_property_value_decode(apdu, len, NULL);
            zassert_equal(
                test_len, BACNET_STATUS_ERROR, "len=%d test_len=%d", len,
                test_len);
        }
    }
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacapp_tests, test_bacapp_same_value)
#else
static void test_bacapp_same_value(void)
#endif
{
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_APPLICATION_DATA_VALUE test_value = { 0 };

    zassert_false(bacapp_same_value(NULL, &test_value), NULL);
    zassert_false(bacapp_same_value(&value, NULL), NULL);

    value.tag = ~test_value.tag;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);

    test_value.tag = BACNET_APPLICATION_TAG_NULL;
    value.tag = test_value.tag;
#if defined(BACAPP_NULL)
    zassert_true(bacapp_same_value(&value, &test_value), NULL);
#else
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#endif

    test_value.tag = BACNET_APPLICATION_TAG_BOOLEAN;
    value.tag = test_value.tag;
#if defined(BACAPP_BOOLEAN)
    zassert_true(bacapp_same_value(&value, &test_value), NULL);
    value.type.Boolean = !test_value.type.Boolean;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#else
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#endif

    memset(&test_value, 0, sizeof(test_value));
    test_value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value = test_value; /* Struct copy */
#if defined(BACAPP_UNSIGNED)
    zassert_true(bacapp_same_value(&value, &test_value), NULL);
    value.type.Unsigned_Int = ~test_value.type.Unsigned_Int;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#else
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#endif

    memset(&test_value, 0, sizeof(test_value));
    test_value.tag = BACNET_APPLICATION_TAG_SIGNED_INT;
    value = test_value; /* Struct copy */
#if defined(BACAPP_SIGNED)
    zassert_true(bacapp_same_value(&value, &test_value), NULL);
    value.type.Signed_Int = test_value.type.Signed_Int + 1;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#else
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#endif

    memset(&test_value, 0, sizeof(test_value));
    test_value.tag = BACNET_APPLICATION_TAG_REAL;
    value = test_value; /* Struct copy */
#if defined(BACAPP_REAL)
    zassert_true(bacapp_same_value(&value, &test_value), NULL);
    value.type.Real = test_value.type.Real + 1.0f;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#else
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#endif

    memset(&test_value, 0, sizeof(test_value));
    test_value.tag = BACNET_APPLICATION_TAG_DOUBLE;
    value = test_value; /* Struct copy */
#if defined(BACAPP_DOUBLE)
    zassert_true(bacapp_same_value(&value, &test_value), NULL);
    value.type.Double = test_value.type.Double + 1.0;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#else
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#endif

    memset(&test_value, 0, sizeof(test_value));
    test_value.tag = BACNET_APPLICATION_TAG_ENUMERATED;
    value = test_value; /* Struct copy */
#if defined(BACAPP_ENUMERATED)
    zassert_true(bacapp_same_value(&value, &test_value), NULL);
    value.type.Enumerated = test_value.type.Enumerated + 1;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#else
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#endif

    memset(&test_value, 0, sizeof(test_value));
    test_value.tag = BACNET_APPLICATION_TAG_DATE;
    value = test_value; /* Struct copy */
#if defined(BACAPP_DATE)
    zassert_true(bacapp_same_value(&value, &test_value), NULL);
    value.type.Date.day = test_value.type.Date.day + 1;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
    value = test_value; /* Struct copy */
    value.type.Date.month = test_value.type.Date.month + 1;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
    value = test_value; /* Struct copy */
    value.type.Date.year = test_value.type.Date.year + 1;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#else
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#endif

#if 0 /*REVISIT: wday is not compared! */
    value = test_value;  /* Struct copy */
    value.type.Date.wday = test_value.type.Date.wday + 1;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#endif

    memset(&test_value, 0, sizeof(test_value));
    test_value.tag = BACNET_APPLICATION_TAG_TIME;
    value = test_value; /* Struct copy */
#if defined(BACAPP_TIME)
    zassert_true(bacapp_same_value(&value, &test_value), NULL);
    value = test_value; /* Struct copy */
    value.type.Time.hour = test_value.type.Time.hour + 1;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);

    value = test_value; /* Struct copy */
    value.type.Time.min = test_value.type.Time.min + 1;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);

    value = test_value; /* Struct copy */
    value.type.Time.sec = test_value.type.Time.sec + 1;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);

    value = test_value; /* Struct copy */
    value.type.Time.hundredths = test_value.type.Time.hundredths + 1;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#else
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#endif

    memset(&test_value, 0, sizeof(test_value));
    test_value.tag = BACNET_APPLICATION_TAG_OBJECT_ID;
    value = test_value; /* Struct copy */
#if defined(BACAPP_OBJECT_ID)
    zassert_true(bacapp_same_value(&value, &test_value), NULL);
    value = test_value; /* Struct copy */
    value.type.Object_Id.type = test_value.type.Object_Id.type + 1;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);

    value = test_value; /* Struct copy */
    value.type.Object_Id.instance = test_value.type.Object_Id.instance + 1;
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#else
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#endif

    memset(&test_value, 0, sizeof(test_value));
    test_value.tag = BACNET_APPLICATION_TAG_CHARACTER_STRING;
    value = test_value; /* Struct copy */
#if defined(BACAPP_CHARACTER_STRING)
    zassert_true(bacapp_same_value(&value, &test_value), NULL);
#else
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#endif

    memset(&test_value, 0, sizeof(test_value));
    test_value.tag = BACNET_APPLICATION_TAG_OCTET_STRING;
    value = test_value; /* Struct copy */
#if defined(BACAPP_OCTET_STRING)
    zassert_true(bacapp_same_value(&value, &test_value), NULL);
#else
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#endif

    memset(&test_value, 0, sizeof(test_value));
    test_value.tag = BACNET_APPLICATION_TAG_BIT_STRING;
    value = test_value; /* Struct copy */
#if defined(BACAPP_BIT_STRING)
    zassert_true(bacapp_same_value(&value, &test_value), NULL);
#else
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#endif

    memset(&test_value, 0, sizeof(test_value));
    test_value.tag = BACNET_APPLICATION_TAG_LIGHTING_COMMAND;
    value = test_value; /* Struct copy */
#if defined(BACAPP_LIGHTING_COMMAND)
    zassert_true(bacapp_same_value(&value, &test_value), NULL);
#else
    zassert_false(bacapp_same_value(&value, &test_value), NULL);
#endif
}

/**
 * @brief Test
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacapp_tests, testBACnetApplicationData_Safe)
#else
static void testBACnetApplicationData_Safe(void)
#endif
{
    int i;
    uint8_t apdu[MAX_APDU];
    int len = 0;
    int apdu_len;
    BACNET_APPLICATION_DATA_VALUE input_value[13];
    uint32_t len_segment[13];
    uint32_t single_length_segment;
    BACNET_APPLICATION_DATA_VALUE value = { 0 };

    for (i = 0; i < 13; i++) {
        input_value[i].tag = (BACNET_APPLICATION_TAG)i;
        input_value[i].context_specific = 0;
        input_value[i].context_tag = 0;
        input_value[i].next = NULL;
        switch (input_value[i].tag) {
            case BACNET_APPLICATION_TAG_NULL:
                /* NULL: no data */
                break;

            case BACNET_APPLICATION_TAG_BOOLEAN:
                input_value[i].type.Boolean = true;
                break;

            case BACNET_APPLICATION_TAG_UNSIGNED_INT:
                input_value[i].type.Unsigned_Int = 0xDEADBEEF;
                break;

            case BACNET_APPLICATION_TAG_SIGNED_INT:
                input_value[i].type.Signed_Int = 0x00C0FFEE;
                break;
            case BACNET_APPLICATION_TAG_REAL:
                input_value[i].type.Real = 3.141592654f;
                break;
            case BACNET_APPLICATION_TAG_DOUBLE:
                input_value[i].type.Double = 2.32323232323;
                break;

            case BACNET_APPLICATION_TAG_OCTET_STRING: {
                uint8_t test_octet[5] = { "Karg" };
                octetstring_init(
                    &input_value[i].type.Octet_String, test_octet,
                    sizeof(test_octet));
            } break;

            case BACNET_APPLICATION_TAG_CHARACTER_STRING:
                characterstring_init_ansi(
                    &input_value[i].type.Character_String, "Hello There!");
                break;

            case BACNET_APPLICATION_TAG_BIT_STRING:
                bitstring_init(&input_value[i].type.Bit_String);
                bitstring_set_bit(&input_value[i].type.Bit_String, 0, true);
                bitstring_set_bit(&input_value[i].type.Bit_String, 1, false);
                bitstring_set_bit(&input_value[i].type.Bit_String, 2, false);
                bitstring_set_bit(&input_value[i].type.Bit_String, 3, true);
                bitstring_set_bit(&input_value[i].type.Bit_String, 4, false);
                bitstring_set_bit(&input_value[i].type.Bit_String, 5, true);
                bitstring_set_bit(&input_value[i].type.Bit_String, 6, true);
                break;

            case BACNET_APPLICATION_TAG_ENUMERATED:
                input_value[i].type.Enumerated = 0x0BADF00D;
                break;

            case BACNET_APPLICATION_TAG_DATE:
                input_value[i].type.Date.day = 10;
                input_value[i].type.Date.month = 9;
                input_value[i].type.Date.wday = 3;
                input_value[i].type.Date.year = 1998;
                break;

            case BACNET_APPLICATION_TAG_TIME:
                input_value[i].type.Time.hour = 12;
                input_value[i].type.Time.hundredths = 56;
                input_value[i].type.Time.min = 20;
                input_value[i].type.Time.sec = 41;
                break;

            case BACNET_APPLICATION_TAG_OBJECT_ID:
                input_value[i].type.Object_Id.instance = 1234;
                input_value[i].type.Object_Id.type = 12;
                break;

            default:
                break;
        }
        single_length_segment = bacapp_encode_data(&apdu[len], &input_value[i]);
        zassert_true(single_length_segment > 0, NULL);
        /* len_segment is accumulated length */
        if (i == 0) {
            len_segment[i] = single_length_segment;
        } else {
            len_segment[i] = single_length_segment + len_segment[i - 1];
        }
        len = len_segment[i];
    }
    /*
     ** Start processing packets at processivly truncated lengths
     */

    for (apdu_len = len; apdu_len >= 0; apdu_len--) {
        bool status;
        bool expected_status;
        for (i = 0; i < 14; i++) {
            if (i == 13) {
                expected_status = false;
            } else {
                if (apdu_len < len_segment[i]) {
                    expected_status = false;
                } else {
                    expected_status = true;
                }
            }
            status = bacapp_decode_application_data_safe(
                i == 0 ? apdu : NULL, apdu_len, &value);

            zassert_equal(status, expected_status, NULL);
            if (status) {
                zassert_equal(value.tag, i, NULL);
                zassert_true(bacapp_same_value(&input_value[i], &value), NULL);
                zassert_true(!value.context_specific, NULL);
                zassert_is_null(value.next, NULL);
            } else {
                break;
            }
        }
    }
}

/**
 * @brief Test
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacapp_tests, testBACnetApplicationDataLength)
#else
static void testBACnetApplicationDataLength(void)
#endif
{
    int apdu_len = 0; /* total length of the apdu, return value */
    int len = 0; /* total length of the apdu, return value */
    int test_len = 0; /* length of the data */
    uint8_t apdu[480] = { 0 };
    BACNET_TIME local_time;
    BACNET_DATE local_date;

    /* create some constructed data */
    /* 1. zero elements */
    test_len = 0;
    apdu_len = 0;
    len = encode_opening_tag(&apdu[apdu_len], 3);
    apdu_len += len;
    len = encode_closing_tag(&apdu[apdu_len], 3);
    apdu_len += len;
    /* verify the length of the data inside the opening/closing tags */
    len = bacnet_enclosed_data_length(&apdu[0], apdu_len);
    zassert_equal(test_len, len, NULL);

    /* 2. application tagged data, one element */
    test_len = 0;
    apdu_len = 0;
    len = encode_opening_tag(&apdu[apdu_len], 3);
    apdu_len += len;
    len = encode_application_unsigned(&apdu[apdu_len], 4194303);
    test_len += len;
    apdu_len += len;
    len = encode_closing_tag(&apdu[apdu_len], 3);
    apdu_len += len;
    /* verify the length of the data inside the opening/closing tags */
    len = bacnet_enclosed_data_length(&apdu[0], apdu_len);
    zassert_equal(test_len, len, NULL);

    /* 3. application tagged data, multiple elements */
    test_len = 0;
    apdu_len = 0;
    len = encode_opening_tag(&apdu[apdu_len], 3);
    apdu_len += len;
    len = encode_application_null(&apdu[apdu_len]);
    test_len += len;
    apdu_len += len;
    len = encode_application_null(&apdu[apdu_len]);
    test_len += len;
    apdu_len += len;
    len = encode_application_unsigned(&apdu[apdu_len], 1);
    test_len += len;
    apdu_len += len;
    len = encode_application_unsigned(&apdu[apdu_len], 42);
    test_len += len;
    apdu_len += len;
    len = encode_application_unsigned(&apdu[apdu_len], 91);
    test_len += len;
    apdu_len += len;
    len = encode_application_null(&apdu[apdu_len]);
    test_len += len;
    apdu_len += len;
    len = encode_application_null(&apdu[apdu_len]);
    test_len += len;
    apdu_len += len;
    len = encode_application_null(&apdu[apdu_len]);
    test_len += len;
    apdu_len += len;
    len = encode_application_null(&apdu[apdu_len]);
    test_len += len;
    apdu_len += len;
    len = encode_application_null(&apdu[apdu_len]);
    test_len += len;
    apdu_len += len;
    len = encode_application_null(&apdu[apdu_len]);
    test_len += len;
    apdu_len += len;
    len = encode_application_null(&apdu[apdu_len]);
    test_len += len;
    apdu_len += len;
    len = encode_application_null(&apdu[apdu_len]);
    test_len += len;
    apdu_len += len;
    len = encode_application_null(&apdu[apdu_len]);
    test_len += len;
    apdu_len += len;
    len = encode_application_null(&apdu[apdu_len]);
    test_len += len;
    apdu_len += len;
    len = encode_application_null(&apdu[apdu_len]);
    test_len += len;
    apdu_len += len;
    len = encode_closing_tag(&apdu[apdu_len], 3);
    apdu_len += len;
    /* verify the length of the data inside the opening/closing tags */
    len = bacnet_enclosed_data_length(&apdu[0], apdu_len);
    zassert_equal(test_len, len, NULL);

    /* 4. complex datatype - one element */
    test_len = 0;
    apdu_len = 0;
    len = encode_opening_tag(&apdu[apdu_len], 3);
    apdu_len += len;
    len = encode_opening_tag(&apdu[apdu_len], 3);
    test_len += len;
    apdu_len += len;
    local_date.year = 2006; /* AD */
    local_date.month = 4; /* 1=Jan */
    local_date.day = 1; /* 1..31 */
    local_date.wday = 6; /* 1=Monday */
    len = encode_application_date(&apdu[apdu_len], &local_date);
    test_len += len;
    apdu_len += len;
    local_time.hour = 7;
    local_time.min = 0;
    local_time.sec = 3;
    local_time.hundredths = 1;
    len = encode_application_time(&apdu[apdu_len], &local_time);
    test_len += len;
    apdu_len += len;
    len = encode_closing_tag(&apdu[apdu_len], 3);
    test_len += len;
    apdu_len += len;
    len = encode_closing_tag(&apdu[apdu_len], 3);
    apdu_len += len;
    /* verify the length of the data inside the opening/closing tags */
    len = bacnet_enclosed_data_length(&apdu[0], apdu_len);
    zassert_equal(test_len, len, NULL);

    /* 5. complex datatype - multiple elements */

    /* 6. context tagged data, one element */
    test_len = 0;
    apdu_len = 0;
    len = encode_opening_tag(&apdu[apdu_len], 3);
    apdu_len += len;
    len = encode_context_unsigned(&apdu[apdu_len], 1, 91);
    test_len += len;
    apdu_len += len;
    len = encode_closing_tag(&apdu[apdu_len], 3);
    apdu_len += len;
    /* verify the length of the data inside the opening/closing tags */
    len = bacnet_enclosed_data_length(&apdu[0], apdu_len);
    zassert_equal(test_len, len, NULL);

    /* 7. context opening & closing tag */
    test_len = 0;
    apdu_len = 0;
    len = encode_opening_tag(&apdu[apdu_len], 3);
    apdu_len += len;
    len = encode_opening_tag(&apdu[apdu_len], 0);
    apdu_len += len;
    test_len += len;
    len = encode_closing_tag(&apdu[apdu_len], 0);
    apdu_len += len;
    test_len += len;
    len = encode_closing_tag(&apdu[apdu_len], 3);
    apdu_len += len;
    /* verify the length of the data inside the opening/closing tags */
    len = bacnet_enclosed_data_length(&apdu[0], apdu_len);
    zassert_equal(test_len, len, NULL);
}

/**
 * @brief Test
 */
static bool
verifyBACnetApplicationDataValue(const BACNET_APPLICATION_DATA_VALUE *value)
{
    uint8_t apdu[480] = { 0 };
    int apdu_len = 0;
    int null_len = 0;
    int test_len = 0;
    int len = 0;
    bool status = false;
    BACNET_APPLICATION_DATA_VALUE test_value = { 0 };

    /* 1. test that encode length matches NULL */
    apdu_len = bacapp_encode_application_data(&apdu[0], value);
    zassert_true(apdu_len > 0, NULL);
    null_len = bacapp_encode_application_data(NULL, value);
    zassert_equal(apdu_len, null_len, NULL);
    /* 2. test that value decoded from buffer matches incoming value */
    test_len = bacapp_decode_application_data(&apdu[0], apdu_len, &test_value);
    zassert_true(test_len != BACNET_STATUS_ERROR, NULL);
    status = bacapp_same_value(value, &test_value);
    /* 3. test that decoded buffer matches encoded buffer */
    while (apdu_len) {
        apdu_len--;
        test_len =
            bacapp_decode_application_data(&apdu[0], apdu_len, &test_value);
        if (apdu_len == 0) {
            zassert_equal(
                test_len, 0, "tag=%u apdu_len=%d test_len=%d\n", value->tag,
                apdu_len, test_len);
        } else {
            zassert_equal(
                test_len, BACNET_STATUS_ERROR,
                "tag=%u apdu_len=%d test_len=%d null_len=%d\n", value->tag,
                apdu_len, test_len, null_len);
        }
    }
    /* 4. test bacnet_enclosed_data_length() matches APDU buffer length */
    apdu_len = 0;
    test_len = 0;
    len = encode_opening_tag(&apdu[0], 3);
    apdu_len += len;
    len = bacapp_encode_application_data(&apdu[apdu_len], value);
    test_len += len;
    apdu_len += len;
    len = encode_closing_tag(&apdu[apdu_len], 3);
    apdu_len += len;
    /* verify the length of the data inside the opening/closing tags */
    len = bacnet_enclosed_data_length(&apdu[0], apdu_len);
    zassert_equal(test_len, len, NULL);
    zassert_equal(null_len, len, NULL);

    return status;
}

/**
 * @brief Test
 */
static void verifyBACnetComplexDataValue(
    const BACNET_APPLICATION_DATA_VALUE *value,
    BACNET_OBJECT_TYPE object_type,
    BACNET_PROPERTY_ID prop)
{
    uint8_t apdu[480] = { 0 };
    int apdu_len = 0;
    int null_len = 0;
    int test_len = 0;
    int len = 0;
    BACNET_APPLICATION_DATA_VALUE test_value = { 0 };
    bool status = false;

    /* 1. test that encode length matches NULL */
    apdu_len = bacapp_encode_application_data(&apdu[0], value);
    zassert_true(apdu_len > 0, NULL);
    null_len = bacapp_encode_application_data(NULL, value);
    zassert_equal(apdu_len, null_len, "encoded length=%d", apdu_len);
    /* 2. test that value decoded from buffer matches incoming value */
    apdu_len = bacapp_decode_known_property(
        &apdu[0], apdu_len, &test_value, object_type, prop);
    zassert_true(
        apdu_len != BACNET_STATUS_ERROR, "decoded length=%d", apdu_len);
    zassert_true(apdu_len > 0, "decoded length=%d", apdu_len);
    status = bacapp_same_value(value, &test_value);
    if (!status) {
        null_len = 0;
    }
    zassert_true(
        status, "bacapp: same-value of tag=%s[%u]\n",
        bactext_application_tag_name(value->tag), value->tag);
    /* 3. test bacnet_enclosed_data_length() matches APDU buffer length */
    apdu_len = 0;
    test_len = 0;
    len = encode_opening_tag(&apdu[0], 3);
    apdu_len += len;
    len = bacapp_encode_application_data(&apdu[apdu_len], value);
    test_len += len;
    apdu_len += len;
    len = encode_closing_tag(&apdu[apdu_len], 3);
    apdu_len += len;
    /* verify the length of the data inside the opening/closing tags */
    len = bacnet_enclosed_data_length(&apdu[0], apdu_len);
    zassert_equal(test_len, len, NULL);
    zassert_equal(null_len, len, NULL);
}

/**
 * @brief Test
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacapp_tests, testBACnetApplicationData)
#else
static void testBACnetApplicationData(void)
#endif
{
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    bool status = false;

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_NULL, NULL, &value);
    zassert_true(status, NULL);
    status = verifyBACnetApplicationDataValue(&value);
    zassert_true(status, NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_BOOLEAN, "1", &value);
    zassert_true(status, NULL);
    zassert_true(value.type.Boolean, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_BOOLEAN, "0", &value);
    zassert_true(status, NULL);
    zassert_false(value.type.Boolean, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_UNSIGNED_INT, "0", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Unsigned_Int, 0, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_UNSIGNED_INT, "0xFFFF", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Unsigned_Int, 0xFFFF, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_UNSIGNED_INT, "0xFFFFFFFF", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Unsigned_Int, 0xFFFFFFFF, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_SIGNED_INT, "0", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Signed_Int, 0, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_SIGNED_INT, "-1", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Signed_Int, -1, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_SIGNED_INT, "32768", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Signed_Int, 32768, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_SIGNED_INT, "-32768", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Signed_Int, -32768, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_REAL, "0.0", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_REAL, "-1.0", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_REAL, "1.0", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_REAL, "3.14159", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_REAL, "-3.14159", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_DOUBLE, "0.0", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_DOUBLE, "-1.0", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_DOUBLE, "1.0", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_DOUBLE, "3.14159", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_DOUBLE, "-3.14159", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_OCTET_STRING, "1234567890ABCDEF", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_OCTET_STRING, "12-34-56-78-90-AB-CD-EF", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_OCTET_STRING, "12 34 56 78 90 AB CD EF", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    /* test empty string */
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_OCTET_STRING, "", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_CHARACTER_STRING, "Karg!", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    /* test empty string */
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_CHARACTER_STRING, "", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_BIT_STRING, "1011010010011111", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_BIT_STRING, "111100001111", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_ENUMERATED, "0", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Enumerated, 0, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_ENUMERATED, "0xFFFF", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Enumerated, 0xFFFF, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_ENUMERATED, "0xFFFFFFFF", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Enumerated, 0xFFFFFFFF, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_DATE, "2005/5/22:1", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Date.year, 2005, NULL);
    zassert_equal(value.type.Date.month, 5, NULL);
    zassert_equal(value.type.Date.day, 22, NULL);
    zassert_equal(value.type.Date.wday, 1, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    /* Happy Valentines Day! */
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_DATE, "2007/2/14", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Date.year, 2007, NULL);
    zassert_equal(value.type.Date.month, 2, NULL);
    zassert_equal(value.type.Date.day, 14, NULL);
    zassert_equal(value.type.Date.wday, BACNET_WEEKDAY_WEDNESDAY, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    /* Wildcard Values */
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_DATE, "2155/255/255:255", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Date.year, 2155, NULL);
    zassert_equal(value.type.Date.month, 255, NULL);
    zassert_equal(value.type.Date.day, 255, NULL);
    zassert_equal(value.type.Date.wday, 255, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_TIME, "23:59:59.12", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Time.hour, 23, NULL);
    zassert_equal(value.type.Time.min, 59, NULL);
    zassert_equal(value.type.Time.sec, 59, NULL);
    zassert_equal(value.type.Time.hundredths, 12, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_TIME, "23:59:59", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Time.hour, 23, NULL);
    zassert_equal(value.type.Time.min, 59, NULL);
    zassert_equal(value.type.Time.sec, 59, NULL);
    zassert_equal(value.type.Time.hundredths, 0, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_TIME, "23:59", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Time.hour, 23, NULL);
    zassert_equal(value.type.Time.min, 59, NULL);
    zassert_equal(value.type.Time.sec, 0, NULL);
    zassert_equal(value.type.Time.hundredths, 0, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    /* Wildcard Values */
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_TIME, "255:255:255.255", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Time.hour, 255, NULL);
    zassert_equal(value.type.Time.min, 255, NULL);
    zassert_equal(value.type.Time.sec, 255, NULL);
    zassert_equal(value.type.Time.hundredths, 255, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_OBJECT_ID, "0:100", &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Object_Id.type, 0, NULL);
    zassert_equal(value.type.Object_Id.instance, 100, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_OBJECT_ID, "8:4194303", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_OBJECT_ID, "0:0", &value);
    zassert_true(status, NULL);
    zassert_true(verifyBACnetApplicationDataValue(&value), NULL);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_HOST_N_PORT, "192", &value);
    zassert_false(status, NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_HOST_N_PORT, "192.168.1.1", &value);
    zassert_true(status, NULL);
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_HOST_N_PORT, "192.168.1.1:47808", &value);
    zassert_true(status, NULL);
    verifyBACnetComplexDataValue(
        &value, OBJECT_NETWORK_PORT, PROP_FD_BBMD_ADDRESS);
    verifyBACnetComplexDataValue(
        &value, OBJECT_NETWORK_PORT, PROP_BACNET_IP_GLOBAL_ADDRESS);

    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_BDT_ENTRY, "192.168.1.1:47808,255.255.255.255",
        &value);
    zassert_true(status, NULL);
    verifyBACnetComplexDataValue(
        &value, OBJECT_NETWORK_PORT, PROP_BBMD_BROADCAST_DISTRIBUTION_TABLE);

    {
        /* BACnetVMACEntry: a ZigBee node's VMAC and its native address,
           the EUI64 and the endpoint (Annex O) */
        static const uint8_t vmac_apdu[] = { 0x0B, 0x00, 0x00, 0x64, 0x1D,
                                             0x09, 0x00, 0x12, 0x4B, 0x00,
                                             0x29, 0xE7, 0xF2, 0x69, 0x06 };
        /* 19 octets: one more than BACNET_VMAC_MAC_MAX */
        static const uint8_t vmac_too_long[] = {
            0x0B, 0x00, 0x00, 0x64, 0x1D, 0x13, 0, 0, 0, 0, 0, 0, 0,
            0,    0,    0,    0,    0,    0,    0, 0, 0, 0, 0, 0
        };
        BACNET_APPLICATION_DATA_VALUE vmac_value = { 0 };
        BACNET_OBJECT_PROPERTY_VALUE object_value = { 0 };
        char vmac_text[64] = "";
        int vmac_len = 0;

        vmac_len = bacapp_decode_known_property(
            vmac_apdu, sizeof(vmac_apdu), &vmac_value, OBJECT_NETWORK_PORT,
            PROP_VIRTUAL_MAC_ADDRESS_TABLE);
        zassert_equal(vmac_len, sizeof(vmac_apdu), NULL);
        zassert_equal(vmac_value.tag, BACNET_APPLICATION_TAG_VMAC_ENTRY, NULL);
        zassert_equal(
            vmac_value.type.VMAC_Entry.virtual_mac_address.len, 3, NULL);
        zassert_equal(
            vmac_value.type.VMAC_Entry.native_mac_address_len, 9, NULL);
        verifyBACnetComplexDataValue(
            &vmac_value, OBJECT_NETWORK_PORT, PROP_VIRTUAL_MAC_ADDRESS_TABLE);
        object_value.object_type = OBJECT_NETWORK_PORT;
        object_value.object_property = PROP_VIRTUAL_MAC_ADDRESS_TABLE;
        object_value.array_index = BACNET_ARRAY_ALL;
        object_value.value = &vmac_value;
        bacapp_snprintf_value(vmac_text, sizeof(vmac_text), &object_value);
        zassert_true(
            strcmp(vmac_text, "{000064,00124B0029E7F26906}") == 0, "%s",
            vmac_text);
        /* a native address longer than the entry holds is refused */
        vmac_len = bacapp_decode_known_property(
            vmac_too_long, sizeof(vmac_too_long), &vmac_value,
            OBJECT_NETWORK_PORT, PROP_VIRTUAL_MAC_ADDRESS_TABLE);
        zassert_true(vmac_len < 0, "decoded length=%d", vmac_len);
        /* and an entry whose lengths exceed its arrays is not encoded */
        vmac_value.tag = BACNET_APPLICATION_TAG_VMAC_ENTRY;
        vmac_value.type.VMAC_Entry.virtual_mac_address.len = 3;
        vmac_value.type.VMAC_Entry.native_mac_address_len =
            BACNET_VMAC_MAC_MAX + 1;
        zassert_equal(
            bacapp_encode_application_data(NULL, &vmac_value), 0, NULL);
        vmac_value.type.VMAC_Entry.native_mac_address_len = 9;
        vmac_value.type.VMAC_Entry.virtual_mac_address.len = MAX_MAC_LEN + 1;
        zassert_equal(
            bacapp_encode_application_data(NULL, &vmac_value), 0, NULL);
    }

    char special_event_calendar[] =
        "calendar:5,{12:30:15.05,15,16:01:02.03,0},5";
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_SPECIAL_EVENT, special_event_calendar, &value);
    zassert_true(status, NULL);
    zassert_equal(
        value.type.Special_Event.periodTag,
        BACNET_SPECIAL_EVENT_PERIOD_CALENDAR_REFERENCE, NULL);
    zassert_equal(
        value.type.Special_Event.period.calendarReference.type, OBJECT_CALENDAR,
        NULL);
    zassert_equal(
        value.type.Special_Event.period.calendarReference.instance, 5, NULL);
    zassert_equal(value.type.Special_Event.timeValues.TV_Count, 2, NULL);
    zassert_equal(value.type.Special_Event.priority, 5, NULL);
    verifyBACnetComplexDataValue(
        &value, OBJECT_SCHEDULE, PROP_EXCEPTION_SCHEDULE);

    char special_event_date[] = "2023/10/24,{08:00:00.00,active},3";
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_SPECIAL_EVENT, special_event_date, &value);
    zassert_true(status, NULL);
    zassert_equal(
        value.type.Special_Event.periodTag,
        BACNET_SPECIAL_EVENT_PERIOD_CALENDAR_ENTRY, NULL);
    zassert_equal(
        value.type.Special_Event.period.calendarEntry.tag, BACNET_CALENDAR_DATE,
        NULL);
    zassert_equal(value.type.Special_Event.timeValues.TV_Count, 1, NULL);
    zassert_equal(value.type.Special_Event.priority, 3, NULL);
    verifyBACnetComplexDataValue(
        &value, OBJECT_SCHEDULE, PROP_EXCEPTION_SCHEDULE);

    char special_event_empty[] = "2023/10/24,{},255";
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_SPECIAL_EVENT, special_event_empty, &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Special_Event.priority, 255, NULL);
    zassert_equal(value.type.Special_Event.timeValues.TV_Count, 0, NULL);
    {
        uint8_t apdu_special[480] = { 0 };
        int special_len = bacapp_encode_application_data(NULL, &value);
        zassert_true(special_len > 0, NULL);
        zassert_equal(
            bacapp_encode_application_data(apdu_special, &value), special_len,
            NULL);
    }
    /* Test: date entry with two numeric time-value pairs (from header comment
     * example). Verifies that sched_str is "{12:30:00.00,100,14:00:00.00,50}"
     * and not just the first token "12:30:00.00". */
    char special_event_date_multi[] =
        "2023/10/24,{12:30:00.00,100,14:00:00.00,50},5";
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_SPECIAL_EVENT, special_event_date_multi, &value);
    zassert_true(status, NULL);
    zassert_equal(
        value.type.Special_Event.periodTag,
        BACNET_SPECIAL_EVENT_PERIOD_CALENDAR_ENTRY, NULL);
    zassert_equal(
        value.type.Special_Event.period.calendarEntry.tag, BACNET_CALENDAR_DATE,
        NULL);
    zassert_equal(value.type.Special_Event.timeValues.TV_Count, 2, NULL);
    zassert_equal(
        value.type.Special_Event.timeValues.Time_Values[0].Time.hour, 12, NULL);
    zassert_equal(
        value.type.Special_Event.timeValues.Time_Values[0].Time.min, 30, NULL);
    zassert_equal(
        value.type.Special_Event.timeValues.Time_Values[0].Value.tag,
        BACNET_APPLICATION_TAG_UNSIGNED_INT, NULL);
    zassert_equal(
        value.type.Special_Event.timeValues.Time_Values[0]
            .Value.type.Unsigned_Int,
        100, NULL);
    zassert_equal(
        value.type.Special_Event.timeValues.Time_Values[1].Time.hour, 14, NULL);
    zassert_equal(
        value.type.Special_Event.timeValues.Time_Values[1].Value.tag,
        BACNET_APPLICATION_TAG_UNSIGNED_INT, NULL);
    zassert_equal(
        value.type.Special_Event.timeValues.Time_Values[1]
            .Value.type.Unsigned_Int,
        50, NULL);
    zassert_equal(value.type.Special_Event.priority, 5, NULL);
    verifyBACnetComplexDataValue(
        &value, OBJECT_SCHEDULE, PROP_EXCEPTION_SCHEDULE);

    /* Test weekNDay: numeric fields */
    char special_event_weeknday_num[] = "{10,1,2},{},3";
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_SPECIAL_EVENT, special_event_weeknday_num,
        &value);
    zassert_true(status, NULL);
    zassert_equal(
        value.type.Special_Event.periodTag,
        BACNET_SPECIAL_EVENT_PERIOD_CALENDAR_ENTRY, NULL);
    zassert_equal(
        value.type.Special_Event.period.calendarEntry.tag,
        BACNET_CALENDAR_WEEK_N_DAY, NULL);
    zassert_equal(
        value.type.Special_Event.period.calendarEntry.type.WeekNDay.month, 10,
        NULL);
    zassert_equal(
        value.type.Special_Event.period.calendarEntry.type.WeekNDay.weekofmonth,
        1, NULL);
    zassert_equal(
        value.type.Special_Event.period.calendarEntry.type.WeekNDay.dayofweek,
        2, NULL);
    zassert_equal(value.type.Special_Event.priority, 3, NULL);

    /* Test weekNDay: wildcard '*' fields map to 255 */
    char special_event_weeknday_wild[] = "{*,*,*},{},1";
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_SPECIAL_EVENT, special_event_weeknday_wild,
        &value);
    zassert_true(status, NULL);
    zassert_equal(
        value.type.Special_Event.period.calendarEntry.tag,
        BACNET_CALENDAR_WEEK_N_DAY, NULL);
    zassert_equal(
        value.type.Special_Event.period.calendarEntry.type.WeekNDay.month, 255,
        NULL);
    zassert_equal(
        value.type.Special_Event.period.calendarEntry.type.WeekNDay.weekofmonth,
        255, NULL);
    zassert_equal(
        value.type.Special_Event.period.calendarEntry.type.WeekNDay.dayofweek,
        255, NULL);

    /* Test weekNDay: named fields (odd month, last week, Monday) */
    char special_event_weeknday_named[] = "{odd,last,Monday},{},5";
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_SPECIAL_EVENT, special_event_weeknday_named,
        &value);
    zassert_true(status, NULL);
    zassert_equal(
        value.type.Special_Event.period.calendarEntry.tag,
        BACNET_CALENDAR_WEEK_N_DAY, NULL);
    zassert_equal(
        value.type.Special_Event.period.calendarEntry.type.WeekNDay.month, 13,
        NULL);
    zassert_equal(
        value.type.Special_Event.period.calendarEntry.type.WeekNDay.weekofmonth,
        6, NULL);
    zassert_equal(
        value.type.Special_Event.period.calendarEntry.type.WeekNDay.dayofweek,
        1, NULL);
    zassert_equal(value.type.Special_Event.priority, 5, NULL);

    /* Test daily schedule: null value */
    char special_event_sched_null[] = "2023/01/01,{08:00:00.00,null},1";
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_SPECIAL_EVENT, special_event_sched_null, &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Special_Event.timeValues.TV_Count, 1, NULL);
    zassert_equal(
        value.type.Special_Event.timeValues.Time_Values[0].Value.tag,
        BACNET_APPLICATION_TAG_NULL, NULL);
    zassert_equal(value.type.Special_Event.priority, 1, NULL);

    /* Test daily schedule: boolean active/inactive values */
    char special_event_sched_bool[] =
        "2023/01/01,{08:00:00.00,active,16:00:00.00,inactive},2";
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_SPECIAL_EVENT, special_event_sched_bool, &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Special_Event.timeValues.TV_Count, 2, NULL);
    zassert_equal(
        value.type.Special_Event.timeValues.Time_Values[0].Value.tag,
        BACNET_APPLICATION_TAG_BOOLEAN, NULL);
    zassert_true(
        value.type.Special_Event.timeValues.Time_Values[0].Value.type.Boolean,
        NULL);
    zassert_equal(
        value.type.Special_Event.timeValues.Time_Values[1].Value.tag,
        BACNET_APPLICATION_TAG_BOOLEAN, NULL);
    zassert_false(
        value.type.Special_Event.timeValues.Time_Values[1].Value.type.Boolean,
        NULL);

    /* Test daily schedule: real value */
    char special_event_sched_real[] = "2023/01/01,{12:00:00.00,3.14},3";
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_SPECIAL_EVENT, special_event_sched_real, &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Special_Event.timeValues.TV_Count, 1, NULL);
    zassert_equal(
        value.type.Special_Event.timeValues.Time_Values[0].Value.tag,
        BACNET_APPLICATION_TAG_REAL, NULL);

    /* Test daily schedule: signed integer value */
    char special_event_sched_signed[] = "2023/01/01,{06:00:00.00,-1},4";
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_SPECIAL_EVENT, special_event_sched_signed,
        &value);
    zassert_true(status, NULL);
    zassert_equal(value.type.Special_Event.timeValues.TV_Count, 1, NULL);
    zassert_equal(
        value.type.Special_Event.timeValues.Time_Values[0].Value.tag,
        BACNET_APPLICATION_TAG_SIGNED_INT, NULL);
    zassert_equal(
        value.type.Special_Event.timeValues.Time_Values[0]
            .Value.type.Signed_Int,
        -1, NULL);

    /* boundary lengths for the special event period/priority/schedule
       tokens: oversized tokens must be rejected without overrunning */
    {
        char text[2048];
        char pad[128];
        size_t i, pad_len;

        /* period token of exactly 63 bytes is accepted */
        pad_len = 63 - strlen("calendar:5");
        memset(pad, ' ', pad_len);
        pad[pad_len] = '\0';
        snprintf(text, sizeof(text), "%scalendar:5,{},5", pad);
        memset(&value, 0, sizeof(value));
        status = bacapp_parse_application_data(
            BACNET_APPLICATION_TAG_SPECIAL_EVENT, text, &value);
        zassert_true(status, NULL);
        zassert_equal(
            value.type.Special_Event.period.calendarReference.instance, 5,
            NULL);
        /* period token of 64 bytes is rejected */
        pad[pad_len] = ' ';
        pad[pad_len + 1] = '\0';
        snprintf(text, sizeof(text), "%scalendar:5,{},5", pad);
        status = bacapp_parse_application_data(
            BACNET_APPLICATION_TAG_SPECIAL_EVENT, text, &value);
        zassert_false(status, NULL);
        /* very long period token is rejected */
        memset(text, 'A', 1000);
        strcpy(&text[1000], ":5,{},5");
        status = bacapp_parse_application_data(
            BACNET_APPLICATION_TAG_SPECIAL_EVENT, text, &value);
        zassert_false(status, NULL);

        /* priority token of exactly 31 bytes is accepted */
        pad_len = 30;
        memset(pad, ' ', pad_len);
        pad[pad_len] = '\0';
        snprintf(text, sizeof(text), "2023/10/24,{},%s5", pad);
        status = bacapp_parse_application_data(
            BACNET_APPLICATION_TAG_SPECIAL_EVENT, text, &value);
        zassert_true(status, NULL);
        zassert_equal(value.type.Special_Event.priority, 5, NULL);
        /* priority token of 32 bytes is rejected */
        pad[pad_len] = ' ';
        pad[pad_len + 1] = '\0';
        snprintf(text, sizeof(text), "2023/10/24,{},%s5", pad);
        status = bacapp_parse_application_data(
            BACNET_APPLICATION_TAG_SPECIAL_EVENT, text, &value);
        zassert_false(status, NULL);

        /* schedule with the maximum number of pairs, far longer than 64
           bytes, is parsed in full */
        strcpy(text, "2023/10/24,{");
        for (i = 0; i < BACNET_DAILY_SCHEDULE_TIME_VALUES_SIZE; i++) {
            snprintf(
                pad, sizeof(pad), "%s%02u:00:00.00,%u", (i == 0) ? "" : ",",
                (unsigned)(i % 24), (unsigned)i);
            strcat(text, pad);
        }
        strcat(text, "},7");
        zassert_true(strlen(text) > 64, NULL);
        memset(&value, 0, sizeof(value));
        status = bacapp_parse_application_data(
            BACNET_APPLICATION_TAG_SPECIAL_EVENT, text, &value);
        zassert_true(status, NULL);
        zassert_equal(
            value.type.Special_Event.timeValues.TV_Count,
            BACNET_DAILY_SCHEDULE_TIME_VALUES_SIZE, NULL);
        zassert_equal(value.type.Special_Event.priority, 7, NULL);
        /* one more pair than fits is rejected */
        strcpy(text, "2023/10/24,{");
        for (i = 0; i <= BACNET_DAILY_SCHEDULE_TIME_VALUES_SIZE; i++) {
            snprintf(
                pad, sizeof(pad), "%s%02u:00:00.00,%u", (i == 0) ? "" : ",",
                (unsigned)(i % 24), (unsigned)i);
            strcat(text, pad);
        }
        strcat(text, "},7");
        status = bacapp_parse_application_data(
            BACNET_APPLICATION_TAG_SPECIAL_EVENT, text, &value);
        zassert_false(status, NULL);
        /* oversized schedule token (32 bytes) is rejected */
        snprintf(text, sizeof(text), "2023/10/24,{08:00:00.00,%032u},7", 1U);
        status = bacapp_parse_application_data(
            BACNET_APPLICATION_TAG_SPECIAL_EVENT, text, &value);
        zassert_false(status, NULL);
        /* very long schedule token is rejected */
        strcpy(text, "2023/10/24,{08:00:00.00,");
        i = strlen(text);
        memset(&text[i], '1', 1500);
        strcpy(&text[i + 1500], "},7");
        status = bacapp_parse_application_data(
            BACNET_APPLICATION_TAG_SPECIAL_EVENT, text, &value);
        zassert_false(status, NULL);
    }

    return;
}

/**
 * @brief Test
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacapp_tests, test_bacapp_data)
#else
static void test_bacapp_data(void)
#endif
{
    uint8_t apdu[480] = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    int apdu_len, null_len, test_len, len;
    unsigned i = 0;

    for (i = 0; i < ARRAY_SIZE(tag_list); i++) {
        /* 1. test encoding matches for NULL and APDU buffer */
        BACNET_APPLICATION_TAG tag = tag_list[i];
        value.tag = tag;
        null_len = bacapp_encode_application_data(NULL, &value);
        apdu_len = bacapp_encode_application_data(apdu, &value);
        if (apdu_len != null_len) {
            printf(
                "bacapp: NULL len=%d != APDU len=%d for tag=%s", null_len,
                apdu_len, bactext_application_tag_name(tag));
        }
        zassert_equal(apdu_len, null_len, NULL);
        /* 2. test bacnet_enclosed_data_length() matches APDU buffer or NULL */
        apdu_len = 0;
        test_len = 0;
        len = encode_opening_tag(apdu, 3);
        apdu_len += len;
        len = bacapp_encode_application_data(&apdu[apdu_len], &value);
        test_len += len;
        apdu_len += len;
        len = encode_closing_tag(&apdu[apdu_len], 3);
        apdu_len += len;
        /* verify the length of the data inside the opening/closing tags */
        len = bacnet_enclosed_data_length(apdu, apdu_len);
        zassert_equal(test_len, len, NULL);
        zassert_equal(null_len, len, NULL);
        /* 3. application tagged */
        null_len = bacapp_encode_application_data(NULL, &value);
        apdu_len = bacapp_encode_application_data(apdu, &value);
        if (apdu_len != null_len) {
            printf(
                "bacapp: NULL len=%d != APDU len=%d for tag=%s", null_len,
                apdu_len, bactext_application_tag_name(tag));
        }
        zassert_equal(apdu_len, null_len, NULL);
        /* 4. test bacnet_enclosed_data_length() matches APDU buffer or NULL */
        apdu_len = 0;
        test_len = 0;
        len = encode_opening_tag(apdu, 3);
        apdu_len += len;
        len = bacapp_encode_application_data(&apdu[apdu_len], &value);
        test_len += len;
        apdu_len += len;
        len = encode_closing_tag(&apdu[apdu_len], 3);
        apdu_len += len;
        /* verify the length of the data inside the opening/closing tags */
        len = bacnet_enclosed_data_length(apdu, apdu_len);
        zassert_equal(test_len, len, NULL);
        zassert_equal(null_len, len, NULL);
    }
}

/**
 * @brief Helper function to test bacapp_snprintf_value()
 * @param tag_number [in] The BACnet application tag to test
 * @param argv [in] The string to parse into a BACNET_APPLICATION_DATA_VALUE
 * @param expected [in] The expected string output from bacapp_snprintf_value()
 */
void test_bacapp_snprintf(
    BACNET_APPLICATION_TAG tag_number, const char *argv, const char *expected)
{
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_OBJECT_PROPERTY_VALUE object_value = { 0 };
    bool status = false;
    int str_len = 0, len, test_len;

    /* object property value is only needed to snprintf ENUMERATED type */
    object_value.object_type = OBJECT_DEVICE;
    object_value.object_instance = 0;
    object_value.object_property = PROP_SEGMENTATION_SUPPORTED;
    object_value.array_index = BACNET_ARRAY_ALL;
    object_value.value = &value;

    status = bacapp_parse_application_data(tag_number, argv, &value);
    zassert_true(status, NULL);
    str_len = bacapp_snprintf_value(NULL, 0, &object_value);
    if (str_len >= 0) {
        char str[str_len + 1];
        str[0] = '\0';
        /* normal case */
        len = bacapp_snprintf_value(str, str_len + 1, &object_value);
        zassert_mem_equal(
            str, expected, str_len, "%s: str='%s' expected='%s'",
            bactext_application_tag_name(tag_number), str, expected);
        zassert_equal(len, str_len, NULL);
        /* test when buffer is too small the behavior matches snprintf(). */
        test_len = len;
        while (test_len >= 0) {
            len = bacapp_snprintf_value(str, test_len, &object_value);
            zassert_equal(len, str_len, "len=%d str_len=%d", len, str_len);
            zassert_equal(
                str[test_len], '\0', "tag=%u '%s':str[%d]=%02X not NULL",
                tag_number, argv, test_len, str[test_len]);
            test_len--;
        }
    }
}

/**
 * @brief Test
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacapp_tests, test_bacapp_sprintf_epics)
#else
static void test_bacapp_sprintf_epics(void)
#endif
{
    test_bacapp_snprintf(BACNET_APPLICATION_TAG_NULL, NULL, "Null");
    test_bacapp_snprintf(BACNET_APPLICATION_TAG_BOOLEAN, "true", "TRUE");
    test_bacapp_snprintf(BACNET_APPLICATION_TAG_BOOLEAN, "false", "FALSE");
    test_bacapp_snprintf(BACNET_APPLICATION_TAG_UNSIGNED_INT, "0", "0");
    test_bacapp_snprintf(BACNET_APPLICATION_TAG_UNSIGNED_INT, "42", "42");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_UNSIGNED_INT, "4294967295", "4294967295");
    test_bacapp_snprintf(BACNET_APPLICATION_TAG_SIGNED_INT, "0", "0");
    test_bacapp_snprintf(BACNET_APPLICATION_TAG_SIGNED_INT, "-42", "-42");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_SIGNED_INT, "2147483647", "2147483647");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_SIGNED_INT, "-2147483648", "-2147483648");
    test_bacapp_snprintf(BACNET_APPLICATION_TAG_REAL, "0.0", "0.000000");
    test_bacapp_snprintf(BACNET_APPLICATION_TAG_REAL, "3.14159", "3.141590");
    test_bacapp_snprintf(BACNET_APPLICATION_TAG_REAL, "-3.14159", "-3.141590");
    test_bacapp_snprintf(BACNET_APPLICATION_TAG_DOUBLE, "0.0", "0.000000");
    test_bacapp_snprintf(BACNET_APPLICATION_TAG_DOUBLE, "3.14159", "3.141590");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_DOUBLE, "-3.14159", "-3.141590");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_OCTET_STRING, "1234567890ABCDEF",
        "X'1234567890ABCDEF'");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_OCTET_STRING, "X'1234567890ABCDEF'",
        "X'1234567890ABCDEF'");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_OCTET_STRING, "X'12-34-56-78-90-AB-CD-EF'",
        "X'1234567890ABCDEF'");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_OCTET_STRING, "X'12 34 56 78 90 AB CD EF'",
        "X'1234567890ABCDEF'");
    test_bacapp_snprintf(BACNET_APPLICATION_TAG_OCTET_STRING, "", "X''");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_CHARACTER_STRING, "Karg!", "\"Karg!\"");
    test_bacapp_snprintf(BACNET_APPLICATION_TAG_CHARACTER_STRING, "", "\"\"");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_BIT_STRING, "1011010010011111",
        "{true,false,true,true,false,true,false,false,true,false,false,true,"
        "true,true,true,true}");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_BIT_STRING, "111100001111",
        "{true,true,true,true,false,false,false,false,true,true,true,true}");
    /* note to tester: enumerated test relies on BACNET_OBJECT_PROPERTY_VALUE
       initialized in test_bacapp_snprintf() as PROP_SEGMENTATION_SUPPORTED */
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_ENUMERATED, "0", "segmented-both");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_ENUMERATED, "1", "segmented-transmit");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_ENUMERATED, "2", "segmented-receive");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_ENUMERATED, "3", "no-segmentation");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_ENUMERATED, "42", "Reserved for Use by ASHRAE");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_DATE, "2005/5/22:1", "Monday, May 22, 2005");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_DATE, "2007/2/14",
        "Wednesday, February 14, 2007");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_DATE, "2155/255/255:255",
        "any day of week, Any Month (unspecified), (unspecified)");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_TIME, "23:59:59.12", "23:59:59.12");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_TIME, "23:59:59", "23:59:59.00");
    test_bacapp_snprintf(BACNET_APPLICATION_TAG_TIME, "23:59", "23:59:00.00");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_TIME, "255:255:255.255", "**:**:**.**");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_OBJECT_ID, "0:100", "(analog-input, 100)");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_OBJECT_ID, "8:4194303", "(device, 4194303)");
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_OBJECT_ID, "0:0", "(analog-input, 0)");
}

/**
 * @brief Test parse_weeklyschedule() via bacapp_parse_application_data()
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacapp_tests, test_parse_weeklyschedule)
#else
static void test_parse_weeklyschedule(void)
#endif
{
#if defined(BACAPP_WEEKLY_SCHEDULE)
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    bool status = false;

    /* round-trip: all 7 days empty, inner type reported as Null */
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_WEEKLY_SCHEDULE,
        "(Null; Mon: []; Tue: []; Wed: []; Thu: []; Fri: []; Sat: []; Sun: [])",
        "(Null; Mon: []; Tue: []; Wed: []; Thu: []; Fri: []; Sat: []; Sun: "
        "[])");

    /* round-trip: Boolean type, Monday has two entries, rest empty */
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_WEEKLY_SCHEDULE,
        "(Boolean; Mon: [07:30:00.00 TRUE, 17:00:00.00 FALSE];"
        " Tue: []; Wed: []; Thu: []; Fri: []; Sat: []; Sun: [])",
        "(Boolean; Mon: [07:30:00.00 TRUE, 17:00:00.00 FALSE];"
        " Tue: []; Wed: []; Thu: []; Fri: []; Sat: []; Sun: [])");

    /* round-trip: numeric inner tag (1 = Boolean) */
    test_bacapp_snprintf(
        BACNET_APPLICATION_TAG_WEEKLY_SCHEDULE,
        "(1; Mon: []; Tue: []; Wed: []; Thu: []; Fri: []; Sat: []; Sun: [])",
        "(Null; Mon: []; Tue: []; Wed: []; Thu: []; Fri: []; Sat: []; Sun: "
        "[])");

    /* single-day format: singleDay flag must be set */
    memset(&value, 0, sizeof(value));
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_WEEKLY_SCHEDULE,
        "(Boolean; Mon: [07:30:00.00 TRUE])", &value);
    zassert_true(status, NULL);
    zassert_equal(value.tag, BACNET_APPLICATION_TAG_WEEKLY_SCHEDULE, NULL);
    zassert_true(value.type.Weekly_Schedule.singleDay, NULL);
    zassert_equal(
        value.type.Weekly_Schedule.weeklySchedule[0].TV_Count, 1, NULL);

    /* full 7-day parse: Monday has one entry, verify fields */
    memset(&value, 0, sizeof(value));
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_WEEKLY_SCHEDULE,
        "(Boolean; Mon: [07:30:00.00 TRUE]; Tue: []; Wed: [];"
        " Thu: []; Fri: []; Sat: []; Sun: [])",
        &value);
    zassert_true(status, NULL);
    zassert_false(value.type.Weekly_Schedule.singleDay, NULL);
    zassert_equal(
        value.type.Weekly_Schedule.weeklySchedule[0].TV_Count, 1, NULL);
    zassert_equal(
        value.type.Weekly_Schedule.weeklySchedule[0].Time_Values[0].Time.hour,
        7, NULL);
    zassert_equal(
        value.type.Weekly_Schedule.weeklySchedule[0].Time_Values[0].Time.min,
        30, NULL);
    zassert_equal(
        value.type.Weekly_Schedule.weeklySchedule[0].Time_Values[0].Time.sec, 0,
        NULL);
    /* remaining days must be empty */
    zassert_equal(
        value.type.Weekly_Schedule.weeklySchedule[1].TV_Count, 0, NULL);

    /* invalid: missing space between time and value → must return false */
    memset(&value, 0, sizeof(value));
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_WEEKLY_SCHEDULE,
        "(Boolean; Mon: [07:30:00.00TRUE]; Tue: []; Wed: [];"
        " Thu: []; Fri: []; Sat: []; Sun: [])",
        &value);
    zassert_false(status, NULL);

    /* invalid: unknown tag name */
    memset(&value, 0, sizeof(value));
    status = bacapp_parse_application_data(
        BACNET_APPLICATION_TAG_WEEKLY_SCHEDULE, "(NoSuchTag; Mon: [])", &value);
    zassert_false(status, NULL);

    /* invalid: one day with more time-value pairs than
       BACNET_DAILY_SCHEDULE_TIME_VALUES_SIZE (40) fits in Time_Values[].
       Without a bounds check, the parser keeps writing past the end of
       weeklySchedule[0].Time_Values[] and corrupts the following days in
       the same array instead of rejecting the input. */
    {
        char too_many[2048] = "(Boolean; Mon: [";
        char pair[24];
        int i;

        for (i = 0; i < 41; i++) {
            snprintf(
                pair, sizeof(pair), "%s%02d:%02d:%02d.00 TRUE",
                (i == 0) ? "" : ", ", (i / 3600) % 24, (i / 60) % 60, i % 60);
            strcat(too_many, pair);
        }
        strcat(
            too_many,
            "]; Tue: []; Wed: []; Thu: []; Fri: []; Sat: []; Sun: [])");

        memset(&value, 0, sizeof(value));
        status = bacapp_parse_application_data(
            BACNET_APPLICATION_TAG_WEEKLY_SCHEDULE, too_many, &value);
        zassert_false(status, NULL);
        /* Tuesday's schedule must stay untouched by Monday's overflow */
        zassert_equal(
            value.type.Weekly_Schedule.weeklySchedule[1].TV_Count, 0, NULL);
    }
#endif
}

/**
 * @brief Test bacapp_encode_data_list() produces the same bytes as calling
 *   bacapp_encode_data() sequentially on each element.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacapp_tests, test_bacapp_encode_data_list)
#else
static void test_bacapp_encode_data_list(void)
#endif
{
    uint8_t apdu_list[64] = { 0 };
    uint8_t apdu_seq[64] = { 0 };
    BACNET_APPLICATION_DATA_VALUE v0 = { 0 };
    BACNET_APPLICATION_DATA_VALUE v1 = { 0 };
    BACNET_APPLICATION_DATA_VALUE v2 = { 0 };
    int list_len = 0, seq_len = 0, len = 0;

    /* build a 3-element linked list: NULL, BOOLEAN true, REAL 3.14 */
    v0.tag = BACNET_APPLICATION_TAG_NULL;
    v0.next = &v1;

    v1.tag = BACNET_APPLICATION_TAG_BOOLEAN;
    v1.type.Boolean = true;
    v1.next = &v2;

    v2.tag = BACNET_APPLICATION_TAG_REAL;
    v2.type.Real = 3.14f;
    v2.next = NULL;

    /* encode via bacapp_encode_data_list() */
    list_len = bacapp_encode_data_list(apdu_list, &v0);

    /* encode by calling bacapp_encode_data() for each element individually */
    len = bacapp_encode_data(&apdu_seq[seq_len], &v0);
    seq_len += len;
    len = bacapp_encode_data(&apdu_seq[seq_len], &v1);
    seq_len += len;
    len = bacapp_encode_data(&apdu_seq[seq_len], &v2);
    seq_len += len;

    zassert_equal(list_len, seq_len, NULL);
    zassert_mem_equal(apdu_list, apdu_seq, seq_len, NULL);

    /* NULL list should encode 0 bytes */
    zassert_equal(bacapp_encode_data_list(apdu_list, NULL), 0, NULL);
    /* NULL APDU (length-only mode) should return same length */
    zassert_equal(bacapp_encode_data_list(NULL, &v0), list_len, NULL);

#if defined(BACAPP_WEEKLY_SCHEDULE)
    {
        uint8_t guarded[8] = { 0 };
        BACNET_APPLICATION_DATA_VALUE bad_ws = { 0 };
        BACNET_APPLICATION_DATA_VALUE null_value = { 0 };

        /* invalid first day, then NULL: a negative length must not
           move the output pointer backward onto the preceding byte */
        bad_ws.context_specific = true;
        bad_ws.context_tag = 0;
        bad_ws.tag = BACNET_APPLICATION_TAG_WEEKLY_SCHEDULE;
        bad_ws.type.Weekly_Schedule.singleDay = false;
        bad_ws.type.Weekly_Schedule.weeklySchedule[0].TV_Count =
            BACNET_DAILY_SCHEDULE_TIME_VALUES_SIZE + 1;
        bad_ws.next = &null_value;
        null_value.tag = BACNET_APPLICATION_TAG_NULL;
        zassert_true(bacapp_encode_data_list(NULL, &bad_ws) < 0, NULL);
        memset(guarded, 0xA5, sizeof(guarded));
        len = bacapp_encode_data_list(&guarded[1], &bad_ws);
        zassert_true(len < 0, NULL);
        zassert_equal(guarded[0], 0xA5, NULL);
    }
#endif
}

/**
 * @brief A value list that does not fit is rejected before the buffer ends.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacapp_tests, test_bacapp_encode_data_bounded)
#else
static void test_bacapp_encode_data_bounded(void)
#endif
{
    uint8_t apdu[MAX_APDU + 32];
    uint8_t expected[16] = { 0 };
    BACNET_APPLICATION_DATA_VALUE v0 = { 0 };
    BACNET_APPLICATION_DATA_VALUE v1 = { 0 };
    BACNET_APPLICATION_DATA_VALUE strings[2] = { 0 };
    char text[MAX_CHARACTER_STRING_BYTES];
    size_t text_len = sizeof(text) - 1;
    int len = 0;
    int list_len = 0;
    int single_len = 0;
    int combined_len = 0;
    int limit = 0;
    unsigned i = 0;

    zassert_equal(
        bacapp_encode_data_bounded(apdu, (int)sizeof(apdu), NULL), 0, NULL);
    v0.tag = BACNET_APPLICATION_TAG_NULL;
    zassert_equal(
        bacapp_encode_data_bounded(NULL, 16, &v0), BACNET_STATUS_ERROR, NULL);
    zassert_equal(
        bacapp_encode_data_bounded(apdu, 0, &v0), BACNET_STATUS_ERROR, NULL);

    v0.next = &v1;
    v1.tag = BACNET_APPLICATION_TAG_BOOLEAN;
    v1.type.Boolean = true;
    list_len = bacapp_encode_data_list(expected, &v0);
    zassert_true(list_len > 1, NULL);
    memset(apdu, 0xA5, sizeof(apdu));
    len = bacapp_encode_data_bounded(apdu, list_len, &v0);
    zassert_equal(len, list_len, NULL);
    zassert_mem_equal(apdu, expected, list_len, NULL);
    zassert_equal(apdu[list_len], 0xA5, NULL);

    /* one byte too small: nothing is stored at or past the limit */
    memset(apdu, 0xA5, sizeof(apdu));
    len = bacapp_encode_data_bounded(apdu, list_len - 1, &v0);
    zassert_equal(len, BACNET_STATUS_ERROR, NULL);
    for (i = (unsigned)(list_len - 1); i < sizeof(apdu); i++) {
        zassert_equal(apdu[i], 0xA5, "wrote past buffer at %u", i);
    }

    /* two max-capacity character strings do not fit within the buffer limit */
    memset(text, 'x', text_len);
    text[text_len] = '\0';
    for (i = 0; i < 2; i++) {
        strings[i].tag = BACNET_APPLICATION_TAG_CHARACTER_STRING;
        zassert_true(
            characterstring_init_ansi(&strings[i].type.Character_String, text),
            NULL);
    }
    single_len = bacapp_encode_data(NULL, &strings[0]);
    zassert_true(single_len > 0, NULL);
    combined_len = single_len * 2;
    if (combined_len > MAX_APDU) {
        limit = MAX_APDU;
    } else {
        limit = combined_len - 1;
    }
    zassert_true((limit > 0) && (limit < combined_len), NULL);
    zassert_true(limit < (int)sizeof(apdu), NULL);
    strings[0].next = &strings[1];
    memset(apdu, 0xA5, sizeof(apdu));
    len = bacapp_encode_data_bounded(apdu, limit, &strings[0]);
    zassert_equal(len, BACNET_STATUS_ERROR, NULL);
    for (i = (unsigned)limit; i < sizeof(apdu); i++) {
        zassert_equal(apdu[i], 0xA5, "wrote past buffer limit at %u", i);
    }

#if defined(BACAPP_WEEKLY_SCHEDULE)
    {
        BACNET_APPLICATION_DATA_VALUE bad_ws = { 0 };

        /* malformed context-tagged weekly schedule must propagate error */
        bad_ws.context_specific = true;
        bad_ws.context_tag = 0;
        bad_ws.tag = BACNET_APPLICATION_TAG_WEEKLY_SCHEDULE;
        bad_ws.type.Weekly_Schedule.singleDay = false;
        bad_ws.type.Weekly_Schedule.weeklySchedule[0].TV_Count = 0;
        bad_ws.type.Weekly_Schedule.weeklySchedule[1].TV_Count =
            BACNET_DAILY_SCHEDULE_TIME_VALUES_SIZE + 1;
        zassert_equal(
            bacapp_encode_data(NULL, &bad_ws), BACNET_STATUS_ERROR, NULL);
        memset(apdu, 0xA5, sizeof(apdu));
        len = bacapp_encode_data_bounded(apdu, 1, &bad_ws);
        zassert_equal(len, BACNET_STATUS_ERROR, NULL);
        for (i = 0; i < sizeof(apdu); i++) {
            zassert_equal(apdu[i], 0xA5, "wrote past buffer at %u", i);
        }
    }
#endif
}

/**
 * @brief Test that decoding an empty Setpoint_Reference does not leave a
 *  stale reference that is later encoded by bacapp_encode_known_property()
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacapp_tests, test_bacapp_setpoint_reference_empty)
#else
static void test_bacapp_setpoint_reference_empty(void)
#endif
{
    uint8_t apdu[MAX_APDU] = { 0 };
    uint8_t empty[1] = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_APPLICATION_DATA_VALUE decoded = { 0 };
    int len = 0, test_len = 0;

    /* start with a populated reference, as in a reused value structure */
    value.tag = BACNET_APPLICATION_TAG_SETPOINT_REFERENCE;
    value.type.Object_Property_Reference.object_identifier.type =
        OBJECT_ANALOG_VALUE;
    value.type.Object_Property_Reference.object_identifier.instance = 42;
    value.type.Object_Property_Reference.property_identifier =
        PROP_PRESENT_VALUE;
    value.type.Object_Property_Reference.property_array_index =
        BACNET_ARRAY_ALL;
    len = bacapp_encode_known_property(
        apdu, &value, OBJECT_LOOP, PROP_SETPOINT_REFERENCE);
    zassert_true(len > 0, NULL);
    test_len = bacapp_decode_known_property(
        apdu, len, &decoded, OBJECT_LOOP, PROP_SETPOINT_REFERENCE);
    zassert_equal(test_len, len, NULL);
    zassert_equal(decoded.tag, BACNET_APPLICATION_TAG_SETPOINT_REFERENCE, NULL);
    zassert_true(
        bacnet_object_property_reference_same(
            &decoded.type.Object_Property_Reference,
            &value.type.Object_Property_Reference),
        NULL);

    /* decode empty over the populated value, with and without data */
    test_len = bacapp_decode_known_property(
        empty, 0, &decoded, OBJECT_LOOP, PROP_SETPOINT_REFERENCE);
    zassert_equal(test_len, 0, NULL);
    zassert_equal(decoded.tag, BACNET_APPLICATION_TAG_EMPTYLIST, NULL);
    zassert_equal(
        decoded.type.Object_Property_Reference.object_identifier.type,
        OBJECT_NONE, NULL);
    /* the value is empty, so the encoders shall emit nothing */
    zassert_equal(bacapp_encode_data(apdu, &decoded), 0, NULL);
    zassert_equal(bacapp_encode_data(NULL, &decoded), 0, NULL);
    len = bacapp_encode_known_property(
        apdu, &decoded, OBJECT_LOOP, PROP_SETPOINT_REFERENCE);
    zassert_equal(len, 0, NULL);
    len = bacapp_encode_known_property(
        NULL, &decoded, OBJECT_LOOP, PROP_SETPOINT_REFERENCE);
    zassert_equal(len, 0, NULL);

    /* closing tag also means empty */
    decoded.tag = BACNET_APPLICATION_TAG_SETPOINT_REFERENCE;
    decoded.type.Object_Property_Reference =
        value.type.Object_Property_Reference;
    empty[0] = 0x0F; /* closing tag 0 */
    test_len = bacapp_decode_known_property(
        empty, 1, &decoded, OBJECT_LOOP, PROP_SETPOINT_REFERENCE);
    zassert_equal(test_len, 0, NULL);
    len = bacapp_encode_known_property(
        apdu, &decoded, OBJECT_LOOP, PROP_SETPOINT_REFERENCE);
    zassert_equal(len, 0, NULL);
}

/**
 * @brief Test that the Command object Action array keeps the list
 *  boundaries and the empty lists after decode and re-encode
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacapp_tests, test_bacapp_action_list_entry)
#else
static void test_bacapp_action_list_entry(void)
#endif
{
    uint8_t apdu[MAX_APDU] = { 0 };
    uint8_t test_apdu[MAX_APDU] = { 0 };
    BACNET_ACTION_LIST cmd[3] = { 0 };
    BACNET_APPLICATION_DATA_VALUE value[4] = { 0 };
    BACNET_APPLICATION_DATA_VALUE reused = { 0 };
    BACNET_OBJECT_PROPERTY_VALUE object_value = { 0 };
    char text[256] = { 0 };
    int apdu_len = 0, len = 0, test_len = 0, empty_offset = 0;
    unsigned i;

    for (i = 0; i < 3; i++) {
        cmd[i].Object_Id.type = OBJECT_ANALOG_VALUE;
        cmd[i].Object_Id.instance = 1 + i;
        cmd[i].Property_Identifier = PROP_PRESENT_VALUE;
        cmd[i].Property_Array_Index = BACNET_ARRAY_ALL;
        cmd[i].Priority = BACNET_NO_PRIORITY;
        cmd[i].Post_Delay = UINT32_MAX;
        cmd[i].Property_Value.data_len = (uint16_t)encode_application_unsigned(
            cmd[i].Property_Value.data, i);
    }
    /* Action array: {cmd0, cmd1}, {}, {cmd2} */
    cmd[0].next = &cmd[1];
    apdu_len = bacnet_action_list_encode(apdu, &cmd[0]);
    empty_offset = apdu_len;
    apdu_len += bacnet_action_list_encode(&apdu[apdu_len], NULL);
    apdu_len += bacnet_action_list_encode(&apdu[apdu_len], &cmd[2]);
    for (i = 0; i < 4; i++) {
        len = bacapp_decode_known_property(
            &apdu[test_len], apdu_len - test_len, &value[i], OBJECT_COMMAND,
            PROP_ACTION);
        zassert_true(len > 0, NULL);
        zassert_equal(
            value[i].tag, BACNET_APPLICATION_TAG_ACTION_LIST_ENTRY, NULL);
        test_len += len;
        if (i < 3) {
            value[i].next = &value[i + 1];
        }
    }
    zassert_equal(test_len, apdu_len, NULL);
    zassert_true(value[2].type.Action_List_Entry.Empty_List, NULL);
    /* the printed command shows its own object identifier */
    object_value.object_type = OBJECT_COMMAND;
    object_value.object_instance = 1;
    object_value.object_property = PROP_ACTION;
    object_value.array_index = BACNET_ARRAY_ALL;
    object_value.value = &value[3];
    len = bacapp_snprintf_value(text, sizeof(text), &object_value);
    zassert_true(len > 0, NULL);
    zassert_not_null(strstr(text, "(analog-value, 3)"), "%s", text);
    /* re-encode the list of values */
    test_len = bacapp_encode_data_list(NULL, &value[0]);
    zassert_equal(test_len, apdu_len, NULL);
    test_len = bacapp_encode_data_list(test_apdu, &value[0]);
    zassert_equal(test_len, apdu_len, NULL);
    zassert_mem_equal(test_apdu, apdu, apdu_len, NULL);
    /* decode an empty slot into a value that holds a stale command */
    reused = value[3];
    reused.next = NULL;
    len = bacapp_decode_known_property(
        &apdu[empty_offset], 2, &reused, OBJECT_COMMAND, PROP_ACTION);
    zassert_equal(len, 2, NULL);
    zassert_true(reused.type.Action_List_Entry.Empty_List, NULL);
    zassert_true(bacapp_same_value(&reused, &value[2]), NULL);
    zassert_false(bacapp_same_value(&reused, &value[3]), NULL);
    len = bacapp_encode_known_property(
        test_apdu, &reused, OBJECT_COMMAND, PROP_ACTION);
    zassert_equal(len, 2, NULL);
    zassert_equal(test_apdu[0], 0x0E, NULL);
    zassert_equal(test_apdu[1], 0x0F, NULL);
}

/**
 * @}
 */

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST_SUITE(bacapp_tests, NULL, NULL, NULL, NULL, NULL);
#else
void test_main(void)
{
    ztest_test_suite(
        bacapp_tests, ztest_unit_test(test_bacapp_decode_application_data),
        ztest_unit_test(test_bacapp_decode_data_len),
        ztest_unit_test(test_bacapp_copy),
        ztest_unit_test(test_bacapp_value_list_init),
        ztest_unit_test(test_bacapp_property_value_list),
        ztest_unit_test(test_bacapp_same_value),
        ztest_unit_test(test_bacapp_data),
        ztest_unit_test(test_bacapp_encode_data_list),
        ztest_unit_test(test_bacapp_encode_data_bounded),
        ztest_unit_test(test_bacapp_setpoint_reference_empty),
        ztest_unit_test(test_bacapp_action_list_entry),
        ztest_unit_test(test_bacapp_sprintf_epics),
        ztest_unit_test(test_parse_weeklyschedule),
        ztest_unit_test(testBACnetApplicationData),
        ztest_unit_test(testBACnetApplicationDataLength),
        ztest_unit_test(testBACnetApplicationData_Safe));

    ztest_run_test_suite(bacapp_tests);
}
#endif
