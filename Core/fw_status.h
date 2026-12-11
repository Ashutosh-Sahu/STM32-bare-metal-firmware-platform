/**
 * @file    fw_status.h
 * @brief   Common return codes shared by every driver and module.
 *
 * Every API that can fail returns fw_status_t so callers can check results
 * in one consistent way. FW_OK is always zero.
 */
#ifndef FW_STATUS_H
#define FW_STATUS_H

typedef enum
{
    FW_OK = 0,          /**< Operation completed successfully.          */
    FW_ERR_PARAM,       /**< An argument was NULL or out of range.      */
    FW_ERR_TIMEOUT,     /**< Hardware did not respond in time.          */
    FW_ERR_BUSY,        /**< Resource is in use; try again later.       */
    FW_ERR_STATE,       /**< Called in the wrong state (e.g. not init). */
    FW_ERR_HW           /**< Hardware reported an error condition.      */
} fw_status_t;

#endif /* FW_STATUS_H */
