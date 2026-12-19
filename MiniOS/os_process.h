#ifndef _OS_PROCESS_H_
#define _OS_PROCESS_H_

#include <os_kernel.h>


#ifdef __cplusplus
	extern "C" {
#endif

extern os_process_t* os_process_ctor(os_proc_id_t pid, void* stackArr, os_stack_size_t stackSz, os_cb_process_t exec, const char* name);
extern uint16_t os_process_stack_slack(os_process_t* const p);
#if OS_PROCESS_RESTART_ENABLE == 1
    extern void os_process_terminate(os_process_t* p);
#endif

INLINE void os_internal_delTimer(os_proc_id_t pr) { CLEAR_BIT(os_kernel.timerMap, os_process_tag(pr)); }

INLINE void os_internal_setTimer(os_proc_id_t pr, os_timeout_t delay)
{
    OS_ASSERT(delay < os_WaitForever);

    os_timeout_t value = os_now() + delay;
    os_kernel.proc_timer[pr] = value;
    if (os_compare_time(value, os_kernel.waitTick) < 0) {
        os_kernel.waitTick = value;
    }
    SET_BIT(os_kernel.timerMap, os_process_tag(pr));
}

INLINE void os_system_timer_isr()
{
    if (os_compare_time(os_now(), os_kernel.waitTick) < 0) {
        return;
    }

    CritSect_t      cs = CritSect_enter();
    os_proc_id_t       pr;
    os_proc_list_t     tag;
    os_timeout_t    minTick = os_now() + 15000;

    for (os_proc_list_t tmWork = os_kernel.timerMap; tmWork; CLEAR_BIT(tmWork, tag)) {
        pr = os_highest_prio(tmWork);
        tag = os_process_tag(pr);

        if (os_compare_time(os_kernel.proc_timer[pr], os_now()) <= 0) {
            CLEAR_BIT(os_kernel.timerMap, tag);
            SET_BIT(os_kernel.SVisorMap, tag);
        }
        else if (os_compare_time(os_kernel.proc_timer[pr], minTick) < 0) {
            minTick = os_kernel.proc_timer[pr];
        }
    }
    os_kernel.waitTick = minTick;
    CritSect_leave(cs);
}

#if OS_PROCESS_RESTART_ENABLE == 1

extern void os_mutex_unlock(os_mutex_t* mx);

INLINE NORETURN void os_process_shutdown(os_proc_id_t pr)
{
    OS_ASSERT (!os_kernel.active[pr]);
    {
        os_service_list_t* ids = &os_kernel.proc_serv[pr];
        if (ids->all != 0) {
            os_kernel.ISR_NestCount++;
            for (unsigned n = 0; n < sizeof(ids->list); n++)
            {
                if (ids->list[n] == 0)
                    continue;
                os_mutex_t* mx = os_get_mutex(ids->list[n]);
                OS_ASSERT(mx->owner == pr);
                mx->count = 1;
                os_mutex_unlock(mx);
            }
            os_kernel.ISR_NestCount--;

            OS_ASSERT(os_kernel.proc_serv[pr].all == 0);
            OS_ASSERT(os_kernel.pr2prio[pr] == pr);
            OS_ASSERT(os_kernel.prio2pr[pr] == pr);
        }
    }

    //заглушить процесс
    CLEAR_BIT( os_kernel.dReadyMap, os_process_tag(os_cur_process_id()) );
    os_scheduler();
    OS_ASSERT(0);
    __builtin_unreachable();
}
#endif

INLINE void os_process_force_wake_up(os_process_t* p)
{
    CritSect_t cs = CritSect_enter();
    OS_ASSERT(os_kernel.active[p->proc_id]);
    os_kernel.SVisorMap |= os_process_tag(p->proc_id);
    os_scheduler();
    CritSect_leave(cs);
}

INLINE void os_process_wake_up(os_process_t* p)
{
    CritSect_t cs = CritSect_enter();
    OS_ASSERT(os_kernel.active[p->proc_id]);
    if ( READ_BIT(os_kernel.timerMap, os_process_tag(p->proc_id)) ) {
        os_kernel.SVisorMap |= os_process_tag(p->proc_id);
        os_scheduler();
    }
    CritSect_leave(cs);
}

INLINE void os_process_set_exec(os_process_t* p, os_cb_process_t exe)
{
    os_kernel.proc_exec[p->proc_id] = exe;
}

INLINE void os_process_start(os_process_t* p)
{
    OS_ASSERT(!os_kernel.active[p->proc_id]);
    OS_ASSERT(os_kernel.pr2prio[p->proc_id] == p->proc_id);
    OS_ASSERT(os_kernel.prio2pr[p->proc_id] == p->proc_id);

    CritSect_t cs = CritSect_enter();
    os_kernel.active[p->proc_id] = 1;
    os_kernel.dReadyMap |= os_process_tag(p->proc_id);
    os_scheduler();
    CritSect_leave(cs);
}

INLINE uint_fast8_t os_process_is_sleeping(const os_process_t* p)
{
    uint_fast8_t result;
    CritSect_t cs = CritSect_enter();
    result = ( READ_BIT(os_kernel.timerMap, os_process_tag(p->proc_id)) ) ?  1 : 0;
    CritSect_leave(cs);
    return result;
}

INLINE uint_fast8_t os_process_is_suspended(const os_process_t* p)
{
    uint_fast8_t result;
    CritSect_t cs = CritSect_enter();
    result = READ_BIT(os_kernel.dReadyMap, os_process_tag(os_kernel.pr2prio [p->proc_id])) ?   0 : 1;
    CritSect_leave(cs);
    return result;
}

#ifdef __cplusplus
	}
#endif
#endif //_OS_PROCESS_H_
