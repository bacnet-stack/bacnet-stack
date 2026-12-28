/**
 * @file
 * @brief test BACnet Device object APIs
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2004
 * @copyright SPDX-License-Identifier: MIT
 */
#include <zephyr/ztest.h>
#include <string.h>
#include <bacnet/bacapp.h>
#include <bacnet/bacdcode.h>
#include <bacnet/basic/object/device.h>
#include <bacnet/basic/object/av.h>
#include <bacnet/basic/object/ao.h>
#if (BACNET_PROTOCOL_REVISION >= 14)
#include <bacnet/basic/object/channel.h>
#endif
#include <bacnet/basic/object/bacfile.h>
#include <bacnet/basic/object/loop.h>
#include <bacnet/basic/object/netport.h>
#include <bacnet/create_object.h>
#include <bacnet/basic/service/h_apdu.h>
#if defined(BACDL_MSTP)
#include <bacnet/datalink/dlmstp.h>
#endif
#include <bacnet/bactext.h>
#include <datetime_local.h>
#include <bacnet/proplist.h>

/**
 * @addtogroup bacnet_tests
 * @{
 */
static int32_t Proprietary_Properties[] = { 512, 513, -1 };
static uint8_t Proprietary_Serial_Number[16] = {
    1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16
};

static unsigned Test_Zero_Count(void)
{
    return 0;
}

static uint32_t Test_Create_Stub(uint32_t object_instance)
{
    return object_instance;
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Protocol_Object_Types_Supported)
#else
static void test_Device_Protocol_Object_Types_Supported(void)
#endif
{
    object_functions_t object_table[7] = { 0 };
    const BACNET_OBJECT_TYPE object_types[] = { OBJECT_PROPRIETARY_MIN,
                                                OBJECT_PROPRIETARY_MIN + 1,
                                                OBJECT_PROPRIETARY_MIN +
                                                    MAX_ASHRAE_OBJECT_TYPE,
                                                MAX_ASHRAE_OBJECT_TYPE,
                                                MAX_ASHRAE_OBJECT_TYPE - 1,
                                                OBJECT_DEVICE,
                                                MAX_BACNET_OBJECT_TYPE };
    BACNET_READ_PROPERTY_DATA rpdata = { 0 };
    object_functions_t create_table[6] = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    unsigned i;
    int len;

    Device_Init(NULL);
    for (i = 0; i < ARRAY_SIZE(object_table); i++) {
        object_table[i].Object_Type = object_types[i];
        object_table[i].Object_Count = Device_Count;
    }
    Device_Object_Functions_Init(object_table);
    rpdata.object_type = OBJECT_DEVICE;
    rpdata.object_instance = Device_Object_Instance_Number();
    rpdata.object_property = PROP_PROTOCOL_OBJECT_TYPES_SUPPORTED;
    rpdata.array_index = BACNET_ARRAY_ALL;
    rpdata.application_data = apdu;
    rpdata.application_data_len = sizeof(apdu);
    len = Device_Read_Property_Local(&rpdata);
    zassert_true(len > 0, NULL);
    zassert_equal(bacapp_decode_application_data(apdu, len, &value), len, NULL);
    zassert_equal(value.tag, BACNET_APPLICATION_TAG_BIT_STRING, NULL);
    zassert_equal(
        bitstring_bits_used(&value.type.Bit_String), MAX_ASHRAE_OBJECT_TYPE,
        NULL);
    for (i = 0; i < MAX_ASHRAE_OBJECT_TYPE; i++) {
        zassert_equal(
            bitstring_bit(&value.type.Bit_String, i),
            (i == OBJECT_DEVICE) || (i == MAX_ASHRAE_OBJECT_TYPE - 1),
            "object type %u", i);
    }
    /* object types that can be created are supported even with zero objects */
    create_table[0].Object_Type = OBJECT_ANALOG_VALUE;
    create_table[0].Object_Count = Test_Zero_Count;
    create_table[0].Object_Create = Test_Create_Stub;
    create_table[1].Object_Type = OBJECT_ANALOG_INPUT;
    create_table[1].Object_Count = Test_Zero_Count;
    create_table[2].Object_Type = OBJECT_ANALOG_OUTPUT;
    create_table[2].Object_Create = Test_Create_Stub;
    create_table[3].Object_Type = OBJECT_DEVICE;
    create_table[3].Object_Count = Device_Count;
    create_table[4].Object_Type = OBJECT_PROPRIETARY_MIN;
    create_table[4].Object_Create = Test_Create_Stub;
    create_table[5].Object_Type = MAX_BACNET_OBJECT_TYPE;
    Device_Object_Functions_Init(create_table);
    len = Device_Read_Property_Local(&rpdata);
    zassert_true(len > 0, NULL);
    zassert_equal(bacapp_decode_application_data(apdu, len, &value), len, NULL);
    zassert_equal(value.tag, BACNET_APPLICATION_TAG_BIT_STRING, NULL);
    zassert_equal(
        bitstring_bits_used(&value.type.Bit_String), MAX_ASHRAE_OBJECT_TYPE,
        NULL);
    for (i = 0; i < MAX_ASHRAE_OBJECT_TYPE; i++) {
        zassert_equal(
            bitstring_bit(&value.type.Bit_String, i),
            (i == OBJECT_DEVICE) || (i == OBJECT_ANALOG_VALUE) ||
                (i == OBJECT_ANALOG_OUTPUT),
            "object type %u", i);
    }
    Device_Init(NULL);
}

/**
 * @brief Test implementation that returns the proprietary properties list.
 * @param object_type [in] The BACNET_OBJECT_TYPE of the object instance
 *  to fetch the property list for.
 * @param object_instance [in] The object instance number of the object
 *  to fetch the property list for.
 * @param pPropertyList [out] Pointer to a property list to be
 *  filled with the property list for this object instance.
 * @return True if the object instance is valid and the property list has been
 *  filled in, false if the object instance is not valid or the property list
 *  could not be filled in.
 */
static bool Property_List_Proprietary(
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    const int32_t **property_list)
{
    (void)object_type;
    (void)object_instance;
    *property_list = Proprietary_Properties;
    return true;
}

/**
 * @brief Only successful child object renames change the database revision.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Object_Name_Database_Revision)
#else
static void test_Device_Object_Name_Database_Revision(void)
#endif
{
    BACNET_WRITE_PROPERTY_DATA wpdata = { 0 };
    BACNET_CHARACTER_STRING name;
    BACNET_CHARACTER_STRING actual_name;
    uint32_t revision;
    const uint32_t instance = 123456;

    Device_Init(NULL);
    zassert_equal(Analog_Value_Create(instance), instance, NULL);
    wpdata.object_type = OBJECT_ANALOG_VALUE;
    wpdata.object_instance = instance;
    wpdata.object_property = PROP_OBJECT_NAME;
    wpdata.array_index = BACNET_ARRAY_ALL;
    characterstring_init_ansi(&name, "Renamed child for revision test");
    wpdata.application_data_len =
        encode_application_character_string(wpdata.application_data, &name);
    revision = Device_Database_Revision();
    zassert_true(Device_Write_Property(&wpdata), NULL);
    zassert_equal(Device_Database_Revision(), revision + 1, NULL);
    zassert_true(Analog_Value_Object_Name(instance, &actual_name), NULL);
    zassert_true(characterstring_same(&name, &actual_name), NULL);

    zassert_true(Device_Write_Property(&wpdata), NULL);
    zassert_equal(Device_Database_Revision(), revision + 1, NULL);

    zassert_true(
        Device_Object_Name(Device_Object_Instance_Number(), &name), NULL);
    wpdata.application_data_len =
        encode_application_character_string(wpdata.application_data, &name);
    zassert_false(Device_Write_Property(&wpdata), NULL);
    zassert_equal(wpdata.error_code, ERROR_CODE_DUPLICATE_NAME, NULL);
    zassert_equal(Device_Database_Revision(), revision + 1, NULL);

    characterstring_init_ansi(&name, "");
    wpdata.application_data_len =
        encode_application_character_string(wpdata.application_data, &name);
    zassert_false(Device_Write_Property(&wpdata), NULL);
    zassert_equal(Device_Database_Revision(), revision + 1, NULL);
    zassert_true(Analog_Value_Object_Name(instance, &name), NULL);
    zassert_true(characterstring_same(&name, &actual_name), NULL);
    zassert_true(Analog_Value_Delete(instance), NULL);

    wpdata.object_type = OBJECT_DEVICE;
    wpdata.object_instance = Device_Object_Instance_Number();
    wpdata.array_index = BACNET_ARRAY_ALL;
    characterstring_init_ansi(&name, "Renamed device for revision test");
    wpdata.application_data_len =
        encode_application_character_string(wpdata.application_data, &name);
    revision = Device_Database_Revision();
    zassert_true(Device_Write_Property(&wpdata), NULL);
    zassert_equal(Device_Database_Revision(), revision + 1, NULL);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Write_Property_Range)
#else
static void test_Device_Write_Property_Range(void)
#endif
{
    BACNET_WRITE_PROPERTY_DATA wpdata = { 0 };
    const int16_t utc_offset_good[] = { 0, -60, 300, -1440, 1440 };
    const int16_t utc_offset_bad[] = { -1441, 1441 };
    unsigned i;
    bool status = false;

    Device_Init(NULL);
    Device_Set_Vendor_Identifier(1234);
    apdu_timeout_set(5000);
    apdu_retries_set(5);
    wpdata.object_type = OBJECT_DEVICE;
    wpdata.object_instance = Device_Object_Instance_Number();
    wpdata.array_index = BACNET_ARRAY_ALL;

    wpdata.object_property = PROP_NUMBER_OF_APDU_RETRIES;
    wpdata.application_data_len = bacnet_unsigned_application_encode(
        wpdata.application_data, sizeof(wpdata.application_data),
        UINT8_MAX + 1u);
    status = Device_Write_Property(&wpdata);
    zassert_false(status, NULL);
    zassert_equal(wpdata.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_equal(apdu_retries(), 5, NULL);

    wpdata.object_property = PROP_APDU_TIMEOUT;
    wpdata.application_data_len = bacnet_unsigned_application_encode(
        wpdata.application_data, sizeof(wpdata.application_data),
        UINT16_MAX + 1u);
    status = Device_Write_Property(&wpdata);
    zassert_false(status, NULL);
    zassert_equal(wpdata.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_equal(apdu_timeout(), 5000, NULL);

    wpdata.object_property = PROP_VENDOR_IDENTIFIER;
    wpdata.application_data_len = bacnet_unsigned_application_encode(
        wpdata.application_data, sizeof(wpdata.application_data),
        UINT16_MAX + 1u);
    status = Device_Write_Property(&wpdata);
    zassert_false(status, NULL);
    zassert_equal(wpdata.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_equal(Device_Vendor_Identifier(), 1234, NULL);

    /* UTC_Offset: the clock accepts the write, so it reads back */
    datetime_local_utc_offset_accept_set(true);
    wpdata.object_property = PROP_UTC_OFFSET;
    for (i = 0; i < ARRAY_SIZE(utc_offset_good); i++) {
        wpdata.application_data_len = encode_application_signed(
            wpdata.application_data, utc_offset_good[i]);
        status = Device_Write_Property(&wpdata);
        zassert_true(status, "UTC_Offset=%d", utc_offset_good[i]);
        zassert_equal(Device_UTC_Offset(), utc_offset_good[i], NULL);
    }
    for (i = 0; i < ARRAY_SIZE(utc_offset_bad); i++) {
        wpdata.application_data_len = encode_application_signed(
            wpdata.application_data, utc_offset_bad[i]);
        status = Device_Write_Property(&wpdata);
        zassert_false(status, "UTC_Offset=%d", utc_offset_bad[i]);
        zassert_equal(wpdata.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
        zassert_equal(Device_UTC_Offset(), 1440, NULL);
    }
    /* the clock refuses the write */
    datetime_local_utc_offset_accept_set(false);
    wpdata.application_data_len =
        encode_application_signed(wpdata.application_data, -120);
    status = Device_Write_Property(&wpdata);
    zassert_false(status, NULL);
    zassert_equal(wpdata.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wpdata.error_code, ERROR_CODE_WRITE_ACCESS_DENIED, NULL);
    zassert_equal(Device_UTC_Offset(), 1440, NULL);
    zassert_false(Device_UTC_Offset_Set(-120), NULL);
    datetime_local_utc_offset_accept_set(true);
}

#if defined(BACDL_MSTP)
/**
 * @brief Test that WriteProperty of the MS/TP Max_Info_Frames property
 *  accepts 1 to 255, and rejects the other values without passing them
 *  to the datalink.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Write_Property_Max_Info_Frames_Range)
#else
static void test_Device_Write_Property_Max_Info_Frames_Range(void)
#endif
{
    BACNET_WRITE_PROPERTY_DATA wpdata = { 0 };
    const BACNET_UNSIGNED_INTEGER max_info_frames_good[] = { 1, 2, 255 };
    const BACNET_UNSIGNED_INTEGER max_info_frames_bad[] = { 0, 256, 65536 };
    unsigned i = 0;
    bool status = false;

    Device_Init(NULL);
    wpdata.object_type = OBJECT_DEVICE;
    wpdata.object_instance = Device_Object_Instance_Number();
    wpdata.array_index = BACNET_ARRAY_ALL;
    wpdata.priority = BACNET_NO_PRIORITY;
    wpdata.object_property = PROP_MAX_INFO_FRAMES;

    for (i = 0; i < ARRAY_SIZE(max_info_frames_good); i++) {
        wpdata.application_data_len = encode_application_unsigned(
            wpdata.application_data, max_info_frames_good[i]);
        status = Device_Write_Property(&wpdata);
        zassert_true(
            status, "Max_Info_Frames=%lu",
            (unsigned long)max_info_frames_good[i]);
        zassert_equal(dlmstp_max_info_frames(), max_info_frames_good[i], NULL);
    }
    dlmstp_set_max_info_frames(5);
    for (i = 0; i < ARRAY_SIZE(max_info_frames_bad); i++) {
        wpdata.error_class = ERROR_CLASS_DEVICE;
        wpdata.error_code = ERROR_CODE_SUCCESS;
        wpdata.application_data_len = encode_application_unsigned(
            wpdata.application_data, max_info_frames_bad[i]);
        status = Device_Write_Property(&wpdata);
        zassert_false(
            status, "Max_Info_Frames=%lu",
            (unsigned long)max_info_frames_bad[i]);
        zassert_equal(wpdata.error_class, ERROR_CLASS_PROPERTY, NULL);
        zassert_equal(wpdata.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
        zassert_equal(dlmstp_max_info_frames(), 5, NULL);
    }
}
#endif

#if (BACNET_PROTOCOL_REVISION >= 17)
/**
 * @brief Test that the property lists of a Network Port object are those
 *  of its own instance, whose network type differs from the first port's.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Network_Port_Property_List_Instance)
#else
static void test_Device_Network_Port_Property_List_Instance(void)
#endif
{
    struct special_property_list_t property_list = { 0 };
    const int32_t *required = NULL;
    const int32_t *optional = NULL;
    const int32_t *proprietary = NULL;

    Device_Init(NULL);
    zassert_true(Network_Port_Object_Instance_Number_Set(0, 1), NULL);
    zassert_true(Network_Port_Type_Set(1, PORT_TYPE_BIP), NULL);
    zassert_true(Network_Port_Object_Instance_Number_Set(1, 2), NULL);
    zassert_true(Network_Port_Type_Set(2, PORT_TYPE_MSTP), NULL);

    Device_Objects_Property_List(OBJECT_NETWORK_PORT, 2, &property_list);
    Network_Port_Property_List(2, &required, &optional, &proprietary);
    zassert_equal(property_list.Optional.pList, optional, NULL);
    zassert_true(
        property_list_member(property_list.Optional.pList, PROP_MAX_MASTER),
        NULL);
    zassert_false(
        property_list_member(
            property_list.Optional.pList, PROP_BACNET_IP_UDP_PORT),
        NULL);

    Device_Objects_Property_List(OBJECT_NETWORK_PORT, 1, &property_list);
    zassert_true(
        property_list_member(
            property_list.Optional.pList, PROP_BACNET_IP_UDP_PORT),
        NULL);
    zassert_false(
        property_list_member(property_list.Optional.pList, PROP_MAX_MASTER),
        NULL);
}
#endif

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Write_Property_Empty_Payload)
#else
static void test_Device_Write_Property_Empty_Payload(void)
#endif
{
    BACNET_WRITE_PROPERTY_DATA wpdata = { 0 };
    BACNET_OBJECT_PROPERTY_REFERENCE reference = { 0 };
    const uint32_t instance = 1234;
    bool status = false;

    Device_Init(NULL);
    zassert_equal(Loop_Create(instance), instance, NULL);
    wpdata.object_type = OBJECT_LOOP;
    wpdata.object_instance = instance;
    wpdata.array_index = BACNET_ARRAY_ALL;
    wpdata.application_data_len = 0;

    /* BACnetSetpointReference is a SEQUENCE with only an OPTIONAL member */
    reference.object_identifier.type = OBJECT_ANALOG_VALUE;
    reference.object_identifier.instance = 5;
    reference.property_identifier = PROP_PRESENT_VALUE;
    reference.property_array_index = BACNET_ARRAY_ALL;
    zassert_true(Loop_Setpoint_Reference_Set(instance, &reference), NULL);
    wpdata.object_property = PROP_SETPOINT_REFERENCE;
    status = Device_Write_Property(&wpdata);
    zassert_true(status, NULL);
    zassert_true(Loop_Setpoint_Reference(instance, &reference), NULL);
    zassert_equal(reference.object_identifier.type, OBJECT_NONE, NULL);
    zassert_equal(
        reference.object_identifier.instance, BACNET_MAX_INSTANCE, NULL);

    /* a primitive value requires a tag */
    wpdata.object_property = PROP_SETPOINT;
    status = Device_Write_Property(&wpdata);
    zassert_false(status, NULL);
    zassert_equal(wpdata.error_class, ERROR_CLASS_SERVICES, NULL);
    zassert_equal(wpdata.error_code, ERROR_CODE_INVALID_TAG, NULL);

    /* the classification used by the Device_Write_Property dispatchers */
    zassert_true(
        property_list_empty_write_member(
            OBJECT_LOOP, PROP_SETPOINT_REFERENCE, BACNET_ARRAY_ALL),
        NULL);
    zassert_false(
        property_list_empty_write_member(
            OBJECT_LOOP, PROP_SETPOINT, BACNET_ARRAY_ALL),
        NULL);
    /* a BACnetLIST can be empty */
    zassert_true(
        property_list_empty_write_member(
            OBJECT_DEVICE, PROP_DEVICE_ADDRESS_BINDING, BACNET_ARRAY_ALL),
        NULL);
    /* a whole BACnetARRAY can be empty, but not one array element */
    zassert_true(
        property_list_empty_write_member(
            OBJECT_MULTI_STATE_VALUE, PROP_STATE_TEXT, BACNET_ARRAY_ALL),
        NULL);
    zassert_false(
        property_list_empty_write_member(
            OBJECT_MULTI_STATE_VALUE, PROP_STATE_TEXT, 1),
        NULL);
    zassert_false(
        property_list_empty_write_member(
            OBJECT_MULTI_STATE_VALUE, PROP_PRESENT_VALUE, BACNET_ARRAY_ALL),
        NULL);
    zassert_true(Loop_Delete(instance), NULL);
}

#if (BACNET_PROTOCOL_REVISION >= 14)
/**
 * @brief Link channels C0 -> C1 -> ... -> C(count-1) -> AO(ao_instance)
 */
static void
Channel_Chain_Link(uint32_t chain_base, unsigned count, uint32_t ao_instance)
{
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    unsigned i = 0;

    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = Device_Object_Instance_Number();
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    for (i = 0; i < count; i++) {
        if ((i + 1) < count) {
            member.objectIdentifier.type = OBJECT_CHANNEL;
            member.objectIdentifier.instance = chain_base + i + 1;
        } else {
            member.objectIdentifier.type = OBJECT_ANALOG_OUTPUT;
            member.objectIdentifier.instance = ao_instance;
        }
        zassert_equal(
            Channel_Reference_List_Member_Element_Add(chain_base + i, &member),
            1, NULL);
    }
}

/**
 * @brief Verify that Device_Write_Property() limits the nesting of writes
 *  made by objects to other objects, and recovers afterwards.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Write_Property_Nesting_Limit)
#else
static void test_Device_Write_Property_Nesting_Limit(void)
#endif
{
    const uint32_t chain_base = 5000;
    const uint32_t ao_instance = 5;
    const unsigned long_chain = BACNET_WRITE_PROPERTY_NESTING_MAX + 4;
    unsigned short_chain = 2;
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    unsigned i = 0;
    bool status = false;

    /* One channel plus the analog output is two dispatcher calls.
       A direct analog output write is one call. Keep at most two channels
       when the configured limit accepts that chain. */
    if (BACNET_WRITE_PROPERTY_NESTING_MAX <= 1) {
        short_chain = 0;
    } else if ((BACNET_WRITE_PROPERTY_NESTING_MAX - 1) < short_chain) {
        short_chain = BACNET_WRITE_PROPERTY_NESTING_MAX - 1;
    }

    Device_Init(NULL);
    zassert_equal(Analog_Output_Create(ao_instance), ao_instance, NULL);
    for (i = 0; i < long_chain; i++) {
        zassert_equal(Channel_Create(chain_base + i), chain_base + i, NULL);
    }
    wp_data.object_type = OBJECT_CHANNEL;
    wp_data.object_instance = chain_base;
    wp_data.object_property = PROP_PRESENT_VALUE;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_MAX_PRIORITY;
    value.tag = BACNET_APPLICATION_TAG_CHANNEL_VALUE;
    value.type.Channel_Value.tag = BACNET_APPLICATION_TAG_REAL;
    value.type.Channel_Value.type.Real = 42.0f;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);

    /* a chain deeper than the limit is refused instead of recursing */
    Channel_Chain_Link(chain_base, long_chain, ao_instance);
    status = Device_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_BUSY, NULL);
    zassert_true(Analog_Output_Present_Value(ao_instance) < 1.0f, NULL);
    for (i = 0; i < long_chain; i++) {
        zassert_true(Channel_Delete(chain_base + i), NULL);
    }

    /* The depth count is zero after the refused write.
       A limit of one accepts only a direct analog output write. */
    if (short_chain == 0) {
        wp_data.object_type = OBJECT_ANALOG_OUTPUT;
        wp_data.object_instance = ao_instance;
        value.tag = BACNET_APPLICATION_TAG_REAL;
        value.type.Real = 42.0f;
        wp_data.application_data_len =
            bacapp_encode_application_data(wp_data.application_data, &value);
    } else {
        for (i = 0; i < short_chain; i++) {
            zassert_equal(Channel_Create(chain_base + i), chain_base + i, NULL);
        }
        Channel_Chain_Link(chain_base, short_chain, ao_instance);
    }
    wp_data.error_class = ERROR_CLASS_PROPERTY;
    wp_data.error_code = ERROR_CODE_OTHER;
    status = Device_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_true(Analog_Output_Present_Value(ao_instance) > 41.0f, NULL);
    for (i = 0; i < short_chain; i++) {
        zassert_true(Channel_Delete(chain_base + i), NULL);
    }
    zassert_true(Analog_Output_Delete(ao_instance), NULL);
}
#endif

/**
 * @brief WriteProperty handler for this objects proprietary properties.
 * For the given WriteProperty data, the application_data is loaded
 * or the error code and class are set and the return value is false.
 * @param  data - BACNET_WRITE_PROPERTY_DATA data, including
 * requested data and space for the reply, or error response.
 * @return false if an error is loaded, true if no errors
 */
static bool Write_Property_Proprietary(BACNET_WRITE_PROPERTY_DATA *data)
{
    bool status = false;
    int apdu_len = 0;
    uint8_t *apdu = NULL;
    size_t apdu_size = 0;
    BACNET_OCTET_STRING octet_value = { 0 };

    if ((data == NULL) || (data->application_data_len == 0)) {
        return false;
    }
    /* none of our proprietary properties are arrays */
    apdu = data->application_data;
    apdu_size = data->application_data_len;
    switch ((int)data->object_property) {
        case 512:
            apdu_len = bacnet_octet_string_application_decode(
                apdu, apdu_size, &octet_value);
            if (apdu_len > 0) {
                octetstring_copy_value(
                    Proprietary_Serial_Number,
                    sizeof(Proprietary_Serial_Number), &octet_value);
                status = true;
            } else if (apdu_len == 0) {
                data->error_class = ERROR_CLASS_PROPERTY;
                data->error_code = ERROR_CODE_INVALID_DATA_TYPE;
            } else {
                data->error_class = ERROR_CLASS_PROPERTY;
                data->error_code = ERROR_CODE_INVALID_DATA_ENCODING;
            }
            break;
        case 513:
        default:
            data->error_class = ERROR_CLASS_PROPERTY;
            data->error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
            break;
    }

    return status;
}

#if defined(BAC_ROUTING) && defined(INTRINSIC_REPORTING)
static unsigned Intrinsic_Reporting_Calls;
static uint16_t Intrinsic_Reporting_Device_Indexes[MAX_NUM_DEVICES];

static unsigned test_intrinsic_reporting_object_count(void)
{
    return 1;
}

static uint32_t
test_intrinsic_reporting_object_index_to_instance(unsigned index)
{
    return index;
}

static bool test_intrinsic_reporting_object_valid(uint32_t object_instance)
{
    return object_instance == 0;
}

static void test_intrinsic_reporting_callback(uint32_t object_instance)
{
    (void)object_instance;
    if (Intrinsic_Reporting_Calls < MAX_NUM_DEVICES) {
        Intrinsic_Reporting_Device_Indexes[Intrinsic_Reporting_Calls] =
            Routed_Device_Object_Index();
    }
    Intrinsic_Reporting_Calls++;
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Local_Reporting_Routing)
#else
static void test_Device_Local_Reporting_Routing(void)
#endif
{
    object_functions_t object_table[2] = { 0 };
    BACNET_CHARACTER_STRING object_name = { 0 };

    object_table[0].Object_Type = OBJECT_DEVICE;
    object_table[0].Object_Count = test_intrinsic_reporting_object_count;
    object_table[0].Object_Index_To_Instance =
        test_intrinsic_reporting_object_index_to_instance;
    object_table[0].Object_Valid_Instance =
        test_intrinsic_reporting_object_valid;
    object_table[0].Object_Intrinsic_Reporting =
        test_intrinsic_reporting_callback;
    object_table[1].Object_Type = MAX_BACNET_OBJECT_TYPE;

    Device_Init(object_table);
    Intrinsic_Reporting_Calls = 0;
    zassert_equal(Get_Num_Managed_Devices(), 0, NULL);
    Device_local_reporting();
    zassert_equal(Intrinsic_Reporting_Calls, 1, NULL);
    zassert_equal(Intrinsic_Reporting_Device_Indexes[0], 0, NULL);

    Routing_Device_Init(1000);
    zassert_true(characterstring_init_ansi(&object_name, "Routed 1001"), NULL);
    zassert_equal(Add_Routed_Device(1001, &object_name, "Virtual"), 1, NULL);
    zassert_true(characterstring_init_ansi(&object_name, "Routed 1002"), NULL);
    zassert_equal(Add_Routed_Device(1002, &object_name, "Virtual"), 2, NULL);
    zassert_true(Set_Routed_Device_Object_Index(1), NULL);
    Intrinsic_Reporting_Calls = 0;
    Device_local_reporting();
    zassert_equal(Intrinsic_Reporting_Calls, 3, NULL);
    zassert_equal(Intrinsic_Reporting_Device_Indexes[0], 0, NULL);
    zassert_equal(Intrinsic_Reporting_Device_Indexes[1], 1, NULL);
    zassert_equal(Intrinsic_Reporting_Device_Indexes[2], 2, NULL);
    zassert_equal(Routed_Device_Object_Index(), 1, NULL);
}
#endif

#if defined(BAC_ROUTING)
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Routed_Device_Object_Name_Database_Revision)
#else
static void test_Routed_Device_Object_Name_Database_Revision(void)
#endif
{
    BACNET_WRITE_PROPERTY_DATA wpdata = { 0 };
    BACNET_CHARACTER_STRING name;
    const uint32_t instance = 123456;

    Device_Init(NULL);
    Routing_Device_Init(1000);
    characterstring_init_ansi(&name, "Revision test virtual device");
    zassert_equal(Add_Routed_Device(1001, &name, "Virtual"), 1, NULL);
    zassert_equal(Analog_Value_Create(instance), instance, NULL);
    zassert_true(Set_Routed_Device_Object_Index(0), NULL);
    Device_Set_Database_Revision(10);
    zassert_true(Set_Routed_Device_Object_Index(1), NULL);
    Device_Set_Database_Revision(20);
    wpdata.object_type = OBJECT_ANALOG_VALUE;
    wpdata.object_instance = instance;
    wpdata.object_property = PROP_OBJECT_NAME;
    wpdata.array_index = BACNET_ARRAY_ALL;
    characterstring_init_ansi(&name, "Renamed routed child for revision test");
    wpdata.application_data_len =
        encode_application_character_string(wpdata.application_data, &name);
    zassert_true(Device_Write_Property(&wpdata), NULL);
    zassert_equal(Device_Database_Revision(), 21, NULL);
    zassert_true(Device_Write_Property(&wpdata), NULL);
    zassert_equal(Device_Database_Revision(), 21, NULL);

    wpdata.object_type = OBJECT_DEVICE;
    wpdata.object_instance = Device_Object_Instance_Number();
    characterstring_init_ansi(&name, "Renamed virtual device");
    wpdata.application_data_len =
        encode_application_character_string(wpdata.application_data, &name);
    zassert_true(Device_Write_Property(&wpdata), NULL);
    zassert_equal(Device_Database_Revision(), 22, NULL);

    zassert_true(Set_Routed_Device_Object_Index(0), NULL);
    zassert_equal(Device_Database_Revision(), 10, NULL);
    zassert_true(Set_Routed_Device_Object_Index(1), NULL);
    zassert_true(Analog_Value_Delete(instance), NULL);
    zassert_true(Set_Routed_Device_Object_Index(0), NULL);
}

/**
 * @brief Verify routed virtual devices still do not expose DCC.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Routed_Device_DCC_Remains_Blocked)
#else
static void test_Routed_Device_DCC_Remains_Blocked(void)
#endif
{
    BACNET_CHARACTER_STRING object_name = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    uint16_t device_index = 0;
    int len = 0;
    bool status = false;

    Device_Init(NULL);
    Routing_Device_Init(1000);
    status = characterstring_init_ansi(&object_name, "Virtual Device");
    zassert_true(status, NULL);
    device_index = Add_Routed_Device(1001, &object_name, "Virtual Device");
    zassert_equal(device_index, 1, NULL);

    status = Set_Routed_Device_Object_Index(0);
    zassert_true(status, NULL);
    len = Routed_Device_Service_Approval(
        SERVICE_SUPPORTED_DEVICE_COMMUNICATION_CONTROL, 0, NULL, 0);
    zassert_equal(len, 0, NULL);

    status = Set_Routed_Device_Object_Index(device_index);
    zassert_true(status, NULL);
    len = Routed_Device_Service_Approval(
        SERVICE_SUPPORTED_DEVICE_COMMUNICATION_CONTROL, 0, NULL, 0);
    zassert_not_equal(len, 0, NULL);

    len = Routed_Device_Service_Approval(
        SERVICE_SUPPORTED_DEVICE_COMMUNICATION_CONTROL, 0, apdu, 1);
    zassert_true(len > 0, NULL);
    status = Set_Routed_Device_Object_Index(0);
    zassert_true(status, NULL);
}
#endif

/**
 * @brief ReadProperty handler for this objects proprietary properties.
 * For the given ReadProperty data, the application_data is loaded
 * or the error code and class are set and the return value is
 * BACNET_STATUS_ERROR.
 * @param  data - BACNET_READ_PROPERTY_DATA data, including
 * requested data and space for the reply, or error response.
 * @return number of bytes in the reply 0..N, or BACNET_STATUS_ERROR
 */
static int Read_Property_Proprietary(BACNET_READ_PROPERTY_DATA *data)
{
    int apdu_len = 0;
    uint8_t *apdu = NULL;
    size_t apdu_size = 0;
    BACNET_OCTET_STRING octet_value = { 0 };
    BACNET_UNSIGNED_INTEGER unsigned_value = 42;

    if ((data == NULL) || (data->application_data == NULL) ||
        (data->application_data_len == 0)) {
        return 0;
    }
    /* none of our proprietary properties are arrays */
    if (data->array_index != BACNET_ARRAY_ALL) {
        data->error_class = ERROR_CLASS_PROPERTY;
        data->error_code = ERROR_CODE_PROPERTY_IS_NOT_AN_ARRAY;
        return BACNET_STATUS_ERROR;
    }
    apdu = data->application_data;
    apdu_size = data->application_data_len;
    switch ((int)data->object_property) {
        case 512:
            octetstring_init(
                &octet_value, Proprietary_Serial_Number,
                sizeof(Proprietary_Serial_Number));
            apdu_len = bacnet_octet_string_application_encode(
                apdu, apdu_size, &octet_value);
            break;
        case 513:
            apdu_len = bacnet_unsigned_application_encode(
                apdu, apdu_size, unsigned_value);
            break;
        default:
            data->error_class = ERROR_CLASS_PROPERTY;
            data->error_code = ERROR_CODE_UNKNOWN_PROPERTY;
            apdu_len = BACNET_STATUS_ERROR;
            break;
    }

    return apdu_len;
}

/**
 * @brief Test ReadProperty API
 */
static void test_Device_Data_Sharing(void)
{
    uint8_t apdu[MAX_APDU] = { 0 };
    int len = 0;
    int test_len = 0;
    BACNET_READ_PROPERTY_DATA rpdata = { 0 };
    BACNET_WRITE_PROPERTY_DATA wpdata = { 0 };
    /* for decode value data */
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    struct special_property_list_t property_list = { 0 };
    const int32_t *pRequired = NULL;
    const int32_t *pOptional = NULL;
    const int32_t *pProprietary = NULL;
    unsigned count = 0;
    bool status = false;

    Device_Init(NULL);
    count = Device_Count();
    zassert_true(count > 0, NULL);

    /* add some proprietary properties */
    Device_Property_List_Proprietary_Callback_Set(Property_List_Proprietary);
    Device_Read_Property_Proprietary_Callback_Set(Read_Property_Proprietary);
    Device_Write_Property_Proprietary_Callback_Set(Write_Property_Proprietary);
    /* configure for ReadProperty test */
    rpdata.application_data = &apdu[0];
    rpdata.application_data_len = sizeof(apdu);
    rpdata.object_type = OBJECT_DEVICE;
    rpdata.object_instance = Device_Index_To_Instance(0);
    /* get the property lists */
    Device_Objects_Property_List(
        OBJECT_DEVICE, rpdata.object_instance, &property_list);
    pRequired = property_list.Required.pList;
    pOptional = property_list.Optional.pList;
    pProprietary = property_list.Proprietary.pList;
    /* test the ReadProperty and WriteProperty handling for every property */
    while ((*pRequired) != -1) {
        rpdata.object_property = *pRequired;
        rpdata.array_index = BACNET_ARRAY_ALL;
        len = Device_Read_Property(&rpdata);
        zassert_not_equal(
            len, BACNET_STATUS_ERROR,
            "property '%s': failed to ReadProperty!\n",
            bactext_property_name(rpdata.object_property));
        if (len > 0) {
            test_len = bacapp_decode_known_property(
                rpdata.application_data, (uint8_t)rpdata.application_data_len,
                &value, rpdata.object_type, rpdata.object_property);
            if ((test_len < len) && (rpdata.array_index == BACNET_ARRAY_ALL)) {
                /* this is one element of an array - assume it is accurate */
                len = test_len;
            }
            zassert_equal(
                test_len, len, "property '%s': ReadProperty decode failure!\n",
                bactext_property_name(rpdata.object_property));
            /* check WriteProperty properties */
            wpdata.object_type = rpdata.object_type;
            wpdata.object_instance = rpdata.object_instance;
            wpdata.object_property = rpdata.object_property;
            wpdata.array_index = rpdata.array_index;
            memcpy(&wpdata.application_data, rpdata.application_data, MAX_APDU);
            wpdata.application_data_len = len;
            wpdata.error_code = ERROR_CODE_SUCCESS;
            status = Device_Write_Property(&wpdata);
            if (!status) {
                /* verify WriteProperty property is known */
                zassert_not_equal(
                    wpdata.error_code, ERROR_CODE_UNKNOWN_PROPERTY,
                    "property '%s': WriteProperty Unknown!\n",
                    bactext_property_name(rpdata.object_property));
            }
        }
        pRequired++;
    }
    while ((*pOptional) != -1) {
        rpdata.object_property = *pOptional;
        rpdata.array_index = BACNET_ARRAY_ALL;
        len = Device_Read_Property(&rpdata);
        zassert_not_equal(
            len, BACNET_STATUS_ERROR,
            "property '%s': failed to ReadProperty!\n",
            bactext_property_name(rpdata.object_property));
        if (len > 0) {
            test_len = bacapp_decode_known_property(
                rpdata.application_data, (uint8_t)rpdata.application_data_len,
                &value, rpdata.object_type, rpdata.object_property);
            zassert_equal(
                test_len, len, "property '%s': ReadProperty decode failure!\n",
                bactext_property_name(rpdata.object_property));
            /* check WriteProperty properties */
            wpdata.object_type = rpdata.object_type;
            wpdata.object_instance = rpdata.object_instance;
            wpdata.object_property = rpdata.object_property;
            wpdata.array_index = rpdata.array_index;
            memcpy(&wpdata.application_data, rpdata.application_data, MAX_APDU);
            wpdata.application_data_len = len;
            wpdata.error_code = ERROR_CODE_SUCCESS;
            status = Device_Write_Property(&wpdata);
            if (!status) {
                /* verify WriteProperty property is known */
                zassert_not_equal(
                    wpdata.error_code, ERROR_CODE_UNKNOWN_PROPERTY,
                    "property '%s': WriteProperty Unknown!\n",
                    bactext_property_name(rpdata.object_property));
            }
        }
        pOptional++;
    }
    while ((*pProprietary) != -1) {
        rpdata.object_property = *pProprietary;
        rpdata.array_index = BACNET_ARRAY_ALL;
        len = Device_Read_Property(&rpdata);
        zassert_not_equal(
            len, BACNET_STATUS_ERROR,
            "property '%s': failed to ReadProperty!\n",
            bactext_property_name(rpdata.object_property));
        if (len > 0) {
            test_len = bacapp_decode_known_property(
                rpdata.application_data, (uint8_t)rpdata.application_data_len,
                &value, rpdata.object_type, rpdata.object_property);
            zassert_equal(
                test_len, len, "property '%s': ReadProperty decode failure!\n",
                bactext_property_name(rpdata.object_property));
            /* check WriteProperty properties */
            wpdata.object_type = rpdata.object_type;
            wpdata.object_instance = rpdata.object_instance;
            wpdata.object_property = rpdata.object_property;
            wpdata.array_index = rpdata.array_index;
            memcpy(&wpdata.application_data, rpdata.application_data, MAX_APDU);
            wpdata.application_data_len = len;
            wpdata.error_code = ERROR_CODE_SUCCESS;
            status = Device_Write_Property(&wpdata);
            if (!status) {
                /* verify WriteProperty property is known */
                zassert_not_equal(
                    wpdata.error_code, ERROR_CODE_UNKNOWN_PROPERTY,
                    "property '%s': WriteProperty Unknown!\n",
                    bactext_property_name(rpdata.object_property));
            }
        }
        pProprietary++;
    }
}

/**
 * @brief Test basic API
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, testDevice)
#else
static void testDevice(void)
#endif
{
    bool status = false;
    const char *name = "Patricia";
    BACNET_REINITIALIZE_DEVICE_DATA rd_data;
    unsigned i, count, writable;
    BACNET_OBJECT_TYPE object_type;
    uint32_t object_instance;
    const int32_t *properties;
    struct special_property_list_t property_list;

    Device_Init(NULL);
    count = Device_Count();
    zassert_true(count > 0, NULL);
    status = Device_Set_Object_Instance_Number(0);
    zassert_equal(Device_Object_Instance_Number(), 0, NULL);
    zassert_true(status, NULL);
    status = Device_Set_Object_Instance_Number(BACNET_MAX_INSTANCE);
    zassert_equal(Device_Object_Instance_Number(), BACNET_MAX_INSTANCE, NULL);
    zassert_true(status, NULL);
    status = Device_Set_Object_Instance_Number(BACNET_MAX_INSTANCE / 2);
    zassert_equal(
        Device_Object_Instance_Number(), (BACNET_MAX_INSTANCE / 2), NULL);
    zassert_true(status, NULL);
    status = Device_Set_Object_Instance_Number(BACNET_MAX_INSTANCE + 1);
    zassert_not_equal(
        Device_Object_Instance_Number(), (BACNET_MAX_INSTANCE + 1), NULL);
    zassert_false(status, NULL);

    Device_Set_System_Status(STATUS_NON_OPERATIONAL, true);
    zassert_equal(Device_System_Status(), STATUS_NON_OPERATIONAL, NULL);

    zassert_equal(Device_Vendor_Identifier(), BACNET_VENDOR_ID, NULL);

    Device_Set_Model_Name(name, strlen(name));
    zassert_equal(strcmp(Device_Model_Name(), name), 0, NULL);

    /* Reinitialize with no device password */
    rd_data.error_class = ERROR_CLASS_DEVICE;
    rd_data.error_code = ERROR_CODE_SUCCESS;
    rd_data.state = BACNET_REINIT_COLDSTART;
    characterstring_init_ansi(&rd_data.password, NULL);
    status = Device_Reinitialize_Password_Set(NULL);
    status = Device_Reinitialize(&rd_data);
    zassert_true(status, NULL);
    zassert_equal(
        rd_data.error_class, ERROR_CLASS_DEVICE, "error-class=%s",
        bactext_error_class_name(rd_data.error_class));
    zassert_equal(
        rd_data.error_code, ERROR_CODE_SUCCESS, "error-code=%s",
        bactext_error_code_name(rd_data.error_code));
    /* Reinitialize with device valid password, service no password */
    status = Device_Reinitialize_Password_Set("valid");
    zassert_true(status, NULL);
    status = characterstring_init_ansi(&rd_data.password, NULL);
    zassert_true(status, NULL);
    status = Device_Reinitialize(&rd_data);
    zassert_false(status, NULL);
    zassert_equal(
        rd_data.error_class, ERROR_CLASS_SECURITY, "error-class=%s",
        bactext_error_class_name(rd_data.error_class));
    zassert_equal(
        rd_data.error_code, ERROR_CODE_PASSWORD_FAILURE, "error-code=%s",
        bactext_error_code_name(rd_data.error_code));
    /* Reinitialize with device valid password, service invalid password */
    status = characterstring_init_ansi(&rd_data.password, "invalid");
    zassert_true(status, NULL);
    status = Device_Reinitialize(&rd_data);
    zassert_false(status, NULL);
    zassert_equal(
        rd_data.error_class, ERROR_CLASS_SECURITY, "error-class=%s",
        bactext_error_class_name(rd_data.error_class));
    zassert_equal(
        rd_data.error_code, ERROR_CODE_PASSWORD_FAILURE, "error-code=%s",
        bactext_error_code_name(rd_data.error_code));
    /* Reinitialize with device valid password, service valid password */
    characterstring_init_ansi(&rd_data.password, "valid");
    status = Device_Reinitialize(&rd_data);
    zassert_true(status, NULL);
    /* Reinitialize with device valid password, service too long password */
    characterstring_init_ansi(&rd_data.password, "abcdefghijklmnopqrstuvwxyz");
    status = Device_Reinitialize(&rd_data);
    zassert_false(status, NULL);
    zassert_equal(
        rd_data.error_class, ERROR_CLASS_SERVICES, "error-class=%s",
        bactext_error_class_name(rd_data.error_class));
    zassert_equal(
        rd_data.error_code, ERROR_CODE_PARAMETER_OUT_OF_RANGE, "error-code=%s",
        bactext_error_code_name(rd_data.error_code));
    /* Reinitialize with device no password, unsupported state */
    status = Device_Reinitialize_Password_Set(NULL);
    zassert_true(status, NULL);
    rd_data.state = BACNET_REINIT_MAX;
    status = Device_Reinitialize(&rd_data);
    zassert_false(status, NULL);
    zassert_equal(
        rd_data.error_class, ERROR_CLASS_SERVICES, "error-class=%s",
        bactext_error_class_name(rd_data.error_class));
    zassert_equal(
        rd_data.error_code, ERROR_CODE_PARAMETER_OUT_OF_RANGE, "error-code=%s",
        bactext_error_code_name(rd_data.error_code));

    count = Device_Object_List_Count();
    for (i = 1; i <= count; i++) {
        bool valid = false;

        valid =
            Device_Object_List_Identifier(i, &object_type, &object_instance);
        zassert_true(valid, "object-list[%u] is not valid", i);
        valid = Device_Valid_Object_Id(object_type, object_instance);
        zassert_true(valid, NULL);
        Device_Objects_Writable_Property_List(
            object_type, object_instance, &properties);
        zassert_not_null(properties, NULL);
        writable = property_list_count(properties);
        zassert_true(
            writable > 0, "%s-%u has no writable properties",
            bactext_object_type_name(object_type), object_instance);
        Device_Objects_Property_List(
            object_type, object_instance, &property_list);
        zassert_true(property_list.Required.count > 0, NULL);
    }

    return;
}

#if defined(BAC_ROUTING)
static void test_Routed_Device_Reinitialize_Unsupported_State(
    BACNET_REINITIALIZED_STATE state)
{
    bool status = false;
    BACNET_REINITIALIZE_DEVICE_DATA rd_data = { 0 };

    Device_Reinitialize_State_Set(BACNET_REINIT_IDLE);
    Device_Reinitialize_Password_Set(NULL);
    rd_data.error_class = ERROR_CLASS_DEVICE;
    rd_data.error_code = ERROR_CODE_SUCCESS;
    rd_data.state = state;
    characterstring_init_ansi(&rd_data.password, NULL);

    status = Device_Reinitialize(&rd_data);
    zassert_false(status, NULL);
    zassert_equal(
        rd_data.error_class, ERROR_CLASS_SERVICES, "error-class=%s",
        bactext_error_class_name(rd_data.error_class));
    zassert_equal(
        rd_data.error_code, ERROR_CODE_OPTIONAL_FUNCTIONALITY_NOT_SUPPORTED,
        "error-code=%s", bactext_error_code_name(rd_data.error_code));
    zassert_equal(Device_Reinitialized_State(), BACNET_REINIT_IDLE, NULL);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Routed_Device_Reinitialize)
#else
static void test_Routed_Device_Reinitialize(void)
#endif
{
    bool status = false;
    BACNET_CHARACTER_STRING object_name = { 0 };
    BACNET_REINITIALIZE_DEVICE_DATA rd_data = { 0 };

    Device_Init(NULL);
    Routing_Device_Init(100);
    characterstring_init_ansi(&object_name, "VirtualDevice");
    zassert_equal(Add_Routed_Device(101, &object_name, "Virtual"), 1, NULL);

    status = Set_Routed_Device_Object_Index(0);
    zassert_true(status, NULL);
    zassert_equal(
        Routed_Device_Service_Approval(
            SERVICE_SUPPORTED_REINITIALIZE_DEVICE, 0, NULL, 0),
        0, NULL);
    zassert_equal(
        Routed_Device_Service_Approval(
            SERVICE_SUPPORTED_DEVICE_COMMUNICATION_CONTROL, 0, NULL, 0),
        0, NULL);
    Device_Reinitialize_State_Set(BACNET_REINIT_IDLE);
    Device_Reinitialize_Password_Set(NULL);
    rd_data.error_class = ERROR_CLASS_DEVICE;
    rd_data.error_code = ERROR_CODE_SUCCESS;
    rd_data.state = BACNET_REINIT_COLDSTART;
    characterstring_init_ansi(&rd_data.password, NULL);
    status = Device_Reinitialize(&rd_data);
    zassert_true(status, NULL);
    zassert_equal(Device_Reinitialized_State(), BACNET_REINIT_COLDSTART, NULL);

    status = Set_Routed_Device_Object_Index(1);
    zassert_true(status, NULL);
    zassert_equal(
        Routed_Device_Service_Approval(
            SERVICE_SUPPORTED_REINITIALIZE_DEVICE, 0, NULL, 0),
        0, NULL);
    zassert_not_equal(
        Routed_Device_Service_Approval(
            SERVICE_SUPPORTED_DEVICE_COMMUNICATION_CONTROL, 0, NULL, 0),
        0, NULL);
    test_Routed_Device_Reinitialize_Unsupported_State(BACNET_REINIT_COLDSTART);
    test_Routed_Device_Reinitialize_Unsupported_State(BACNET_REINIT_WARMSTART);
    test_Routed_Device_Reinitialize_Unsupported_State(
        BACNET_REINIT_ACTIVATE_CHANGES);
}

/**
 * @brief Verify ReadProperty of a routed Device answers as that Device
 *  and rejects the instance of any other Device in the routing table
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Routed_Device_Read_Property_Instance)
#else
static void test_Routed_Device_Read_Property_Instance(void)
#endif
{
    BACNET_CHARACTER_STRING object_name = { 0 };
    BACNET_OBJECT_ID object_id = { 0 };
    BACNET_READ_PROPERTY_DATA rpdata = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    uint16_t routed_index = 0;
    uint32_t gateway_instance = 260001;
    uint32_t routed_instance = 260002;
    uint32_t other_instance = 260003;
    int len = 0;
    bool status = false;

    Device_Init(NULL);
    Routing_Device_Init(gateway_instance);
    characterstring_init_ansi(&object_name, "Routed Device 2");
    routed_index = Add_Routed_Device(routed_instance, &object_name, "2");
    zassert_equal(routed_index, 1, NULL);
    characterstring_init_ansi(&object_name, "Routed Device 3");
    zassert_equal(
        Add_Routed_Device(other_instance, &object_name, "3"), 2, NULL);
    status = Set_Routed_Device_Object_Index(routed_index);
    zassert_true(status, NULL);

    rpdata.application_data = apdu;
    rpdata.application_data_len = sizeof(apdu);
    rpdata.array_index = BACNET_ARRAY_ALL;
    rpdata.object_type = OBJECT_DEVICE;
    rpdata.object_property = PROP_OBJECT_IDENTIFIER;

    /* Object_Identifier is the routed instance, not the gateway instance */
    rpdata.object_instance = routed_instance;
    len = Device_Read_Property(&rpdata);
    zassert_true(len > 0, NULL);
    len = bacnet_object_id_application_decode(
        apdu, len, &object_id.type, &object_id.instance);
    zassert_true(len > 0, NULL);
    zassert_equal(object_id.type, OBJECT_DEVICE, NULL);
    zassert_equal(object_id.instance, routed_instance, NULL);
    zassert_equal(Routed_Device_Object_Index(), routed_index, NULL);

    /* the instance of another Device in the table is an unknown object */
    rpdata.object_property = PROP_OBJECT_NAME;
    rpdata.object_instance = other_instance;
    len = Device_Read_Property(&rpdata);
    zassert_equal(len, BACNET_STATUS_ERROR, NULL);
    zassert_equal(rpdata.error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(rpdata.error_code, ERROR_CODE_UNKNOWN_OBJECT, NULL);
    zassert_equal(Routed_Device_Object_Index(), routed_index, NULL);

    /* the gateway instance is an unknown object for the routed Device */
    rpdata.object_instance = gateway_instance;
    len = Device_Read_Property(&rpdata);
    zassert_equal(len, BACNET_STATUS_ERROR, NULL);
    zassert_equal(rpdata.error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(rpdata.error_code, ERROR_CODE_UNKNOWN_OBJECT, NULL);
    zassert_equal(Routed_Device_Object_Index(), routed_index, NULL);

    /* the addressed Device is still served */
    rpdata.object_instance = routed_instance;
    len = Device_Read_Property(&rpdata);
    zassert_true(len > 0, NULL);
    status = Set_Routed_Device_Object_Index(0);
    zassert_true(status, NULL);
}
#endif

#if defined(BAC_ROUTING)
/**
 * @brief Read a character string property of the current routed Device
 */
static void
routed_read_string(BACNET_PROPERTY_ID property, const char *expected)
{
    BACNET_READ_PROPERTY_DATA rpdata = { 0 };
    BACNET_CHARACTER_STRING value = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    int len;

    rpdata.application_data = apdu;
    rpdata.application_data_len = sizeof(apdu);
    rpdata.array_index = BACNET_ARRAY_ALL;
    rpdata.object_type = OBJECT_DEVICE;
    rpdata.object_instance = Device_Object_Instance_Number();
    rpdata.object_property = property;
    len = Device_Read_Property(&rpdata);
    zassert_true(len > 0, NULL);
    len = bacnet_character_string_application_decode(apdu, len, &value);
    zassert_true(len > 0, NULL);
    zassert_equal(strcmp(characterstring_value(&value), expected), 0, NULL);
}

/**
 * @brief Read an unsigned property of the current routed Device
 */
static BACNET_UNSIGNED_INTEGER routed_read_unsigned(BACNET_PROPERTY_ID property)
{
    BACNET_READ_PROPERTY_DATA rpdata = { 0 };
    BACNET_UNSIGNED_INTEGER value = 0;
    uint8_t apdu[MAX_APDU] = { 0 };
    int len;

    rpdata.application_data = apdu;
    rpdata.application_data_len = sizeof(apdu);
    rpdata.array_index = BACNET_ARRAY_ALL;
    rpdata.object_type = OBJECT_DEVICE;
    rpdata.object_instance = Device_Object_Instance_Number();
    rpdata.object_property = property;
    len = Device_Read_Property(&rpdata);
    zassert_true(len > 0, NULL);
    len = bacnet_unsigned_application_decode(apdu, len, &value);
    zassert_true(len > 0, NULL);

    return value;
}

/**
 * @brief Verify System_Status is independent for gateway and routed Devices.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Routed_Device_System_Status)
#else
static void test_Routed_Device_System_Status(void)
#endif
{
    BACNET_CHARACTER_STRING object_name = { 0 };
    BACNET_WRITE_PROPERTY_DATA wpdata = { 0 };
    BACNET_READ_PROPERTY_DATA rpdata = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    const BACNET_DEVICE_STATUS writable[] = { STATUS_OPERATIONAL,
                                              STATUS_OPERATIONAL_READ_ONLY,
                                              STATUS_NON_OPERATIONAL };
    const BACNET_DEVICE_STATUS rejected[] = { STATUS_DOWNLOAD_REQUIRED,
                                              STATUS_DOWNLOAD_IN_PROGRESS,
                                              STATUS_BACKUP_IN_PROGRESS,
                                              MAX_DEVICE_STATUS };
    unsigned target, current, i;
    int len;

    Device_Init(NULL);
    zassert_equal(Device_Set_System_Status(STATUS_OPERATIONAL, true), 0, NULL);
    Routing_Device_Init(500);
    characterstring_init_ansi(&object_name, "Virtual 501");
    zassert_equal(Add_Routed_Device(501, &object_name, "501"), 1, NULL);
    characterstring_init_ansi(&object_name, "Virtual 502");
    zassert_equal(Add_Routed_Device(502, &object_name, "502"), 2, NULL);
    for (current = 0; current < 3; current++) {
        zassert_true(Set_Routed_Device_Object_Index((int)current), NULL);
        zassert_equal(Device_System_Status(), STATUS_OPERATIONAL, NULL);
    }
    wpdata.object_type = OBJECT_DEVICE;
    wpdata.object_property = PROP_SYSTEM_STATUS;
    wpdata.array_index = BACNET_ARRAY_ALL;
    rpdata.object_type = OBJECT_DEVICE;
    rpdata.object_property = PROP_SYSTEM_STATUS;
    rpdata.array_index = BACNET_ARRAY_ALL;
    rpdata.application_data = apdu;
    rpdata.application_data_len = sizeof(apdu);
    for (target = 0; target < 3; target++) {
        zassert_true(Set_Routed_Device_Object_Index((int)target), NULL);
        wpdata.object_instance = Device_Object_Instance_Number();
        for (i = 0; i < ARRAY_SIZE(writable); i++) {
            wpdata.application_data_len = encode_application_enumerated(
                wpdata.application_data, writable[i]);
            zassert_true(Device_Write_Property(&wpdata), NULL);
            zassert_equal(Device_System_Status(), writable[i], NULL);
        }
        for (i = 0; i < ARRAY_SIZE(rejected); i++) {
            wpdata.application_data_len = encode_application_enumerated(
                wpdata.application_data, rejected[i]);
            zassert_false(Device_Write_Property(&wpdata), NULL);
            zassert_equal(wpdata.error_class, ERROR_CLASS_PROPERTY, NULL);
            zassert_equal(
                wpdata.error_code,
                i == 3 ? ERROR_CODE_VALUE_OUT_OF_RANGE
                       : ERROR_CODE_OPTIONAL_FUNCTIONALITY_NOT_SUPPORTED,
                NULL);
            zassert_equal(Device_System_Status(), STATUS_NON_OPERATIONAL, NULL);
        }
        wpdata.application_data_len =
            encode_application_unsigned(wpdata.application_data, 0);
        zassert_false(Device_Write_Property(&wpdata), NULL);
        zassert_equal(wpdata.error_code, ERROR_CODE_INVALID_DATA_TYPE, NULL);
        for (current = 0; current < 3; current++) {
            zassert_true(Set_Routed_Device_Object_Index((int)current), NULL);
            zassert_equal(
                Device_System_Status(),
                current == target ? STATUS_NON_OPERATIONAL : STATUS_OPERATIONAL,
                NULL);
            rpdata.object_instance = Device_Object_Instance_Number();
            len = Device_Read_Property(&rpdata);
            zassert_true(len > 0, NULL);
            zassert_equal(
                bacapp_decode_application_data(apdu, len, &value), len, NULL);
            zassert_equal(value.tag, BACNET_APPLICATION_TAG_ENUMERATED, NULL);
            zassert_equal(value.type.Enumerated, Device_System_Status(), NULL);
        }
        zassert_true(Set_Routed_Device_Object_Index((int)target), NULL);
        zassert_equal(
            Device_Set_System_Status(STATUS_DOWNLOAD_REQUIRED, true), 0, NULL);
        rpdata.object_instance = Device_Object_Instance_Number();
        len = Device_Read_Property(&rpdata);
        zassert_true(len > 0, NULL);
        zassert_equal(
            bacapp_decode_application_data(apdu, len, &value), len, NULL);
        zassert_equal(value.type.Enumerated, STATUS_DOWNLOAD_REQUIRED, NULL);
        zassert_equal(
            Device_Set_System_Status(STATUS_OPERATIONAL, true), 0, NULL);
    }
}

/**
 * @brief Write a character string property of the current routed Device
 */
static bool routed_write_string(BACNET_PROPERTY_ID property, const char *text)
{
    BACNET_WRITE_PROPERTY_DATA wpdata = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };

    value.tag = BACNET_APPLICATION_TAG_CHARACTER_STRING;
    characterstring_init_ansi(&value.type.Character_String, text);
    wpdata.object_type = OBJECT_DEVICE;
    wpdata.object_instance = Device_Object_Instance_Number();
    wpdata.object_property = property;
    wpdata.array_index = BACNET_ARRAY_ALL;
    wpdata.application_data_len =
        bacapp_encode_application_data(wpdata.application_data, &value);
    return Device_Write_Property(&wpdata);
}

/**
 * @brief Verify the per-Device properties of routed Devices: a set value is
 *  read from that Device only, an unset value reads the global value, and a
 *  written value reads back from the written Device
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Routed_Device_Properties)
#else
static void test_Routed_Device_Properties(void)
#endif
{
    BACNET_CHARACTER_STRING object_name = { 0 };
    uint32_t revision;

    Device_Init(NULL);
    zassert_true(Device_Set_Model_Name("Global", 6), NULL);
    zassert_true(Device_Set_Location("Global Location", 15), NULL);
    zassert_true(Device_Set_Description("server", 6), NULL);
    Device_Set_Vendor_Identifier(260);
    Routing_Device_Init(400);
    characterstring_init_ansi(&object_name, "Routed Device 401");
    zassert_equal(Add_Routed_Device(401, &object_name, "401"), 1, NULL);
    characterstring_init_ansi(&object_name, "Routed Device 402");
    zassert_equal(Add_Routed_Device(402, &object_name, "402"), 2, NULL);

    zassert_true(Set_Routed_Device_Object_Index(1), NULL);
    zassert_true(Routed_Device_Set_Vendor_Name("Routed Vendor", 13), NULL);
    Routed_Device_Set_Vendor_Identifier(236);
    zassert_true(Routed_Device_Set_Model_Name("Model 401", 9), NULL);
    zassert_true(Routed_Device_Set_Firmware_Revision("FW 401", 6), NULL);
    zassert_true(
        Routed_Device_Set_Application_Software_Version("SW 401", 6), NULL);
    zassert_true(Routed_Device_Set_Location("Room 401", 8), NULL);
    zassert_true(Routed_Device_Set_Serial_Number("SN 401", 6), NULL);
    routed_read_string(PROP_VENDOR_NAME, "Routed Vendor");
    zassert_equal(routed_read_unsigned(PROP_VENDOR_IDENTIFIER), 236, NULL);
    zassert_equal(Device_Vendor_Identifier(), 236, NULL);
    routed_read_string(PROP_MODEL_NAME, "Model 401");
    routed_read_string(PROP_FIRMWARE_REVISION, "FW 401");
    routed_read_string(PROP_APPLICATION_SOFTWARE_VERSION, "SW 401");
    routed_read_string(PROP_LOCATION, "Room 401");
    routed_read_string(PROP_SERIAL_NUMBER, "SN 401");

    /* a Device without set values reads the global values */
    zassert_true(Set_Routed_Device_Object_Index(2), NULL);
    routed_read_string(PROP_VENDOR_NAME, BACNET_VENDOR_NAME);
    zassert_equal(routed_read_unsigned(PROP_VENDOR_IDENTIFIER), 260, NULL);
    zassert_equal(Device_Vendor_Identifier(), 260, NULL);
    routed_read_string(PROP_MODEL_NAME, "Global");
    routed_read_string(PROP_LOCATION, "Global Location");
    routed_read_string(PROP_FIRMWARE_REVISION, Device_Firmware_Revision());

    /* a written value reads back from the written Device only */
    zassert_true(routed_write_string(PROP_DESCRIPTION, "Written 402"), NULL);
    routed_read_string(PROP_DESCRIPTION, "Written 402");
    zassert_true(routed_write_string(PROP_MODEL_NAME, "Written 402"), NULL);
    routed_read_string(PROP_MODEL_NAME, "Written 402");
    zassert_equal(strcmp(Device_Description(), "server"), 0, NULL);
    zassert_true(Set_Routed_Device_Object_Index(0), NULL);
    routed_read_string(PROP_MODEL_NAME, "Global");
    routed_read_string(PROP_DESCRIPTION, "server");
    zassert_true(routed_write_string(PROP_DESCRIPTION, "Gateway"), NULL);
    routed_read_string(PROP_DESCRIPTION, "Gateway");
    zassert_true(Set_Routed_Device_Object_Index(1), NULL);
    routed_read_string(PROP_DESCRIPTION, "401");
    routed_read_string(PROP_MODEL_NAME, "Model 401");

    /* the database revision of the current Device is incremented */
    revision = routed_read_unsigned(PROP_DATABASE_REVISION);
    Device_Inc_Database_Revision();
    zassert_equal(
        routed_read_unsigned(PROP_DATABASE_REVISION), revision + 1, NULL);
    zassert_equal(Device_Database_Revision(), revision + 1, NULL);
    Device_Set_Database_Revision(77);
    zassert_equal(routed_read_unsigned(PROP_DATABASE_REVISION), 77, NULL);
    zassert_true(Set_Routed_Device_Object_Index(2), NULL);
    zassert_equal(
        routed_read_unsigned(PROP_DATABASE_REVISION),
        Get_Routed_Device_Object(2)->Database_Revision, NULL);
    zassert_true(Set_Routed_Device_Object_Index(0), NULL);
}
#endif

#if defined(BACNET_BACKUP_RESTORE)
/**
 * @brief Test that internal reads and writes of other objects, such as
 *  object property references, let the backup failure timeout expire
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Backup_Failure_Timeout_Internal_Access)
#else
static void test_Device_Backup_Failure_Timeout_Internal_Access(void)
#endif
{
    const uint32_t config_file = 7;
    BACNET_READ_PROPERTY_DATA rpdata = { 0 };
    BACNET_WRITE_PROPERTY_DATA wpdata = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    bool status = false;
    int len = 0;

    Device_Init(NULL);
    Device_Configuration_File_Set(0, config_file);
    Device_Backup_Failure_Timeout_Set(1);
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_PERFORMING_A_BACKUP);
    Device_Backup_Failure_Timeout_Restart();

    Device_Timer(250);
    rpdata.object_type = OBJECT_DEVICE;
    rpdata.object_instance = Device_Object_Instance_Number();
    rpdata.object_property = PROP_OBJECT_NAME;
    rpdata.array_index = BACNET_ARRAY_ALL;
    rpdata.application_data = apdu;
    rpdata.application_data_len = sizeof(apdu);
    len = Device_Read_Property(&rpdata);
    zassert_true(len > 0, NULL);

    /* a File object that is not a configuration file */
    Device_Timer(250);
    rpdata.object_type = OBJECT_FILE;
    rpdata.object_instance = config_file + 1;
    (void)Device_Read_Property(&rpdata);

    Device_Timer(250);
    wpdata.object_type = OBJECT_DEVICE;
    wpdata.object_instance = Device_Object_Instance_Number();
    wpdata.object_property = PROP_NUMBER_OF_APDU_RETRIES;
    wpdata.array_index = BACNET_ARRAY_ALL;
    wpdata.application_data_len = bacnet_unsigned_application_encode(
        wpdata.application_data, sizeof(wpdata.application_data), 3);
    status = Device_Write_Property(&wpdata);
    zassert_true(status, NULL);
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_BACKUP,
        NULL);

    /* the one second timeout expires despite the internal access */
    Device_Timer(250);
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_BACKUP_FAILURE, NULL);
    Device_Configuration_File_Set(0, 0);
}

/**
 * @brief Test that reading a configuration File object restarts the
 *  backup failure timeout
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Backup_Failure_Timeout_Configuration_File)
#else
static void test_Device_Backup_Failure_Timeout_Configuration_File(void)
#endif
{
    const uint32_t config_file = 7;
    BACNET_READ_PROPERTY_DATA rpdata = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };

    Device_Init(NULL);
    Device_Configuration_File_Set(0, config_file);
    Device_Backup_Failure_Timeout_Set(1);
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_PERFORMING_A_BACKUP);
    Device_Backup_Failure_Timeout_Restart();

    Device_Timer(600);
    rpdata.object_type = OBJECT_FILE;
    rpdata.object_instance = config_file;
    rpdata.object_property = PROP_OBJECT_NAME;
    rpdata.array_index = BACNET_ARRAY_ALL;
    rpdata.application_data = apdu;
    rpdata.application_data_len = sizeof(apdu);
    /* the File object may not exist, but the request still counts */
    (void)Device_Read_Property(&rpdata);
    Device_Timer(600);
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_BACKUP,
        NULL);

    /* without another request the restarted timeout expires */
    Device_Timer(400);
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_BACKUP_FAILURE, NULL);
    Device_Configuration_File_Set(0, 0);
}
#endif

#if defined(BAC_ROUTING) && defined(BACNET_BACKUP_RESTORE)
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Routed_Device_Backup_Restore_Independence)
#else
static void test_Routed_Device_Backup_Restore_Independence(void)
#endif
{
    bool status = false;
    BACNET_CHARACTER_STRING object_name = { 0 };
    BACNET_REINITIALIZE_DEVICE_DATA rd_data = { 0 };

    Device_Init(NULL);
    Routing_Device_Init(200);
    characterstring_init_ansi(&object_name, "VirtualDevice1");
    zassert_equal(Add_Routed_Device(201, &object_name, "Virtual1"), 1, NULL);
    characterstring_init_ansi(&object_name, "VirtualDevice2");
    zassert_equal(Add_Routed_Device(202, &object_name, "Virtual2"), 2, NULL);

    rd_data.error_class = ERROR_CLASS_DEVICE;
    rd_data.error_code = ERROR_CODE_SUCCESS;
    rd_data.state = BACNET_REINIT_STARTRESTORE;
    characterstring_init_ansi(&rd_data.password, NULL);

    Set_Routed_Device_Object_Index(1);
    Device_Reinitialize_Password_Set(NULL);
    status = Device_Reinitialize(&rd_data);
    zassert_true(status, NULL);
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_RESTORE,
        NULL);

    rd_data.error_class = ERROR_CLASS_DEVICE;
    rd_data.error_code = ERROR_CODE_SUCCESS;
    status = Device_Reinitialize(&rd_data);
    zassert_false(status, NULL);
    zassert_equal(rd_data.error_class, ERROR_CLASS_DEVICE, NULL);
    zassert_equal(
        rd_data.error_code, ERROR_CODE_CONFIGURATION_IN_PROGRESS, NULL);

    Set_Routed_Device_Object_Index(0);
    zassert_equal(Device_Backup_And_Restore_State(), BACKUP_STATE_IDLE, NULL);
    Set_Routed_Device_Object_Index(2);
    Device_Reinitialize_Password_Set(NULL);
    zassert_equal(Device_Backup_And_Restore_State(), BACKUP_STATE_IDLE, NULL);
    status = Device_Reinitialize(&rd_data);
    zassert_true(status, NULL);
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_RESTORE,
        NULL);

    Set_Routed_Device_Object_Index(1);
    rd_data.error_class = ERROR_CLASS_DEVICE;
    rd_data.error_code = ERROR_CODE_SUCCESS;
    rd_data.state = BACNET_REINIT_ABORTRESTORE;
    status = Device_Reinitialize(&rd_data);
    zassert_true(status, NULL);
    zassert_equal(Device_Backup_And_Restore_State(), BACKUP_STATE_IDLE, NULL);

    Set_Routed_Device_Object_Index(2);
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_RESTORE,
        NULL);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Routed_Device_Backup_Countdown_Per_Device)
#else
static void test_Routed_Device_Backup_Countdown_Per_Device(void)
#endif
{
    bool status = false;
    BACNET_CHARACTER_STRING object_name = { 0 };

    Device_Init(NULL);
    Routing_Device_Init(300);
    characterstring_init_ansi(&object_name, "VirtualDevice1");
    zassert_equal(Add_Routed_Device(301, &object_name, "Virtual1"), 1, NULL);
    characterstring_init_ansi(&object_name, "VirtualDevice2");
    zassert_equal(Add_Routed_Device(302, &object_name, "Virtual2"), 2, NULL);

    status = Set_Routed_Device_Object_Index(1);
    zassert_true(status, NULL);
    Device_Backup_Failure_Timeout_Set(1);
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_PERFORMING_A_BACKUP);
    Device_Backup_Failure_Timeout_Restart();

    status = Set_Routed_Device_Object_Index(2);
    zassert_true(status, NULL);
    zassert_equal(Device_Backup_And_Restore_State(), BACKUP_STATE_IDLE, NULL);

    status = Set_Routed_Device_Object_Index(1);
    zassert_true(status, NULL);
    Device_Timer(500);
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_BACKUP,
        NULL);

    Device_Timer(500);
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_BACKUP_FAILURE, NULL);

    status = Set_Routed_Device_Object_Index(2);
    zassert_true(status, NULL);
    zassert_equal(Device_Backup_And_Restore_State(), BACKUP_STATE_IDLE, NULL);
}
#endif
/**
 * @}
 */

static bool Test_Create_Approve_Allowed = true;
static uint32_t Test_Create_Approve_Calls = 0;
static uint32_t Test_Uncounted_Create_Calls = 0;

static uint32_t test_uncounted_object_create(uint32_t object_instance)
{
    Test_Uncounted_Create_Calls++;
    if (object_instance == BACNET_MAX_INSTANCE) {
        return 1;
    }

    return object_instance;
}

static bool test_device_create_object_approve(BACNET_CREATE_OBJECT_DATA *data)
{
    Test_Create_Approve_Calls++;
    if (!Test_Create_Approve_Allowed) {
        data->error_class = ERROR_CLASS_RESOURCES;
        data->error_code = ERROR_CODE_NO_SPACE_FOR_OBJECT;
        return false;
    }

    return true;
}

/**
 * @brief Test Device_Create_Object limits and approval callback
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Create_Object_Limits)
#else
static void test_Device_Create_Object_Limits(void)
#endif
{
    BACNET_CREATE_OBJECT_DATA create_data = { 0 };
    BACNET_DELETE_OBJECT_DATA delete_data = { 0 };
    object_functions_t uncounted_table[2] = { { 0 } };
    unsigned default_list_max = 0;
    unsigned default_type_max = 0;
    unsigned base_count = 0;
    uint32_t av_instance = BACNET_MAX_INSTANCE;
    uint32_t bv_instance = BACNET_MAX_INSTANCE;
    bool status = false;

    Device_Init(NULL);
    Device_Delete_Objects();
    default_list_max = Device_Create_Object_List_Max();
    default_type_max = Device_Create_Object_Type_Max();
    zassert_equal(default_list_max, BACNET_CREATE_OBJECT_LIST_MAX, NULL);
    zassert_equal(default_type_max, BACNET_CREATE_OBJECT_TYPE_MAX, NULL);

    /* NULL data */
    zassert_false(Device_Create_Object(NULL), NULL);

    /* Per-type cap */
    base_count = Device_Object_List_Count();
    Device_Create_Object_List_Max_Set(base_count + 10);
    Device_Create_Object_Type_Max_Set(1);

    create_data.object_type = OBJECT_ANALOG_VALUE;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    status = Device_Create_Object(&create_data);
    zassert_true(status, NULL);
    av_instance = create_data.object_instance;

    /* 2nd AV hits per-type cap */
    create_data.object_type = OBJECT_ANALOG_VALUE;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    status = Device_Create_Object(&create_data);
    zassert_false(status, NULL);
    zassert_equal(create_data.error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(create_data.error_code, ERROR_CODE_NO_SPACE_FOR_OBJECT, NULL);

    /* Existing AV still reports OBJECT_IDENTIFIER_ALREADY_EXISTS at cap */
    create_data.object_type = OBJECT_ANALOG_VALUE;
    create_data.object_instance = av_instance;
    status = Device_Create_Object(&create_data);
    zassert_false(status, NULL);
    zassert_equal(create_data.error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(
        create_data.error_code, ERROR_CODE_OBJECT_IDENTIFIER_ALREADY_EXISTS,
        NULL);

    /* Another type still succeeds within its own per-type cap */
    create_data.object_type = OBJECT_BINARY_VALUE;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    status = Device_Create_Object(&create_data);
    zassert_true(status, NULL);
    bv_instance = create_data.object_instance;

    /* Per-device cap across types */
    Device_Create_Object_Type_Max_Set(10);
    Device_Create_Object_List_Max_Set(Device_Object_List_Count());
    create_data.object_type = OBJECT_ANALOG_INPUT;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    status = Device_Create_Object(&create_data);
    zassert_false(status, NULL);
    zassert_equal(create_data.error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(create_data.error_code, ERROR_CODE_NO_SPACE_FOR_OBJECT, NULL);

    /* Deleting an object frees capacity for a new create */
    delete_data.object_type = OBJECT_BINARY_VALUE;
    delete_data.object_instance = bv_instance;
    status = Device_Delete_Object(&delete_data);
    zassert_true(status, NULL);

    create_data.object_type = OBJECT_ANALOG_VALUE;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    status = Device_Create_Object(&create_data);
    zassert_true(status, NULL);

    /* Zero cap blocks dynamic creation */
    Device_Create_Object_List_Max_Set(0);
    create_data.object_type = OBJECT_ANALOG_INPUT;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    status = Device_Create_Object(&create_data);
    zassert_false(status, NULL);
    zassert_equal(create_data.error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(create_data.error_code, ERROR_CODE_NO_SPACE_FOR_OBJECT, NULL);

    /* Application approval callback */
    Device_Create_Object_List_Max_Set(base_count + 10);
    Device_Create_Object_Type_Max_Set(10);
    Device_Create_Object_Callback_Set(test_device_create_object_approve);
    Test_Create_Approve_Calls = 0;
    Test_Create_Approve_Allowed = false;
    create_data.object_type = OBJECT_ANALOG_INPUT;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    status = Device_Create_Object(&create_data);
    zassert_false(status, NULL);
    zassert_equal(Test_Create_Approve_Calls, 1, NULL);
    zassert_equal(create_data.error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(create_data.error_code, ERROR_CODE_NO_SPACE_FOR_OBJECT, NULL);

    Test_Create_Approve_Allowed = true;
    status = Device_Create_Object(&create_data);
    zassert_true(status, NULL);
    zassert_equal(Test_Create_Approve_Calls, 2, NULL);

    /* Custom object table with Object_Create but missing Object_Count */
    Device_Create_Object_Callback_Set(NULL);
    uncounted_table[0].Object_Type = OBJECT_ANALOG_VALUE;
    uncounted_table[0].Object_Create = test_uncounted_object_create;
    uncounted_table[1].Object_Type = MAX_BACNET_OBJECT_TYPE;
    Device_Init(uncounted_table);

    Test_Uncounted_Create_Calls = 0;
    Device_Create_Object_List_Max_Set(10);
    Device_Create_Object_Type_Max_Set(10);
    create_data.object_type = OBJECT_ANALOG_VALUE;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    status = Device_Create_Object(&create_data);
    zassert_false(status, NULL);
    zassert_equal(Test_Uncounted_Create_Calls, 0, NULL);
    zassert_equal(create_data.error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(create_data.error_code, ERROR_CODE_NO_SPACE_FOR_OBJECT, NULL);

    Device_Create_Object_Type_Max_Set(0);
    status = Device_Create_Object(&create_data);
    zassert_false(status, NULL);
    zassert_equal(Test_Uncounted_Create_Calls, 0, NULL);
    zassert_equal(create_data.error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(create_data.error_code, ERROR_CODE_NO_SPACE_FOR_OBJECT, NULL);

    /* Restore defaults and cleanup */
    Device_Init(NULL);
    Device_Create_Object_Callback_Set(NULL);
    Device_Create_Object_List_Max_Set(default_list_max);
    Device_Create_Object_Type_Max_Set(default_type_max);
    Device_Delete_Objects();
}

#if defined(BACNET_BACKUP_RESTORE)
static uint8_t Test_Restore_Buffer[MAX_APDU * 8];
static size_t Test_Restore_Buffer_Len = 0;

static size_t test_restore_file_size(const char *pathname)
{
    (void)pathname;
    return Test_Restore_Buffer_Len;
}

static size_t test_restore_file_read(
    const char *pathname, int32_t offset, uint8_t *buffer, size_t buffer_size)
{
    size_t remaining = 0;
    size_t to_copy = 0;

    (void)pathname;
    if ((offset < 0) || ((size_t)offset >= Test_Restore_Buffer_Len)) {
        return 0;
    }
    remaining = Test_Restore_Buffer_Len - (size_t)offset;
    to_copy = (remaining < buffer_size) ? remaining : buffer_size;
    memcpy(buffer, &Test_Restore_Buffer[offset], to_copy);

    return to_copy;
}

/**
 * @brief Test Device_End_Restore marks failure when CreateObject fails
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_End_Restore_Create_Failure)
#else
static void test_Device_End_Restore_Create_Failure(void)
#endif
{
    const uint32_t config_file = 7;
    BACNET_CREATE_OBJECT_DATA create_data = { 0 };
    unsigned default_list_max = 0;
    unsigned default_type_max = 0;
    int encoded_len = 0;

    Device_Init(NULL);
    Device_Delete_Objects();
    default_list_max = Device_Create_Object_List_Max();
    default_type_max = Device_Create_Object_Type_Max();

    bacfile_create(config_file);
    bacfile_pathname_set(config_file, "test-restore.bin");
    bacfile_file_size_callback_set(test_restore_file_size);
    bacfile_read_stream_data_callback_set(test_restore_file_read);
    Device_Configuration_File_Set(0, config_file);

    create_data.object_type = OBJECT_ANALOG_VALUE;
    create_data.object_instance = 1;
    encoded_len =
        create_object_encode_service_request(Test_Restore_Buffer, &create_data);
    zassert_true(encoded_len > 0, NULL);
    Test_Restore_Buffer_Len = (size_t)encoded_len;

    /* Capacity limit failure during restore must end in RESTORE_FAILURE */
    Device_Create_Object_Type_Max_Set(0);
    Device_Start_Restore();
    Device_End_Restore();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_RESTORE_FAILURE, NULL);
    zassert_false(Analog_Value_Valid_Instance(1), NULL);

    /* Approval callback rejection during restore must end in RESTORE_FAILURE */
    Device_Create_Object_Type_Max_Set(default_type_max);
    Device_Create_Object_Callback_Set(test_device_create_object_approve);
    Test_Create_Approve_Allowed = false;
    Device_Start_Restore();
    Device_End_Restore();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_RESTORE_FAILURE, NULL);
    zassert_false(Analog_Value_Valid_Instance(1), NULL);

    /* Approved restore within limits succeeds and ends in IDLE */
    Test_Create_Approve_Allowed = true;
    Device_Start_Restore();
    Device_End_Restore();
    zassert_equal(Device_Backup_And_Restore_State(), BACKUP_STATE_IDLE, NULL);
    zassert_true(Analog_Value_Valid_Instance(1), NULL);

    /* Static / already-existing objects (e.g. Device, config File) restore
     * cleanly even with zero limits and a rejecting approval callback */
    create_data.object_type = OBJECT_DEVICE;
    create_data.object_instance = Device_Object_Instance_Number();
    encoded_len =
        create_object_encode_service_request(Test_Restore_Buffer, &create_data);
    zassert_true(encoded_len > 0, NULL);
    Test_Restore_Buffer_Len = (size_t)encoded_len;

    create_data.object_type = OBJECT_FILE;
    create_data.object_instance = config_file;
    encoded_len = create_object_encode_service_request(
        &Test_Restore_Buffer[Test_Restore_Buffer_Len], &create_data);
    zassert_true(encoded_len > 0, NULL);
    Test_Restore_Buffer_Len += (size_t)encoded_len;

    Device_Create_Object_List_Max_Set(0);
    Device_Create_Object_Type_Max_Set(0);
    Device_Create_Object_Callback_Set(test_device_create_object_approve);
    Test_Create_Approve_Allowed = false;
    Device_Start_Restore();
    Device_End_Restore();
    zassert_equal(Device_Backup_And_Restore_State(), BACKUP_STATE_IDLE, NULL);

    /* Cleanup */
    Device_Create_Object_Callback_Set(NULL);
    Device_Create_Object_List_Max_Set(default_list_max);
    Device_Create_Object_Type_Max_Set(default_type_max);
    Device_Configuration_File_Set(0, 0);
    bacfile_file_size_callback_set(NULL);
    bacfile_read_stream_data_callback_set(NULL);
    Device_Delete_Objects();
}

static size_t Test_Backup_Bytes;
static bool Test_Backup_Limit_Writes;
static size_t Test_Backup_Write_Limit;
static unsigned Test_Backup_Write_Count;
static bool Test_Backup_Store_Data;

static size_t test_backup_file_write(
    const char *pathname,
    int32_t offset,
    const uint8_t *buffer,
    size_t buffer_size)
{
    size_t written = buffer_size;

    (void)pathname;
    Test_Backup_Write_Count++;
    if (Test_Backup_Limit_Writes && (written > Test_Backup_Write_Limit)) {
        written = Test_Backup_Write_Limit;
    }
    if (Test_Backup_Store_Data && (offset >= 0) &&
        ((size_t)offset + written <= sizeof(Test_Restore_Buffer))) {
        memcpy(&Test_Restore_Buffer[offset], buffer, written);
        if ((size_t)offset + written > Test_Restore_Buffer_Len) {
            Test_Restore_Buffer_Len = (size_t)offset + written;
        }
    }
    Test_Backup_Bytes += written;

    return written;
}

/**
 * @brief Test Device_Start_Backup marks failure when the record of an
 *  object does not fit in the APDU, instead of leaving the object out
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Start_Backup_Record_Overflow)
#else
static void test_Device_Start_Backup_Record_Overflow(void)
#endif
{
    const uint32_t config_file = 7;
    const uint32_t large_file = 8;
    /* the longest string that a CharacterString can hold */
    char description[MAX_CHARACTER_STRING_BYTES] = { 0 };

    Device_Init(NULL);
    Device_Delete_Objects();
    bacfile_create(config_file);
    bacfile_pathname_set(config_file, "test-backup.bin");
    bacfile_write_stream_data_callback_set(test_backup_file_write);
    Device_Configuration_File_Set(0, config_file);
    zassert_equal(bacfile_create(large_file), large_file, NULL);

    /* the records of all the objects fit */
    Test_Backup_Bytes = 0;
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_BACKUP,
        NULL);
    zassert_true(Test_Backup_Bytes > 0, NULL);

    /* the Description is too large for the record of the File object */
    memset(description, 'D', sizeof(description) - 1);
    zassert_true(bacfile_description_set(large_file, description), NULL);
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_BACKUP_FAILURE, NULL);

    /* the next backup works again when the record fits */
    zassert_true(bacfile_description_set(large_file, "short"), NULL);
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_BACKUP,
        NULL);

    /* Cleanup */
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Configuration_File_Set(0, 0);
    bacfile_write_stream_data_callback_set(NULL);
    Device_Delete_Objects();
}

/**
 * @brief Test Device_Start_Backup marks failure when the backup file
 *  does not store the whole record
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Start_Backup_Short_Write)
#else
static void test_Device_Start_Backup_Short_Write(void)
#endif
{
    const uint32_t config_file = 7;

    Device_Init(NULL);
    Device_Delete_Objects();
    bacfile_create(config_file);
    bacfile_write_stream_data_callback_set(NULL);
    Device_Configuration_File_Set(0, config_file);
    Test_Backup_Limit_Writes = false;
    Test_Backup_Bytes = 0;
    Test_Backup_Write_Count = 0;

    /* a configuration File with no pathname stores nothing */
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_BACKUP_FAILURE, NULL);
    zassert_equal(Test_Backup_Write_Count, 0, NULL);

    /* a write that stores no bytes fails the backup */
    bacfile_pathname_set(config_file, "test-backup.bin");
    bacfile_write_stream_data_callback_set(test_backup_file_write);
    Test_Backup_Write_Limit = 0;
    Test_Backup_Limit_Writes = true;
    Test_Backup_Bytes = 0;
    Test_Backup_Write_Count = 0;
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_BACKUP_FAILURE, NULL);
    zassert_equal(Test_Backup_Write_Count, 1, NULL);
    zassert_equal(Test_Backup_Bytes, 0, NULL);

    /* a write that stores fewer bytes than the record fails the backup */
    Test_Backup_Write_Limit = 1;
    Test_Backup_Bytes = 0;
    Test_Backup_Write_Count = 0;
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_BACKUP_FAILURE, NULL);
    zassert_equal(Test_Backup_Write_Count, 1, NULL);
    zassert_equal(Test_Backup_Bytes, 1, NULL);

    /* a complete write lets the next backup succeed */
    Test_Backup_Limit_Writes = false;
    Test_Backup_Bytes = 0;
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_BACKUP,
        NULL);
    zassert_true(Test_Backup_Bytes > 1, NULL);

    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Configuration_File_Set(0, 0);
    bacfile_write_stream_data_callback_set(NULL);
    Test_Backup_Limit_Writes = false;
    Device_Delete_Objects();
}

/**
 * @brief Test Device_Start_Backup and Device_End_Restore round trip when an
 *  object has a long Description that requires multiple CreateObject records
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Backup_Restore_Long_Description)
#else
static void test_Device_Backup_Restore_Long_Description(void)
#endif
{
    const uint32_t config_file = 7;
    const uint32_t large_file = 8;
    char description[MAX_CHARACTER_STRING_BYTES] = { 0 };
    size_t long_len = 0;
    unsigned short_writes = 0;
    unsigned long_writes = 0;

    if (MAX_APDU <= 64) {
        return;
    }
    long_len = MAX_APDU - 51;
    if (long_len >= sizeof(description)) {
        long_len = sizeof(description) - 1;
    }

    Device_Init(NULL);
    Device_Delete_Objects();
    bacfile_create(config_file);
    bacfile_pathname_set(config_file, "test-backup.bin");
    bacfile_write_stream_data_callback_set(test_backup_file_write);
    bacfile_file_size_callback_set(test_restore_file_size);
    bacfile_read_stream_data_callback_set(test_restore_file_read);
    Device_Configuration_File_Set(0, config_file);
    zassert_equal(bacfile_create(large_file), large_file, NULL);

    /* Baseline backup with short description */
    zassert_true(bacfile_description_set(large_file, "short"), NULL);
    Test_Backup_Limit_Writes = false;
    Test_Backup_Store_Data = false;
    Test_Backup_Bytes = 0;
    Test_Backup_Write_Count = 0;
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_BACKUP,
        NULL);
    short_writes = Test_Backup_Write_Count;

    /* Backup with a long Description splits the object across >1 record */
    memset(description, 'L', long_len);
    description[long_len] = '\0';
    zassert_true(bacfile_description_set(large_file, description), NULL);
    zassert_true(bacfile_archive_set(large_file, true), NULL);
    Test_Restore_Buffer_Len = 0;
    Test_Backup_Store_Data = true;
    Test_Backup_Bytes = 0;
    Test_Backup_Write_Count = 0;
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_BACKUP,
        NULL);
    long_writes = Test_Backup_Write_Count;
    zassert_true(long_writes > short_writes, NULL);
    zassert_true(Test_Restore_Buffer_Len > MAX_APDU, NULL);

    /* Restore recreates the object and preserves both long Description and
       Archive across the split CreateObject records */
    Device_Start_Restore();
    Device_End_Restore();
    zassert_equal(Device_Backup_And_Restore_State(), BACKUP_STATE_IDLE, NULL);
    zassert_true(bacfile_valid_instance(large_file), NULL);
    zassert_true(bacfile_archive(large_file), NULL);
    zassert_not_null(bacfile_description(large_file), NULL);
    zassert_equal(
        strcmp(bacfile_description(large_file), description), 0, NULL);

    /* Cleanup */
    Test_Backup_Store_Data = false;
    Test_Restore_Buffer_Len = 0;
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Configuration_File_Set(0, 0);
    bacfile_write_stream_data_callback_set(NULL);
    bacfile_file_size_callback_set(NULL);
    bacfile_read_stream_data_callback_set(NULL);
    Device_Delete_Objects();
}
#endif

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST_SUITE(device_tests, NULL, NULL, NULL, NULL, NULL);
#else
#if (BACNET_PROTOCOL_REVISION >= 17)
#define TEST_DEVICE_NETWORK_PORT_PROPERTY_LIST_INSTANCE \
    ztest_unit_test(test_Device_Network_Port_Property_List_Instance),
#else
#define TEST_DEVICE_NETWORK_PORT_PROPERTY_LIST_INSTANCE
#endif
#if (BACNET_PROTOCOL_REVISION >= 14)
#define TEST_DEVICE_WRITE_PROPERTY_NESTING_LIMIT \
    ztest_unit_test(test_Device_Write_Property_Nesting_Limit),
#else
#define TEST_DEVICE_WRITE_PROPERTY_NESTING_LIMIT
#endif
#if defined(BAC_ROUTING) && defined(INTRINSIC_REPORTING)
#define TEST_DEVICE_LOCAL_REPORTING_ROUTING \
    ztest_unit_test(test_Device_Local_Reporting_Routing),
#else
#define TEST_DEVICE_LOCAL_REPORTING_ROUTING
#endif
void test_main(void)
{
#if defined(BAC_ROUTING) && defined(BACNET_BACKUP_RESTORE)
    ztest_test_suite(
        device_tests, ztest_unit_test(testDevice),
        ztest_unit_test(test_Device_Protocol_Object_Types_Supported),
        ztest_unit_test(test_Device_Data_Sharing),
        ztest_unit_test(test_Device_Write_Property_Range),
        ztest_unit_test(test_Device_Object_Name_Database_Revision),
        ztest_unit_test(test_Device_Write_Property_Empty_Payload),
        TEST_DEVICE_LOCAL_REPORTING_ROUTING
            TEST_DEVICE_NETWORK_PORT_PROPERTY_LIST_INSTANCE
                TEST_DEVICE_WRITE_PROPERTY_NESTING_LIMIT ztest_unit_test(
                    test_Device_Backup_Failure_Timeout_Internal_Access),
        ztest_unit_test(test_Device_Backup_Failure_Timeout_Configuration_File),
        ztest_unit_test(test_Routed_Device_Object_Name_Database_Revision),
        ztest_unit_test(test_Routed_Device_DCC_Remains_Blocked),
        ztest_unit_test(test_Routed_Device_Reinitialize),
        ztest_unit_test(test_Routed_Device_Read_Property_Instance),
        ztest_unit_test(test_Routed_Device_System_Status),
        ztest_unit_test(test_Routed_Device_Properties),
        ztest_unit_test(test_Routed_Device_Backup_Restore_Independence),
        ztest_unit_test(test_Routed_Device_Backup_Countdown_Per_Device),
        ztest_unit_test(test_Device_Create_Object_Limits),
        ztest_unit_test(test_Device_End_Restore_Create_Failure),
        ztest_unit_test(test_Device_Start_Backup_Record_Overflow),
        ztest_unit_test(test_Device_Start_Backup_Short_Write),
        ztest_unit_test(test_Device_Backup_Restore_Long_Description));
#elif defined(BAC_ROUTING)
    ztest_test_suite(
        device_tests, ztest_unit_test(testDevice),
        ztest_unit_test(test_Device_Protocol_Object_Types_Supported),
        ztest_unit_test(test_Device_Data_Sharing),
        ztest_unit_test(test_Device_Write_Property_Range),
        ztest_unit_test(test_Device_Object_Name_Database_Revision),
        ztest_unit_test(test_Device_Write_Property_Empty_Payload),
        TEST_DEVICE_LOCAL_REPORTING_ROUTING
            TEST_DEVICE_NETWORK_PORT_PROPERTY_LIST_INSTANCE
                TEST_DEVICE_WRITE_PROPERTY_NESTING_LIMIT ztest_unit_test(
                    test_Routed_Device_Object_Name_Database_Revision),
        ztest_unit_test(test_Routed_Device_DCC_Remains_Blocked),
        ztest_unit_test(test_Routed_Device_Reinitialize),
        ztest_unit_test(test_Routed_Device_Read_Property_Instance),
        ztest_unit_test(test_Routed_Device_System_Status),
        ztest_unit_test(test_Routed_Device_Properties),
        ztest_unit_test(test_Device_Create_Object_Limits));
#elif defined(BACNET_BACKUP_RESTORE)
    ztest_test_suite(
        device_tests, ztest_unit_test(testDevice),
        ztest_unit_test(test_Device_Protocol_Object_Types_Supported),
        ztest_unit_test(test_Device_Data_Sharing),
        ztest_unit_test(test_Device_Write_Property_Range),
        ztest_unit_test(test_Device_Object_Name_Database_Revision),
        ztest_unit_test(test_Device_Write_Property_Empty_Payload),
        TEST_DEVICE_LOCAL_REPORTING_ROUTING
            TEST_DEVICE_NETWORK_PORT_PROPERTY_LIST_INSTANCE
                TEST_DEVICE_WRITE_PROPERTY_NESTING_LIMIT ztest_unit_test(
                    test_Device_Backup_Failure_Timeout_Internal_Access),
        ztest_unit_test(test_Device_Backup_Failure_Timeout_Configuration_File),
        ztest_unit_test(test_Device_Create_Object_Limits),
        ztest_unit_test(test_Device_End_Restore_Create_Failure),
        ztest_unit_test(test_Device_Start_Backup_Record_Overflow),
        ztest_unit_test(test_Device_Start_Backup_Short_Write),
        ztest_unit_test(test_Device_Backup_Restore_Long_Description));
#elif defined(BACDL_MSTP)
    ztest_test_suite(
        device_tests, ztest_unit_test(testDevice),
        ztest_unit_test(test_Device_Protocol_Object_Types_Supported),
        ztest_unit_test(test_Device_Data_Sharing),
        ztest_unit_test(test_Device_Write_Property_Range),
        ztest_unit_test(test_Device_Write_Property_Max_Info_Frames_Range),
        ztest_unit_test(test_Device_Object_Name_Database_Revision),
        ztest_unit_test(test_Device_Write_Property_Empty_Payload),
        TEST_DEVICE_LOCAL_REPORTING_ROUTING
            TEST_DEVICE_NETWORK_PORT_PROPERTY_LIST_INSTANCE
                TEST_DEVICE_WRITE_PROPERTY_NESTING_LIMIT ztest_unit_test(
                    test_Device_Create_Object_Limits));
#else
    ztest_test_suite(
        device_tests, ztest_unit_test(testDevice),
        ztest_unit_test(test_Device_Protocol_Object_Types_Supported),
        ztest_unit_test(test_Device_Data_Sharing),
        ztest_unit_test(test_Device_Write_Property_Range),
        ztest_unit_test(test_Device_Object_Name_Database_Revision),
        ztest_unit_test(test_Device_Write_Property_Empty_Payload),
        TEST_DEVICE_LOCAL_REPORTING_ROUTING
            TEST_DEVICE_NETWORK_PORT_PROPERTY_LIST_INSTANCE
                TEST_DEVICE_WRITE_PROPERTY_NESTING_LIMIT ztest_unit_test(
                    test_Device_Create_Object_Limits));
#endif

    ztest_run_test_suite(device_tests);
}
#endif
