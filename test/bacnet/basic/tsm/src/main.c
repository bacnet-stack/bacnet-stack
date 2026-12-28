/**
 * @file
 * @brief Test the server side of the Transaction State Machine with
 *  segmentation enabled
 * @date 2026
 * @copyright SPDX-License-Identifier: MIT
 */
#include <string.h>
#include <zephyr/ztest.h>
#include <bacnet/bacdef.h>
#include <bacnet/apdu.h>
#include <bacnet/bacenum.h>
#include <bacnet/npdu.h>
#include <bacnet/basic/service/h_apdu.h>
#include <bacnet/basic/tsm/tsm.h>
#include <bacnet/datalink/bip.h>

/**
 * @addtogroup bacnet_tests
 * @{
 */

/* the invoke ID of the peer is not one that the TSM gives to its own slots
   in these tests, so a PDU with an internal invoke ID is detected */
#define PEER_INVOKE_ID 200
#define SERVICE_CHOICE SERVICE_CONFIRMED_READ_PROPERTY
#define SEGMENT_TIMEOUT_MS 1000
#define RESPONSE_SIZE 1000

/* the PDUs that the stack sent */
static unsigned Sent_Count;
static uint8_t Sent_APDU[8][MAX_APDU];
static unsigned Sent_APDU_Len[8];
/* the requests that arrived in the service handler */
static unsigned Handler_Count;
static uint8_t Handler_Request[MAX_APDU];
static uint16_t Handler_Request_Len;
/* reply to the request with a response that needs segments */
static bool Handler_Segmented_Reply;

/**
 * @brief Datalink stub that keeps the APDU of the first PDUs
 */
int bip_send_pdu(
    BACNET_ADDRESS *dest,
    BACNET_NPDU_DATA *npdu_data,
    uint8_t *pdu,
    unsigned pdu_len)
{
    BACNET_ADDRESS npdu_dest = { 0 };
    BACNET_ADDRESS npdu_src = { 0 };
    BACNET_NPDU_DATA data = { 0 };
    int len;

    (void)dest;
    (void)npdu_data;
    if (Sent_Count < 8) {
        len = bacnet_npdu_decode(
            pdu, (uint16_t)pdu_len, &npdu_dest, &npdu_src, &data);
        zassert_true(len > 0, NULL);
        Sent_APDU_Len[Sent_Count] = pdu_len - (unsigned)len;
        memcpy(Sent_APDU[Sent_Count], &pdu[len], pdu_len - (unsigned)len);
    }
    Sent_Count++;

    return (int)pdu_len;
}

/**
 * @brief Datalink stub for the address of this device
 */
void bip_get_my_address(BACNET_ADDRESS *my_address)
{
    memset(my_address, 0, sizeof(*my_address));
}

/**
 * @brief Service handler that keeps the request
 */
static void test_handler(
    uint8_t *service_request,
    uint16_t service_len,
    BACNET_ADDRESS *src,
    BACNET_CONFIRMED_SERVICE_DATA *service_data)
{
    static uint8_t response[RESPONSE_SIZE];
    BACNET_APDU_FIXED_HEADER header = { 0 };
    BACNET_NPDU_DATA npdu_data = { 0 };

    Handler_Count++;
    Handler_Request_Len = service_len;
    zassert_true(service_len <= sizeof(Handler_Request), NULL);
    if (service_len > 0) {
        zassert_not_null(service_request, NULL);
        memcpy(Handler_Request, service_request, service_len);
    }
    if (Handler_Segmented_Reply) {
        apdu_init_fixed_header(
            &header, PDU_TYPE_COMPLEX_ACK, service_data->invoke_id,
            SERVICE_CHOICE, service_data->max_resp);
        npdu_encode_npdu_data(&npdu_data, true, MESSAGE_PRIORITY_NORMAL);
        (void)tsm_set_complexack_transaction(
            src, &npdu_data, &header, service_data, response, sizeof(response));
    }
}

/**
 * @brief Set up the handler and clear the counts
 */
static void test_setup(BACNET_ADDRESS *src)
{
    memset(src, 0, sizeof(*src));
    src->mac_len = 6;
    src->mac[0] = 192;
    src->mac[1] = 168;
    src->mac[3] = 5;
    src->mac[4] = 0xBA;
    src->mac[5] = 0xC0;
    Sent_Count = 0;
    Handler_Count = 0;
    Handler_Request_Len = 0;
    Handler_Segmented_Reply = false;
    apdu_segment_timeout_set(SEGMENT_TIMEOUT_MS);
    apdu_set_confirmed_handler(SERVICE_CHOICE, test_handler);
    zassert_equal(tsm_transaction_idle_count(), MAX_TSM_TRANSACTIONS, NULL);
}

/**
 * @brief Give the stack an unsegmented request that accepts segments
 */
static void receive_unsegmented(
    BACNET_ADDRESS *src, const uint8_t *request, uint16_t request_len)
{
    uint8_t apdu[MAX_APDU] = { 0 };

    apdu[0] = PDU_TYPE_CONFIRMED_SERVICE_REQUEST | BIT(1);
    /* up to 64 segments of up to 480 octets */
    apdu[1] = 0x63;
    apdu[2] = PEER_INVOKE_ID;
    apdu[3] = SERVICE_CHOICE;
    if (request_len > 0) {
        memcpy(&apdu[4], request, request_len);
    }
    apdu_handler(src, apdu, (uint16_t)(4 + request_len));
}

/**
 * @brief Give the stack one segment of a request
 */
static void receive_segment(
    BACNET_ADDRESS *src,
    uint8_t sequence_number,
    bool more_follows,
    const uint8_t *request,
    uint16_t request_len)
{
    uint8_t apdu[MAX_APDU] = { 0 };

    apdu[0] = PDU_TYPE_CONFIRMED_SERVICE_REQUEST | BIT(3) | BIT(1);
    if (more_follows) {
        apdu[0] |= BIT(2);
    }
    apdu[1] = 0x63;
    apdu[2] = PEER_INVOKE_ID;
    apdu[3] = sequence_number;
    apdu[4] = 2; /* proposed window size */
    apdu[5] = SERVICE_CHOICE;
    memcpy(&apdu[6], request, request_len);
    apdu_handler(src, apdu, (uint16_t)(6 + request_len));
}

/**
 * @brief Check that a sent PDU is an Abort from the server to the peer
 */
static void verify_abort(unsigned index, uint8_t reason)
{
    zassert_true(index < Sent_Count, NULL);
    zassert_equal(Sent_APDU_Len[index], 3, NULL);
    zassert_equal(Sent_APDU[index][0], PDU_TYPE_ABORT | 1, NULL);
    zassert_equal(Sent_APDU[index][1], PEER_INVOKE_ID, NULL);
    zassert_equal(Sent_APDU[index][2], reason, NULL);
}

/**
 * @brief An unsegmented request arrives in the service handler, once and whole
 */
static void test_unsegmented_request(void)
{
    BACNET_ADDRESS src;
    const uint8_t request[] = { 0x0C, 0x02, 0x00, 0x00, 0x01, 0x19, 0x4D };
    uint8_t more_follows[] = { PDU_TYPE_CONFIRMED_SERVICE_REQUEST | BIT(2),
                               0x03, PEER_INVOKE_ID, SERVICE_CHOICE, 0xAA };
    unsigned i;

    test_setup(&src);
    receive_unsegmented(&src, request, sizeof(request));
    zassert_equal(Handler_Count, 1, NULL);
    zassert_equal(Handler_Request_Len, sizeof(request), NULL);
    zassert_mem_equal(Handler_Request, request, sizeof(request), NULL);
    zassert_equal(Sent_Count, 0, NULL);
    zassert_equal(tsm_transaction_idle_count(), MAX_TSM_TRANSACTIONS, NULL);
    /* a request without service data */
    receive_unsegmented(&src, NULL, 0);
    zassert_equal(Handler_Count, 2, NULL);
    zassert_equal(Handler_Request_Len, 0, NULL);
    /* 'more-follows' has no meaning in an unsegmented request */
    apdu_handler(&src, more_follows, sizeof(more_follows));
    zassert_equal(Handler_Count, 3, NULL);
    zassert_equal(Handler_Request_Len, 1, NULL);
    zassert_equal(tsm_transaction_idle_count(), MAX_TSM_TRANSACTIONS, NULL);
    /* the same invoke ID again and again does not use up the slots */
    for (i = 0; i < 1000; i++) {
        receive_unsegmented(&src, request, sizeof(request));
    }
    zassert_equal(Handler_Count, 1003, NULL);
    zassert_equal(tsm_transaction_idle_count(), MAX_TSM_TRANSACTIONS, NULL);
    /* nothing is left that can time out */
    for (i = 0; i < 100; i++) {
        tsm_timer_milliseconds(SEGMENT_TIMEOUT_MS);
    }
    zassert_equal(Sent_Count, 0, NULL);
}

/**
 * @brief A segmented request arrives in the service handler, once and whole
 */
static void test_segmented_request(void)
{
    BACNET_ADDRESS src;
    const uint8_t request[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9 };

    test_setup(&src);
    receive_segment(&src, 0, true, &request[0], 4);
    receive_segment(&src, 1, true, &request[4], 4);
    zassert_equal(Handler_Count, 0, NULL);
    receive_segment(&src, 2, false, &request[8], 1);
    zassert_equal(Handler_Count, 1, NULL);
    zassert_equal(Handler_Request_Len, sizeof(request), NULL);
    zassert_mem_equal(Handler_Request, request, sizeof(request), NULL);
    /* the first and the last segment are acknowledged */
    zassert_equal(Sent_Count, 2, NULL);
    zassert_equal(Sent_APDU[0][0], PDU_TYPE_SEGMENT_ACK | 1, NULL);
    zassert_equal(Sent_APDU[0][1], PEER_INVOKE_ID, NULL);
    zassert_equal(Sent_APDU[0][2], 0, NULL);
    zassert_equal(Sent_APDU[1][0], PDU_TYPE_SEGMENT_ACK | 1, NULL);
    zassert_equal(Sent_APDU[1][2], 2, NULL);
    zassert_equal(tsm_transaction_idle_count(), MAX_TSM_TRANSACTIONS, NULL);
}

/**
 * @brief An unsegmented request aborts a segmented request that is active
 *  with the same invoke ID (135-2020, 5.4.5.2, UnexpectedPDU_Received)
 */
static void test_unsegmented_during_segmented_request(void)
{
    BACNET_ADDRESS src;
    const uint8_t request[] = { 1, 2, 3, 4 };

    test_setup(&src);
    receive_segment(&src, 0, true, request, sizeof(request));
    zassert_equal(Sent_Count, 1, NULL);
    receive_unsegmented(&src, request, sizeof(request));
    zassert_equal(Handler_Count, 0, NULL);
    zassert_equal(Sent_Count, 2, NULL);
    verify_abort(1, ABORT_REASON_INVALID_APDU_IN_THIS_STATE);
    zassert_equal(tsm_transaction_idle_count(), MAX_TSM_TRANSACTIONS, NULL);
}

/**
 * @brief An unsegmented request aborts a segmented response that is active
 *  with the same invoke ID (135-2020, 5.4.5.4, UnexpectedPDU_Received)
 */
static void test_unsegmented_during_segmented_response(void)
{
    BACNET_ADDRESS src;
    const uint8_t request[] = { 1, 2, 3, 4 };

    test_setup(&src);
    Handler_Segmented_Reply = true;
    receive_unsegmented(&src, request, sizeof(request));
    zassert_equal(Handler_Count, 1, NULL);
    /* the first segment of the response waits for an acknowledgment */
    zassert_equal(Sent_Count, 1, NULL);
    zassert_equal(
        Sent_APDU[0][0], PDU_TYPE_COMPLEX_ACK | BIT(3) | BIT(2), NULL);
    zassert_equal(Sent_APDU[0][1], PEER_INVOKE_ID, NULL);
    zassert_equal(tsm_transaction_idle_count(), MAX_TSM_TRANSACTIONS - 1, NULL);
    receive_unsegmented(&src, request, sizeof(request));
    zassert_equal(Handler_Count, 1, NULL);
    zassert_equal(Sent_Count, 2, NULL);
    verify_abort(1, ABORT_REASON_INVALID_APDU_IN_THIS_STATE);
    zassert_equal(tsm_transaction_idle_count(), MAX_TSM_TRANSACTIONS, NULL);
}

/**
 * @brief A segmented request aborts a segmented response that is active
 *  with the same invoke ID (135-2020, 5.4.5.4, UnexpectedPDU_Received)
 */
static void test_segmented_during_segmented_response(void)
{
    BACNET_ADDRESS src;
    const uint8_t request[] = { 1, 2, 3, 4 };
    uint8_t sequence_number;

    /* the first segment of a request, and then a later segment */
    for (sequence_number = 0; sequence_number < 2; sequence_number++) {
        test_setup(&src);
        Handler_Segmented_Reply = true;
        receive_unsegmented(&src, request, sizeof(request));
        zassert_equal(Handler_Count, 1, NULL);
        zassert_equal(Sent_Count, 1, NULL);
        zassert_equal(
            tsm_transaction_idle_count(), MAX_TSM_TRANSACTIONS - 1, NULL);
        receive_segment(&src, sequence_number, true, request, sizeof(request));
        zassert_equal(Handler_Count, 1, NULL);
        zassert_equal(Sent_Count, 2, NULL);
        verify_abort(1, ABORT_REASON_INVALID_APDU_IN_THIS_STATE);
        zassert_equal(tsm_transaction_idle_count(), MAX_TSM_TRANSACTIONS, NULL);
    }
}

/**
 * @brief A SegmentACK from the client aborts a segmented request that is
 *  active (135-2020, 5.4.5.2, UnexpectedPDU_Received)
 */
static void test_segmentack_during_segmented_request(void)
{
    BACNET_ADDRESS src;
    const uint8_t request[] = { 1, 2, 3, 4 };
    uint8_t segmentack[] = { PDU_TYPE_SEGMENT_ACK, PEER_INVOKE_ID, 0, 2 };

    test_setup(&src);
    receive_segment(&src, 0, true, request, sizeof(request));
    zassert_equal(Sent_Count, 1, NULL);
    apdu_handler(&src, segmentack, sizeof(segmentack));
    zassert_equal(Handler_Count, 0, NULL);
    zassert_equal(Sent_Count, 2, NULL);
    verify_abort(1, ABORT_REASON_INVALID_APDU_IN_THIS_STATE);
    zassert_equal(tsm_transaction_idle_count(), MAX_TSM_TRANSACTIONS, NULL);
}

/**
 * @brief An unsegmented request arrives in the service handler while
 *  segmented requests from other peers use all of the peer slots
 */
static void test_unsegmented_without_free_slot(void)
{
    BACNET_ADDRESS src;
    const uint8_t request[] = { 1, 2, 3, 4 };
    unsigned i;

    test_setup(&src);
    /* use the slots until a segmented request is refused */
    for (i = 0; i < MAX_TSM_TRANSACTIONS; i++) {
        src.mac[2] = (uint8_t)(i + 1);
        Sent_Count = 0;
        receive_segment(&src, 0, true, request, sizeof(request));
        zassert_equal(Sent_Count, 1, NULL);
        if (Sent_APDU[0][0] != (PDU_TYPE_SEGMENT_ACK | 1)) {
            break;
        }
    }
    zassert_true(i > 0, NULL);
    zassert_true(i < MAX_TSM_TRANSACTIONS, NULL);
    verify_abort(0, ABORT_REASON_PREEMPTED_BY_HIGHER_PRIORITY_TASK);
    zassert_equal(tsm_transaction_idle_count(), MAX_TSM_TRANSACTIONS - i, NULL);
    Sent_Count = 0;
    receive_unsegmented(&src, request, sizeof(request));
    zassert_equal(Handler_Count, 1, NULL);
    zassert_equal(Handler_Request_Len, sizeof(request), NULL);
    zassert_mem_equal(Handler_Request, request, sizeof(request), NULL);
    zassert_equal(Sent_Count, 0, NULL);
    /* the segmented requests of the other peers are still active */
    zassert_equal(tsm_transaction_idle_count(), MAX_TSM_TRANSACTIONS - i, NULL);
    for (i = 0; i < 100; i++) {
        tsm_timer_milliseconds(SEGMENT_TIMEOUT_MS);
    }
    zassert_equal(tsm_transaction_idle_count(), MAX_TSM_TRANSACTIONS, NULL);
}

/**
 * @brief A request that the application does not answer in time is aborted
 *  one time, with the invoke ID of the peer, and its slot becomes free
 *  (135-2020, 5.4.5.3, Timeout)
 */
static void test_await_response_timeout(void)
{
    BACNET_ADDRESS src;
    BACNET_CONFIRMED_SERVICE_DATA service_data = { 0 };
    uint8_t request[] = { 1, 2, 3, 4 };
    uint8_t *service_request = request;
    uint16_t service_request_len = sizeof(request);
    uint8_t internal_invoke_id = 0;
    unsigned i;
    bool status;

    test_setup(&src);
    service_data.invoke_id = PEER_INVOKE_ID;
    status = tsm_set_confirmed_service_received(
        &src, &service_data, &internal_invoke_id, &service_request,
        &service_request_len);
    zassert_true(status, NULL);
    zassert_not_equal(internal_invoke_id, PEER_INVOKE_ID, NULL);
    zassert_equal(service_request, request, NULL);
    zassert_equal(service_request_len, sizeof(request), NULL);
    /* the same request again is a duplicate, and is discarded */
    status = tsm_set_confirmed_service_received(
        &src, &service_data, &internal_invoke_id, &service_request,
        &service_request_len);
    zassert_false(status, NULL);
    zassert_equal(Sent_Count, 0, NULL);
    for (i = 0; i < 100; i++) {
        tsm_timer_milliseconds(SEGMENT_TIMEOUT_MS);
    }
    zassert_equal(Sent_Count, 1, NULL);
    verify_abort(0, ABORT_REASON_APPLICATION_EXCEEDED_REPLY_TIME);
    zassert_equal(tsm_transaction_idle_count(), MAX_TSM_TRANSACTIONS, NULL);
    /* the peer can use the invoke ID again */
    receive_unsegmented(&src, request, sizeof(request));
    zassert_equal(Handler_Count, 1, NULL);
}
/**
 * @}
 */

void test_main(void)
{
    ztest_test_suite(
        tsm_tests, ztest_unit_test(test_unsegmented_request),
        ztest_unit_test(test_segmented_request),
        ztest_unit_test(test_unsegmented_during_segmented_request),
        ztest_unit_test(test_unsegmented_during_segmented_response),
        ztest_unit_test(test_segmented_during_segmented_response),
        ztest_unit_test(test_segmentack_during_segmented_request),
        ztest_unit_test(test_unsegmented_without_free_slot),
        ztest_unit_test(test_await_response_timeout));

    ztest_run_test_suite(tsm_tests);
}
