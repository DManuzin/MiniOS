#ifndef _OS_KERNEL_H_
#define _OS_KERNEL_H_

#include <os_def.h>

#ifdef __cplusplus
	extern "C" {
#endif

#ifndef NULL
#define NULL (0u)
#endif

#ifndef SET_BIT
#define SET_BIT(REG, BIT)     ((REG) |= (BIT))
#endif

#ifndef CLEAR_BIT
#define CLEAR_BIT(REG, BIT)   ((REG) &= ~(BIT))
#endif

#ifndef READ_BIT
#define READ_BIT(REG, BIT)    ((REG) & (BIT))
#endif

#ifndef ALIGN_SIZE
#define ALIGN_SIZE(size, N) (((size) + N - 1U) & ~(N-1U))
#endif

    extern os_kernel_t              os_kernel;
    extern os_process_t             os_process_tbl[OS_PROCESS_COUNT + 1];
    extern os_mutex_t               os_mutex_arr[];

    INLINE uint32_t         os_now() { return os_kernel.tickCount; }
    extern void             os_run(proc_id_t start);

    INLINE os_process_t*    os_get_process(proc_id_t pid)   { return &os_process_tbl[pid]; }
    INLINE os_process_t*    os_cur_process()                { return os_get_process( os_kernel.CurProcessID ); }
    INLINE proc_id_t        os_cur_process_id()             { return os_kernel.CurProcessID; }
    #define                 os_process_tag(pr)              ((proc_tag_t) (0x80000000UL >> pr))
    INLINE proc_id_t        os_highest_prio(proc_list_t pm) { return __builtin_clz(pm); }
    INLINE proc_tag_t       os_dprio_tag(proc_id_t pr)      { return os_process_tag(os_kernel.pr2prio[pr]); }
    INLINE void             os_set_process_ready  (const proc_id_t pr)  { OS_ASSERT(pr < OS_PROCESS_COUNT && os_kernel.pr2prio[pr] < OS_PROCESS_COUNT); SET_BIT( os_kernel.dReadyMap, os_dprio_tag(pr) ); }
    INLINE void             os_set_process_unready(const proc_id_t pr)  { OS_ASSERT(pr < OS_PROCESS_COUNT && os_kernel.pr2prio[pr] < OS_PROCESS_COUNT); CLEAR_BIT( os_kernel.dReadyMap, os_dprio_tag(pr) ); }

    INLINE os_mutex_t*      os_get_mutex(uint_fast8_t id)   { return &os_mutex_arr[id]; }
    INLINE uint_fast8_t     os_is_running() { return (os_kernel.CurProcessID != INVALID_PROCESS_ID) ? 1 : 0; }

    //Установить динамический приоритет процессу
    INLINE void os_set_dprio(proc_id_t pr, proc_prio_t prio)
    {
        OS_ASSERT(prio <= pr); //динамический приоритет можно установить только выше натурального
        proc_tag_t tag = READ_BIT(os_kernel.dReadyMap, os_dprio_tag(pr));
        os_kernel.prio2pr[pr]   = OS_DPRIO_STUB;
        os_kernel.pr2prio[prio] = OS_DPRIO_STUB;

        os_kernel.prio2pr[prio] = pr;
        os_kernel.pr2prio[pr] = prio;
        if (tag) {
            CLEAR_BIT(os_kernel.dReadyMap, tag);
            SET_BIT(os_kernel.dReadyMap, os_dprio_tag(pr));
        }
    }

    INLINE int os_compare_time(os_timeout_t a, os_timeout_t b)
    {
        //сравнение в кольце вычетов зависит от размера операндов
        if (sizeof(os_timeout_t) == 2) {
            return (int16_t)(a - b);
        }
        else if (sizeof(os_timeout_t) == 4) {
            return (int32_t)(a - b);
        }
    }

#include <os_target.h>

    INLINE void os_scheduler()
    {
        extern void os_internal_sched();

        if (os_kernel.ISR_NestCount == 0)
            os_internal_sched();
    }

    INLINE void os_sched_isr()
    {
        proc_id_t next;
        next = (os_kernel.SVisorMap) ? os_highest_prio(os_kernel.SVisorMap)
                                     : os_kernel.prio2pr[os_highest_prio(os_kernel.dReadyMap)];
        if (next != os_kernel.CurProcessID) {
            os_kernel.SchedProcessID = next;
            raise_context_switch();
        }
    }

    //-----------------------------------------------------------------------------
    //
    //     The Critical Section
    //
    //
    INLINE CritSect_t CritSect_enter()
    {
        CritSect_t state = get_interrupt_state();
        disable_interrupts();
        return state;
    }

    INLINE void CritSect_leave(CritSect_t state)
    {
        set_interrupt_state(state);
    }

    //--------------------------------------------------------------------------
    //
    //      OS ISR support
    //
    //
    INLINE void os_ISR_enter()
    {
        CritSect_t cs = CritSect_enter();
        os_kernel.ISR_NestCount++;
        CritSect_leave(cs);
    }

    INLINE void os_ISR_leave()
    {
        CritSect_t cs = CritSect_enter();
        if (--os_kernel.ISR_NestCount == 0) {
            os_sched_isr();
        }
        CritSect_leave(cs);
    }


#ifdef __cplusplus
	}
#endif
#endif //_OS_KERNEL_H_
