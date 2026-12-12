#ifndef _OS_SERVICE_H_
#define _OS_SERVICE_H_

#include <os_kernel.h>
#include "RingBuffer.h"

#ifdef __cplusplus
	extern "C" {
#endif

#define OS_ERR_OK               0
#define OS_ERR_TMO              1
#define OS_ERR_ABORT            2

//--------------------------------------------------------------------------
// service paused and waiting to resume
//
// return OS_ERR_OK service resume
// return OS_ERR_TMO time out or wake_up
// return OS_ERR_ABORT aborted process
//
extern int os_service_co_await(volatile proc_list_t* waiters_map);

//найти "лучший" путь по дереву ожидания
extern proc_list_t os_get_resume_path(proc_list_t wait);

//--------------------------------------------------------------------------
extern void os_service_resume_all(proc_list_t volatile * waiters_map);
extern void os_service_resume_next_ready (volatile proc_list_t* waiters_map);

INLINE void os_service_finaly_err(int err)
{
    OS_ASSERT(os_kernel.pr2prio[os_cur_process_id()] != OS_DPRIO_STUB);
    OS_ASSERT(os_kernel.prio2pr[os_kernel.pr2prio[os_cur_process_id()]] == os_cur_process_id());
#if OS_PROCESS_RESTART_ENABLE == 1
    if (err == OS_ERR_ABORT) {
        os_process_shutdown();
        __builtin_unreachable();
    }
#endif
    os_set_process_ready(os_cur_process_id());
    os_scheduler();
}

//--------------------------------------------------------------------------
//
//   os_sleep
//
//
INLINE void os_sleep(os_timeout_t timeout)
{
    if (timeout == 0)
        return;

    CritSect_t cs = CritSect_enter();
    if (timeout < os_WaitForever) {
        os_internal_setTimer(os_cur_process_id(), timeout);
    }

    proc_list_t waiter = 0;
    int err = os_service_co_await(&waiter);
    if (err) {
        os_service_finaly_err(err);
    }
    CritSect_leave(cs);
}

//--------------------------------------------------------------------------
//
//   os_event_t
//
//
typedef struct
{
    volatile proc_list_t   ProcessMap;
    volatile uint_fast8_t   value;
} os_event_t;

INLINE os_event_t* os_event_ctor(void* rawEv)
{
    os_event_t* ev = (os_event_t*)rawEv;
    ev->ProcessMap  = 0;
    ev->value = 0;
    return ev;
}

extern uint_fast8_t os_event_wait(os_event_t* ev, uint32_t timeout);

INLINE void os_event_signal(os_event_t* ev)
{
    CritSect_t cs = CritSect_enter();
    ev->value = 1;
    os_service_resume_all(&ev->ProcessMap);
    CritSect_leave(cs);
}

INLINE void os_event_signal_isr(os_event_t* ev)
{
    OS_ASSERT(os_kernel.ISR_NestCount);
    os_event_signal(ev);
}

//--------------------------------------------------------------------------
//
//   os_semaphore_t
//
//
typedef struct
{
    volatile proc_list_t   ProcessMap;
    uint16_t	           max_count;
    volatile int16_t       value;
} os_semaphore_t;

INLINE os_semaphore_t* os_semaphore_ctor(void* rawsm, uint32_t max_count, uint32_t initial)
{
	os_semaphore_t* sm = (os_semaphore_t*) rawsm;
	sm->ProcessMap  = 0;
	sm->max_count = max_count;
	sm->value = initial;
	return sm;
}

extern uint_fast8_t os_semaphore_wait(os_semaphore_t* sm, uint32_t timeout);

INLINE void os_semaphore_signal(os_semaphore_t* sm)
{
    CritSect_t cs = CritSect_enter();

    if( sm->value < sm->max_count ) {
        sm->value++;
    }
    os_service_resume_all(&sm->ProcessMap);

    CritSect_leave(cs);
}

INLINE void os_semaphore_signal_isr(os_semaphore_t* sm)
{
    OS_ASSERT(os_kernel.ISR_NestCount);
    os_semaphore_signal(sm);
}

INLINE void os_semaphore_reset(os_semaphore_t* sm, uint32_t initial)
{
    CritSect_t cs = CritSect_enter();
    os_service_resume_all(&sm->ProcessMap);
    sm->value = initial;
    CritSect_leave(cs);
}

INLINE void os_semaphore_reset_isr(os_semaphore_t* sm, uint32_t initial)
{
    OS_ASSERT(os_kernel.ISR_NestCount);
    os_semaphore_reset(sm, initial);
}

INLINE uint_fast8_t os_semaphore_is_signaled(const os_semaphore_t* sm)
{
    uint_fast8_t result;
    CritSect_t cs = CritSect_enter();
    result = (sm->value > 0);
    CritSect_leave(cs);
    return result;
}

INLINE uint_fast16_t os_semaphore_count(const os_semaphore_t* sm)
{
    uint_fast16_t result;
    CritSect_t cs = CritSect_enter();
    result = sm->value;
    CritSect_leave(cs);
    return result;
}

//--------------------------------------------------------------------------
//
//          os_mutex_t
//
//
extern os_mutex_t* os_mutex_ctor(uint_fast8_t recursive);

INLINE proc_id_t os_mutex_owner(const os_mutex_t* mx)
{
	CritSect_t cs = CritSect_enter();
	proc_id_t result = mx->owner;
	CritSect_leave(cs);
	return result;
}

INLINE uint_fast8_t os_mutex_is_lock(const os_mutex_t* mx)
{
    return ( os_mutex_owner(mx) == os_cur_process_id() );
}

extern uint_fast8_t os_mutex_lock(os_mutex_t* mx, os_timeout_t timeout);
extern void os_mutex_unlock(os_mutex_t* mx);

INLINE void os_mutex_unlock_isr(os_mutex_t* mx)
{
    OS_ASSERT(os_kernel.ISR_NestCount);
    os_mutex_unlock(mx);
}

//--------------------------------------------------------------------------
//
//              os_queue_t
//
//
typedef struct
{
    volatile proc_list_t ProducersProcessMap;
    volatile proc_list_t ConsumersProcessMap;
    RingBuffer_t* m_buf;
} os_queue_t;

INLINE os_queue_t* os_queue_ctor(void* rawqu, RingBuffer_t* buf)
{
	os_queue_t* qu = (os_queue_t*)rawqu;

	qu->ProducersProcessMap = 0;
	qu->ConsumersProcessMap = 0;
	qu->m_buf = buf;

	return qu;
}

INLINE uint_fast8_t os_queue_is_empty(const os_queue_t* qu)
{
	CritSect_t cs = CritSect_enter();
	uint_fast8_t result = RingBuffer_is_empty(qu->m_buf);
	CritSect_leave(cs);
	return result;
}

INLINE uint_fast8_t os_queue_is_full(const os_queue_t* qu)
{
	CritSect_t cs = CritSect_enter();
	uint_fast8_t result = RingBuffer_is_full(qu->m_buf);
	CritSect_leave(cs);
	return result;
}

extern uint_fast8_t os_queue_push(os_queue_t* qu, const void* item, os_timeout_t timeout);
extern uint_fast8_t os_queue_push_front(os_queue_t* qu, const void* item, os_timeout_t timeout);
extern uint_fast8_t os_queue_pop(os_queue_t* qu, void* item, os_timeout_t timeout);

INLINE uint_fast8_t os_queue_push_isr(os_queue_t* qu, const void* item, os_timeout_t timeout)
{
    OS_ASSERT(os_kernel.ISR_NestCount);
    return os_queue_push(qu, item, timeout);
}

INLINE uint_fast8_t os_queue_push_front_isr(os_queue_t* qu, const void* item, os_timeout_t timeout)
{
    OS_ASSERT(os_kernel.ISR_NestCount);
    return os_queue_push_front(qu, item, timeout);
}

INLINE uint_fast8_t os_queue_pop_isr(os_queue_t* qu, void* item, os_timeout_t timeout)
{
    OS_ASSERT(os_kernel.ISR_NestCount);
    return os_queue_pop(qu, item, timeout);
}


__attribute__((constructor))
static void os_process_module() {
    extern void os_process_module_();
    os_process_module_();
}


#ifdef __cplusplus
	}
#endif
#endif //_OS_SERVICE_H_
