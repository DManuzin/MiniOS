#ifndef _OS_PROCESS_H_
#define _OS_PROCESS_H_

#include <os_kernel.h>


#ifdef __cplusplus
	extern "C" {
#endif

extern os_process_t* os_process_ctor(proc_id_t pid, void* stackArr, stack_size_t stackSz, cb_process_t exec, const char* name);
extern uint32_t os_process_stack_slack(os_process_t* const p);
#if OS_PROCESS_RESTART_ENABLE == 1
    extern void os_process_terminate(os_process_t* p);
#endif

INLINE void os_internal_delTimer(proc_id_t pr) { CLEAR_BIT(os_kernel.timerMap, os_process_tag(pr)); }

INLINE void os_internal_setTimer(proc_id_t pr, os_timeout_t delay)
{
    OS_ASSERT(delay < os_WaitForever);

    os_timeout_t value = os_now() + delay;
    os_kernel.timer[pr] = value;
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
    proc_id_t       pr;
    proc_list_t     tag;
    os_timeout_t    minTick = os_now() + 15000;

    for (proc_list_t tmWork = os_kernel.timerMap; tmWork; CLEAR_BIT(tmWork, tag)) {
        pr = os_highest_prio(tmWork);
        tag = os_process_tag(pr);

        if (os_compare_time(os_kernel.timer[pr], os_now()) <= 0) {
            CLEAR_BIT(os_kernel.timerMap, tag);
            SET_BIT(os_kernel.SVisorMap, os_process_tag(pr));
        }
        else if (os_compare_time(os_kernel.timer[pr], minTick) < 0) {
            minTick = os_kernel.timer[pr];
        }
    }
    os_kernel.waitTick = minTick;
    CritSect_leave(cs);
}

#if OS_PROCESS_RESTART_ENABLE == 1
INLINE NORETURN void os_process_shutdown()
{
    //заглушить процесс
    OS_ASSERT(os_kernel.pr2prio[os_cur_process_id()] == os_cur_process_id());
    OS_ASSERT(os_kernel.prio2pr[os_cur_process_id()] == os_cur_process_id());
    CLEAR_BIT( os_kernel.dReadyMap, os_process_tag(os_cur_process_id()) );
    os_scheduler();
    OS_ASSERT(0);
    __builtin_unreachable();
}
#endif

INLINE void os_process_force_wake_up(os_process_t* p)
{
    CritSect_t cs = CritSect_enter();
    OS_ASSERT(READ_BIT(p->flag, OS_FLAG_ACTIVE));
    os_kernel.SVisorMap |= os_process_tag(p->proc_id);
    os_scheduler();
    CritSect_leave(cs);
}

INLINE void os_process_wake_up(os_process_t* p)
{
    CritSect_t cs = CritSect_enter();
    OS_ASSERT(READ_BIT(p->flag, OS_FLAG_ACTIVE));
    if ( READ_BIT(os_kernel.timerMap, os_process_tag(p->proc_id)) ) {
        os_kernel.SVisorMap |= os_process_tag(p->proc_id);
        os_scheduler();
    }
    CritSect_leave(cs);
}

INLINE void os_process_start(os_process_t* p)
{
    OS_ASSERT(READ_BIT(p->flag, OS_FLAG_ACTIVE) == 0);
    OS_ASSERT(os_kernel.pr2prio[p->proc_id] == p->proc_id);
    OS_ASSERT(os_kernel.prio2pr[p->proc_id] == p->proc_id);

    CritSect_t cs = CritSect_enter();
    p->flag = OS_FLAG_ACTIVE;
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
