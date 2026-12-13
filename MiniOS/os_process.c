#include <os_process.h>
#include <os_service.h>
#include <malloc.h>
#include <stdio.h>


extern void os_init_stack_frame(stack_item_t** Stack, stack_item_t* const StackBegin);

static void system_timer_stub() { }

os_kernel_t os_kernel = {
		  .CurProcessID         = INVALID_PROCESS_ID
		, .ISR_NestCount        = 1                                   // set 1 for blocked os_sched_isr
		, .dReadyMap            = os_process_tag(OS_PROCESS_IDLE_ID)  // set IDEL_process_tag
		, .cb_system_timer      = &system_timer_stub
};

os_process_t            os_process_tbl [OS_PROCESS_COUNT + 1];

//---------------------------------------------------------------------------------------
os_process_t* os_process_ctor(proc_id_t pr, void* stackArr, stack_size_t stackSz, cb_process_t exec, const char* name)
{
    OS_ASSERT(stackSz == OS_ALIGN_SIZE(stackSz));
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
        OS_ASSERT(p->proc_id == pr);

        os_kernel.pr2prio[pr] = pr;
        os_kernel.prio2pr[pr] = pr;
        os_kernel.process_exec[pr] = exec;
        p->name = name;
        p->StackPool = stackArr;
        p->StackSize = stackSz / sizeof(stack_item_t);
        p->StackPointer = p->StackPool + p->StackSize;
        os_init_stack_frame(&p->StackPointer, p->StackPool);
    }
    CritSect_leave(cs);

    return p;
}

NORETURN void os_internal_execute(void* arg)
{
    proc_id_t pr = os_cur_process_id();
    cb_process_t exec = os_kernel.process_exec[pr];
    OS_ASSERT (exec != NULL);
    os_get_process(pr)->flag = OS_FLAG_ACTIVE;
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
    for (proc_id_t pr = 0; pr < OS_PROCESS_COUNT; pr++)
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
size_t os_process_stack_slack(os_process_t* const p)
{
     size_t slack = 0;
     const stack_item_t * Stack = p->StackPool;
     while (*Stack++ == os_STACK_DEFAULT_PATTERN)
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

NORETURN static void cb_idle(void* arg)
{
    for (;;) {
    #if OS_IDLE_HOOK_ENABLE == 1
        idle_process_user_hook();
    #endif
    }
}

void os_run(proc_id_t pr_start)
{
    extern NORETURN void os_internal_start(stack_item_t *sp);

    OS_ASSERT( !os_is_running() );
    OS_ASSERT( READ_BIT(os_kernel.dReadyMap, os_process_tag(OS_PROCESS_IDLE_ID)) ); //check IDLE proces is active

    os_process_ctor(OS_PROCESS_IDLE_ID, stackIdle, sizeof(stackIdle), cb_idle, "IDLE");

    if (pr_start < OS_PROCESS_COUNT) {
        OS_ASSERT(os_kernel.pr2prio[pr_start] == pr_start);
        os_kernel.dReadyMap |= os_process_tag(pr_start);
    }

    proc_id_t pr = os_highest_prio(os_kernel.dReadyMap);
    OS_ASSERT( pr < OS_PROCESS_IDLE_ID );  //some user process must be active
    os_kernel.CurProcessID = pr;
    os_kernel.ISR_NestCount = 0;
    os_kernel.waitTick = os_now();
#if (OS_PROCESS_LEAK > 0)
    os_kernel.process_leak[pr] = OS_PROCESS_LEAK;
#endif
    stack_item_t *sp = os_get_process(pr)->StackPointer;
    os_internal_start(sp);
}

stack_item_t* os_context_switch_hook(stack_item_t* sp)
{
    os_cur_process()->StackPointer = sp;
    OS_ASSERT(*os_cur_process()->StackPool == os_STACK_DEFAULT_PATTERN); //stack overflow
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
     *  1) для убиваемого процесса сбрасывает флаг OS_FLAG_ACTIVE и переходим в режим супервизора
     *
     *  2) возобновиться выполнение процесса os_service_co_await() в контексте убиваемого процесса.
     *     Если флаг OS_FLAG_ACTIVE не устанвлен, значит процесс в режиме завершения работы (return value OS_ERR_ABORT).
     *
     *     после os_process_co_await сервис должен выполнить необходимые действия связанные с прерыванием ожидания.
     *     Суть действий - подготовить убиваемый процесс к восстановлению его нормального приоритета.
     *     Мутекс вычеркивает убиваемый процесс из дерева ожиданий.
     *     Остальные сервисы не выполняют действий, так приоритет не менялся.
     *
     *   3) вызываем os_service_finaly_err(err)
     *      Выполняется общий код обработки ошибки co_await
     *
     *   4) В случая OS_ERR_ABORT будет вызвана процедура os_process_shutdown()
     *      Она выполнит освобождение ресурсов, приведет процесс к исходному состоянию и завершит.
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

        CritSect_t cs = CritSect_enter();
        if (READ_BIT(p->flag, OS_FLAG_ACTIVE) == 0) {
            CritSect_leave(cs);
            return;
        }
        if (p->proc_id == os_cur_process_id()) {
            OS_ASSERT(0); //процесс не может убить сам себя.
            Error_Handler();
        }
        CLEAR_BIT(p->flag, OS_FLAG_ACTIVE);
        SET_BIT(os_kernel.SVisorMap, os_process_tag(p->proc_id));
        os_scheduler();
        CritSect_leave(cs);
        //процесс выполнился и зачистил себя.

        OS_ASSERT( os_kernel.pr2prio[p->proc_id] == p->proc_id );
        OS_ASSERT( os_kernel.prio2pr[p->proc_id] == p->proc_id );
        OS_ASSERT( READ_BIT(os_kernel.dReadyMap, os_process_tag(p->proc_id)) == 0 );
        OS_ASSERT( READ_BIT(os_kernel.timerMap, os_process_tag(p->proc_id)) == 0 );
        OS_ASSERT( os_kernel.serv[p->proc_id].all == 0 );
        OS_ASSERT( p->flag == 0 );
    #if (OS_PROCESS_LEAK > 0)
        os_kernel.process_leak[p->proc_id] = 0;
    #endif
        p->StackPointer = p->StackPool + p->StackSize;
        os_init_stack_frame(&(p->StackPointer), p->StackPool);
    }

#endif


void os_process_module_()
{
    static int fl_ctor = 0;
    if (fl_ctor == 0) {
        fl_ctor = 1;
        for (int n = 0; n < OS_PROCESS_COUNT + 1; n++) {
            os_kernel.pr2prio[n] = OS_DPRIO_STUB;
            os_kernel.prio2pr[n] = OS_DPRIO_STUB;
            os_get_process(n)->proc_id = n;
        }
    }
}
