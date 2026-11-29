// QP/C configuration for FreeRTOS on STM32C031xx
#ifndef QP_CONFIG_H_
#define QP_CONFIG_H_

// QP API compatibility version
#define QP_API_VERSION 0

// Event signal size (default 2 bytes, enough for lab)
#define Q_SIGNAL_SIZE 2U

// Maximum # Active Objects
// Set to configMAX_PRIORITIES in FreeRTOSConfig.h (should be >= 8)
#define QF_MAX_ACTIVE  configMAX_PRIORITIES

// Maximum # event pools (dynamic events)
// 3 pools are enough for this lab
#define QF_MAX_EPOOL 3U

// Maximum # clock tick rates (for QTimeEvt)
#define QF_MAX_TICK_RATE 1U

// Event size (dynamic events)
#define QF_EVENT_SIZ_SIZE 2U

// Time event counter size
#define QF_TIMEEVT_CTR_SIZE 4U

#endif // QP_CONFIG_H_