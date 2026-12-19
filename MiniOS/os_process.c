#include <os_process.h>
#include <os_service.h>
#include <malloc.h>
#include <stdio.h>


extern void os_init_stack_frame(os_stack_item_t** Stack, os_stack_item_t* const StackBegin);

static void system_timer_stub() { }

os_kernel_t os_kernel = {
		  .CurProcessID         = OS_INVALID_PROCESS_ID
		, .ISR_NestCount        = 1                                   // set 1 for blocked os_sched_isr
		, .dReadyMap            = os_process_tag(OS_PROCESS_IDLE_ID)  // set IDEL_process_tag
		, .cb_system_timer      = &system_timer_stub
};

os_process_t            os_process_tbl [OS_PROCESS_COUNT + 1];

//---------------------------------------------------------------------------------------
os_process_t* os_process_ctor(os_proc_id_t pr, void* stackArr, os_stack_size_t stackSz, os_cb_process_t exec, const char* name)
{
    OS_ASSERT(stackSz == OS_STACK_ALIGN_SIZE(stackSz));
    OS_ASSERT(pr < OS_PROCESS_COUNT + 1);

    if (stackArr == NULL) {
        stackArr = malloc(stackSz);
        if (stackArr == NULL) {
            Error_Handler();
        }
    }

    os_process_t* p = os_get_process(pr);

    CritSect_t cs = CritSect_enter();
    {
        OS_ASSERT(p->StackPool == NULL);
        os_kernel.proc_exec[pr] = exec;
        os_kernel.prio2pr[pr] = pr;
        os_kernel.pr2prio[pr] = pr;
        os_kernel.uplink[pr] = OS_LINK_STUB;
        p->proc_id = pr;
        p->name = name;
        p->StackPool = stackArr;
        p->StackSize = stackSz / sizeof(os_stack_item_t);
        p->StackPointer = p->StackPool + p->StackSize;
        os_init_stack_frame(&p->StackPointer, p->StackPool);
    }
    CritSect_leave(cs);

    return p;
}

NORETURN void os_internal_execute(void* arg)
{
    os_proc_id_t pr = os_cur_process_id();
    os_cb_process_t exec = os_kernel.proc_exec[pr];
    OS_ASSERT (exec != NULL);
    os_kernel.active[pr] = 1;
    (*exec)(arg);
    Error_Handler();
}

#if (OS_PROCESS_LEAK > 0)

INLINE uint32_t* get_pc_proc() {
    uint32_t* sr;
    __asm__ __volatile__ (
        "   MRS     R3, PSP         \n"
        "   LDR     %0, [R3, #24]   \n"
        : "=r"(sr)                // output
        :                         // no input
        : "r3"                    // clobbers
    );
    return sr;
}

static void os_proc_leak_control()
{
    for (os_proc_id_t pr = 0; pr < OS_PROCESS_COUNT; pr++)
    {
        if (os_kernel.process_leak[pr] == 0) continue;
        if (--os_kernel.process_leak[pr]) continue;

        os_process_t* p = os_get_process(pr);
        printf("LEAK PROCESS(%d %s) %s os_cur_process()\n"
               "cur_id=%d  pc = %p\n"
                , p->proc_id
                , p->name
                , (p == os_cur_process()) ?  "==" : "!="
                , os_cur_process_id()
                , get_pc_proc()
        );
    #if (OS_PROCESS_LEAK_STOP != 0)
        Error_Handler();
    #endif
    }
}
#endif

/*
 * System timer stuff.
 */
#if (OS_SYSTICK_HANDLER == 1)
void SysTick_Handler()
{
    os_ISR_enter();
    os_kernel.tickCount++;
    (*os_kernel.cb_system_timer)();
    os_system_timer_isr();
#if (OS_PROCESS_LEAK > 0)
    if ((os_now() & 0xff) == 0) {
        os_proc_leak_control();
    }
#endif
    os_ISR_leave();
}
#endif

//------------------------------------------------------------------------------
#if OS_DEBUG_ENABLE == 1
uint16_t os_process_stack_slack(os_process_t* const p)
{
    uint16_t slack = 0;
     const os_stack_item_t * Stack = p->StackPool;
     while (*Stack++ == OS_STACK_DEFAULT_PATTERN)
         slack++;
     return slack;
}
#endif // OS_DEBUG_ENABLE

//------------------------------------------------------------------------------
//
//
//   Idle Process
//
//
static uint8_t stackIdle [OS_PROCESS_IDLE_STACK];

static void cb_idle(void* arg)
{
    for (;;) {
    #if OS_IDLE_HOOK_ENABLE == 1
        idle_process_user_hook();
    #endif
    }
}

void os_run(os_proc_id_t pr_start)
{
    extern NORETURN void os_internal_start(os_stack_item_t *sp);

    OS_ASSERT( !os_is_running() );
    OS_ASSERT( READ_BIT(os_kernel.dReadyMap, os_process_tag(OS_PROCESS_IDLE_ID)) ); //check IDLE proces is active

    for (int n = 0; n < OS_PROCESS_COUNT; n++) {
        if (os_get_process(n)->StackPool == NULL) {
            os_get_process(n)->proc_id = n;
        }
    }

    os_process_ctor(OS_PROCESS_IDLE_ID, stackIdle, sizeof(stackIdle), cb_idle, "IDLE");

    if (pr_start < OS_PROCESS_COUNT) {
        OS_ASSERT(os_kernel.pr2prio[pr_start] == pr_start);
        os_kernel.dReadyMap |= os_process_tag(pr_start);
    }

    os_proc_id_t pr = os_highest_prio(os_kernel.dReadyMap);
    OS_ASSERT( pr < OS_PROCESS_IDLE_ID );  //some user process must be active
    os_kernel.CurProcessID = pr;
    os_kernel.ISR_NestCount = 0;
    os_kernel.waitTick = os_now();
#if (OS_PROCESS_LEAK > 0)
    os_kernel.process_leak[pr] = OS_PROCESS_LEAK;
#endif
    os_stack_item_t *sp = os_get_process(pr)->StackPointer;
    os_internal_start(sp);
}

os_stack_item_t* os_context_switch_hook(os_stack_item_t* sp)
{
    os_cur_process()->StackPointer = sp;
    OS_ASSERT(*os_cur_process()->StackPool == OS_STACK_DEFAULT_PATTERN); //stack overflow
    os_kernel.CurProcessID = os_kernel.SchedProcessID;
#if (OS_PROCESS_LEAK > 0)
    os_kernel.process_leak[os_kernel.CurProcessID] = OS_PROCESS_LEAK;
#endif
    sp = os_cur_process()->StackPointer;
    return sp;
}

//------------------------------------------------------------------------------
#if OS_PROCESS_RESTART_ENABLE == 1
    //Есть проблема "Утечка мутексов".
    //пример: процесс удерживает мутекс и висит на ожидании получения сообщения через os_queue_t
    //При вызове os_process_terminate надо разблокировать все ресурсы процесса и убить процесс.

    //Процесс содержит список захваченных ресурсов p->mtx_list на 4 элемента
    // os_process_shutdown() освобождает ресурсы при завершении процесса

    /*
     *  os_process_terminate()  описание выполнения.
     *
     *  1) для убиваемого процесса сбрасываем флаг OS_FLAG_ACTIVE и переходим в режим супервизора
     *
     *  2) возобновиться выполнение процесса os_service_co_await() в контексте убиваемого процесса.
     *     Если флаг OS_FLAG_ACTIVE не устанвлен, значит процесс в режиме завершения работы (return value OS_ERR_ABORT).
     *
     *     после os_process_co_await сервис должен выполнить необходимые действия связанные с прерыванием ожидания.
     *     Суть действий - выполнить необходимый clean up и восстановить нормальный приоритет процесса.
     *     Мутекс пересчитывает приоритеты для поддеревьев.
     *     Остальные сервисы не выполняют действий, так как приоритет не меняли.
     *
     *   3) вызываем os_service_finaly_err(err)
     *      Выполняется общий код обработки ошибки os_service_co_await.
     *      В частности, освобожение ресурсов удерживаемых процессом и вызов s_shutdown
     *
     *   4) os_process_shutdown()
     *      Приведет процесс к исходному состоянию и завершит.
     *
     *      os_process_shutdown() специфицирована как NORETUR.
     *      Бит процесса сброшен в dReadyMap и вызывается os_shceduler().
     *      Возврата из процедуры не будет! (Отказ от диспетчирезации процесса).
     */

    void os_process_terminate(os_process_t* p)
    {
        //Для удалени процесса p нужен вспомогательный процесс, который зачистит его стек
        //Поэтому процесс не может удалить сам себя.
        //Можно решить на прикладном уровне, запустить отдельный процесс который будет обрабатывать запросы на удалене

        os_proc_id_t pr = p->proc_id;
        CritSect_t cs = CritSect_enter();
        if (!os_kernel.active[pr]) {
            CritSect_leave(cs);
            return;
        }
        if (pr == os_cur_process_id()) {
            OS_ASSERT(0); //процесс не может убить сам себя.
            Error_Handler();
        }
        os_kernel.active[pr] = 0;
        SET_BIT(os_kernel.SVisorMap, os_process_tag(pr));
        os_scheduler();
    #if (OS_PROCESS_LEAK > 0)
        os_kernel.process_leak[pr] = 0;
    #endif
        CritSect_leave(cs);

        //процесс выполнился и зачистил себя.
        OS_ASSERT( os_kernel.pr2prio[pr] == pr);
        OS_ASSERT( os_kernel.prio2pr[pr] == pr);
        OS_ASSERT( os_kernel.uplink[pr] == OS_LINK_STUB );
        OS_ASSERT( READ_BIT(os_kernel.dReadyMap, os_process_tag(pr)) == 0 );
        OS_ASSERT( READ_BIT(os_kernel.timerMap, os_process_tag(pr)) == 0 );
        OS_ASSERT( os_kernel.proc_serv[pr].all == 0 );

        p->StackPointer = p->StackPool + p->StackSize;
        os_init_stack_frame(&(p->StackPointer), p->StackPool);
    }

#endif
