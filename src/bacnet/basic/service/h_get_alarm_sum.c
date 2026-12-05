/**
 * @file
 * @brief A basic GetAlarmSummary-Request service handler
 * @author Krzysztof Malorny <malornykrzysztof@gmail.com>
 * @date 2011
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
/* BACnet Stack API */
#include "bacnet/bacdcode.h"
#include "bacnet/bacerror.h"
#include "bacnet/apdu.h"
#include "bacnet/npdu.h"
#include "bacnet/abort.h"
#include "bacnet/reject.h"
/* basic services, TSM, and datalink */
#include "bacnet/basic/tsm/tsm.h"
#include "bacnet/basic/services.h"
#include "bacnet/basic/sys/debug.h"
#include "bacnet/datalink/datalink.h"

static get_alarm_summary_function Get_Alarm_Summary[MAX_BACNET_OBJECT_TYPE];

void handler_get_alarm_summary_set(
    BACNET_OBJECT_TYPE object_type, get_alarm_summary_function pFunction)
{
    if (object_type < MAX_BACNET_OBJECT_TYPE) {
        Get_Alarm_Summary[object_type] = pFunction;
    }
}

void handler_get_alarm_summary(
    uint8_t *service_request,
    uint16_t service_len,
    BACNET_ADDRESS *src,
    BACNET_CONFIRMED_SERVICE_DATA *service_data)
{
    int len = 0;
    int pdu_len = 0;
    int apdu_len = 0;
    int bytes_sent = 0;
    int alarm_value = 0;
    unsigned i = 0;
    unsigned j = 0;
    size_t apdu_size = 0;
    bool error = false;
    BACNET_ADDRESS my_address;
    BACNET_NPDU_DATA npdu_data;
    BACNET_GET_ALARM_SUMMARY_DATA getalarm_data;

    (void)service_request;
    (void)service_len;
    /* encode the NPDU portion of the packet */
    datalink_get_my_address(&my_address);
    npdu_encode_npdu_data(&npdu_data, false, service_data->priority);
    pdu_len = npdu_encode_pdu(
        &Handler_Transmit_Buffer[0], src, &my_address, &npdu_data);
    if (service_len == 0) {
        apdu_len = reject_encode_apdu(
            &Handler_Transmit_Buffer[pdu_len], service_data->invoke_id,
            REJECT_REASON_MISSING_REQUIRED_PARAMETER);
        debug_print("GetAlarmSummary: Missing Required Parameter. "
                    "Sending Reject!\n");
        goto GET_ALARM_SUMMARY_ABORT;
    } else if (service_data->segmented_message) {
        /* we don't support segmentation - send an abort */
        apdu_len = abort_encode_apdu(
            &Handler_Transmit_Buffer[pdu_len], service_data->invoke_id,
            ABORT_REASON_SEGMENTATION_NOT_SUPPORTED, true);
        debug_print("GetAlarmSummary: Segmented message. "
                    "Sending Abort!\n");
        goto GET_ALARM_SUMMARY_ABORT;
    }
    /* the reply must fit the transmit buffer, our APDU size,
       and the APDU size accepted by the requester */
    apdu_size = sizeof(Handler_Transmit_Buffer) - pdu_len;
    if (apdu_size > MAX_APDU) {
        apdu_size = MAX_APDU;
    }
    if (service_data->max_resp < 0) {
        apdu_size = 0;
    } else if (apdu_size > (size_t)service_data->max_resp) {
        apdu_size = (size_t)service_data->max_resp;
    }
    /* init header */
    apdu_len = get_alarm_summary_ack_encode_apdu_init(NULL, 0);
    if ((size_t)apdu_len > apdu_size) {
        len = BACNET_STATUS_ABORT;
        error = true;
        goto GET_ALARM_SUMMARY_ERROR;
    }
    apdu_len = get_alarm_summary_ack_encode_apdu_init(
        &Handler_Transmit_Buffer[pdu_len], service_data->invoke_id);

    for (i = 0; i < MAX_BACNET_OBJECT_TYPE; i++) {
        if (Get_Alarm_Summary[i]) {
            for (j = 0; j < 0xffff; j++) {
                alarm_value = Get_Alarm_Summary[i](j, &getalarm_data);
                if (alarm_value > 0) {
                    len = get_alarm_summary_ack_encode_apdu_data(
                        &Handler_Transmit_Buffer[pdu_len + apdu_len],
                        apdu_size - (size_t)apdu_len, &getalarm_data);
                    if (len <= 0) {
                        error = true;
                        goto GET_ALARM_SUMMARY_ERROR;
                    } else {
                        apdu_len += len;
                    }
                } else if (alarm_value < 0) {
                    break;
                }
            }
        }
    }
    debug_print("GetAlarmSummary: Sending response!\n");
GET_ALARM_SUMMARY_ERROR:
    if (error) {
        if (len == BACNET_STATUS_ABORT) {
            /* BACnet APDU too small to fit data, so proper response is Abort */
            apdu_len = abort_encode_apdu(
                &Handler_Transmit_Buffer[pdu_len], service_data->invoke_id,
                ABORT_REASON_SEGMENTATION_NOT_SUPPORTED, true);
            debug_print("GetAlarmSummary: Reply too big to fit into APDU!\n");
        } else {
            apdu_len = bacerror_encode_apdu(
                &Handler_Transmit_Buffer[pdu_len], service_data->invoke_id,
                SERVICE_CONFIRMED_GET_ALARM_SUMMARY, ERROR_CLASS_PROPERTY,
                ERROR_CODE_OTHER);
            debug_print("GetAlarmSummary: Sending Error!\n");
        }
    }
GET_ALARM_SUMMARY_ABORT:
    pdu_len += apdu_len;
    bytes_sent = datalink_send_pdu(
        src, &npdu_data, &Handler_Transmit_Buffer[0], pdu_len);
    if (bytes_sent <= 0) {
        debug_perror("GetAlarmSummary: Failed to send PDU");
    }

    return;
}
