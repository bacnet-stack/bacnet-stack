/**
 * @file
 * @brief test BACnet CharacterString, BitString, and OctetString APIs
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2004
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <zephyr/ztest.h>
#include <bacnet/bacstr.h>

/**
 * @brief compare two double precision floating points to 3 decimal places
 * @param x1 - first comparison value
 * @param x2 - second comparison value
 * @return true if the value is the same to 3 decimal points
 */
static bool is_double_equal(double x1, double x2)
{
    return fabs(x1 - x2) < 0.001;
}

/**
 * @brief compare two long double precision floating points to 3 decimal places
 * @param x1 - first comparison value
 * @param x2 - second comparison value
 * @return true if the value is the same to 3 decimal points
 */
static bool is_long_double_equal(long double x1, long double x2)
{
    return fabsl(x1 - x2) < 0.001;
}

/**
 * @addtogroup bacnet_tests
 * @{
 */

/**
 * @brief Test encode/decode API for strings
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, testBitString)
#else
static void testBitString(void)
#endif
{
    uint8_t bit = 0, octet = 0, octet_index = 0;
    uint8_t bits_used = 0, test_bits_used = 0, bits_unused = 0;
    int max_bit;
    BACNET_BIT_STRING bit_string;
    BACNET_BIT_STRING bit_string2;
    BACNET_BIT_STRING bit_string3;
    bool status = false;
    uint8_t bytes = 0;

    bitstring_init(&bit_string);
    /* verify initialization */
    zassert_equal(bitstring_bits_used(&bit_string), 0, NULL);
    for (bit = 0; bit < (MAX_BITSTRING_BYTES * 8); bit++) {
        zassert_false(bitstring_bit(&bit_string, bit), NULL);
    }
    zassert_equal(bitstring_bytes_used(&bit_string), 0, NULL);
    /* test for true */
    for (bit = 0; bit < (MAX_BITSTRING_BYTES * 8); bit++) {
        bitstring_set_bit(&bit_string, bit, true);
        bits_used = bitstring_bits_used(&bit_string);
        zassert_equal(bits_used, (bit + 1), NULL);
        zassert_true(bitstring_bit(&bit_string, bit), NULL);
        zassert_true(bitstring_bits_used_set(&bit_string, (bit + 1)), NULL);
        zassert_equal(bitstring_bits_used(&bit_string), (bit + 1), NULL);
        bytes = bitstring_bytes_used(&bit_string);
        zassert_true(bytes > 0, "bytes=%u", bit, bytes);
        /* manipulate the bitstring per octet */
        octet_index = bytes - 1;
        octet = bitstring_octet(&bit_string, octet_index);
        zassert_true(octet > 0, "octet=0x%02X byte=%u", octet, octet_index);
        zassert_true(
            bitstring_set_octet(&bit_string, octet_index, octet), NULL);
        /* manipulate the bitstring bits used based on the last set octet */
        bits_unused = 8 - (bits_used - (octet_index * 8));
        zassert_true(
            bitstring_set_bits_used(&bit_string, bytes, bits_unused), NULL);
        test_bits_used = bitstring_bits_used(&bit_string);
        zassert_equal(
            bits_used, test_bits_used,
            "bits_used=%u bits_unused=%u test_bits_used=%u", bits_used,
            bits_unused, test_bits_used);
    }
    /* test for false */
    bitstring_init(&bit_string);
    for (bit = 0; bit < (MAX_BITSTRING_BYTES * 8); bit++) {
        bitstring_set_bit(&bit_string, bit, false);
        zassert_equal(bitstring_bits_used(&bit_string), (bit + 1), NULL);
        zassert_false(bitstring_bit(&bit_string, bit), NULL);
    }

    /* test for compare equals */
    for (max_bit = 0; max_bit < (MAX_BITSTRING_BYTES * 8); max_bit++) {
        bitstring_init(&bit_string);
        bitstring_init(&bit_string2);
        bitstring_set_bit(&bit_string, bit, true);
        bitstring_set_bit(&bit_string2, bit, true);
        zassert_true(bitstring_same(&bit_string, &bit_string2), NULL);
    }
    /* test for compare not equals */
    for (max_bit = 1; max_bit < (MAX_BITSTRING_BYTES * 8); max_bit++) {
        bitstring_init(&bit_string);
        bitstring_init(&bit_string2);
        bitstring_init(&bit_string3);
        /* Set the first bit of bit_string2 and the last bit of bit_string3 to
         * be different */
        bitstring_set_bit(&bit_string2, 0, !bitstring_bit(&bit_string, 0));
        bitstring_set_bit(
            &bit_string3, max_bit - 1,
            !bitstring_bit(&bit_string, max_bit - 1));
        zassert_false(bitstring_same(&bit_string, &bit_string2), NULL);
        zassert_false(bitstring_same(&bit_string, &bit_string3), NULL);
    }
    /* An over-capacity partial byte must not be compared. */
#if (MAX_BITSTRING_BYTES * 8 + 1) <= UINT8_MAX
    bitstring_init(&bit_string);
    bitstring_init(&bit_string2);
    zassert_true(
        bitstring_bits_used_set(
            &bit_string, (uint8_t)(MAX_BITSTRING_BYTES * 8 + 1)),
        NULL);
    zassert_true(
        bitstring_bits_used_set(
            &bit_string2, (uint8_t)(MAX_BITSTRING_BYTES * 8 + 1)),
        NULL);
    zassert_false(bitstring_same(&bit_string, &bit_string2), NULL);
#endif
    status = bitstring_init_ascii(&bit_string, "1111000010100101");
    zassert_true(status, NULL);
    status = bitstring_init_ascii(&bit_string2, "1110000010101111");
    zassert_true(status, NULL);
    status = bitstring_same(&bit_string, &bit_string2);
    zassert_false(status, NULL);
    status = bitstring_copy(&bit_string2, &bit_string);
    zassert_true(status, NULL);
    status = bitstring_same(&bit_string, &bit_string2);
    zassert_true(status, NULL);
    zassert_equal(
        bitstring_bits_capacity(&bit_string), (MAX_BITSTRING_BYTES * 8), NULL);
    zassert_equal(bitstring_bits_capacity(NULL), 0, NULL);

    /* bitstring_init_ascii negative tests */
    /* test NULL bit_string pointer */
    status = bitstring_init_ascii(NULL, "1111");
    zassert_false(status, "NULL bit_string should return false");
    /* test empty ascii string */
    status = bitstring_init_ascii(&bit_string, "");
    zassert_true(status, "Empty string should return true");
    zassert_equal(
        bitstring_bits_used(&bit_string), 0, "Empty string should have 0 bits");
    /* test ascii string with only invalid characters */
    status = bitstring_init_ascii(&bit_string, "xyz-._:");
    zassert_false(status, "String with only invalid chars should return false");
    /* test string that exceeds capacity by 10 bits */
    char overflow_string[((MAX_BITSTRING_BYTES * 8) + 10) + 1] = { 0 };
    memset(overflow_string, '1', ((MAX_BITSTRING_BYTES * 8) + 10));
    status = bitstring_init_ascii(&bit_string, overflow_string);
    zassert_false(status, "String exceeding capacity should return false");
    /* test valid string at exact capacity boundary */
    char capacity_string[(MAX_BITSTRING_BYTES * 8) + 1] = { 0 };
    memset(capacity_string, '1', MAX_BITSTRING_BYTES * 8);
    status = bitstring_init_ascii(&bit_string, capacity_string);
    zassert_true(status, "String at exact capacity should return true");
    zassert_equal(
        bitstring_bits_used(&bit_string), MAX_BITSTRING_BYTES * 8,
        "Should have max bits");
    /* test string with mixed valid and invalid characters */
    status = bitstring_init_ascii(&bit_string, "1a1b0c0d1e0");
    zassert_true(status, "Mixed valid/invalid chars should skip invalid ones");
    zassert_equal(
        bitstring_bits_used(&bit_string), 6,
        "Should have 6 bits from valid chars: 110010");
}

/**
 * @brief Test encode/decode API for character strings
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, testCharacterString)
#else
static void testCharacterString(void)
#endif
{
    BACNET_CHARACTER_STRING bacnet_string = { 0 }, bacnet_string2 = { 0 };
    const char *value = "Joshua,Mary,Anna,Christopher";
    const char *utf8_value = "Joshua😍Mary😍Anna😍Christopher";
    const char *result = NULL;
    char test_value[MAX_APDU] = "Patricia";
    char test_append_value[MAX_APDU] = " and the Kids";
    char test_append_string[MAX_APDU] = "";
    char test_string[MAX_APDU] = { 0 };
    bool status = false;
    size_t length = 0;
    size_t test_length = 0;
    size_t i = 0;

    /* verify UTF8 initialization */
    status = characterstring_init(&bacnet_string, CHARACTER_UTF8, NULL, 0);
    zassert_true(status, NULL);
    zassert_equal(characterstring_length(&bacnet_string), 0, NULL);
    zassert_equal(
        characterstring_encoding(&bacnet_string), CHARACTER_UTF8, NULL);
    /* verify ANSI initialization */
    status = characterstring_init(&bacnet_string, CHARACTER_UTF8, NULL, 0);
    zassert_true(status, NULL);
    zassert_equal(characterstring_length(&bacnet_string), 0, NULL);
    zassert_equal(
        characterstring_encoding(&bacnet_string), CHARACTER_UTF8, NULL);

    /* empty string is the same as NULL */
    status = characterstring_same(&bacnet_string, NULL);
    zassert_true(status, NULL);
    status = characterstring_same(NULL, &bacnet_string);
    zassert_true(status, NULL);
    /* bounds check */
    status = characterstring_init(
        &bacnet_string, CHARACTER_UTF8, NULL,
        characterstring_capacity(&bacnet_string) + 1);
    zassert_false(status, NULL);
    status = characterstring_truncate(
        &bacnet_string, characterstring_capacity(&bacnet_string) + 1);
    zassert_false(status, NULL);
    status = characterstring_truncate(
        &bacnet_string, characterstring_capacity(&bacnet_string));
    zassert_true(status, NULL);

    test_length = strlen(test_value);
    status = characterstring_init(
        &bacnet_string, CHARACTER_UTF8, &test_value[0], test_length);
    zassert_true(status, NULL);
    result = characterstring_value(&bacnet_string);
    length = characterstring_length(&bacnet_string);
    zassert_equal(length, test_length, NULL);
    for (i = 0; i < test_length; i++) {
        zassert_equal(result[i], test_value[i], NULL);
    }
    test_length = characterstring_copy_value(
        test_string, sizeof(test_string), &bacnet_string);
    zassert_equal(length, test_length, NULL);

    test_length = strlen(test_append_value);
    status = characterstring_append(
        &bacnet_string, &test_append_value[0], test_length);
    strcat(test_append_string, test_value);
    strcat(test_append_string, test_append_value);
    test_length = strlen(test_append_string);
    zassert_true(status, NULL);
    length = characterstring_length(&bacnet_string);
    result = characterstring_value(&bacnet_string);
    zassert_equal(length, test_length, NULL);
    for (i = 0; i < test_length; i++) {
        zassert_equal(result[i], test_append_string[i], NULL);
    }
    /* init from valid ASCII string */
    status = characterstring_init_ansi(&bacnet_string, value);
    zassert_true(status, NULL);
    /* check for valid string */
    status = characterstring_valid(&bacnet_string);
    zassert_true(status, NULL);
    /* check for same string */
    status = characterstring_ansi_same(&bacnet_string, value);
    zassert_true(status, NULL);
    status = characterstring_copy(&bacnet_string, &bacnet_string2);
    zassert_true(status, NULL);
    status = characterstring_same(&bacnet_string, &bacnet_string2);
    zassert_true(status, NULL);

    /* set the encoding */
    status = characterstring_set_encoding(&bacnet_string, CHARACTER_UTF8);
    zassert_true(status, NULL);
    /* validate that string is printable */
    status = characterstring_printable(&bacnet_string);
    zassert_true(status, NULL);
    /* pass NULL arguments */
    status = characterstring_init_ansi(NULL, value);
    zassert_false(status, NULL);
    status = characterstring_valid(NULL);
    zassert_false(status, NULL);
    status = characterstring_printable(NULL);
    zassert_false(status, NULL);
    status = characterstring_copy(&bacnet_string, NULL);
    zassert_false(status, NULL);
    status = characterstring_copy(NULL, &bacnet_string);
    zassert_false(status, NULL);
    /* null arguments that succeed */
    status = characterstring_init_ansi(&bacnet_string, NULL);
    zassert_true(status, NULL);
    status = characterstring_ansi_same(&bacnet_string, NULL);
    zassert_true(status, NULL);
    status = characterstring_ansi_same(NULL, "");
    zassert_true(status, NULL);
    /* alternate API for init and copy */
    status =
        characterstring_init_ansi_safe(&bacnet_string, value, strlen(value));
    status = characterstring_ansi_copy(
        test_append_string, sizeof(test_append_string), &bacnet_string);
    zassert_equal(strncmp(value, test_append_string, strlen(value)), 0, NULL);
    /* UTF-8 specific */
    status = characterstring_init_ansi(&bacnet_string, value);
    zassert_true(status, NULL);
    length = characterstring_length(&bacnet_string);
    status = characterstring_init_ansi(&bacnet_string, utf8_value);
    zassert_true(status, NULL);
    zassert_equal(
        characterstring_encoding(&bacnet_string), CHARACTER_UTF8, NULL);
    status = characterstring_valid(&bacnet_string);
    zassert_true(status, NULL);
    test_length = characterstring_utf8_length(&bacnet_string);
    zassert_equal(
        length, test_length, "value=\"%s\" length=%d, test_length=%d", value,
        length, test_length);
    status = characterstring_printable(&bacnet_string);
    zassert_false(status, NULL);
}

/**
 * @brief Test BACNET_CHARACTER_CSTRING helper APIs.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, testCharacterStringAnsiHelpers)
#else
static void testCharacterStringAnsiHelpers(void)
#endif
{
    BACNET_CHARACTER_STRING bacnet_string = { 0 };
    BACNET_CHARACTER_CSTRING ansi_string = { 0 };
    BACNET_CHARACTER_CSTRING duplicated = { 0 };
    const char *value = "Hello BACnet";
    const char *expected = "Hello";
    char capacity_value[MAX_CHARACTER_STRING_BYTES] = { 0 };
    char max_value[MAX_CHARACTER_STRING_BYTES + 1] = { 0 };
    bool status = false;

    /* Last byte of the fixed character string is the NUL terminator. */
    memset(capacity_value, 'A', sizeof(capacity_value) - 1);
    status = bacnet_character_cstring_set(&ansi_string, capacity_value);
    zassert_true(
        status,
        "ANSI strings at MAX_CHARACTER_STRING_BYTES - 1 should be accepted");
    zassert_equal(
        bacnet_character_cstring_length(&ansi_string),
        MAX_CHARACTER_STRING_BYTES - 1, NULL);
    status = characterstring_init_ansi(
        &bacnet_string, bacnet_character_cstring_value_const(&ansi_string));
    zassert_true(
        status,
        "A stored C string at capacity should initialize a character string");
    zassert_equal(
        characterstring_length(&bacnet_string), MAX_CHARACTER_STRING_BYTES - 1,
        NULL);

    memset(max_value, 'B', sizeof(max_value) - 1);
    status = bacnet_character_cstring_set(&ansi_string, max_value);
    zassert_false(
        status,
        "ANSI strings of MAX_CHARACTER_STRING_BYTES should be rejected");
    zassert_equal(
        bacnet_character_cstring_length(&ansi_string),
        MAX_CHARACTER_STRING_BYTES - 1, NULL);
    zassert_equal(ansi_string.buffer[0], 'A', NULL);
    status = bacnet_character_cstring_strndup(
        &duplicated, max_value, sizeof(max_value) - 1);
    zassert_false(
        status,
        "Duplicated ANSI strings of MAX_CHARACTER_STRING_BYTES should be "
        "rejected");
    /* A caller-supplied limit at capacity still copies that prefix. */
    status = bacnet_character_cstring_strndup(
        &duplicated, max_value, MAX_CHARACTER_STRING_BYTES - 1);
    zassert_true(status, NULL);
    zassert_equal(
        bacnet_character_cstring_length(&duplicated),
        MAX_CHARACTER_STRING_BYTES - 1, NULL);
    status = bacnet_character_cstring_to_characterstring(
        &bacnet_string, &duplicated);
    zassert_true(status, NULL);
    zassert_equal(
        characterstring_length(&bacnet_string), MAX_CHARACTER_STRING_BYTES - 1,
        NULL);
    bacnet_character_cstring_free(&duplicated);

    bacnet_character_cstring_set(&ansi_string, value);
    zassert_not_null(bacnet_character_cstring_value_const(&ansi_string), NULL);
    zassert_equal(
        strcmp(bacnet_character_cstring_value_const(&ansi_string), value), 0,
        NULL);
    zassert_equal(
        bacnet_character_cstring_length(&ansi_string), strlen(value), NULL);
    zassert_equal(
        bacnet_character_cstring_encoding(&ansi_string), CHARACTER_UTF8, NULL);

    status = bacnet_character_cstring_strndup(&duplicated, value, 5);
    zassert_true(status, NULL);
    zassert_true(duplicated.buffer_allocated, NULL);
    zassert_equal(strncmp(duplicated.buffer, expected, 5), 0, NULL);
    zassert_equal(bacnet_character_cstring_length(&duplicated), 5, NULL);
    bacnet_character_cstring_free(&duplicated);
    zassert_is_null(duplicated.buffer, NULL);

    status = bacnet_character_cstring_length_init(&ansi_string, NULL, 5);
    zassert_true(status, NULL);
    zassert_is_null(bacnet_character_cstring_value_const(&ansi_string), NULL);

    status = bacnet_character_cstring_length_init(&ansi_string, NULL, 0);
    zassert_true(status, NULL);
    zassert_is_null(bacnet_character_cstring_value_const(&ansi_string), NULL);

    status = bacnet_character_cstring_length_init(&ansi_string, value, 0);
    zassert_true(status, NULL);
    zassert_equal(
        strcmp(bacnet_character_cstring_value_const(&ansi_string), value), 0,
        NULL);

    status = bacnet_character_cstring_length_init(&ansi_string, value, 5);
    zassert_true(status, NULL);
    zassert_true(ansi_string.buffer_allocated, NULL);
    zassert_equal(strncmp(ansi_string.buffer, expected, 5), 0, NULL);

    status = characterstring_init_ansi(&bacnet_string, value);
    zassert_true(status, NULL);
    status = bacnet_character_cstring_from_characterstring_strdup(
        &ansi_string, &bacnet_string);
    zassert_true(status, NULL);
    zassert_true(ansi_string.buffer_allocated, NULL);
    zassert_equal(strcmp(ansi_string.buffer, value), 0, NULL);
    zassert_true(
        bacnet_character_cstring_same_characterstring(
            &ansi_string, &bacnet_string),
        NULL);

    status = bacnet_character_cstring_to_characterstring(
        &bacnet_string, &ansi_string);
    zassert_true(status, NULL);
    zassert_equal(
        characterstring_length(&bacnet_string),
        bacnet_character_cstring_length(&ansi_string), NULL);
    zassert_equal(
        strcmp(
            characterstring_value_const(&bacnet_string),
            bacnet_character_cstring_value_const(&ansi_string)),
        0, NULL);

    status = bacnet_character_cstring_to_characterstring_default(
        &bacnet_string, &ansi_string, "default-value");
    zassert_true(status, NULL);
    zassert_equal(
        strcmp(characterstring_value_const(&bacnet_string), value), 0, NULL);

    /* setting an owned (duplicated) string to its own value must not
       free it and leave a dangling reference */
    status = bacnet_character_cstring_strndup(
        &ansi_string, "owned-value", MAX_CHARACTER_STRING_BYTES);
    zassert_true(status, NULL);
    status = bacnet_character_cstring_set(
        &ansi_string, bacnet_character_cstring_value_const(&ansi_string));
    zassert_true(status, NULL);
    zassert_equal(
        strcmp(
            bacnet_character_cstring_value_const(&ansi_string), "owned-value"),
        0, NULL);

    bacnet_character_cstring_set(&ansi_string, NULL);
    zassert_is_null(bacnet_character_cstring_value_const(&ansi_string), NULL);
    zassert_equal(bacnet_character_cstring_length(&ansi_string), 0, NULL);
    zassert_is_null(
        bacnet_character_cstring_value_default(&ansi_string, NULL), NULL);
    zassert_equal(
        strcmp(
            bacnet_character_cstring_value_default(
                &ansi_string, "default-value"),
            "default-value"),
        0, NULL);
    status = bacnet_character_cstring_to_characterstring_default(
        &bacnet_string, &ansi_string, "default-value");
    zassert_true(status, NULL);
    zassert_equal(
        strcmp(characterstring_value_const(&bacnet_string), "default-value"), 0,
        NULL);

    status = bacnet_character_cstring_to_characterstring_default(
        NULL, &ansi_string, "default-value");
    zassert_false(status, NULL);

    bacnet_character_cstring_free(&ansi_string);
    zassert_is_null(ansi_string.buffer, NULL);

    zassert_equal(bacnet_character_cstring_length(NULL), 0, NULL);
    zassert_is_null(bacnet_character_cstring_value_const(NULL), NULL);
    zassert_false(
        bacnet_character_cstring_same_characterstring(NULL, &bacnet_string),
        NULL);
    zassert_false(
        bacnet_character_cstring_same_characterstring(&ansi_string, NULL),
        NULL);
    zassert_false(
        bacnet_character_cstring_from_characterstring_strdup(
            NULL, &bacnet_string),
        NULL);
    zassert_false(
        bacnet_character_cstring_from_characterstring_strdup(
            &ansi_string, NULL),
        NULL);
    zassert_false(
        bacnet_character_cstring_to_characterstring(NULL, &ansi_string), NULL);
    zassert_false(
        bacnet_character_cstring_to_characterstring(&bacnet_string, NULL),
        NULL);
}

/**
 * @brief Validate a copy of the bytes held in an exactly-sized heap buffer,
 *  so that any read past the end is detectable by a memory checker
 */
static bool utf8_isvalid_exact(const uint8_t *bytes, size_t length)
{
    char *buffer = malloc(length);
    bool status = false;

    zassert_not_null(buffer, NULL);
    memcpy(buffer, bytes, length);
    status = utf8_isvalid(buffer, length);
    free(buffer);

    return status;
}

/**
 * @brief Test utf8_isvalid function
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, testUtf8IsValid)
#else
static void testUtf8IsValid(void)
#endif
{
    static const char ascii_value[] = "Joshua,Mary,Anna";
    static const char utf8_value[] = "Joshua😍Mary😍Anna";
    static const char valid_two_byte[] = { (char)0xC2, (char)0xA9 };
    static const char valid_three_byte[] = { (char)0xE2, (char)0x82,
                                             (char)0xAC };
    static const char valid_five_byte[] = { (char)0xF8, (char)0x88, (char)0x80,
                                            (char)0x80, (char)0x80 };
    static const char valid_six_byte[] = { (char)0xFC, (char)0x84, (char)0x80,
                                           (char)0x80, (char)0x80, (char)0x80 };
    static const char embedded_nul[] = { 'A', '\0', 'B' };
    static const char lone_continuation[] = { (char)0x80 };
    static const char truncated_multibyte[] = { 'A', (char)0xF0 };
    static const char invalid_continuation[] = { (char)0xC2, 'A' };
    static const char invalid_late_continuation[] = { (char)0xE2, (char)0x82,
                                                      'A' };
    static const char raw_two_byte[] = { (char)0xC3, (char)0x80 };
    static const char raw_three_byte[] = { (char)0xE2, (char)0x82, (char)0xAC };
    static const char raw_six_byte[] = { (char)0xFC, (char)0x84, (char)0x80,
                                         (char)0x80, (char)0x80, (char)0x80 };
    static const char raw_after_ascii[] = { 'A', 'B', (char)0xC3, (char)0x80 };
    static const uint8_t trunc_two[] = { 0xC3 };
    static const uint8_t trunc_two_a[] = { 'a', 0xC3 };
    static const uint8_t trunc_three[] = { 'a', 0xE2, 0x82 };
    static const uint8_t trunc_four[] = { 0xF0, 0x9F, 0x98 };
    static const uint8_t trunc_six[] = { 0xFC, 0x84, 0x80, 0x80, 0x80 };
    static const uint8_t complete_a[] = { 'a', 0xC3, 0xA9 };
    static const char overlong_two_byte[] = { (char)0xC0, (char)0x80 };
    static const char overlong_three_byte[] = { (char)0xE0, (char)0x80,
                                                (char)0x80 };
    static const char overlong_four_byte[] = { (char)0xF0, (char)0x80,
                                               (char)0x80, (char)0x80 };
    static const char overlong_five_byte[] = { (char)0xF8, (char)0x80,
                                               (char)0x80, (char)0x80,
                                               (char)0x80 };
    static const char overlong_six_byte[] = { (char)0xFC, (char)0x80,
                                              (char)0x80, (char)0x80,
                                              (char)0x80, (char)0x80 };
    static const char invalid_fe[] = { (char)0xFE, (char)0x80, (char)0x80,
                                       (char)0x80, (char)0x80, (char)0x80 };
    static const char invalid_ff[] = { (char)0xFF, (char)0x80, (char)0x80,
                                       (char)0x80, (char)0x80, (char)0x80 };

    zassert_true(utf8_isvalid(NULL, 0), "Empty input should be valid");
    zassert_true(
        utf8_isvalid(ascii_value, strlen(ascii_value)),
        "ASCII input should be valid UTF-8");
    zassert_true(
        utf8_isvalid(valid_two_byte, sizeof(valid_two_byte)),
        "Valid 2-byte UTF-8 should pass validation");
    zassert_true(
        utf8_isvalid(valid_three_byte, sizeof(valid_three_byte)),
        "Valid 3-byte UTF-8 should pass validation");
    zassert_true(
        utf8_isvalid(utf8_value, strlen(utf8_value)),
        "Valid multibyte UTF-8 should pass validation");
    zassert_true(
        utf8_isvalid(valid_five_byte, sizeof(valid_five_byte)),
        "Valid 5-byte legacy UTF-8 should pass validation");
    zassert_true(
        utf8_isvalid(valid_six_byte, sizeof(valid_six_byte)),
        "Valid 6-byte legacy UTF-8 should pass validation");

    zassert_false(utf8_isvalid(NULL, 1), "NULL input should be rejected");
    zassert_false(
        utf8_isvalid(embedded_nul, sizeof(embedded_nul)),
        "Embedded NUL should be rejected");
    zassert_false(
        utf8_isvalid(lone_continuation, sizeof(lone_continuation)),
        "Lone continuation byte should be rejected");
    zassert_false(
        utf8_isvalid(truncated_multibyte, sizeof(truncated_multibyte)),
        "Truncated multibyte sequence should be rejected");
    zassert_false(
        utf8_isvalid(invalid_continuation, sizeof(invalid_continuation)),
        "Invalid continuation byte should be rejected");
    zassert_false(
        utf8_isvalid(
            invalid_late_continuation, sizeof(invalid_late_continuation)),
        "Invalid later continuation byte should be rejected");
    /* the bytes beyond the length are valid continuations, but must be
       ignored for a truncated, non-NUL-terminated slice */
    zassert_false(
        utf8_isvalid(raw_two_byte, 1), "Truncated 2-byte slice rejected");
    zassert_false(
        utf8_isvalid(raw_three_byte, 1), "Truncated 3-byte slice rejected");
    zassert_false(
        utf8_isvalid(raw_three_byte, 2), "Truncated 3-byte slice rejected");
    zassert_false(
        utf8_isvalid(raw_six_byte, 5), "Truncated 6-byte slice rejected");
    zassert_false(
        utf8_isvalid(raw_after_ascii, 3), "Truncated trailing sequence");
    zassert_true(
        utf8_isvalid(raw_after_ascii, 4), "Complete trailing sequence");
    /* exact-size buffers: nothing follows the last byte to read */
    zassert_false(utf8_isvalid_exact(trunc_two, sizeof(trunc_two)), NULL);
    zassert_false(utf8_isvalid_exact(trunc_two_a, sizeof(trunc_two_a)), NULL);
    zassert_false(utf8_isvalid_exact(trunc_three, sizeof(trunc_three)), NULL);
    zassert_false(utf8_isvalid_exact(trunc_four, sizeof(trunc_four)), NULL);
    zassert_false(utf8_isvalid_exact(trunc_six, sizeof(trunc_six)), NULL);
    zassert_true(utf8_isvalid_exact(complete_a, sizeof(complete_a)), NULL);
    zassert_false(
        utf8_isvalid(overlong_two_byte, sizeof(overlong_two_byte)),
        "Overlong 2-byte sequence should be rejected");
    zassert_false(
        utf8_isvalid(overlong_three_byte, sizeof(overlong_three_byte)),
        "Overlong 3-byte sequence should be rejected");
    zassert_false(
        utf8_isvalid(overlong_four_byte, sizeof(overlong_four_byte)),
        "Overlong 4-byte sequence should be rejected");
    zassert_false(
        utf8_isvalid(overlong_five_byte, sizeof(overlong_five_byte)),
        "Overlong 5-byte sequence should be rejected");
    zassert_false(
        utf8_isvalid(overlong_six_byte, sizeof(overlong_six_byte)),
        "Overlong 6-byte sequence should be rejected");
    zassert_false(
        utf8_isvalid(invalid_fe, sizeof(invalid_fe)),
        "0xFE lead byte should be rejected");
    zassert_false(
        utf8_isvalid(invalid_ff, sizeof(invalid_ff)),
        "0xFF lead byte should be rejected");
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, testUtf8IsPrintable)
#else
static void testUtf8IsPrintable(void)
#endif
{
    const char *const printable[] = {
        "",
        "Backup of the device",
        "a ~b",
        "B\xC3\xBCro 2. Stock",
        "\xE6\xB8\xA9\xE5\xBA\xA6",
        "\xF0\x9F\x8C\xA1",
        "nbsp\xC2\xA0",
        "\xED\x9F\xBF", /* U+D7FF */
        "\xEE\x80\x80", /* U+E000 */
        "\xF4\x8F\xBF\xBF" /* U+10FFFF */
    };
    const char *const rejected[] = {
        "\x01", /* C0 start */
        "two\nlines",
        "tab\there",
        "cr\rhere",
        "\x1F", /* C0 end */
        "del\x7F", /* DEL */
        "\xC2\x80", /* C1 start U+0080 */
        "\xC2\x9F", /* C1 end U+009F */
        "\xC3\x28", /* invalid UTF-8 */
        "\xED\xA0\x80", /* surrogate U+D800 */
        "\xED\xBF\xBF", /* surrogate U+DFFF */
        "\xF4\x90\x80\x80", /* U+110000 */
        "\xF5\x80\x80\x80", /* above U+10FFFF */
        "\xF8\x88\x80\x80\x80" /* 5-byte sequence */
    };
    const char embedded_nul[] = { 'a', '\0', 'b' };
    const char overlong_nul[] = { '\xC0', '\x80' };
    const char overlong_c1[] = { '\xC0', '\x81' };
    size_t i;

    zassert_true(utf8_isprintable(NULL, 0), NULL);
    zassert_false(utf8_isprintable(NULL, 1), NULL);
    zassert_false(utf8_isprintable(embedded_nul, sizeof(embedded_nul)), NULL);
    zassert_false(utf8_isprintable(overlong_nul, sizeof(overlong_nul)), NULL);
    zassert_false(utf8_isprintable(overlong_c1, sizeof(overlong_c1)), NULL);
    for (i = 0; i < ARRAY_SIZE(printable); i++) {
        zassert_true(
            utf8_isprintable(printable[i], strlen(printable[i])),
            "printable[%u]", (unsigned)i);
    }
    for (i = 0; i < ARRAY_SIZE(rejected); i++) {
        zassert_false(
            utf8_isprintable(rejected[i], strlen(rejected[i])), "rejected[%u]",
            (unsigned)i);
    }
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, testCharacterStringUtf8Printable)
#else
static void testCharacterStringUtf8Printable(void)
#endif
{
    BACNET_CHARACTER_STRING bacnet_string = { 0 };
    const char *utf8_value = "B\xC3\xBCro \xE6\xB8\xA9\xE5\xBA\xA6";
    const char *control_value = "line1\nline2";
    const char *c1_value = "bad\xC2\x85";

    zassert_false(characterstring_utf8_printable(NULL), NULL);
    zassert_true(
        characterstring_init(&bacnet_string, CHARACTER_UTF8, NULL, 0), NULL);
    zassert_true(characterstring_utf8_printable(&bacnet_string), NULL);
    zassert_true(characterstring_init_ansi(&bacnet_string, utf8_value), NULL);
    zassert_true(characterstring_utf8_printable(&bacnet_string), NULL);
    /* non-UTF-8 encoding is rejected */
    zassert_true(
        characterstring_set_encoding(&bacnet_string, CHARACTER_MS_DBCS), NULL);
    zassert_false(characterstring_utf8_printable(&bacnet_string), NULL);
    /* over-capacity length is rejected without reading past value[] */
    zassert_true(
        characterstring_set_encoding(&bacnet_string, CHARACTER_UTF8), NULL);
    bacnet_string.length = MAX_CHARACTER_STRING_BYTES;
    zassert_false(characterstring_utf8_printable(&bacnet_string), NULL);
    /* C0 and C1 control characters are rejected */
    zassert_true(
        characterstring_init_ansi(&bacnet_string, control_value), NULL);
    zassert_false(characterstring_utf8_printable(&bacnet_string), NULL);
    zassert_true(characterstring_init_ansi(&bacnet_string, c1_value), NULL);
    zassert_false(characterstring_utf8_printable(&bacnet_string), NULL);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, testCharacterStringUtf8Valid)
#else
static void testCharacterStringUtf8Valid(void)
#endif
{
    BACNET_CHARACTER_STRING bacnet_string = { 0 };
    const char *utf8_value = "Joshua😍Mary😍Anna";
    const char *ascii_value = "Joshua,Mary,Anna";
    bool status = false;

    /* Test NULL pointer */
    status = characterstring_utf8_valid(NULL);
    zassert_false(status, "NULL pointer should return false");

    /* Test non-UTF8 encoding - use CHARACTER_MS_DBCS (value 1) */
    status = characterstring_init_ansi(&bacnet_string, utf8_value);
    zassert_true(status, NULL);
    /* Verify it detects UTF-8 */
    zassert_equal(
        characterstring_encoding(&bacnet_string), CHARACTER_UTF8, NULL);
    /* Change encoding to a different non-UTF8 encoding (CHARACTER_MS_DBCS) */
    status = characterstring_set_encoding(&bacnet_string, CHARACTER_MS_DBCS);
    zassert_true(status, NULL);
    /* Now it should fail UTF-8 validation because encoding is not UTF-8 */
    status = characterstring_utf8_valid(&bacnet_string);
    zassert_false(status, "Non-UTF8 encoding should return false");

    /* Test valid UTF-8 string */
    status = characterstring_init_ansi(&bacnet_string, utf8_value);
    zassert_true(status, NULL);
    zassert_equal(
        characterstring_encoding(&bacnet_string), CHARACTER_UTF8, NULL);
    status = characterstring_utf8_valid(&bacnet_string);
    zassert_true(status, "Valid UTF-8 string should return true");

    /* Test empty UTF-8 string */
    status = characterstring_init(&bacnet_string, CHARACTER_UTF8, NULL, 0);
    zassert_true(status, NULL);
    status = characterstring_utf8_valid(&bacnet_string);
    zassert_true(status, "Empty UTF-8 string should return true");

    /* Test valid UTF-8 string with plain ASCII */
    status = characterstring_init(
        &bacnet_string, CHARACTER_UTF8, ascii_value, strlen(ascii_value));
    zassert_true(status, NULL);
    status = characterstring_utf8_valid(&bacnet_string);
    zassert_true(status, "Valid ASCII-only UTF-8 string should return true");
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, testCharacterCStringUtf8Valid)
#else
static void testCharacterCStringUtf8Valid(void)
#endif
{
    BACNET_CHARACTER_CSTRING cstring = { 0 };
    char valid[] = "Joshua😍Mary";
    char empty[] = "";
    char invalid[] = { 'a', (char)0xC3, 'b', 0 };
    char truncated[] = { 'a', (char)0xE2, (char)0x82, 0 };

    zassert_false(bacnet_character_cstring_utf8_valid(NULL), NULL);
    /* buffer not set */
    zassert_false(bacnet_character_cstring_utf8_valid(&cstring), NULL);
    cstring.buffer = valid;
    zassert_true(bacnet_character_cstring_utf8_valid(&cstring), NULL);
    cstring.buffer = empty;
    zassert_true(bacnet_character_cstring_utf8_valid(&cstring), NULL);
    cstring.buffer = invalid;
    zassert_false(bacnet_character_cstring_utf8_valid(&cstring), NULL);
    cstring.buffer = truncated;
    zassert_false(bacnet_character_cstring_utf8_valid(&cstring), NULL);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, testCharacterStringBufferUtf8Valid)
#else
static void testCharacterStringBufferUtf8Valid(void)
#endif
{
    BACNET_CHARACTER_STRING_BUFFER value = { 0 };
    char valid[] = "Joshua😍Mary";
    char invalid[] = { 'a', (char)0xC3, 'b' };
    char big[MAX_CHARACTER_STRING_BYTES];

    zassert_false(bacnet_character_string_buffer_utf8_valid(NULL), NULL);
    /* empty UTF-8 string without a buffer */
    value.encoding = CHARACTER_UTF8;
    zassert_true(bacnet_character_string_buffer_utf8_valid(&value), NULL);
    /* valid UTF-8 string */
    value.buffer = valid;
    value.buffer_size = sizeof(valid);
    value.buffer_length = strlen(valid);
    zassert_true(bacnet_character_string_buffer_utf8_valid(&value), NULL);
    /* length greater than the buffer size */
    value.buffer_size = value.buffer_length - 1;
    zassert_false(bacnet_character_string_buffer_utf8_valid(&value), NULL);
    /* not UTF-8 encoding */
    value.buffer_size = sizeof(valid);
    value.encoding = CHARACTER_MS_DBCS;
    zassert_false(bacnet_character_string_buffer_utf8_valid(&value), NULL);
    /* invalid UTF-8 content */
    value.encoding = CHARACTER_UTF8;
    value.buffer = invalid;
    value.buffer_size = sizeof(invalid);
    value.buffer_length = sizeof(invalid);
    zassert_false(bacnet_character_string_buffer_utf8_valid(&value), NULL);
    /* the longest value that fits a BACNET_CHARACTER_STRING */
    memset(big, 'A', sizeof(big));
    value.buffer = big;
    value.buffer_size = sizeof(big);
    value.buffer_length = MAX_CHARACTER_STRING_BYTES - 1;
    zassert_true(bacnet_character_string_buffer_utf8_valid(&value), NULL);
    /* no room left for the NUL terminator */
    value.buffer_length = MAX_CHARACTER_STRING_BYTES;
    zassert_false(bacnet_character_string_buffer_utf8_valid(&value), NULL);
}

/**
 * @brief Test characterstring_utf8_strdup function
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, testCharacterStringUtf8Strdup)
#else
static void testCharacterStringUtf8Strdup(void)
#endif
{
    BACNET_CHARACTER_STRING bacnet_string = { 0 };
    const char *utf8_value = "Joshua😍Mary😍Anna";
    const char *ascii_value = "Joshua,Mary,Anna";
    char *dup_string = NULL;
    bool status = false;
    size_t length = 0;
    size_t i = 0;

    /* Test NULL pointer */
    dup_string = characterstring_utf8_strdup(NULL);
    zassert_is_null(dup_string, "NULL pointer should return NULL");

    /* Test non-UTF8 encoding - use CHARACTER_MS_DBCS (value 1) */
    status = characterstring_init_ansi(&bacnet_string, utf8_value);
    zassert_true(status, NULL);
    /* Verify it detects UTF-8 */
    zassert_equal(
        characterstring_encoding(&bacnet_string), CHARACTER_UTF8, NULL);
    /* Change encoding to a different non-UTF8 encoding (CHARACTER_MS_DBCS) */
    status = characterstring_set_encoding(&bacnet_string, CHARACTER_MS_DBCS);
    zassert_true(status, NULL);
    dup_string = characterstring_utf8_strdup(&bacnet_string);
    zassert_is_null(dup_string, "Non-UTF8 encoding should return NULL");

    /* Test valid UTF-8 string duplication */
    status = characterstring_init_ansi(&bacnet_string, utf8_value);
    zassert_true(status, NULL);
    zassert_equal(
        characterstring_encoding(&bacnet_string), CHARACTER_UTF8, NULL);
    dup_string = characterstring_utf8_strdup(&bacnet_string);
    zassert_not_null(dup_string, "Valid UTF-8 string should return non-NULL");
    length = characterstring_length(&bacnet_string);
    /* Verify the duplicated string has correct content */
    for (i = 0; i < length; i++) {
        zassert_equal(
            dup_string[i], characterstring_value(&bacnet_string)[i],
            "Duplicated strings should match at byte %u", i);
    }
    /* Verify NUL-termination */
    zassert_equal(dup_string[length], 0, "String should be NUL-terminated");
    free(dup_string);
    dup_string = NULL;

    /* Test empty UTF-8 string duplication */
    status = characterstring_init(&bacnet_string, CHARACTER_UTF8, NULL, 0);
    zassert_true(status, NULL);
    dup_string = characterstring_utf8_strdup(&bacnet_string);
    zassert_not_null(dup_string, "Empty UTF-8 string should return non-NULL");
    zassert_equal(dup_string[0], 0, "Empty string should be NUL-terminated");
    free(dup_string);
    dup_string = NULL;

    /* Test valid UTF-8 string with plain ASCII */
    status = characterstring_init(
        &bacnet_string, CHARACTER_UTF8, ascii_value, strlen(ascii_value));
    zassert_true(status, NULL);
    dup_string = characterstring_utf8_strdup(&bacnet_string);
    zassert_not_null(dup_string, "ASCII UTF-8 string should return non-NULL");
    length = characterstring_length(&bacnet_string);
    zassert_equal(
        strncmp(dup_string, ascii_value, length), 0,
        "Duplicated ASCII-UTF8 string should match original");
    zassert_equal(dup_string[length], 0, "String should be NUL-terminated");
    free(dup_string);
    dup_string = NULL;
}

/**
 * @brief Validate UTF-8 BACnet formatting helper.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, testCharacterStringUtf8Snprintf)
#else
static void testCharacterStringUtf8Snprintf(void)
#endif
{
    BACNET_CHARACTER_STRING value = { 0 };
    const char *expected = "Hello BACnet 42";
    int ret = 0;
    char oversized[MAX_CHARACTER_STRING_BYTES + 16];

    ret = characterstring_utf8_snprintf(NULL, "%s", expected);
    zassert_equal(ret, -1, "NULL destination should fail");

    ret = characterstring_utf8_snprintf(&value, "%s %d", "Hello BACnet", 42);
    zassert_equal(
        ret, (int)strlen(expected), "Return length should match bytes");
    zassert_equal(characterstring_encoding(&value), CHARACTER_UTF8, NULL);
    zassert_equal(characterstring_length(&value), strlen(expected), NULL);
    zassert_equal(
        strcmp(characterstring_value_const(&value), expected), 0,
        "UTF-8 formatted string should match expected output");

    ret = characterstring_utf8_snprintf(
        &value, "%s", "ABCDEFGHIJKLMNOPQRSTUVWXYZ");
    zassert_true(ret > 0, "Formatting should succeed");
    zassert_equal(characterstring_encoding(&value), CHARACTER_UTF8, NULL);
    zassert_equal(
        characterstring_length(&value),
        strlen(characterstring_value_const(&value)), NULL);

    memset(oversized, 'A', sizeof(oversized) - 1);
    oversized[sizeof(oversized) - 1] = '\0';
    ret = characterstring_utf8_snprintf(&value, "%s", oversized);
    zassert_true(
        ret > 0, "Formatting an oversized UTF-8 string should truncate");
    zassert_equal(
        characterstring_length(&value), MAX_CHARACTER_STRING_BYTES - 1,
        "Truncated string length should be capped at the final usable byte");
    zassert_equal(
        strlen(characterstring_value_const(&value)),
        MAX_CHARACTER_STRING_BYTES - 1,
        "Truncated content should retain the final usable NUL terminator");
    zassert_equal(
        value.value[MAX_CHARACTER_STRING_BYTES - 1], '\0',
        "The terminator should be placed at the last valid index");
}

/**
 * @brief Validate ANSI BACnet formatting helper.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, testCharacterStringAnsiSprintf)
#else
static void testCharacterStringAnsiSprintf(void)
#endif
{
    BACNET_CHARACTER_CSTRING value = { 0 };
    const char *expected = "Hello BACnet 42";
    int ret = 0;
    char capacity_value[MAX_CHARACTER_STRING_BYTES] = { 0 };
    char max_value[MAX_CHARACTER_STRING_BYTES + 1] = { 0 };

    ret = bacnet_character_cstring_asprintf(NULL, "%s", expected);
    zassert_equal(ret, -1, "NULL destination should fail");
    ret = bacnet_character_cstring_asprintf(&value, NULL);
    zassert_equal(ret, -1, "NULL format should fail");

    ret =
        bacnet_character_cstring_asprintf(&value, "%s %d", "Hello BACnet", 42);
    zassert_equal(
        ret, (int)strlen(expected), "Return length should match bytes");
    zassert_true(value.buffer_allocated, NULL);
    zassert_equal(
        bacnet_character_cstring_length(&value), strlen(expected), NULL);
    zassert_equal(
        strcmp(bacnet_character_cstring_value_const(&value), expected), 0,
        "ANSI formatted string should match expected output");
    zassert_equal(
        bacnet_character_cstring_encoding(&value), CHARACTER_UTF8, NULL);

    ret = bacnet_character_cstring_asprintf(&value, "%.4s", "ABCDEFGH");
    zassert_equal(ret, 4, "Formatted length should be exact for precision");
    zassert_equal(
        strcmp(bacnet_character_cstring_value_const(&value), "ABCD"), 0,
        "Precision should truncate correctly");

    memset(capacity_value, 'C', sizeof(capacity_value) - 1);
    ret = bacnet_character_cstring_asprintf(&value, "%s", capacity_value);
    zassert_equal(ret, (int)(MAX_CHARACTER_STRING_BYTES - 1), NULL);
    zassert_equal(
        bacnet_character_cstring_length(&value), MAX_CHARACTER_STRING_BYTES - 1,
        NULL);

    memset(max_value, 'D', sizeof(max_value) - 1);
    ret = bacnet_character_cstring_asprintf(&value, "%s", max_value);
    zassert_equal(ret, -1, "A formatted string at the buffer size should fail");
    zassert_equal(
        bacnet_character_cstring_length(&value), MAX_CHARACTER_STRING_BYTES - 1,
        NULL);
    zassert_equal(value.buffer[0], 'C', NULL);

    bacnet_character_cstring_free(&value);
    zassert_is_null(value.buffer, NULL);
}

/**
 * @brief Test dynamic/const BACNET_CHARACTER_STRING_BUFFER APIs
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, testCharacterStringBufferApi_strdups)
#else
static void testCharacterStringBufferApi_strdups(void)
#endif
{
    BACNET_CHARACTER_STRING src = { 0 };
    BACNET_CHARACTER_STRING_BUFFER dyn_buffer = { 0 };
    const char *value = "Francine";
    const char *buf_value = NULL;
    bool status = false;

    // Null argument checks for strdup/dynamic APIs
    zassert_false(characterstring_buffer_strdup(NULL, &src), NULL);
    zassert_false(characterstring_buffer_strdup(&dyn_buffer, NULL), NULL);
    zassert_false(characterstring_buffer_ansi_strdup(NULL, value), NULL);
    zassert_true(characterstring_buffer_ansi_strdup(&dyn_buffer, NULL), NULL);
    zassert_equal(characterstring_buffer_value(&dyn_buffer), NULL, NULL);

    // characterstring_buffer_ansi_strdup: dynamic allocation
    status = characterstring_buffer_ansi_strdup(&dyn_buffer, value);
    zassert_true(status, NULL);
    zassert_equal(dyn_buffer.encoding, CHARACTER_UTF8, NULL);
    zassert_equal(
        characterstring_buffer_length(&dyn_buffer), strlen(value), NULL);
    zassert_equal(
        bacnet_strcmp(characterstring_buffer_value(&dyn_buffer), value), 0,
        NULL);
    zassert_not_equal(
        (uintptr_t)dyn_buffer.buffer, (uintptr_t)value,
        "Should allocate new buffer");
    characterstring_buffer_free(&dyn_buffer);

    // characterstring_buffer_strdup: dynamic allocation from
    // BACNET_CHARACTER_STRING
    status = characterstring_init_ansi(&src, value);
    zassert_true(status, NULL);
    status = characterstring_buffer_strdup(&dyn_buffer, &src);
    zassert_true(status, NULL);
    zassert_equal(dyn_buffer.encoding, characterstring_encoding(&src), NULL);
    zassert_equal(
        characterstring_buffer_length(&dyn_buffer),
        characterstring_length(&src), NULL);
    buf_value = characterstring_buffer_value(&dyn_buffer);
    zassert_equal(
        bacnet_strcmp(buf_value, characterstring_value(&src)), 0, NULL);
    zassert_not_equal(
        (uintptr_t)buf_value, (uintptr_t)characterstring_value(&src),
        "Should allocate new buffer");
    characterstring_buffer_free(&dyn_buffer);

    // Only call free on buffers known to be dynamically allocated
    status = characterstring_buffer_ansi_strdup(&dyn_buffer, value);
    zassert_true(status, NULL);
    characterstring_buffer_free(&dyn_buffer);
    zassert_equal(dyn_buffer.buffer_size, 0, NULL);
    zassert_equal(dyn_buffer.buffer_length, 0, NULL);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, testCharacterStringBufferApi_static)
#else
static void testCharacterStringBufferApi_static(void)
#endif
{
    BACNET_CHARACTER_STRING src = { 0 };
    BACNET_CHARACTER_STRING out = { 0 };
    BACNET_CHARACTER_STRING_BUFFER buffer = { 0 };
    char long_value[MAX_CHARACTER_STRING_BYTES + 16] = { 0 };
    const char *value = "Francine";
    bool status = false;
    size_t i = 0;

    // Null argument checks for static/reference APIs
    status = characterstring_buffer_ansi_init(NULL, value);
    zassert_false(status, NULL);
    zassert_equal(characterstring_buffer_length(NULL), 0, NULL);
    zassert_false(
        characterstring_buffer_to_characterstring(NULL, &buffer), NULL);
    zassert_false(characterstring_buffer_to_characterstring(&out, NULL), NULL);

    // characterstring_buffer_ansi_init: static buffer, no allocation
    status = characterstring_buffer_ansi_init(&buffer, value);
    zassert_true(status, NULL);
    zassert_equal(buffer.encoding, CHARACTER_UTF8, NULL);
    zassert_equal(characterstring_buffer_length(&buffer), strlen(value), NULL);
    zassert_equal(
        bacnet_strcmp(characterstring_buffer_value(&buffer), value), 0, NULL);
    zassert_equal(
        (uintptr_t)buffer.buffer, (uintptr_t)value,
        "Should reference input string");

    // characterstring_buffer_from_characterstring: static reference to
    // BACNET_CHARACTER_STRING
    status = characterstring_init_ansi(&src, value);
    zassert_true(status, NULL);
    status = characterstring_buffer_from_characterstring(&buffer, &src);
    zassert_true(status, NULL);
    zassert_equal(buffer.encoding, characterstring_encoding(&src), NULL);
    zassert_equal(
        characterstring_buffer_length(&buffer), characterstring_length(&src),
        NULL);
    zassert_equal(
        (uintptr_t)buffer.buffer, (uintptr_t)characterstring_value(&src),
        "Should reference BACNET_CHARACTER_STRING buffer");

    // characterstring_buffer_to_characterstring: round-trip
    status = characterstring_buffer_to_characterstring(&out, &buffer);
    zassert_true(status, NULL);
    zassert_true(characterstring_same(&src, &out), NULL);

    // NULL input for ansi_init
    status = characterstring_buffer_ansi_init(&buffer, NULL);
    zassert_true(status, NULL);
    zassert_equal(characterstring_buffer_length(&buffer), 0, NULL);

    // Overlong input for ansi_init (should still reference input, but length is
    // too large for BACnet string)
    memset(long_value, 'A', sizeof(long_value) - 1);
    status = characterstring_buffer_ansi_init(&buffer, long_value);
    zassert_true(status, NULL);
    zassert_equal(
        characterstring_buffer_length(&buffer), strlen(long_value), NULL);
    status = characterstring_buffer_to_characterstring(&out, &buffer);
    zassert_false(status, NULL);

    // Freeing static buffer should not crash or change pointer
    // Only test static buffer init, do not call free on static buffers
    for (i = 0; i < 8; i++) {
        status = characterstring_buffer_ansi_init(
            &buffer, (i % 2) ? "Cycle-1" : "Cycle-2");
        zassert_true(status, NULL);
        zassert_equal(
            buffer.buffer_size, strlen((i % 2) ? "Cycle-1" : "Cycle-2"), NULL);
        zassert_equal(
            buffer.buffer_length, strlen((i % 2) ? "Cycle-1" : "Cycle-2"),
            NULL);
        // Do not call characterstring_buffer_free here
    }
}

/**
 * @brief Test mixed static and dynamic BACNET_CHARACTER_STRING_BUFFER APIs
 * Ensures robust functionality when combining static references and dynamic
 * allocations, round-trip conversions, and buffer transitions.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, testCharacterStringBufferApi_mixed)
#else
static void testCharacterStringBufferApi_mixed(void)
#endif
{
    BACNET_CHARACTER_STRING src = { 0 };
    BACNET_CHARACTER_STRING dst = { 0 };
    BACNET_CHARACTER_STRING_BUFFER static_buffer = { 0 };
    BACNET_CHARACTER_STRING_BUFFER dynamic_buffer = { 0 };
    const char *static_value = "StaticString";
    const char *dynamic_value = "DynamicString";
    bool status = false;

    // Test 1: Static buffer -> Dynamic buffer conversion
    // Initialize static buffer with ansi_init (references input)
    status = characterstring_buffer_ansi_init(&static_buffer, static_value);
    zassert_true(status, NULL);
    zassert_equal(
        (uintptr_t)static_buffer.buffer, (uintptr_t)static_value,
        "Static buffer should reference input");

    // Convert static buffer to characterstring
    status = characterstring_buffer_to_characterstring(&src, &static_buffer);
    zassert_true(status, NULL);

    // Create dynamic buffer from the characterstring derived from static buffer
    status = characterstring_buffer_strdup(&dynamic_buffer, &src);
    zassert_true(status, NULL);
    zassert_not_equal(
        (uintptr_t)dynamic_buffer.buffer, (uintptr_t)static_value,
        "Dynamic buffer should allocate new memory");
    zassert_equal(
        bacnet_strcmp(
            characterstring_buffer_value(&dynamic_buffer), static_value),
        0, NULL);

    // Clean up dynamic buffer
    characterstring_buffer_free(&dynamic_buffer);

    // Test 2: Dynamic buffer -> Static buffer transition
    // Create new dynamic buffer with ansi_strdup
    status = characterstring_buffer_ansi_strdup(&dynamic_buffer, dynamic_value);
    zassert_true(status, NULL);
    zassert_not_equal(
        (uintptr_t)dynamic_buffer.buffer, (uintptr_t)dynamic_value,
        "Dynamic buffer should allocate new memory");

    // Convert dynamic buffer to characterstring
    status = characterstring_buffer_to_characterstring(&dst, &dynamic_buffer);
    zassert_true(status, NULL);

    // Create static buffer from the characterstring
    // Static buffer will reference the dynamic buffer's data
    status = characterstring_buffer_from_characterstring(&static_buffer, &dst);
    zassert_true(status, NULL);
    zassert_equal(
        (uintptr_t)static_buffer.buffer, (uintptr_t)characterstring_value(&dst),
        "Static buffer should reference characterstring data");

    // Verify the values match
    zassert_equal(
        bacnet_strcmp(
            characterstring_buffer_value(&static_buffer), dynamic_value),
        0, NULL);

    // Clean up
    characterstring_buffer_free(&dynamic_buffer);

    // Test 3: Round-trip with multiple conversions
    // Start with a static init
    const char *test_value = "RoundTripTest";
    status = characterstring_buffer_ansi_init(&static_buffer, test_value);
    zassert_true(status, NULL);

    // Round-trip 1: static -> characterstring -> dynamic
    status = characterstring_buffer_to_characterstring(&src, &static_buffer);
    zassert_true(status, NULL);
    status = characterstring_buffer_strdup(&dynamic_buffer, &src);
    zassert_true(status, NULL);

    // Round-trip 2: dynamic -> characterstring -> static
    status = characterstring_buffer_to_characterstring(&dst, &dynamic_buffer);
    zassert_true(status, NULL);
    status = characterstring_buffer_from_characterstring(&static_buffer, &dst);
    zassert_true(status, NULL);

    // Verify final values match original
    zassert_equal(
        bacnet_strcmp(characterstring_buffer_value(&static_buffer), test_value),
        0, "Round-trip conversion should preserve value");

    // Clean up
    characterstring_buffer_free(&dynamic_buffer);

    // Test 4: Mixed operations with same source data
    BACNET_CHARACTER_STRING mixed_src = { 0 };
    BACNET_CHARACTER_STRING_BUFFER mixed_static1 = { 0 };
    BACNET_CHARACTER_STRING_BUFFER mixed_static2 = { 0 };
    BACNET_CHARACTER_STRING_BUFFER mixed_dynamic = { 0 };
    const char *shared_value = "SharedData";

    // Initialize mixed_src from shared value
    status = characterstring_init_ansi(&mixed_src, shared_value);
    zassert_true(status, NULL);

    // Create two static buffers referencing the same characterstring
    status =
        characterstring_buffer_from_characterstring(&mixed_static1, &mixed_src);
    zassert_true(status, NULL);
    status =
        characterstring_buffer_from_characterstring(&mixed_static2, &mixed_src);
    zassert_true(status, NULL);

    // Verify both static buffers reference the same data
    zassert_equal(
        (uintptr_t)mixed_static1.buffer, (uintptr_t)mixed_static2.buffer,
        "Both static buffers should reference same data");

    // Create dynamic buffer from the characterstring
    status = characterstring_buffer_strdup(&mixed_dynamic, &mixed_src);
    zassert_true(status, NULL);

    // Verify dynamic buffer has different allocation than static buffers
    zassert_not_equal(
        (uintptr_t)mixed_dynamic.buffer, (uintptr_t)mixed_static1.buffer,
        "Dynamic buffer should have different allocation");

    // All three should have the same value
    zassert_equal(
        bacnet_strcmp(
            characterstring_buffer_value(&mixed_static1),
            characterstring_buffer_value(&mixed_dynamic)),
        0, "Values should match");
    zassert_equal(
        bacnet_strcmp(
            characterstring_buffer_value(&mixed_static2),
            characterstring_buffer_value(&mixed_dynamic)),
        0, "Values should match");

    // Clean up
    characterstring_buffer_free(&mixed_dynamic);

    // Test 5: Empty and NULL value transitions
    // Static buffer with NULL
    status = characterstring_buffer_ansi_init(&static_buffer, NULL);
    zassert_true(status, NULL);
    zassert_equal(characterstring_buffer_length(&static_buffer), 0, NULL);

    // Convert to characterstring and then to dynamic
    status = characterstring_buffer_to_characterstring(&src, &static_buffer);
    zassert_true(status, NULL);
    status = characterstring_buffer_strdup(&dynamic_buffer, &src);
    zassert_true(status, NULL);

    // Dynamic buffer with empty string should be valid
    zassert_equal(
        bacnet_strcmp(characterstring_buffer_value(&dynamic_buffer), ""), 0,
        "Empty string should be handled");

    // Clean up
    characterstring_buffer_free(&dynamic_buffer);

    // Test 6: Multiple dynamic allocations from different sources
    BACNET_CHARACTER_STRING_BUFFER dyn1 = { 0 };
    BACNET_CHARACTER_STRING_BUFFER dyn2 = { 0 };
    BACNET_CHARACTER_STRING_BUFFER dyn3 = { 0 };

    // Direct ansi_strdup
    status = characterstring_buffer_ansi_strdup(&dyn1, "FirstDynamic");
    zassert_true(status, NULL);

    // strdup from characterstring
    status = characterstring_init_ansi(&src, "SecondDynamic");
    zassert_true(status, NULL);
    status = characterstring_buffer_strdup(&dyn2, &src);
    zassert_true(status, NULL);

    // strdup from static buffer's characterstring
    status = characterstring_buffer_ansi_init(&static_buffer, "ThirdDynamic");
    zassert_true(status, NULL);
    status = characterstring_buffer_to_characterstring(&dst, &static_buffer);
    zassert_true(status, NULL);
    status = characterstring_buffer_strdup(&dyn3, &dst);
    zassert_true(status, NULL);

    // All dynamic buffers should have independent allocations
    zassert_not_equal((uintptr_t)dyn1.buffer, (uintptr_t)dyn2.buffer, NULL);
    zassert_not_equal((uintptr_t)dyn2.buffer, (uintptr_t)dyn3.buffer, NULL);
    zassert_not_equal((uintptr_t)dyn1.buffer, (uintptr_t)dyn3.buffer, NULL);

    // Values should match their respective source strings
    zassert_equal(
        bacnet_strcmp(characterstring_buffer_value(&dyn1), "FirstDynamic"), 0,
        NULL);
    zassert_equal(
        bacnet_strcmp(characterstring_buffer_value(&dyn2), "SecondDynamic"), 0,
        NULL);
    zassert_equal(
        bacnet_strcmp(characterstring_buffer_value(&dyn3), "ThirdDynamic"), 0,
        NULL);

    // Clean up all dynamic buffers
    characterstring_buffer_free(&dyn1);
    characterstring_buffer_free(&dyn2);
    characterstring_buffer_free(&dyn3);
}

/**
 * @brief Test encode/decode API for octet strings
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, testOctetString)
#else
static void testOctetString(void)
#endif
{
    BACNET_OCTET_STRING bacnet_string;
    BACNET_OCTET_STRING bacnet_string_twin;
    BACNET_OCTET_STRING_BUFFER octet_string_buffer;
    BACNET_OCTET_STRING_BUFFER octet_string_buffer_src;
    uint8_t *value = NULL;
    uint8_t test_value[MAX_APDU] = "Patricia";
    uint8_t test_value_twin[MAX_APDU] = "PATRICIA";
    uint8_t test_append_value[MAX_APDU] = " and the Kids";
    uint8_t test_append_string[MAX_APDU] = "";
    uint8_t duplicate_value[] = { 0x01, 0x23, 0x45, 0x67, 0x89 };
    uint8_t duplicate_value_realloc[] = { 0x00, 0x01, 0x02, 0x03, 0x04, 0x05,
                                          0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B };
    uint8_t from_buffer_value[] = { 0xA5, 0x5A, 0xC3 };
    uint8_t max_octet_string_value[MAX_OCTET_STRING_BYTES] = { 0 };
    uint8_t over_limit_value[MAX_OCTET_STRING_BYTES + 1] = { 0 };
    const char *hex_value_valid = "1234567890ABCDEF";
    const char *hex_value_skips = "12:34:56:78:90:AB:CD:EF";
    const char *hex_value_odd = "1234567890ABCDE";
    char hex_value_long[MAX_APDU + MAX_APDU] = "";
    uint8_t apdu[MAX_APDU] = { 0 };
    bool status = false;
    size_t length = 0;
    size_t test_length = 0;
    size_t i = 0;

    /* verify initialization */
    status = octetstring_init(&bacnet_string, NULL, 0);
    zassert_true(status, NULL);
    zassert_equal(octetstring_length(&bacnet_string), 0, NULL);
    value = octetstring_value(&bacnet_string);
    for (i = 0; i < octetstring_capacity(&bacnet_string); i++) {
        zassert_equal(value[i], 0, NULL);
    }
    /* bounds check */
    status = octetstring_init(
        &bacnet_string, NULL, octetstring_capacity(&bacnet_string) + 1);
    zassert_false(status, NULL);
    status = octetstring_init(
        &bacnet_string, NULL, octetstring_capacity(&bacnet_string));
    zassert_true(status, NULL);
    status = octetstring_truncate(
        &bacnet_string, octetstring_capacity(&bacnet_string) + 1);
    zassert_false(status, NULL);
    status = octetstring_truncate(
        &bacnet_string, octetstring_capacity(&bacnet_string));
    zassert_true(status, NULL);

    test_length = strlen((char *)test_value);
    status = octetstring_init(&bacnet_string, &test_value[0], test_length);
    zassert_true(status, NULL);
    length = octetstring_length(&bacnet_string);
    value = octetstring_value(&bacnet_string);
    zassert_equal(length, test_length, NULL);
    for (i = 0; i < test_length; i++) {
        zassert_equal(value[i], test_value[i], NULL);
    }

    test_length = strlen((char *)test_append_value);
    status =
        octetstring_append(&bacnet_string, &test_append_value[0], test_length);
    strcat((char *)test_append_string, (char *)test_value);
    strcat((char *)test_append_string, (char *)test_append_value);
    test_length = strlen((char *)test_append_string);
    zassert_true(status, NULL);
    length = octetstring_length(&bacnet_string);
    value = octetstring_value(&bacnet_string);
    zassert_equal(length, test_length, NULL);
    for (i = 0; i < test_length; i++) {
        zassert_equal(value[i], test_append_string[i], NULL);
    }
    /* twins, almost */
    test_length = strlen((char *)test_value);
    status = octetstring_init(&bacnet_string, &test_value[0], test_length);
    zassert_true(status, NULL);
    test_length = strlen((char *)test_value_twin);
    status =
        octetstring_init(&bacnet_string_twin, &test_value_twin[0], test_length);
    zassert_true(status, NULL);
    status = octetstring_value_same(&bacnet_string, &bacnet_string_twin);
    zassert_false(status, NULL);
    /* null argument */
    status = octetstring_value_same(NULL, &bacnet_string_twin);
    zassert_false(status, NULL);
    status = octetstring_value_same(&bacnet_string, NULL);
    zassert_false(status, NULL);
    status = octetstring_value_same(NULL, NULL);
    zassert_false(status, NULL);
    /* self-healing length too long */
    bacnet_string.length = MAX_OCTET_STRING_BYTES + 1;
    length = octetstring_length(&bacnet_string);
    zassert_equal(length, MAX_OCTET_STRING_BYTES, NULL);
    /* valid case - empty string */
    status = octetstring_init_ascii_hex(&bacnet_string, "");
    zassert_true(status, NULL);
    /* valid case - valid hex string */
    status = octetstring_init_ascii_hex(&bacnet_string, hex_value_valid);
    zassert_true(status, NULL);
    test_length = strlen(hex_value_valid) / 2;
    length = octetstring_length(&bacnet_string);
    zassert_equal(length, test_length, NULL);
    /* valid case - with non-hex characters interspersed */
    status = octetstring_init_ascii_hex(&bacnet_string, hex_value_skips);
    zassert_true(status, NULL);
    length = octetstring_length(&bacnet_string);
    zassert_equal(length, test_length, NULL);
    /* invalid case - not enough pairs */
    status = octetstring_init_ascii_hex(&bacnet_string, hex_value_odd);
    zassert_false(status, NULL);
    /* invalid case - too long */
    memset(hex_value_long, 'F', sizeof(hex_value_long));
    hex_value_long[sizeof(hex_value_long) - 1] = 0;
    status = octetstring_init_ascii_hex(&bacnet_string, hex_value_long);
    zassert_false(status, NULL);
    /* invalid case - null arguments */
    status = octetstring_init_ascii_hex(&bacnet_string, NULL);
    zassert_false(status, NULL);
    status = octetstring_init_ascii_hex(NULL, hex_value_long);
    zassert_false(status, NULL);
    status = octetstring_init_ascii_hex(NULL, NULL);
    zassert_false(status, NULL);
    /* copy value */
    test_length = strlen((char *)test_value);
    status = octetstring_init(&bacnet_string, &test_value[0], test_length);
    zassert_true(status, NULL);
    length = octetstring_copy_value(apdu, sizeof(apdu), &bacnet_string);
    zassert_equal(length, test_length, NULL);
    /* test the buffer is too small */
    while (test_length) {
        test_length--;
        length = octetstring_copy_value(apdu, test_length, &bacnet_string);
        zassert_equal(
            length, 0, "test_length=%u length=%u", test_length, length);
    }
    /* copy */
    test_length = strlen((char *)test_value);
    status = octetstring_init(&bacnet_string, &test_value[0], test_length);
    zassert_true(status, NULL);
    status = octetstring_copy(&bacnet_string_twin, &bacnet_string);
    zassert_true(status, NULL);
    status = octetstring_value_same(&bacnet_string_twin, &bacnet_string);
    zassert_true(status, NULL);

    /* to buffer duplicate */
    memset(&octet_string_buffer, 0, sizeof(octet_string_buffer));
    octet_string_buffer.buffer_size = 8;
    octet_string_buffer.buffer = malloc(octet_string_buffer.buffer_size);
    zassert_not_null(octet_string_buffer.buffer, NULL);
    test_length = sizeof(duplicate_value);
    status = octetstring_init(&bacnet_string, duplicate_value, test_length);
    zassert_true(status, NULL);
    status =
        octetstring_to_buffer_duplicate(&octet_string_buffer, &bacnet_string);
    zassert_true(status, NULL);
    zassert_equal(octet_string_buffer.buffer_length, test_length, NULL);
    zassert_equal(
        memcmp(octet_string_buffer.buffer, duplicate_value, test_length), 0,
        NULL);
    status = octetstring_to_buffer_duplicate(NULL, &bacnet_string);
    zassert_false(status, NULL);
    status = octetstring_to_buffer_duplicate(&octet_string_buffer, NULL);
    zassert_false(status, NULL);
    status = octetstring_init(
        &bacnet_string, duplicate_value_realloc,
        sizeof(duplicate_value_realloc));
    zassert_true(status, NULL);
    status =
        octetstring_to_buffer_duplicate(&octet_string_buffer, &bacnet_string);
    zassert_true(status, NULL);
    zassert_equal(
        octet_string_buffer.buffer_size, sizeof(duplicate_value_realloc), NULL);
    zassert_equal(
        octet_string_buffer.buffer_length, sizeof(duplicate_value_realloc),
        NULL);
    zassert_equal(
        memcmp(
            octet_string_buffer.buffer, duplicate_value_realloc,
            sizeof(duplicate_value_realloc)),
        0, NULL);
    status = octetstring_init(&bacnet_string, NULL, 0);
    zassert_true(status, NULL);
    status =
        octetstring_to_buffer_duplicate(&octet_string_buffer, &bacnet_string);
    zassert_true(status, NULL);
    zassert_equal(octet_string_buffer.buffer_length, 0, NULL);
    free(octet_string_buffer.buffer);

    /* from buffer copy */
    memset(&octet_string_buffer_src, 0, sizeof(octet_string_buffer_src));
    octet_string_buffer_src.buffer = from_buffer_value;
    octet_string_buffer_src.buffer_size = sizeof(from_buffer_value);
    octet_string_buffer_src.buffer_length = sizeof(from_buffer_value);
    status =
        octetstring_from_buffer_copy(&bacnet_string, &octet_string_buffer_src);
    zassert_true(status, NULL);
    zassert_equal(bacnet_string.length, sizeof(from_buffer_value), NULL);
    zassert_equal(
        memcmp(
            bacnet_string.value, from_buffer_value, sizeof(from_buffer_value)),
        0, NULL);
    octet_string_buffer_src.buffer_length = 0;
    status =
        octetstring_from_buffer_copy(&bacnet_string, &octet_string_buffer_src);
    zassert_true(status, NULL);
    zassert_equal(bacnet_string.length, 0, NULL);
    for (i = 0; i < MAX_OCTET_STRING_BYTES; i++) {
        max_octet_string_value[i] = (uint8_t)i;
    }
    octet_string_buffer_src.buffer = max_octet_string_value;
    octet_string_buffer_src.buffer_size = sizeof(max_octet_string_value);
    octet_string_buffer_src.buffer_length = sizeof(max_octet_string_value);
    status =
        octetstring_from_buffer_copy(&bacnet_string, &octet_string_buffer_src);
    zassert_true(status, NULL);
    zassert_equal(bacnet_string.length, sizeof(max_octet_string_value), NULL);
    zassert_equal(
        memcmp(
            bacnet_string.value, max_octet_string_value,
            sizeof(max_octet_string_value)),
        0, NULL);
    status = octetstring_from_buffer_copy(NULL, &octet_string_buffer_src);
    zassert_false(status, NULL);
    status = octetstring_from_buffer_copy(&bacnet_string, NULL);
    zassert_false(status, NULL);
    status = octetstring_init(
        &bacnet_string, duplicate_value, sizeof(duplicate_value));
    zassert_true(status, NULL);
    for (i = 0; i < sizeof(over_limit_value); i++) {
        over_limit_value[i] = (uint8_t)i;
    }
    octet_string_buffer_src.buffer = over_limit_value;
    octet_string_buffer_src.buffer_size = sizeof(over_limit_value);
    octet_string_buffer_src.buffer_length = sizeof(over_limit_value);
    status =
        octetstring_from_buffer_copy(&bacnet_string, &octet_string_buffer_src);
    zassert_false(status, NULL);
    zassert_equal(bacnet_string.length, sizeof(duplicate_value), NULL);
    zassert_equal(
        memcmp(bacnet_string.value, duplicate_value, sizeof(duplicate_value)),
        0, NULL);

    /* to buffer copy (no reallocation, fixed-size copy) */
    memset(&octet_string_buffer, 0, sizeof(octet_string_buffer));
    octet_string_buffer.buffer_size = 8;
    octet_string_buffer.buffer = malloc(octet_string_buffer.buffer_size);
    zassert_not_null(octet_string_buffer.buffer, NULL);
    test_length = sizeof(duplicate_value);
    status = octetstring_init(&bacnet_string, duplicate_value, test_length);
    zassert_true(status, NULL);
    status = octetstring_to_buffer_copy(&octet_string_buffer, &bacnet_string);
    zassert_true(status, NULL);
    zassert_equal(octet_string_buffer.buffer_length, test_length, NULL);
    zassert_equal(octet_string_buffer.buffer_size, 8, NULL);
    zassert_equal(
        memcmp(octet_string_buffer.buffer, duplicate_value, test_length), 0,
        NULL);
    status = octetstring_to_buffer_copy(NULL, &bacnet_string);
    zassert_false(status, NULL);
    status = octetstring_to_buffer_copy(&octet_string_buffer, NULL);
    zassert_false(status, NULL);
    /* test copy with empty string */
    status = octetstring_init(&bacnet_string, NULL, 0);
    zassert_true(status, NULL);
    status = octetstring_to_buffer_copy(&octet_string_buffer, &bacnet_string);
    zassert_true(status, NULL);
    zassert_equal(octet_string_buffer.buffer_length, 0, NULL);
    zassert_equal(octet_string_buffer.buffer_size, 8, NULL);
    /* test copy failure when data exceeds buffer size */
    status = octetstring_init(
        &bacnet_string, duplicate_value_realloc,
        sizeof(duplicate_value_realloc));
    zassert_true(status, NULL);
    status = octetstring_to_buffer_copy(&octet_string_buffer, &bacnet_string);
    zassert_false(status, "Copy should fail when src length > buffer_size");
    zassert_equal(
        octet_string_buffer.buffer_size, 8,
        "Buffer size should not change on failed copy");
    /* test copy fits exactly at buffer boundary */
    octet_string_buffer.buffer_size = sizeof(duplicate_value);
    status = octetstring_init(
        &bacnet_string, duplicate_value, sizeof(duplicate_value));
    zassert_true(status, NULL);
    status = octetstring_to_buffer_copy(&octet_string_buffer, &bacnet_string);
    zassert_true(status, "Copy should succeed when size equals buffer_size");
    zassert_equal(
        octet_string_buffer.buffer_length, sizeof(duplicate_value), NULL);
    zassert_equal(
        memcmp(
            octet_string_buffer.buffer, duplicate_value,
            sizeof(duplicate_value)),
        0, NULL);
    free(octet_string_buffer.buffer);
}

/**
 * @brief Test octetstring_init_ascii_epics API
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, test_octetstring_init_ascii_epics)
#else
static void test_octetstring_init_ascii_epics(void)
#endif
{
    BACNET_OCTET_STRING bacnet_string;
    const char *epics_valid_hex = "X'1234567890ABCDEF'";
    const char *epics_valid_hex_with_colons = "X'12:34:56:78:90:AB:CD:EF'";
    const char *epics_invalid_no_prefix = "1234567890ABCDEF";
    const char *epics_invalid_wrong_prefix = "H'1234567890ABCDEF'";
    const char *epics_invalid_odd_single = "X'1";
    char epics_too_long[MAX_APDU + MAX_APDU] = "";
    bool status = false;
    size_t length = 0;
    size_t test_length = 0;
    uint8_t *value = NULL;

    /* test valid EPICS format with hex string */
    status = octetstring_init_ascii_epics(&bacnet_string, epics_valid_hex);
    zassert_true(status, "Valid EPICS hex should return true");
    length = octetstring_length(&bacnet_string);
    test_length = strlen(epics_valid_hex) - 3; /* subtract X'' */
    test_length = test_length / 2; /* convert hex chars to byte count */
    zassert_equal(length, test_length, "Length should be 8 bytes");
    value = octetstring_value(&bacnet_string);
    zassert_equal(value[0], 0x12, "First byte should be 0x12");
    zassert_equal(value[1], 0x34, "Second byte should be 0x34");
    zassert_equal(value[7], 0xEF, "Last byte should be 0xEF");

    /* test valid EPICS format with colons as separators */
    status = octetstring_init_ascii_epics(
        &bacnet_string, epics_valid_hex_with_colons);
    zassert_true(status, "Valid EPICS hex with colons should return true");
    length = octetstring_length(&bacnet_string);
    zassert_equal(length, 8, "Length should be 8 bytes");
    value = octetstring_value(&bacnet_string);
    zassert_equal(value[0], 0x12, "First byte should be 0x12");
    zassert_equal(value[1], 0x34, "Second byte should be 0x34");

    /* test invalid - NULL octet string pointer */
    status = octetstring_init_ascii_epics(NULL, epics_valid_hex);
    zassert_false(status, "NULL octet_string pointer should return false");

    /* test invalid - NULL arg pointer */
    status = octetstring_init_ascii_epics(&bacnet_string, NULL);
    zassert_false(status, "NULL arg pointer should return false");

    /* test invalid - both NULL */
    status = octetstring_init_ascii_epics(NULL, NULL);
    zassert_false(status, "Both NULL pointers should return false");

    /* test invalid - no X' prefix */
    status =
        octetstring_init_ascii_epics(&bacnet_string, epics_invalid_no_prefix);
    zassert_false(status, "String without X' prefix should return false");

    /* test invalid - wrong prefix */
    status = octetstring_init_ascii_epics(
        &bacnet_string, epics_invalid_wrong_prefix);
    zassert_false(status, "String with H' prefix should return false");

    /* test invalid - odd number of hex digits */
    status =
        octetstring_init_ascii_epics(&bacnet_string, epics_invalid_odd_single);
    zassert_false(status, "Single hex digit without pair should return false");

    /* test invalid - string too long */
    memset(
        epics_too_long, 'F',
        sizeof(epics_too_long) - 1); /* -1 for null terminator */
    epics_too_long[0] = 'X';
    epics_too_long[1] = '\'';
    epics_too_long[sizeof(epics_too_long) - 1] = 0; /* null terminate */
    status = octetstring_init_ascii_epics(&bacnet_string, epics_too_long);
    zassert_false(status, "String exceeding capacity should return false");
}

/**
 * @brief Test encode/decode API for bacnet_stricmp
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, test_bacnet_stricmp)
#else
static void test_bacnet_stricmp(void)
#endif
{
    int rv;
    const char *name_a = "Patricia", *test_name_a = "patricia";
    const char *name_b = "CamelCase", *test_name_b = "CAMELCASE";

    rv = bacnet_stricmp(name_a, test_name_a);
    zassert_equal(rv, 0, NULL);
    rv = bacnet_stricmp(name_b, test_name_b);
    zassert_equal(rv, 0, NULL);
    rv = bacnet_stricmp(name_a, name_b);
    zassert_not_equal(rv, 0, NULL);
    rv = bacnet_stricmp(test_name_a, test_name_b);
    zassert_not_equal(rv, 0, NULL);
    rv = bacnet_stricmp(NULL, test_name_b);
    zassert_not_equal(rv, 0, NULL);
    rv = bacnet_stricmp(test_name_a, NULL);
    zassert_not_equal(rv, 0, NULL);
    /* case sensitive */
    rv = bacnet_strcmp(name_a, name_a);
    zassert_equal(rv, 0, NULL);
    rv = bacnet_strcmp(name_a, test_name_a);
    zassert_not_equal(rv, 0, NULL);
    rv = bacnet_strcmp(test_name_a, test_name_b);
    zassert_not_equal(rv, 0, NULL);
    rv = bacnet_strcmp(NULL, test_name_b);
    zassert_not_equal(rv, 0, NULL);
    rv = bacnet_strcmp(test_name_a, NULL);
    zassert_not_equal(rv, 0, NULL);
}

/**
 * @brief Test encode/decode API for bacnet_strnicmp
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, test_bacnet_strnicmp)
#else
static void test_bacnet_strnicmp(void)
#endif
{
    int rv, len;
    const char *name_a = "Patricia", *test_name_a = "patricia";
    const char *name_b = "CamelCase", *test_name_b = "CAMELCASE";

    /* case sensitive */
    rv = bacnet_strncmp(name_a, name_a, strlen(name_a));
    zassert_equal(rv, 0, NULL);
    rv = bacnet_strncmp(name_a, test_name_a, strlen(name_a));
    zassert_not_equal(rv, 0, NULL);
    rv = bacnet_strncmp(test_name_a, test_name_b, strlen(test_name_a));
    zassert_not_equal(rv, 0, NULL);
    rv = bacnet_strncmp(NULL, test_name_b, strlen(test_name_b));
    zassert_not_equal(rv, 0, NULL);
    rv = bacnet_strncmp(test_name_a, NULL, strlen(test_name_a));
    zassert_not_equal(rv, 0, NULL);
    /* case insensitive */
    rv = bacnet_strnicmp(name_a, test_name_a, strlen(name_a));
    zassert_equal(rv, 0, NULL);
    rv = bacnet_strnicmp(name_b, test_name_b, strlen(name_b));
    zassert_equal(rv, 0, NULL);
    rv = bacnet_strnicmp(name_a, name_b, strlen(name_a));
    zassert_not_equal(rv, 0, NULL);
    rv = bacnet_strnicmp(test_name_a, test_name_b, strlen(test_name_a));
    zassert_not_equal(rv, 0, NULL);
    rv = bacnet_strnicmp(NULL, test_name_b, strlen(test_name_b));
    zassert_not_equal(rv, 0, NULL);
    rv = bacnet_strnicmp(test_name_a, NULL, strlen(test_name_a));
    zassert_not_equal(rv, 0, NULL);
    /* shrink the test space */
    len = strlen(name_a);
    while (len >= 0) {
        len--;
        rv = bacnet_strnicmp(name_a, test_name_a, len);
        zassert_equal(rv, 0, NULL);
    }
}
/**
 * @brief Test encode/decode API for bacnet_stricmp
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, test_bacnet_strnlen)
#else
static void test_bacnet_strnlen(void)
#endif
{
    size_t len, test_len;
    const char *test_name = "Patricia";

    len = strlen(test_name);
    while (len) {
        test_len = bacnet_strnlen(test_name, len);
        zassert_equal(len, test_len, NULL);
        len--;
    }
    len = strlen(test_name);
    test_len = bacnet_strnlen(test_name, 512);
    zassert_equal(len, test_len, "len=%u test_len=%d", len, test_len);
}

/**
 * @brief Test encode/decode API for bacnet_strto. functions
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, test_bacnet_strto)
#else
static void test_bacnet_strto(void)
#endif
{
    bool status;
    const char *empty_string = "";
    const char *extra_text_string = "123yyx";
    const char *test_unsigned_long_string = "1234567890";
    unsigned long unsigned_long_value, test_unsigned_long_value = 1234567890;
    const char *test_long_string = "-1234567890";
    long long_value, test_long_value = -1234567890;
    const char *test_float_positive_string = "1.23";
    float float_value, test_float_value = 1.23f;
    double double_value, test_double_value = 1.23;
    long double long_double_value, test_long_double_value = 1.23L;
    const char *test_float_negative_string = "-1.23";
    float float_negative_value, test_float_negative_value = -1.23f;
    double double_negative_value, test_double_negative_value = -1.23;
    long double long_double_negative_value,
        test_long_double_negative_value = -1.23L;
    char buffer[80] = "", *ascii_result = NULL;

    /* unsigned long */
    status = bacnet_strtoul(test_unsigned_long_string, &unsigned_long_value);
    zassert_true(status, NULL);
    zassert_equal(unsigned_long_value, test_unsigned_long_value, NULL);
    status = bacnet_strtoul(empty_string, &unsigned_long_value);
    zassert_false(status, NULL);
    status = bacnet_strtoul(extra_text_string, &unsigned_long_value);
    zassert_false(status, NULL);
    ascii_result = bacnet_ultoa(unsigned_long_value, buffer, sizeof(buffer));
    zassert_equal(bacnet_strcmp(buffer, test_unsigned_long_string), 0, NULL);
    zassert_equal(ascii_result, buffer, NULL);
    ascii_result = bacnet_utoa(unsigned_long_value, buffer, sizeof(buffer));
    zassert_equal(bacnet_strcmp(buffer, test_unsigned_long_string), 0, NULL);
    zassert_equal(ascii_result, buffer, NULL);
    /* long */
    status = bacnet_strtol(test_long_string, &long_value);
    zassert_true(status, NULL);
    zassert_equal(long_value, test_long_value, NULL);
    status = bacnet_strtol(empty_string, &long_value);
    zassert_false(status, NULL);
    status = bacnet_strtol(extra_text_string, &long_value);
    zassert_false(status, NULL);
    ascii_result = bacnet_ltoa(long_value, buffer, sizeof(buffer));
    zassert_equal(bacnet_strcmp(buffer, test_long_string), 0, NULL);
    zassert_equal(ascii_result, buffer, NULL);
    ascii_result = bacnet_itoa(long_value, buffer, sizeof(buffer));
    zassert_equal(bacnet_strcmp(buffer, test_long_string), 0, NULL);
    zassert_equal(ascii_result, buffer, NULL);
    /* single precision */
    status = bacnet_strtof(test_float_positive_string, &float_value);
    zassert_true(status, NULL);
    zassert_true(
        is_double_equal((double)float_value, (double)test_float_value), NULL);
    status = bacnet_strtof(test_float_negative_string, &float_negative_value);
    zassert_true(status, NULL);
    zassert_true(
        is_double_equal(
            (double)float_negative_value, (double)test_float_negative_value),
        NULL);
    status = bacnet_strtof(empty_string, &float_value);
    zassert_false(status, NULL);
    status = bacnet_strtof(extra_text_string, &float_value);
    zassert_false(status, NULL);
    /* double precision */
    status = bacnet_strtod(test_float_positive_string, &double_value);
    zassert_true(status, NULL);
    zassert_true(is_double_equal(double_value, test_double_value), NULL);
    status = bacnet_strtod(test_float_negative_string, &double_negative_value);
    zassert_true(status, NULL);
    zassert_true(
        is_double_equal(double_negative_value, test_double_negative_value),
        NULL);
    status = bacnet_strtod(empty_string, &double_value);
    zassert_false(status, NULL);
    status = bacnet_strtod(extra_text_string, &double_value);
    zassert_false(status, NULL);
    ascii_result =
        bacnet_dtoa(double_negative_value, buffer, sizeof(buffer), 2);
    zassert_equal(bacnet_strcmp(buffer, test_float_negative_string), 0, NULL);
    zassert_equal(ascii_result, buffer, NULL);
    /* long double precision */
    status = bacnet_strtold(test_float_positive_string, &long_double_value);
    zassert_true(status, NULL);
    zassert_true(
        is_long_double_equal(long_double_value, test_long_double_value), NULL);
    status =
        bacnet_strtold(test_float_negative_string, &long_double_negative_value);
    zassert_true(status, NULL);
    zassert_true(
        is_long_double_equal(
            long_double_negative_value, test_long_double_negative_value),
        NULL);
    status = bacnet_strtold(empty_string, &long_double_value);
    zassert_false(status, NULL);
    status = bacnet_strtold(extra_text_string, &long_double_value);
    zassert_false(status, NULL);
}

/**
 * @brief Test encode/decode API for bacnet_string_to_x functions
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, test_bacnet_string_to_x)
#else
static void test_bacnet_string_to_x(void)
#endif
{
    bool status;
    const char *empty_string = "";
    const char *extra_text_string = "123yyx";
    const char *test_uint8_t_string = "123";
    const char *test_uint16_t_string = "12345";
    const char *test_uint32_t_string = "1234567890";
    const char *test_int32_t_string = "-1234567890";
    const char *test_true_string = "true";
    const char *test_false_string = "false";
    const char *test_active_string = "active";
    const char *test_inactive_string = "inactive";
    const char *test_true_numeric_string = "1";
    const char *test_false_numeric_string = "0";
    const char *test_unsigned_string = "1234567890";
    const char *test_ascii_string = "abcdefghijklmnopqrstuvwxyz";
    uint8_t uint8_t_value, test_uint8_t_value = 123;
    uint16_t uint16_t_value, test_uint16_t_value = 12345;
    uint32_t uint32_t_value, test_uint32_t_value = 1234567890;
    int32_t int32_t_value, test_int32_t_value = -1234567890;
    BACNET_UNSIGNED_INTEGER bacnet_unsigned_integer,
        test_bacnet_unsigned_integer = 1234567890;
    bool bool_value, test_true_value = true, test_false_value = false;
    char ascii_string[80] = "", *ascii_string_result = NULL;

    /* uint8_t */
    status = bacnet_string_to_uint8(test_uint8_t_string, &uint8_t_value);
    zassert_true(status, NULL);
    zassert_equal(uint8_t_value, test_uint8_t_value, NULL);
    status = bacnet_string_to_uint8(empty_string, &uint8_t_value);
    zassert_false(status, NULL);
    status = bacnet_string_to_uint8(extra_text_string, &uint8_t_value);
    zassert_false(status, NULL);
    /* uint16_t */
    status = bacnet_string_to_uint16(test_uint16_t_string, &uint16_t_value);
    zassert_true(status, NULL);
    zassert_equal(uint16_t_value, test_uint16_t_value, NULL);
    status = bacnet_string_to_uint16(empty_string, &uint16_t_value);
    zassert_false(status, NULL);
    status = bacnet_string_to_uint16(extra_text_string, &uint16_t_value);
    zassert_false(status, NULL);
    /* uint32_t */
    status = bacnet_string_to_uint32(test_uint32_t_string, &uint32_t_value);
    zassert_true(status, NULL);
    zassert_equal(uint32_t_value, test_uint32_t_value, NULL);
    status = bacnet_string_to_uint32(empty_string, &uint32_t_value);
    zassert_false(status, NULL);
    status = bacnet_string_to_uint32(extra_text_string, &uint32_t_value);
    zassert_false(status, NULL);
    /* int32_t */
    status = bacnet_string_to_int32(test_int32_t_string, &int32_t_value);
    zassert_true(status, NULL);
    zassert_equal(int32_t_value, test_int32_t_value, NULL);
    status = bacnet_string_to_int32(empty_string, &int32_t_value);
    zassert_false(status, NULL);
    /* bool */
    status = bacnet_string_to_bool(test_true_string, &bool_value);
    zassert_true(status, NULL);
    zassert_equal(bool_value, test_true_value, NULL);
    status = bacnet_string_to_bool(test_false_string, &bool_value);
    zassert_true(status, NULL);
    zassert_equal(bool_value, test_false_value, NULL);
    status = bacnet_string_to_bool(empty_string, &bool_value);
    zassert_false(status, NULL);
    status = bacnet_string_to_bool(extra_text_string, &bool_value);
    zassert_false(status, NULL);
    /* active/inactive */
    status = bacnet_string_to_bool(test_active_string, &bool_value);
    zassert_true(status, NULL);
    zassert_equal(bool_value, test_true_value, NULL);
    status = bacnet_string_to_bool(test_inactive_string, &bool_value);
    zassert_true(status, NULL);
    zassert_equal(bool_value, test_false_value, NULL);
    status = bacnet_string_to_bool(empty_string, &bool_value);
    zassert_false(status, NULL);
    /* 0/1 */
    status = bacnet_string_to_bool(test_true_numeric_string, &bool_value);
    zassert_true(status, NULL);
    zassert_equal(bool_value, test_true_value, NULL);
    status = bacnet_string_to_bool(test_false_numeric_string, &bool_value);
    zassert_true(status, NULL);
    zassert_equal(bool_value, test_false_value, NULL);
    /* bacnet_unsigned_integer */
    status = bacnet_string_to_unsigned(
        test_unsigned_string, &bacnet_unsigned_integer);
    zassert_true(status, NULL);
    zassert_equal(bacnet_unsigned_integer, test_bacnet_unsigned_integer, NULL);
    status = bacnet_string_to_unsigned(empty_string, &bacnet_unsigned_integer);
    zassert_false(status, NULL);
    status =
        bacnet_string_to_unsigned(extra_text_string, &bacnet_unsigned_integer);
    zassert_false(status, NULL);
    /* ascii string */
    ascii_string_result = bacnet_snprintf_to_ascii(
        ascii_string, sizeof(ascii_string), "%s", test_ascii_string);
    zassert_equal(
        bacnet_strcmp(ascii_string_result, test_ascii_string), 0, NULL);
}

/**
 * @brief Test encode/decode API for bacnet trim functions
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, test_bacnet_string_trim)
#else
static void test_bacnet_string_trim(void)
#endif
{
    char trim_left[80] = "    abcdefg", *trim_left_result = NULL;
    char trim_right[80] = "abcdefg    ", *trim_right_result = NULL;
    char trim_both[80] = "   abcdefg   ", *trim_both_result = NULL;
    char trim_empty[80] = "";
    const char *trim_test_value = "abcdefg";

    trim_left_result = bacnet_ltrim(trim_left, " ");
    trim_right_result = bacnet_rtrim(trim_right, " ");
    trim_both_result = bacnet_trim(trim_both, " ");
    zassert_equal(bacnet_strcmp(trim_left_result, trim_test_value), 0, NULL);
    zassert_equal(bacnet_strcmp(trim_right_result, trim_test_value), 0, NULL);
    zassert_equal(bacnet_strcmp(trim_both_result, trim_test_value), 0, NULL);
    trim_left_result = bacnet_ltrim(trim_empty, " ");
    trim_right_result = bacnet_rtrim(trim_empty, " ");
    trim_both_result = bacnet_trim(trim_empty, " ");
    zassert_equal(bacnet_strcmp(trim_left_result, trim_empty), 0, NULL);
    zassert_equal(bacnet_strcmp(trim_right_result, trim_empty), 0, NULL);
    zassert_equal(bacnet_strcmp(trim_both_result, trim_empty), 0, NULL);
    /* string made up only of trimmed characters must stop at the NUL */
    strcpy(trim_left, "    ");
    trim_left_result = bacnet_ltrim(trim_left, " ");
    zassert_equal(trim_left_result, &trim_left[4], NULL);
    zassert_equal(trim_left_result[0], 0, NULL);
    /* NULL pointers are handled */
    zassert_is_null(bacnet_ltrim(NULL, " "), NULL);
    zassert_is_null(bacnet_rtrim(NULL, " "), NULL);
    zassert_is_null(bacnet_trim(NULL, " "), NULL);
    strcpy(trim_both, "  abc  ");
    zassert_equal(bacnet_ltrim(trim_both, NULL), trim_both, NULL);
    zassert_equal(bacnet_rtrim(trim_both, NULL), trim_both, NULL);
    zassert_equal(bacnet_strcmp(trim_both, "  abc  "), 0, NULL);
}

/**
 * @brief Test bacnet_stptok string tokenizer
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, test_bacnet_stptok)
#else
static void test_bacnet_stptok(void)
#endif
{
    const char *pCmd = "I Love You\r\n";
    char token[80] = "";

    pCmd = bacnet_stptok(pCmd, token, sizeof(token), " \r\n");

    zassert_true(bacnet_strcmp(token, "I") == 0, NULL);
    zassert_true(bacnet_strcmp(pCmd, "Love You\r\n") == 0, NULL);

    pCmd = bacnet_stptok(pCmd, token, sizeof(token), " \r\n");

    zassert_true(bacnet_strcmp(token, "Love") == 0, NULL);
    zassert_true(bacnet_strcmp(pCmd, "You\r\n") == 0, NULL);

    pCmd = bacnet_stptok(pCmd, token, sizeof(token), " \r\n");

    zassert_true(bacnet_strcmp(token, "You") == 0, NULL);
    zassert_true(pCmd == NULL, NULL);
}

/**
 * @brief Test encode/decode API for bacnet snprintf and shift functions
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, test_bacnet_snprintf)
#else
static void test_bacnet_snprintf(void)
#endif
{
    int buf_len = 0, str_len, null_len = 0, test_null_len = 0;
    int i;
    char str[30] = "";
    const char *null_string = "REALLY BIG NULL STRING";
    const char *one_char_string = "1";
    const char *two_char_string = "12";

    /* one char */
    buf_len = 0;
    str_len = 1;
    buf_len = bacnet_snprintf(str, str_len, buf_len, "%s", one_char_string);
    zassert_equal(buf_len, str_len, "buf_len=%d str_len=%d", buf_len, str_len);
    /* two char */
    buf_len = 0;
    str_len = 2;
    buf_len = bacnet_snprintf(str, str_len, buf_len, "%s", two_char_string);
    zassert_equal(buf_len, str_len, "buf_len=%d str_len=%d", buf_len, str_len);
    buf_len = bacnet_snprintf(str, str_len, buf_len, "%s", two_char_string);
    zassert_equal(buf_len, str_len, "buf_len=%d str_len=%d", buf_len, str_len);
    /* large chars */
    buf_len = 0;
    str_len = sizeof(str);
    for (i = 0; i < 5; i++) {
        /* appending formatted strings */
        buf_len = bacnet_snprintf(str, str_len, buf_len, "{");
        buf_len =
            bacnet_snprintf(str, str_len, buf_len, "REALLY BIG STRING BASS");
        buf_len = bacnet_snprintf(str, str_len, buf_len, "}");
        /* appending to a NULL string for length */
        null_len = bacnet_snprintf(NULL, 0, null_len, null_string);
        test_null_len += strlen(null_string);
    }
    zassert_equal(buf_len, str_len, "buf_len=%d str_len=%d", buf_len, str_len);
    zassert_equal(
        str[buf_len - 1], 0, "str[%d]=%c", buf_len - 1, str[buf_len - 1]);
    zassert_equal(null_len, test_null_len, "null_len=%d", null_len);
}

/**
 * @brief Test bacnet_strdup string duplication
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, test_bacnet_strdup)
#else
static void test_bacnet_strdup(void)
#endif
{
    const char *original = "Test String";
    const char *empty_string = "";
    const char *long_string =
        "This is a longer test string with multiple words";
    char *dup_string = NULL;

    /* Test NULL pointer */
    dup_string = bacnet_strdup(NULL);
    zassert_is_null(dup_string, "NULL input should return NULL");

    /* Test empty string */
    dup_string = bacnet_strdup(empty_string);
    zassert_not_null(dup_string, "Empty string should allocate memory");
    zassert_equal(
        strlen(dup_string), 0, "Duplicated empty string should have length 0");
    zassert_equal(
        bacnet_strcmp(dup_string, empty_string), 0,
        "Duplicated string should match original");
    free(dup_string);

    /* Test normal string */
    dup_string = bacnet_strdup(original);
    zassert_not_null(dup_string, "Normal string should allocate memory");
    zassert_equal(
        bacnet_strcmp(dup_string, original), 0,
        "Duplicated string should match original");
    /* Verify different memory addresses */
    zassert_not_equal(
        (uintptr_t)dup_string, (uintptr_t)original,
        "Duplicated string should have different address");
    /* Verify string length is preserved */
    zassert_equal(
        strlen(dup_string), strlen(original),
        "String length should be preserved");
    free(dup_string);

    /* Test longer string */
    dup_string = bacnet_strdup(long_string);
    zassert_not_null(dup_string, "Longer string should allocate memory");
    zassert_equal(
        bacnet_strcmp(dup_string, long_string), 0,
        "Duplicated longer string should match original");
    zassert_equal(
        strlen(dup_string), strlen(long_string),
        "Longer string length should be preserved");
    free(dup_string);

    /* Test string with special characters */
    const char *special_chars = "Hello\tWorld\nTest!";
    dup_string = bacnet_strdup(special_chars);
    zassert_not_null(
        dup_string, "String with special chars should allocate memory");
    zassert_equal(
        bacnet_strcmp(dup_string, special_chars), 0,
        "Special characters should be preserved");
    free(dup_string);
}

/**
 * @brief Test bacnet_strncpy string copy with guaranteed null-termination
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, test_bacnet_strncpy)
#else
static void test_bacnet_strncpy(void)
#endif
{
    char dst[16];
    char *result;
    const char *src_short = "Hi";
    const char *src_exact = "Hello, World!";
    const char *src_long = "This string is too long to fit";

    /* NULL s1, n=0: return NULL */
    result = bacnet_strncpy(NULL, src_short, 0);
    zassert_is_null(result, "NULL s1 with n=0 should return NULL");

    /* NULL s1, n>0: return NULL */
    result = bacnet_strncpy(NULL, src_short, sizeof(dst));
    zassert_is_null(result, "NULL s1 with n>0 should return NULL");

    /* n=0: return s1 unchanged */
    memset(dst, 'X', sizeof(dst));
    result = bacnet_strncpy(dst, src_short, 0);
    zassert_equal_ptr(result, dst, "n=0 should return dst");
    zassert_equal(dst[0], 'X', "n=0 should not modify dst");

    /* NULL s2, n>0: set s1[0] to NUL */
    memset(dst, 'X', sizeof(dst));
    result = bacnet_strncpy(dst, NULL, sizeof(dst));
    zassert_equal_ptr(result, dst, "NULL s2 should return dst");
    zassert_equal(dst[0], '\0', "NULL s2 should NUL-terminate dst");

    /* Short source fits within buffer */
    memset(dst, 'X', sizeof(dst));
    result = bacnet_strncpy(dst, src_short, sizeof(dst));
    zassert_equal_ptr(result, dst, "Short copy should return dst");
    zassert_equal(
        bacnet_strcmp(dst, src_short), 0, "Short copy should match src");

    /* Source exactly fills buffer (truncated, null-terminated) */
    memset(dst, 'X', sizeof(dst));
    result = bacnet_strncpy(dst, src_exact, sizeof(dst));
    zassert_equal_ptr(result, dst, "Exact copy should return dst");
    zassert_equal(dst[sizeof(dst) - 1], '\0', "Last byte must be NUL");

    /* Long source truncated to buffer size */
    memset(dst, 'X', sizeof(dst));
    result = bacnet_strncpy(dst, src_long, sizeof(dst));
    zassert_equal_ptr(result, dst, "Long copy should return dst");
    zassert_equal(
        dst[sizeof(dst) - 1], '\0', "Last byte must be NUL after truncation");
    zassert_equal(
        bacnet_strncmp(dst, src_long, sizeof(dst) - 1), 0,
        "Truncated copy should match first n-1 bytes of src");

    /* Empty source string */
    memset(dst, 'X', sizeof(dst));
    result = bacnet_strncpy(dst, "", sizeof(dst));
    zassert_equal_ptr(result, dst, "Empty src copy should return dst");
    zassert_equal(dst[0], '\0', "Empty src should produce empty dst");
}

/**
 * @brief Test bacnet_splite and bacnet_subsstr list helpers
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacstr_tests, test_bacnet_splite_subsstr)
#else
static void test_bacnet_splite_subsstr(void)
#endif
{
    /* guard elements placed after the index array detect overruns */
    struct {
        int idx[3];
        int guard[8];
    } s;
    char buf[16];
    int count;
    int i;

    for (i = 0; i < 8; i++) {
        s.guard[i] = 0x5A5A5A5A;
    }
    /* many separators, but only max_count entries are reported */
    count = bacnet_splite("a b c d e f g h", ' ', s.idx, 2);
    zassert_equal(count, 2, "count=%d", count);
    zassert_equal(s.idx[0], 0, NULL);
    zassert_equal(s.idx[1], 2, NULL);
    zassert_equal(s.idx[2], 4, NULL);
    for (i = 0; i < 8; i++) {
        zassert_equal(s.guard[i], 0x5A5A5A5A, "guard %d overwritten", i);
    }
    /* fewer entries than max_count */
    count = bacnet_splite("ab cd", ' ', s.idx, 2);
    zassert_equal(count, 2, NULL);
    zassert_equal(s.idx[1], 3, NULL);
    zassert_equal(s.idx[2], 6, NULL);
    count = bacnet_splite("ab", ' ', s.idx, 2);
    zassert_equal(count, 1, NULL);
    zassert_equal(s.idx[1], 3, NULL);
    count = bacnet_splite("", ' ', s.idx, 2);
    zassert_equal(count, 1, NULL);
    for (i = 0; i < 8; i++) {
        zassert_equal(s.guard[i], 0x5A5A5A5A, "guard %d overwritten", i);
    }

    /* append, replace, grow and shrink entries */
    buf[0] = 0;
    zassert_true(bacnet_subsstr(buf, sizeof(buf), 0, "one"), NULL);
    zassert_equal(strcmp(buf, "one"), 0, "%s", buf);
    zassert_true(bacnet_subsstr(buf, sizeof(buf), 1, "two"), NULL);
    zassert_equal(strcmp(buf, "one two"), 0, "%s", buf);
    zassert_true(bacnet_subsstr(buf, sizeof(buf), 0, "1"), NULL);
    zassert_equal(strcmp(buf, "1 two"), 0, "%s", buf);
    zassert_true(bacnet_subsstr(buf, sizeof(buf), 1, "three"), NULL);
    zassert_equal(strcmp(buf, "1 three"), 0, "%s", buf);
    zassert_true(bacnet_subsstr(buf, sizeof(buf), 0, "uno"), NULL);
    zassert_equal(strcmp(buf, "uno three"), 0, "%s", buf);

    /* too large to fit leaves the string unchanged and terminated */
    zassert_false(
        bacnet_subsstr(buf, sizeof(buf), 1, "0123456789ABCDEF"), NULL);
    zassert_equal(strcmp(buf, "uno three"), 0, "%s", buf);
    zassert_false(bacnet_subsstr(buf, sizeof(buf), 2, "0123456789"), NULL);
    zassert_equal(strcmp(buf, "uno three"), 0, "%s", buf);
    /* exact fit: 15 characters plus NUL */
    zassert_true(bacnet_subsstr(buf, sizeof(buf), 1, "01234567890"), NULL);
    zassert_equal(strcmp(buf, "uno 01234567890"), 0, "%s", buf);

    /* invalid arguments */
    zassert_false(bacnet_subsstr(NULL, sizeof(buf), 0, "x"), NULL);
    zassert_false(bacnet_subsstr(buf, sizeof(buf), 0, NULL), NULL);
    zassert_false(bacnet_subsstr(buf, sizeof(buf), -1, "x"), NULL);
    zassert_false(bacnet_subsstr(buf, 0, 0, "x"), NULL);
    zassert_equal(strcmp(buf, "uno 01234567890"), 0, "%s", buf);
    zassert_equal(bacnet_splite(NULL, ' ', s.idx, 2), 0, NULL);
    zassert_equal(bacnet_splite("a b", ' ', NULL, 2), 0, NULL);
    s.idx[0] = 0x5A5A5A5A;
    zassert_equal(bacnet_splite("a b", ' ', s.idx, 0), 0, NULL);
    zassert_equal(bacnet_splite("a b", ' ', s.idx, -1), 0, NULL);
    zassert_equal(s.idx[0], 0x5A5A5A5A, "idx written for max_count <= 0");

    /* substr containing the separator would add entries: reject */
    zassert_false(bacnet_subsstr(buf, sizeof(buf), 0, "a b"), NULL);
    zassert_false(bacnet_subsstr(buf, sizeof(buf), 2, " "), NULL);
    zassert_equal(strcmp(buf, "uno 01234567890"), 0, "%s", buf);

    /* substr pointing into the str buffer: reject */
    zassert_false(bacnet_subsstr(buf, sizeof(buf), 0, buf + 4), NULL);
    zassert_false(bacnet_subsstr(buf, sizeof(buf), 0, buf), NULL);
    zassert_false(
        bacnet_subsstr(buf, sizeof(buf), 0, buf + sizeof(buf) - 1), NULL);
    zassert_equal(strcmp(buf, "uno 01234567890"), 0, "%s", buf);
    {
        /* source starts before the list buffer but reaches into it */
        char backing[32] = "abcdef";
        char before[32];

        memcpy(before, backing, sizeof(backing));
        zassert_false(bacnet_subsstr(backing + 2, 30, 0, backing), NULL);
        zassert_equal(memcmp(backing, before, sizeof(backing)), 0, NULL);
        /* source ends exactly at the NUL just before the list buffer */
        backing[0] = 'x';
        backing[1] = 0;
        memcpy(before, backing, sizeof(backing));
        zassert_false(bacnet_subsstr(backing + 1, 31, 0, backing), NULL);
        zassert_equal(memcmp(backing, before, sizeof(backing)), 0, NULL);
        /* source ends just before the list buffer: no overlap, accepted */
        backing[2] = 0;
        backing[3] = 0;
        zassert_true(bacnet_subsstr(backing + 2, 30, 0, backing), NULL);
        zassert_equal(strcmp(backing + 2, "x"), 0, NULL);
    }

    /* str not NUL-terminated within length: reject without over-read */
    memset(buf, 'Z', sizeof(buf));
    zassert_false(bacnet_subsstr(buf, sizeof(buf), 0, "x"), NULL);
    zassert_false(bacnet_subsstr(buf, sizeof(buf), 5, "x"), NULL);
    for (i = 0; i < (int)sizeof(buf); i++) {
        zassert_equal(buf[i], 'Z', "buf[%d] modified", i);
    }
    /* NUL in the last byte is valid; only appending is out of room */
    buf[sizeof(buf) - 1] = 0;
    zassert_false(bacnet_subsstr(buf, sizeof(buf), 1, "x"), NULL);
    zassert_true(bacnet_subsstr(buf, sizeof(buf), 0, "x"), NULL);
    zassert_equal(strcmp(buf, "x"), 0, "%s", buf);
}

/**
 * @}
 */

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST_SUITE(bacstr_tests, NULL, NULL, NULL, NULL, NULL);
#else
void test_main(void)
{
    ztest_test_suite(
        bacstr_tests, ztest_unit_test(testBitString),
        ztest_unit_test(testCharacterString),
        ztest_unit_test(testCharacterStringAnsiHelpers),
        ztest_unit_test(testUtf8IsValid), ztest_unit_test(testUtf8IsPrintable),
        ztest_unit_test(testCharacterStringUtf8Printable),
        ztest_unit_test(testCharacterStringUtf8Valid),
        ztest_unit_test(testCharacterCStringUtf8Valid),
        ztest_unit_test(testCharacterStringBufferUtf8Valid),
        ztest_unit_test(testCharacterStringUtf8Strdup),
        ztest_unit_test(testCharacterStringUtf8Snprintf),
        ztest_unit_test(testCharacterStringAnsiSprintf),
        ztest_unit_test(testCharacterStringBufferApi_strdups),
        ztest_unit_test(testCharacterStringBufferApi_static),
        ztest_unit_test(testCharacterStringBufferApi_mixed),
        ztest_unit_test(testOctetString),
        ztest_unit_test(test_octetstring_init_ascii_epics),
        ztest_unit_test(test_bacnet_stricmp),
        ztest_unit_test(test_bacnet_strnicmp),
        ztest_unit_test(test_bacnet_strnlen),
        ztest_unit_test(test_bacnet_strto),
        ztest_unit_test(test_bacnet_string_to_x),
        ztest_unit_test(test_bacnet_string_trim),
        ztest_unit_test(test_bacnet_stptok),
        ztest_unit_test(test_bacnet_snprintf),
        ztest_unit_test(test_bacnet_strdup),
        ztest_unit_test(test_bacnet_strncpy),
        ztest_unit_test(test_bacnet_splite_subsstr));
    ztest_run_test_suite(bacstr_tests);
}
#endif
