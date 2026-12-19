/**
 * @file
 * @brief BACnet bitstring, octectstring, and characterstring encode
 *  and decode functions
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2012
 * @copyright SPDX-License-Identifier: MIT
 */
#ifndef BACNET_STRING_H
#define BACNET_STRING_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"

/* bit strings
   They could be as large as 256/8=32 octets */
typedef struct BACnet_Bit_String {
    uint8_t bits_used;
    uint8_t value[MAX_BITSTRING_BYTES];
} BACNET_BIT_STRING;

/* fixed size buffer version of Character String */
typedef struct BACnet_Character_String {
    size_t length;
    uint8_t encoding;
    char value[MAX_CHARACTER_STRING_BYTES];
} BACNET_CHARACTER_STRING;

/* fixed size buffer version of Octet String */
typedef struct BACnet_Octet_String {
    size_t length;
    uint8_t value[MAX_OCTET_STRING_BYTES];
} BACNET_OCTET_STRING;

/* buffer pointer version of Character String */
typedef struct BACnetCharacterStringBuffer {
    uint8_t encoding;
    char *buffer;
    bool buffer_allocated : 1;
    size_t buffer_size;
    size_t buffer_length;
} BACNET_CHARACTER_STRING_BUFFER;

/* allocated or static pointer version of Character C String */
typedef struct BACnetCharacterCString {
    char *buffer;
    bool buffer_allocated : 1;
} BACNET_CHARACTER_CSTRING;

/* buffer pointer version of Octet String */
typedef struct BACnetOctetStringBuffer {
    uint8_t *buffer;
    size_t buffer_size;
    size_t buffer_length;
} BACNET_OCTET_STRING_BUFFER;

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

BACNET_STACK_EXPORT
void bitstring_init(BACNET_BIT_STRING *bit_string);
BACNET_STACK_EXPORT
void bitstring_set_bit(
    BACNET_BIT_STRING *bit_string, uint8_t bit_number, bool value);
BACNET_STACK_EXPORT
bool bitstring_bit(const BACNET_BIT_STRING *bit_string, uint8_t bit_number);
BACNET_STACK_EXPORT
uint8_t bitstring_bits_used(const BACNET_BIT_STRING *bit_string);
BACNET_STACK_EXPORT
bool bitstring_bits_used_set(BACNET_BIT_STRING *bit_string, uint8_t bits_used);
/* returns the number of bytes that a bit string is using */
BACNET_STACK_EXPORT
uint8_t bitstring_bytes_used(const BACNET_BIT_STRING *bit_string);
BACNET_STACK_EXPORT
unsigned bitstring_bits_capacity(const BACNET_BIT_STRING *bit_string);
/* used for encoding and decoding from the APDU */
BACNET_STACK_EXPORT
uint8_t
bitstring_octet(const BACNET_BIT_STRING *bit_string, uint8_t octet_index);
BACNET_STACK_EXPORT
bool bitstring_set_octet(
    BACNET_BIT_STRING *bit_string, uint8_t index, uint8_t octet);
BACNET_STACK_EXPORT
bool bitstring_set_bits_used(
    BACNET_BIT_STRING *bit_string, uint8_t bytes_used, uint8_t unused_bits);
BACNET_STACK_EXPORT
bool bitstring_copy(BACNET_BIT_STRING *dest, const BACNET_BIT_STRING *src);
BACNET_STACK_EXPORT
bool bitstring_same(
    const BACNET_BIT_STRING *bitstring1, const BACNET_BIT_STRING *bitstring2);
BACNET_STACK_EXPORT
bool bitstring_init_ascii(BACNET_BIT_STRING *bit_string, const char *ascii);

/* returns false if the string exceeds capacity
   initialize by using length=0 */
BACNET_STACK_EXPORT
bool characterstring_init(
    BACNET_CHARACTER_STRING *char_string,
    uint8_t encoding,
    const char *value,
    size_t length);
/* used for ANSI C-Strings */
BACNET_STACK_EXPORT
bool characterstring_init_ansi(
    BACNET_CHARACTER_STRING *char_string, const char *value);
BACNET_STACK_EXPORT
bool characterstring_init_ansi_safe(
    BACNET_CHARACTER_STRING *char_string, const char *value, size_t tmax);
BACNET_STACK_EXPORT
bool characterstring_copy(
    BACNET_CHARACTER_STRING *dest, const BACNET_CHARACTER_STRING *src);
BACNET_STACK_EXPORT
size_t characterstring_copy_value(
    char *dest, size_t dest_max_len, const BACNET_CHARACTER_STRING *src);
BACNET_STACK_EXPORT
bool characterstring_ansi_copy(
    char *dest, size_t dest_max_len, const BACNET_CHARACTER_STRING *src);
/* returns true if the strings are the same length, encoding, value */
BACNET_STACK_EXPORT
bool characterstring_same(
    const BACNET_CHARACTER_STRING *dest, const BACNET_CHARACTER_STRING *src);
BACNET_STACK_EXPORT
bool characterstring_ansi_same(
    const BACNET_CHARACTER_STRING *dest, const char *src);
/* returns false if the string exceeds capacity */
BACNET_STACK_EXPORT
bool characterstring_append(
    BACNET_CHARACTER_STRING *char_string, const char *value, size_t length);
/* This function sets a new length without changing the value.
   If length exceeds capacity, no modification happens and
   function returns false.  */
BACNET_STACK_EXPORT
bool characterstring_truncate(
    BACNET_CHARACTER_STRING *char_string, size_t length);
BACNET_STACK_EXPORT
bool characterstring_set_encoding(
    BACNET_CHARACTER_STRING *char_string, uint8_t encoding);
/* Returns the value */
BACNET_STACK_EXPORT
char *characterstring_value(BACNET_CHARACTER_STRING *char_string);
BACNET_STACK_EXPORT
const char *
characterstring_value_const(const BACNET_CHARACTER_STRING *char_string);
/* returns the length */
BACNET_STACK_EXPORT
size_t characterstring_length(const BACNET_CHARACTER_STRING *char_string);
BACNET_STACK_EXPORT
size_t characterstring_utf8_length(const BACNET_CHARACTER_STRING *str);
BACNET_STACK_EXPORT
uint8_t characterstring_encoding(const BACNET_CHARACTER_STRING *char_string);
BACNET_STACK_EXPORT
size_t characterstring_capacity(const BACNET_CHARACTER_STRING *char_string);
BACNET_STACK_EXPORT
bool characterstring_printable(const BACNET_CHARACTER_STRING *char_string);
BACNET_STACK_EXPORT
bool characterstring_valid(const BACNET_CHARACTER_STRING *char_string);
BACNET_STACK_EXPORT
bool utf8_isvalid(const char *str, size_t length);
BACNET_STACK_EXPORT
bool utf8_isprintable(const char *str, size_t length);
BACNET_STACK_EXPORT
bool characterstring_utf8_valid(const BACNET_CHARACTER_STRING *char_string);
BACNET_STACK_EXPORT
bool characterstring_utf8_printable(const BACNET_CHARACTER_STRING *char_string);
BACNET_STACK_EXPORT
char *characterstring_utf8_strdup(const BACNET_CHARACTER_STRING *char_string);
BACNET_STACK_EXPORT
int characterstring_utf8_snprintf(
    BACNET_CHARACTER_STRING *char_string, const char *format, ...);

BACNET_STACK_EXPORT
bool characterstring_buffer_ansi_length_init(
    BACNET_CHARACTER_STRING_BUFFER *char_string,
    const char *value,
    size_t length);
BACNET_STACK_EXPORT
bool characterstring_buffer_ansi_init(
    BACNET_CHARACTER_STRING_BUFFER *char_string, const char *value);
BACNET_STACK_EXPORT
bool characterstring_buffer_ansi_strndup(
    BACNET_CHARACTER_STRING_BUFFER *char_string,
    const char *value,
    size_t tmax);
BACNET_STACK_EXPORT
bool characterstring_buffer_ansi_strdup(
    BACNET_CHARACTER_STRING_BUFFER *char_string, const char *value);
BACNET_STACK_EXPORT
size_t characterstring_buffer_length(
    const BACNET_CHARACTER_STRING_BUFFER *char_string);
BACNET_STACK_EXPORT
bool characterstring_buffer_strdup(
    BACNET_CHARACTER_STRING_BUFFER *dest, const BACNET_CHARACTER_STRING *src);
BACNET_STACK_EXPORT
void characterstring_buffer_free(BACNET_CHARACTER_STRING_BUFFER *char_string);
BACNET_STACK_EXPORT
bool characterstring_buffer_from_characterstring(
    BACNET_CHARACTER_STRING_BUFFER *dest, BACNET_CHARACTER_STRING *src);
BACNET_STACK_EXPORT
bool characterstring_buffer_to_characterstring(
    BACNET_CHARACTER_STRING *dest, const BACNET_CHARACTER_STRING_BUFFER *src);
BACNET_STACK_EXPORT
bool characterstring_buffer_same(
    const BACNET_CHARACTER_STRING_BUFFER *s1,
    const BACNET_CHARACTER_STRING *s2);
BACNET_STACK_EXPORT
char *characterstring_buffer_value(BACNET_CHARACTER_STRING_BUFFER *char_string);
BACNET_STACK_EXPORT
const char *characterstring_buffer_value_const(
    const BACNET_CHARACTER_STRING_BUFFER *char_string);
BACNET_STACK_EXPORT
uint8_t characterstring_buffer_encoding(
    const BACNET_CHARACTER_STRING_BUFFER *char_string);

/* lightweight BACnetCharacterString for ANSI C strings */
BACNET_STACK_EXPORT
bool bacnet_character_cstring_set(
    BACNET_CHARACTER_CSTRING *char_string, const char *value);
BACNET_STACK_EXPORT
bool bacnet_character_cstring_strndup(
    BACNET_CHARACTER_CSTRING *char_string, const char *value, size_t tmax);
BACNET_STACK_EXPORT
bool bacnet_character_cstring_length_init(
    BACNET_CHARACTER_CSTRING *char_string, const char *value, size_t tmax);
BACNET_STACK_EXPORT
bool bacnet_character_cstring_from_characterstring_strdup(
    BACNET_CHARACTER_CSTRING *dest, const BACNET_CHARACTER_STRING *src);
BACNET_STACK_EXPORT
bool bacnet_character_cstring_to_characterstring(
    BACNET_CHARACTER_STRING *dest, const BACNET_CHARACTER_CSTRING *src);
BACNET_STACK_EXPORT
void bacnet_character_cstring_free(BACNET_CHARACTER_CSTRING *char_string);
BACNET_STACK_EXPORT
size_t
bacnet_character_cstring_length(const BACNET_CHARACTER_CSTRING *char_string);
BACNET_STACK_EXPORT
bool bacnet_character_cstring_same_characterstring(
    const BACNET_CHARACTER_CSTRING *s1, const BACNET_CHARACTER_STRING *s2);
BACNET_STACK_EXPORT
uint8_t
bacnet_character_cstring_encoding(const BACNET_CHARACTER_CSTRING *char_string);
BACNET_STACK_EXPORT
const char *bacnet_character_cstring_value_default(
    const BACNET_CHARACTER_CSTRING *char_string, const char *default_value);
BACNET_STACK_EXPORT
const char *bacnet_character_cstring_value_const(
    const BACNET_CHARACTER_CSTRING *char_string);
BACNET_STACK_EXPORT
bool bacnet_character_cstring_to_characterstring_default(
    BACNET_CHARACTER_STRING *dest,
    const BACNET_CHARACTER_CSTRING *src,
    const char *default_value);
BACNET_STACK_EXPORT
int bacnet_character_cstring_asprintf(
    BACNET_CHARACTER_CSTRING *char_string, const char *format, ...);
BACNET_STACK_EXPORT
bool bacnet_character_cstring_utf8_valid(
    const BACNET_CHARACTER_CSTRING *char_string);
BACNET_STACK_EXPORT
bool bacnet_character_string_buffer_utf8_valid(
    const BACNET_CHARACTER_STRING_BUFFER *value);

/* returns false if the string exceeds capacity
   initialize by using length=0 */
BACNET_STACK_EXPORT
bool octetstring_init(
    BACNET_OCTET_STRING *octet_string, const uint8_t *value, size_t length);
/* converts an null terminated ASCII Hex string to an octet string.
   returns true if successfully converted and fits; false if too long */
BACNET_STACK_EXPORT
bool octetstring_init_ascii_hex(
    BACNET_OCTET_STRING *octet_string, const char *ascii_hex);
BACNET_STACK_EXPORT
bool octetstring_init_ascii_epics(
    BACNET_OCTET_STRING *octet_string, const char *arg);
BACNET_STACK_EXPORT
bool octetstring_copy(
    BACNET_OCTET_STRING *dest, const BACNET_OCTET_STRING *src);
BACNET_STACK_EXPORT
size_t octetstring_copy_value(
    uint8_t *dest, size_t length, const BACNET_OCTET_STRING *src);
/* returns false if the string exceeds capacity */
BACNET_STACK_EXPORT
bool octetstring_append(
    BACNET_OCTET_STRING *octet_string, const uint8_t *value, size_t length);
/* This function sets a new length without changing the value.
   If length exceeds capacity, no modification happens and
   function returns false.  */
BACNET_STACK_EXPORT
bool octetstring_truncate(BACNET_OCTET_STRING *octet_string, size_t length);
/* Returns the value */
BACNET_STACK_EXPORT
uint8_t *octetstring_value(BACNET_OCTET_STRING *octet_string);
BACNET_STACK_EXPORT
const uint8_t *octetstring_value_const(const BACNET_OCTET_STRING *octet_string);
/* Returns the length.*/
BACNET_STACK_EXPORT
size_t octetstring_length(const BACNET_OCTET_STRING *octet_string);
BACNET_STACK_EXPORT
size_t octetstring_capacity(const BACNET_OCTET_STRING *octet_string);
BACNET_STACK_EXPORT
bool octetstring_length_value_same(
    const BACNET_OCTET_STRING *octet_string1,
    size_t length,
    const uint8_t *value);
BACNET_STACK_EXPORT
bool octetstring_value_same(
    const BACNET_OCTET_STRING *octet_string1,
    const BACNET_OCTET_STRING *octet_string2);

BACNET_STACK_EXPORT
bool octetstring_buffer_duplicate(
    BACNET_OCTET_STRING_BUFFER *dest, const uint8_t *value, size_t length);
BACNET_STACK_EXPORT
bool octetstring_to_buffer_duplicate(
    BACNET_OCTET_STRING_BUFFER *dest, const BACNET_OCTET_STRING *src);
BACNET_STACK_EXPORT
bool octetstring_to_buffer_copy(
    BACNET_OCTET_STRING_BUFFER *dest, const BACNET_OCTET_STRING *src);
BACNET_STACK_EXPORT
bool octetstring_from_buffer_copy(
    BACNET_OCTET_STRING *dest, const BACNET_OCTET_STRING_BUFFER *src);

BACNET_STACK_EXPORT
int bacnet_strcmp(const char *a, const char *b);
BACNET_STACK_EXPORT
int bacnet_stricmp(const char *a, const char *b);
BACNET_STACK_EXPORT
int bacnet_strncmp(const char *a, const char *b, size_t length);
BACNET_STACK_EXPORT
int bacnet_strnicmp(const char *a, const char *b, size_t length);

BACNET_STACK_EXPORT
size_t bacnet_strnlen(const char *str, size_t maxlen);

BACNET_STACK_EXPORT
bool bacnet_strtoul(const char *str, unsigned long *long_value);
BACNET_STACK_EXPORT
bool bacnet_strtol(const char *str, long *long_value);
BACNET_STACK_EXPORT
bool bacnet_strtof(const char *str, float *float_value);
BACNET_STACK_EXPORT
bool bacnet_strtod(const char *str, double *double_value);
BACNET_STACK_EXPORT
bool bacnet_strtold(const char *str, long double *long_double_value);

BACNET_STACK_EXPORT
bool bacnet_string_to_uint8(const char *str, uint8_t *uint8_value);
BACNET_STACK_EXPORT
bool bacnet_string_to_uint16(const char *str, uint16_t *uint16_value);
BACNET_STACK_EXPORT
bool bacnet_string_to_uint32(const char *str, uint32_t *uint32_value);
BACNET_STACK_EXPORT
bool bacnet_string_to_int32(const char *str, int32_t *int32_value);
BACNET_STACK_EXPORT
bool bacnet_string_to_bool(const char *str, bool *bool_value);
BACNET_STACK_EXPORT
bool bacnet_string_to_unsigned(
    const char *str, BACNET_UNSIGNED_INTEGER *unsigned_int);

BACNET_STACK_EXPORT
char *bacnet_dtoa(double value, char *buffer, size_t size, unsigned precision);
BACNET_STACK_EXPORT
char *bacnet_itoa(int value, char *buffer, size_t size);
BACNET_STACK_EXPORT
char *bacnet_ltoa(long value, char *buffer, size_t size);
BACNET_STACK_EXPORT
char *bacnet_utoa(unsigned value, char *buffer, size_t size);
BACNET_STACK_EXPORT
char *bacnet_ultoa(unsigned long value, char *buffer, size_t size);
BACNET_STACK_EXPORT
char *
bacnet_snprintf_to_ascii(char *buffer, size_t count, const char *format, ...);
BACNET_STACK_EXPORT
int bacnet_snprintf(
    char *buffer, size_t count, int offset, const char *format, ...);

BACNET_STACK_EXPORT
char *bacnet_ltrim(const char *str, const char *trimmedchars);
BACNET_STACK_EXPORT
char *bacnet_rtrim(char *str, const char *trimmedchars);
BACNET_STACK_EXPORT
char *bacnet_trim(char *str, const char *trimmedchars);

BACNET_STACK_EXPORT
const char *
bacnet_stptok(const char *s, char *tok, size_t toklen, const char *brk);
BACNET_STACK_EXPORT
char *bacnet_strncpy(char *s1, const char *s2, size_t n);
BACNET_STACK_EXPORT
char *bacnet_strndup(const char *s, size_t n);
BACNET_STACK_EXPORT
char *bacnet_strdup(const char *s);

BACNET_STACK_EXPORT
int bacnet_splite(const char *str, char separator, int *indexes, int max_count);
BACNET_STACK_EXPORT
bool bacnet_subsstr(char *str, int length, int index, const char *substr);

#ifdef __cplusplus
}
#endif /* __cplusplus */
#endif
