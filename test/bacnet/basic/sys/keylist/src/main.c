/**
 * @file
 * @brief test Key List container API
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2003
 * @copyright SPDX-License-Identifier: MIT
 */
#include <zephyr/ztest.h>
#include <bacnet/basic/sys/keylist.h>

/**
 * @addtogroup bacnet_tests
 * @{
 */

/**
 * @brief Test the FIFO
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(keylist_tests, testKeyListFIFO)
#else
static void testKeyListFIFO(void)
#endif
{
    OS_Keylist list;
    KEY key;
    int index;
    char *data1 = "Joshua";
    char *data2 = "Anna";
    char *data3 = "Mary";
    char *data;

    list = Keylist_Create();
    zassert_not_null(list, NULL);

    key = 0;
    index = Keylist_Data_Add(list, key, data1);
    zassert_equal(index, 0, NULL);
    index = Keylist_Data_Add(list, key, data2);
    zassert_equal(index, 0, NULL);
    index = Keylist_Data_Add(list, key, data3);
    zassert_equal(index, 0, NULL);

    zassert_equal(Keylist_Count(list), 3, NULL);

    data = Keylist_Data_Pop(list);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data1), 0, NULL);
    data = Keylist_Data_Pop(list);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data2), 0, NULL);
    data = Keylist_Data_Pop(list);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data3), 0, NULL);
    data = Keylist_Data_Pop(list);
    zassert_equal(data, NULL, NULL);
    data = Keylist_Data_Pop(list);
    zassert_equal(data, NULL, NULL);

    Keylist_Delete(list);

    return;
}

/* test the FILO */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(keylist_tests, testKeyListFILO)
#else
static void testKeyListFILO(void)
#endif
{
    OS_Keylist list;
    KEY key;
    int index;
    char *data1 = "Joshua";
    char *data2 = "Anna";
    char *data3 = "Mary";
    char *data;

    list = Keylist_Create();
    zassert_not_null(list, NULL);

    key = 0;
    index = Keylist_Data_Add(list, key, data1);
    zassert_equal(index, 0, NULL);
    index = Keylist_Data_Add(list, key, data2);
    zassert_equal(index, 0, NULL);
    index = Keylist_Data_Add(list, key, data3);
    zassert_equal(index, 0, NULL);

    zassert_equal(Keylist_Count(list), 3, NULL);

    data = Keylist_Data_Delete_By_Index(list, 0);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data3), 0, NULL);

    data = Keylist_Data_Delete_By_Index(list, 0);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data2), 0, NULL);

    data = Keylist_Data_Delete_By_Index(list, 0);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data1), 0, NULL);

    data = Keylist_Data_Delete_By_Index(list, 0);
    zassert_equal(data, NULL, NULL);

    data = Keylist_Data_Delete_By_Index(list, 0);
    zassert_equal(data, NULL, NULL);

    Keylist_Delete(list);

    return;
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(keylist_tests, testKeyListDataKey)
#else
static void testKeyListDataKey(void)
#endif
{
    bool status = false;
    OS_Keylist list;
    KEY key;
    KEY test_key;
    int index;
    char *data1 = "Joshua";
    char *data2 = "Anna";
    char *data3 = "Mary";
    char *data;

    list = Keylist_Create();
    zassert_not_null(list, NULL);

    key = 1;
    index = Keylist_Data_Add(list, key, data1);
    zassert_equal(index, 0, NULL);
    status = Keylist_Index_Key(list, index, &test_key);
    zassert_true(status, NULL);
    zassert_equal(test_key, key, NULL);

    key = 2;
    index = Keylist_Data_Add(list, key, data2);
    zassert_equal(index, 1, NULL);
    status = Keylist_Index_Key(list, index, &test_key);
    zassert_true(status, NULL);
    zassert_equal(test_key, key, NULL);

    key = 3;
    index = Keylist_Data_Add(list, key, data3);
    zassert_equal(index, 2, NULL);
    status = Keylist_Index_Key(list, index, &test_key);
    zassert_true(status, NULL);
    zassert_equal(test_key, key, NULL);

    zassert_equal(Keylist_Count(list), 3, NULL);

    /* look at the data */
    key = 2;
    data = Keylist_Data(list, key);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data2), 0, NULL);

    key = 1;
    data = Keylist_Data(list, key);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data1), 0, NULL);

    key = 3;
    data = Keylist_Data(list, key);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data3), 0, NULL);

    /* work the data */
    key = 2;
    data = Keylist_Data_Delete(list, key);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data2), 0, NULL);
    data = Keylist_Data_Delete(list, key);
    zassert_equal(data, NULL, NULL);
    zassert_equal(Keylist_Count(list), 2, NULL);

    key = 1;
    data = Keylist_Data(list, key);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data1), 0, NULL);

    key = 3;
    data = Keylist_Data(list, key);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data3), 0, NULL);

    /* cleanup */
    do {
        data = Keylist_Data_Pop(list);
    } while (data);

    Keylist_Delete(list);

    return;
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(keylist_tests, testKeyListDataIndex)
#else
static void testKeyListDataIndex(void)
#endif
{
    OS_Keylist list;
    KEY key;
    int index;
    char *data1 = "Joshua";
    char *data2 = "Anna";
    char *data3 = "Mary";
    char *data;

    list = Keylist_Create();
    zassert_not_null(list, NULL);

    key = 0;
    index = Keylist_Data_Add(list, key, data1);
    zassert_equal(index, 0, NULL);
    index = Keylist_Data_Add(list, key, data2);
    zassert_equal(index, 0, NULL);
    index = Keylist_Data_Add(list, key, data3);
    zassert_equal(index, 0, NULL);

    zassert_equal(Keylist_Count(list), 3, NULL);

    /* look at the data */
    data = Keylist_Data_Index(list, 0);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data3), 0, NULL);

    data = Keylist_Data_Index(list, 1);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data2), 0, NULL);

    data = Keylist_Data_Index(list, 2);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data1), 0, NULL);

    /* work the data */
    data = Keylist_Data_Delete_By_Index(list, 1);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data2), 0, NULL);

    zassert_equal(Keylist_Count(list), 2, NULL);

    data = Keylist_Data_Index(list, 0);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data3), 0, NULL);

    data = Keylist_Data_Index(list, 1);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data1), 0, NULL);

    data = Keylist_Data_Delete_By_Index(list, 1);
    zassert_not_null(data, NULL);
    zassert_equal(strcmp(data, data1), 0, NULL);

    data = Keylist_Data_Delete_By_Index(list, 1);
    zassert_equal(data, NULL, NULL);

    /* cleanup */
    do {
        data = Keylist_Data_Pop(list);
    } while (data);

    Keylist_Delete(list);

    return;
}

/* test access of a lot of entries */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(keylist_tests, testKeyListLarge)
#else
static void testKeyListLarge(void)
#endif
{
    bool status = false;
    int data_list[1024 * 16] = { 0 };
    int *data;
    OS_Keylist list;
    KEY key;
    int index;
    const unsigned num_keys = 1024 * 16;

    list = Keylist_Create();
    if (!list) {
        return;
    }

    for (key = 0; key < num_keys; key++) {
        data_list[key] = 42 + key;
        index = Keylist_Data_Add(list, key, &data_list[key]);
    }
    for (key = 0; key < num_keys; key++) {
        data = Keylist_Data(list, key);
        zassert_equal(*data, data_list[key], NULL);
    }
    for (index = 0; index < num_keys; index++) {
        data = Keylist_Data_Index(list, index);
        status = Keylist_Index_Key(list, index, &key);
        zassert_true(status, NULL);
        zassert_equal(*data, data_list[key], NULL);
    }
    Keylist_Delete(list);

    return;
}

/* test Keylist_Next_Empty_Key across contiguous, gapped, duplicate, and
 * boundary cases */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(keylist_tests, testKeyListNextEmptyKey)
#else
static void testKeyListNextEmptyKey(void)
#endif
{
    OS_Keylist list;
    KEY key;
    int value = 1;
    int i;

    /* NULL and empty list */
    zassert_equal(Keylist_Next_Empty_Key(NULL, 1), 1, NULL);
    list = Keylist_Create();
    zassert_not_null(list, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 0), 0, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 1), 1, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 42), 42, NULL);

    /* Contiguous keys 1..100 */
    for (i = 1; i <= 100; i++) {
        key = Keylist_Next_Empty_Key(list, 1);
        zassert_equal(key, (KEY)i, NULL);
        zassert_true(Keylist_Data_Add(list, key, &value) >= 0, NULL);
    }
    zassert_equal(Keylist_Next_Empty_Key(list, 0), 0, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 1), 101, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 50), 101, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 100), 101, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 101), 101, NULL);

    /* Single gap in the middle */
    zassert_not_null(Keylist_Data_Delete(list, 37), NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 1), 37, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 36), 37, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 37), 37, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 38), 101, NULL);

    /* Multiple gaps */
    zassert_not_null(Keylist_Data_Delete(list, 1), NULL);
    zassert_not_null(Keylist_Data_Delete(list, 75), NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 1), 1, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 2), 37, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 38), 75, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 76), 101, NULL);

    /* Refill gaps and verify return to contiguous fast path */
    zassert_true(Keylist_Data_Add(list, 1, &value) >= 0, NULL);
    zassert_true(Keylist_Data_Add(list, 37, &value) >= 0, NULL);
    zassert_true(Keylist_Data_Add(list, 75, &value) >= 0, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 1), 101, NULL);
    Keylist_Delete(list);

    /* Duplicate keys must not mask gaps */
    list = Keylist_Create();
    zassert_not_null(list, NULL);
    zassert_true(Keylist_Data_Add(list, 1, &value) >= 0, NULL);
    zassert_true(Keylist_Data_Add(list, 1, &value) >= 0, NULL);
    zassert_true(Keylist_Data_Add(list, 1, &value) >= 0, NULL);
    zassert_true(Keylist_Data_Add(list, 2, &value) >= 0, NULL);
    zassert_true(Keylist_Data_Add(list, 2, &value) >= 0, NULL);
    zassert_true(Keylist_Data_Add(list, 4, &value) >= 0, NULL);
    zassert_equal(list->duplicate_count, 3, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 1), 3, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 2), 3, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 3), 3, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 4), 5, NULL);

    /* Removing duplicates restores duplicate_count to 0 and keeps gap search
     * accurate */
    zassert_not_null(Keylist_Data_Delete(list, 1), NULL);
    zassert_not_null(Keylist_Data_Delete(list, 1), NULL);
    zassert_not_null(Keylist_Data_Delete(list, 2), NULL);
    zassert_equal(list->duplicate_count, 0, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 1), 3, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, 4), 5, NULL);
    Keylist_Delete(list);

    /* KEY_LAST boundary (last instance stops instead of crossing into next
     * key type) for unique and duplicate lists */
    list = Keylist_Create();
    zassert_not_null(list, NULL);
    zassert_true(Keylist_Data_Add(list, KEY_ID_MASK - 2, &value) >= 0, NULL);
    zassert_true(Keylist_Data_Add(list, KEY_ID_MASK, &value) >= 0, NULL);
    zassert_equal(
        Keylist_Next_Empty_Key(list, KEY_ID_MASK - 2), KEY_ID_MASK - 1, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, KEY_ID_MASK), KEY_ID_MASK, NULL);
    zassert_true(Keylist_Data_Add(list, KEY_ID_MASK - 1, &value) >= 0, NULL);
    zassert_equal(
        Keylist_Next_Empty_Key(list, KEY_ID_MASK - 2), KEY_ID_MASK, NULL);
    /* Presence of next type's keys must not let search cross KEY_ID_MASK */
    zassert_true(Keylist_Data_Add(list, KEY_ENCODE(1, 0), &value) >= 0, NULL);
    zassert_equal(
        Keylist_Next_Empty_Key(list, KEY_ID_MASK - 2), KEY_ID_MASK, NULL);
    /* Duplicate at KEY_LAST boundary */
    zassert_true(Keylist_Data_Add(list, KEY_ID_MASK - 1, &value) >= 0, NULL);
    zassert_equal(
        Keylist_Next_Empty_Key(list, KEY_ID_MASK - 2), KEY_ID_MASK, NULL);
    Keylist_Delete(list);

    /* UINT32_MAX boundary (no wraparound) for unique and duplicate lists */
    list = Keylist_Create();
    zassert_not_null(list, NULL);
    zassert_true(Keylist_Data_Add(list, UINT32_MAX - 2, &value) >= 0, NULL);
    zassert_true(Keylist_Data_Add(list, UINT32_MAX, &value) >= 0, NULL);
    zassert_equal(
        Keylist_Next_Empty_Key(list, UINT32_MAX - 2), UINT32_MAX - 1, NULL);
    zassert_equal(Keylist_Next_Empty_Key(list, UINT32_MAX), UINT32_MAX, NULL);
    zassert_true(Keylist_Data_Add(list, UINT32_MAX - 1, &value) >= 0, NULL);
    zassert_equal(
        Keylist_Next_Empty_Key(list, UINT32_MAX - 2), UINT32_MAX, NULL);
    /* Duplicate at UINT32_MAX boundary */
    zassert_true(Keylist_Data_Add(list, UINT32_MAX - 1, &value) >= 0, NULL);
    zassert_equal(
        Keylist_Next_Empty_Key(list, UINT32_MAX - 2), UINT32_MAX, NULL);
    Keylist_Delete(list);
}

/* test geometric growth and hysteresis shrinking of the backing array */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(keylist_tests, testKeyListGeometricGrowth)
#else
static void testKeyListGeometricGrowth(void)
#endif
{
    OS_Keylist list;
    KEY key;
    int values[1024];
    int *data;
    int i;

    list = Keylist_Create();
    zassert_not_null(list, NULL);
    zassert_equal(list->size, 8, NULL);

    for (i = 0; i < 1024; i++) {
        values[i] = i + 100;
        key = Keylist_Next_Empty_Key(list, 1);
        zassert_equal(key, (KEY)(i + 1), NULL);
        zassert_true(Keylist_Data_Add(list, key, &values[i]) >= 0, NULL);
    }
    zassert_equal(Keylist_Count(list), 1024, NULL);
    zassert_equal(list->size, 1024, NULL);

    /* Shrink with hysteresis: deleting down to > size/4 keeps capacity at 1024
     */
    for (i = 0; i < 767; i++) {
        data = Keylist_Data_Pop(list);
        zassert_not_null(data, NULL);
    }
    zassert_equal(Keylist_Count(list), 257, NULL);
    zassert_equal(list->size, 1024, NULL);

    /* Crossing count <= size/4 shrinks capacity by half */
    data = Keylist_Data_Pop(list);
    zassert_not_null(data, NULL);
    zassert_equal(Keylist_Count(list), 256, NULL);
    zassert_equal(list->size, 512, NULL);

    /* Drain completely and verify capacity returns to minimum */
    while (Keylist_Count(list) > 0) {
        data = Keylist_Data_Pop(list);
        zassert_not_null(data, NULL);
    }
    zassert_equal(list->size, 8, NULL);

    Keylist_Delete(list);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(keylist_tests, testKeyListDataSet)
#else
static void testKeyListDataSet(void)
#endif
{
    OS_Keylist list;
    char *data1 = "Joshua";
    char *data2 = "Anna";
    char *data3 = "Mary";
    char *updated = "Updated";
    char *data;
    int index;

    /* NULL list must return -1 */
    zassert_equal(Keylist_Data_Set(NULL, 1, updated), -1, NULL);

    list = Keylist_Create();
    zassert_not_null(list, NULL);

    /* empty list must return -1 */
    zassert_equal(Keylist_Data_Set(list, 1, updated), -1, NULL);

    zassert_equal(Keylist_Data_Add(list, 10, data1), 0, NULL);
    zassert_equal(Keylist_Data_Add(list, 30, data3), 1, NULL);

    /* missing keys before, between, and after existing keys must return -1 */
    zassert_equal(Keylist_Data_Set(list, 5, updated), -1, NULL);
    zassert_equal(Keylist_Data_Set(list, 20, updated), -1, NULL);
    zassert_equal(Keylist_Data_Set(list, 40, updated), -1, NULL);
    zassert_equal(Keylist_Count(list), 2, NULL);

    /* existing keys are updated in place and return their index */
    index = Keylist_Data_Set(list, 10, data2);
    zassert_equal(index, 0, NULL);
    data = Keylist_Data(list, 10);
    zassert_equal(data, data2, NULL);

    index = Keylist_Data_Set(list, 30, updated);
    zassert_equal(index, 1, NULL);
    data = Keylist_Data(list, 30);
    zassert_equal(data, updated, NULL);

    Keylist_Delete(list);
}

/* test the encode and decode macros */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(keylist_tests, testKeySample)
#else
static void testKeySample(void)
#endif
{
    int type, id;
    int type_list[] = { 0, 1, KEY_TYPE_MAX / 2, KEY_TYPE_MAX - 1, -1 };
    int id_list[] = { 0, 1, KEY_ID_MAX / 2, KEY_ID_MAX - 1, -1 };
    int type_index = 0;
    int id_index = 0;
    int decoded_type, decoded_id;
    KEY key;

    while (type_list[type_index] != -1) {
        while (id_list[id_index] != -1) {
            type = type_list[type_index];
            id = id_list[id_index];
            key = KEY_ENCODE(type, id);
            decoded_type = KEY_DECODE_TYPE(key);
            decoded_id = KEY_DECODE_ID(key);
            zassert_equal(decoded_type, type, NULL);
            zassert_equal(decoded_id, id, NULL);
            if (id == (KEY_ID_MAX - 1)) {
                zassert_true(KEY_LAST(key), NULL);
            } else {
                zassert_false(KEY_LAST(key), NULL);
            }
            id_index++;
        }
        id_index = 0;
        type_index++;
    }

    return;
}
/**
 * @}
 */

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST_SUITE(keylist_tests, NULL, NULL, NULL, NULL, NULL);
#else
void test_main(void)
{
    ztest_test_suite(
        keylist_tests, ztest_unit_test(testKeyListFIFO),
        ztest_unit_test(testKeyListFILO), ztest_unit_test(testKeyListDataKey),
        ztest_unit_test(testKeyListDataIndex),
        ztest_unit_test(testKeyListLarge),
        ztest_unit_test(testKeyListNextEmptyKey),
        ztest_unit_test(testKeyListGeometricGrowth),
        ztest_unit_test(testKeyListDataSet), ztest_unit_test(testKeySample));

    ztest_run_test_suite(keylist_tests);
}
#endif
