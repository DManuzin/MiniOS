#include "MiniOS.h"
#include "stdio.h"
#include "stdlib.h"
#include "applib.h"

#pragma GCC diagnostic ignored "-Wunused-const-variable"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-function"


static os_proc_list_t tag0 = os_process_tag(0);
static os_proc_list_t tag1 = os_process_tag(1);
static os_proc_list_t tag2 = os_process_tag(2);
static os_proc_list_t tag3 = os_process_tag(3);
static os_proc_list_t tag4 = os_process_tag(4);
static os_proc_list_t tag5 = os_process_tag(5);
static os_proc_list_t tag6 = os_process_tag(6);
static os_proc_list_t tag7 = os_process_tag(7);
static os_proc_list_t tag8 = os_process_tag(8);

static os_queue_t  q0;
static os_queue_t  q1;
static os_queue_t  q2;
static os_queue_t  q3;
static os_queue_t  q4;
static os_queue_t  q5;
static os_queue_t  q6;
static os_queue_t  q7;

static os_mutex_t*   mtx1;
static os_mutex_t*   mtx2;
static os_mutex_t*   mtx3;
static os_mutex_t*   mtx4;

struct cmd_t {
    void (*exec)();
};

static void cmd(os_queue_t* qu, void (*exec)())
{
    struct cmd_t fn;
    fn.exec = exec;
    os_queue_push(qu, &fn, os_WaitForever);
}

static NORETURN void cb_proc0(void* v) { struct cmd_t cmd; while (1){ if (os_queue_pop(&q0, &cmd, os_WaitForever)) (*cmd.exec)(); }}
static NORETURN void cb_proc1(void* v) { struct cmd_t cmd; while (1){ if (os_queue_pop(&q1, &cmd, os_WaitForever)) (*cmd.exec)(); }}
static NORETURN void cb_proc2(void* v) { struct cmd_t cmd; while (1){ if (os_queue_pop(&q2, &cmd, os_WaitForever)) (*cmd.exec)(); }}
static NORETURN void cb_proc3(void* v) { struct cmd_t cmd; while (1){ if (os_queue_pop(&q3, &cmd, os_WaitForever)) (*cmd.exec)(); }}
static NORETURN void cb_proc4(void* v) { struct cmd_t cmd; while (1){ if (os_queue_pop(&q4, &cmd, os_WaitForever)) (*cmd.exec)(); }}
static NORETURN void cb_proc5(void* v) { struct cmd_t cmd; while (1){ if (os_queue_pop(&q5, &cmd, os_WaitForever)) (*cmd.exec)(); }}
static NORETURN void cb_proc6(void* v) { struct cmd_t cmd; while (1){ if (os_queue_pop(&q6, &cmd, os_WaitForever)) (*cmd.exec)(); }}
static NORETURN void cb_proc7(void* v) { struct cmd_t cmd; while (1){ if (os_queue_pop(&q7, &cmd, os_WaitForever)) (*cmd.exec)(); }}

static void restart_proc()
{
    for (int n = 7; n >= 0; n--) {
        os_process_terminate(os_get_process(n));
        os_process_start(os_get_process(n));
    }
}

//=================================================================================================================
static void st_lock_mtx1() { os_mutex_lock(mtx1, os_WaitForever); }
static void st_lock_mtx1_tm2() { os_mutex_lock(mtx1, 2); }
static void st_lock_mtx2() { os_mutex_lock(mtx2, os_WaitForever); }
static void st_lock_mtx2_tm2() { os_mutex_lock(mtx2, 2); }
static void st_lock_mtx2_tm5() { os_mutex_lock(mtx2, 5); }
static void st_lock_mtx3() { os_mutex_lock(mtx3, os_WaitForever); }
static void st_lock_mtx3_tm2() { os_mutex_lock(mtx3, 2); }
static void st_lock_mtx3_tm5() { os_mutex_lock(mtx3, 5); }
static void st_lock_mtx4() { os_mutex_lock(mtx4, os_WaitForever); }
static void st_unlock_mtx1() { os_mutex_unlock(mtx1); }
static void st_unlock_mtx2() { os_mutex_unlock(mtx2); }
static void st_unlock_mtx3() { os_mutex_unlock(mtx3); }
static void st_unlock_mtx4() { os_mutex_unlock(mtx4); }

static void st_wake_up3() { os_process_force_wake_up( os_get_process(3) ); }
static void st_wake_up4() { os_process_force_wake_up( os_get_process(4) ); }
static void st_sleep_2s() { os_sleep(2000); }
static void st_terminate0() { os_process_terminate(os_get_process(0)); }
static void st_terminate3() { os_process_terminate(os_get_process(3)); }
static void st_empty() {}

static void test_build(int arg)
{
    //test_build(3);  //pr7 захват mtx3 с таймаутом 2; pr1 захват mtx2 с таймаутом 5
    //test_build(4);  //pr7 захват mtx3 с таймаутом 5; pr1 захват mtx2 с таймаутом 2
    //test_build(5);  //pr7 захват mtx3 с таймаутом 2; pr1 захват mtx2 с таймаутом 2; ; pr3 захват mtx1 с таймаутом 2

    cmd(&q7, st_lock_mtx1);
    cmd(&q7, st_lock_mtx2);
    ASSERT(os_kernel.pr2prio[7] == 7);

    cmd(&q3, st_lock_mtx4);
    ASSERT(os_kernel.pr2prio[3] == 3);

    cmd(&q5, st_lock_mtx2);
    ASSERT(os_kernel.pr2prio[7] == 5); ASSERT(os_kernel.prio2pr[5] == 7);

    if (arg == 4 || arg == 5)
        cmd(&q1, st_lock_mtx2_tm2);
    else if (arg == 3)
        cmd(&q1, st_lock_mtx2_tm5);
    else
        cmd(&q1, st_lock_mtx2);
    ASSERT(os_kernel.pr2prio[7] == 1);

    if (arg == 5)
        cmd(&q2, st_lock_mtx1_tm2);
    else
        cmd(&q2, st_lock_mtx1);
    ASSERT(os_kernel.pr2prio[7] == 1);

    cmd(&q4, st_lock_mtx3);
    ASSERT(os_kernel.pr2prio[4] == 4);

    cmd(&q6, st_lock_mtx1);
    ASSERT(os_kernel.pr2prio[7] == 1); ASSERT(os_kernel.prio2pr[1] == 7);

    cmd(&q3, st_lock_mtx3);
    ASSERT(os_kernel.pr2prio[4] == 3); ASSERT(os_kernel.prio2pr[3] == 4);
    ASSERT(os_kernel.uplink[3] == 4);

    if (arg == 3 || arg == 5)
        cmd(&q7, st_lock_mtx3_tm2);
    else if (arg == 4)
        cmd(&q7, st_lock_mtx3_tm5);
    else
        cmd(&q7, st_lock_mtx3);
    ASSERT(os_kernel.pr2prio[4] == 1);
    ASSERT(mtx1->owner == 7);
    ASSERT(mtx2->owner == 7);
    ASSERT(mtx3->owner == 4);
    ASSERT(mtx4->owner == 3);
    ASSERT(mtx1->ProcessMap == (tag2|tag6));
    ASSERT(mtx2->ProcessMap == (tag1|tag5));
    ASSERT(mtx3->ProcessMap == (tag3|tag7));
    ASSERT(mtx4->ProcessMap == 0);

    ASSERT(os_kernel.pr2prio[4] == 1);
    ASSERT(os_kernel.prio2pr[1] == 4);
    ASSERT(os_kernel.active[4]);
    ASSERT(os_kernel.uplink[1] < OS_LINK_STUB);
    ASSERT(os_kernel.uplink[2] < OS_LINK_STUB);
    ASSERT(os_kernel.uplink[3] < OS_LINK_STUB);
    ASSERT(os_kernel.uplink[5] < OS_LINK_STUB);
    ASSERT(os_kernel.uplink[6] < OS_LINK_STUB);
    ASSERT(os_kernel.uplink[7] < OS_LINK_STUB);

    ASSERT(q4.ConsumersProcessMap == tag4);
    ASSERT(q4.ProducersProcessMap == 0);
    cmd(&q4, st_empty);
}

static NORETURN void cb_proc8(void* arg)
{
    os_sleep(5);

#if 1
    printf("Test 5.0 start\n");

    cmd(&q7, st_lock_mtx2);
    cmd(&q4, st_lock_mtx3);
    cmd(&q3, st_lock_mtx3);
    ASSERT(mtx3->ProcessMap == tag3);

    cmd(&q7, st_lock_mtx3);
    ASSERT(mtx3->ProcessMap == (tag7|tag3));
    ASSERT(mtx3->owner == 4);
    ASSERT(mtx2->owner == 7);
    ASSERT(os_kernel.active[4]);
    ASSERT(os_kernel.uplink[3] == 4);
    ASSERT(os_kernel.uplink[7] == 4);

    cmd(&q4, st_unlock_mtx3);
    ASSERT(mtx3->owner == 3);
    ASSERT(mtx3->ProcessMap == tag7);

    cmd(&q3, st_unlock_mtx3);
    cmd(&q7, st_unlock_mtx3);
    cmd(&q7, st_unlock_mtx2);

    printf("Test 5.0 final\n");

    //=============================================================================
    printf("Test 5.1 start\n");
    test_build(1);

    //отпустить mtx3
    cmd(&q4, st_unlock_mtx3);
    ASSERT(mtx3->owner == 7);
    ASSERT(mtx3->ProcessMap == (tag3));
    ASSERT(os_kernel.pr2prio[4] == 4);

    os_process_terminate(os_get_process(7));
    ASSERT(mtx3->owner == 3);
    ASSERT(mtx4->owner == 3);
    ASSERT(mtx1->owner == 2);
    ASSERT(mtx2->owner == 1);
    ASSERT(mtx1->ProcessMap == tag6);
    ASSERT(mtx2->ProcessMap == tag5);

    printf("Test 5.1 finish\n");
#endif

    //=============================================================================
    // Проверка терминации процесса на сложном дереве зависимостей
    printf("Test 5.2 start\n");
    restart_proc();
    test_build(2);

    os_process_terminate(os_get_process(7));
    ASSERT(mtx3->owner == 4);
    ASSERT(mtx4->owner == 3);
    ASSERT(mtx1->owner == 2);
    ASSERT(mtx2->owner == 1);

    ASSERT(mtx1->ProcessMap == tag6);
    ASSERT(mtx2->ProcessMap == tag5);
    ASSERT(mtx3->ProcessMap == tag3);
    ASSERT(mtx4->ProcessMap == 0);

    printf("Test 5.2 finish\n");

    //=================================================================================
    // Проверка таймаута os_mutex_lock на сложной структуре
    printf("Test 5.3 start\n");
    restart_proc();
    test_build(3);  //pr7 захват mtx3 с таймаутом 2; pr1 захват mtx2 с таймаутом 5

    ASSERT(os_kernel.pr2prio[4] == 1);
    ASSERT(os_kernel.uplink[7] < OS_LINK_STUB);
    ASSERT(mtx1->owner == 7);
    ASSERT(mtx2->owner == 7);
    ASSERT(mtx3->owner == 4);
    ASSERT(mtx4->owner == 3);
    ASSERT(mtx1->ProcessMap == (tag2|tag6));
    ASSERT(mtx2->ProcessMap == (tag1|tag5));
    ASSERT(mtx3->ProcessMap == (tag3|tag7));
    ASSERT(mtx4->ProcessMap == 0);

    os_sleep(3);
    ASSERT(mtx1->ProcessMap == (tag2|tag6));
    ASSERT(mtx2->ProcessMap == (tag1|tag5));
    ASSERT(mtx3->ProcessMap == (tag3));
    ASSERT(mtx4->ProcessMap == 0);
    ASSERT(os_kernel.uplink[1] < OS_LINK_STUB);
    ASSERT(os_kernel.pr2prio[7] == 1);
    ASSERT(mtx1->owner == 7);
    ASSERT(mtx2->owner == 7);
    ASSERT(mtx3->owner == 4);
    ASSERT(mtx4->owner == 3);

    os_sleep(4);
    ASSERT(mtx1->ProcessMap == (tag2|tag6));
    ASSERT(mtx2->ProcessMap == (tag5));
    ASSERT(mtx3->ProcessMap == (tag3));
    ASSERT(mtx4->ProcessMap == 0);
    ASSERT(os_kernel.pr2prio[1] == 1);
    ASSERT(os_kernel.uplink[2] < OS_LINK_STUB);
    ASSERT(os_kernel.pr2prio[7] == 2);
    ASSERT(mtx1->owner == 7);
    ASSERT(mtx2->owner == 7);
    ASSERT(mtx3->owner == 4);
    ASSERT(mtx4->owner == 3);

    os_process_force_wake_up( os_get_process(2) );
    ASSERT(mtx1->ProcessMap == (tag6));
    ASSERT(mtx2->ProcessMap == (tag5));
    ASSERT(mtx3->ProcessMap == (tag3));
    ASSERT(mtx4->ProcessMap == 0);
    ASSERT(os_kernel.pr2prio[1] == 1);
    ASSERT(os_kernel.pr2prio[2] == 2);
    ASSERT(os_kernel.pr2prio[7] == 5);
    ASSERT(mtx1->owner == 7);
    ASSERT(mtx2->owner == 7);
    ASSERT(mtx3->owner == 4);
    ASSERT(mtx4->owner == 3);

    printf("Test 5.3 finish\n");

    //=================================================================================
    // Проверка таймаута os_mutex_lock на сложной структуре
    printf("Test 5.4 start\n");
    restart_proc();
    test_build(4);  //pr7 захват mtx3 с таймаутом 5; pr1 захват mtx2 с таймаутом 2

    ASSERT(os_kernel.pr2prio[4] == 1);
    ASSERT(os_kernel.uplink[7] < OS_LINK_STUB);
    ASSERT(mtx1->owner == 7);
    ASSERT(mtx2->owner == 7);
    ASSERT(mtx3->owner == 4);
    ASSERT(mtx4->owner == 3);
    ASSERT(mtx1->ProcessMap == (tag2|tag6));
    ASSERT(mtx2->ProcessMap == (tag1|tag5));
    ASSERT(mtx3->ProcessMap == (tag3|tag7));
    ASSERT(mtx4->ProcessMap == 0);

    os_sleep(3);
    ASSERT(mtx1->ProcessMap == (tag2|tag6));
    ASSERT(mtx2->ProcessMap == (tag5));
    ASSERT(mtx3->ProcessMap == (tag3|tag7));
    ASSERT(mtx4->ProcessMap == 0);
    ASSERT(os_kernel.pr2prio[7] == 1);
    ASSERT(os_kernel.active[1]);
    ASSERT(os_kernel.uplink[2] < OS_LINK_STUB);
    ASSERT(os_kernel.uplink[7] < OS_LINK_STUB);
    ASSERT(os_kernel.pr2prio[4] == 2);
    ASSERT(mtx1->owner == 7);
    ASSERT(mtx2->owner == 7);
    ASSERT(mtx3->owner == 4);
    ASSERT(mtx4->owner == 3);

    os_sleep(4);
    ASSERT(mtx1->ProcessMap == (tag2|tag6));
    ASSERT(mtx2->ProcessMap == (tag5));
    ASSERT(mtx3->ProcessMap == (tag3));
    ASSERT(mtx4->ProcessMap == 0);
    ASSERT(os_kernel.pr2prio[1] == 1);
    ASSERT(os_kernel.uplink[2] < OS_LINK_STUB);
    ASSERT(os_kernel.pr2prio[7] == 2);
    ASSERT(mtx1->owner == 7);
    ASSERT(mtx2->owner == 7);
    ASSERT(mtx3->owner == 4);
    ASSERT(mtx4->owner == 3);

    os_process_force_wake_up( os_get_process(2) );
    ASSERT(mtx1->ProcessMap == (tag6));
    ASSERT(mtx2->ProcessMap == (tag5));
    ASSERT(mtx3->ProcessMap == (tag3));
    ASSERT(mtx4->ProcessMap == 0);
    ASSERT(os_kernel.pr2prio[1] == 1);
    ASSERT(os_kernel.pr2prio[2] == 2);
    ASSERT(os_kernel.pr2prio[7] == 5);
    ASSERT(mtx1->owner == 7);
    ASSERT(mtx2->owner == 7);
    ASSERT(mtx3->owner == 4);
    ASSERT(mtx4->owner == 3);

    printf("Test 5.4 finish\n");

    //=================================================================================
    // Проверка таймаута os_mutex_lock на сложной структуре. Одновременное срабатывание таймеров
    printf("Test 5.5 start\n");
    restart_proc();
    os_sleep(1);
    test_build(5);  //pr7 захват mtx3 с таймаутом 2; pr1 захват mtx2 с таймаутом 2; ; pr3 захват mtx1 с таймаутом 2

    ASSERT(os_kernel.pr2prio[4] == 1);
    ASSERT(os_kernel.uplink[7] < OS_LINK_STUB);
    ASSERT(mtx1->owner == 7);
    ASSERT(mtx2->owner == 7);
    ASSERT(mtx3->owner == 4);
    ASSERT(mtx4->owner == 3);
    ASSERT(mtx1->ProcessMap == (tag2|tag6));
    ASSERT(mtx2->ProcessMap == (tag1|tag5));
    ASSERT(mtx3->ProcessMap == (tag3|tag7));
    ASSERT(mtx4->ProcessMap == 0);

    os_sleep(4);
    ASSERT(mtx1->ProcessMap == (tag6));
    ASSERT(mtx2->ProcessMap == (tag5));
    ASSERT(mtx3->ProcessMap == (tag3));
    ASSERT(mtx4->ProcessMap == 0);
    ASSERT(os_kernel.pr2prio[1] == 1);
    ASSERT(os_kernel.pr2prio[2] == 2);
    ASSERT(os_kernel.pr2prio[7] == 5);
    ASSERT(mtx1->owner == 7);
    ASSERT(mtx2->owner == 7);
    ASSERT(mtx3->owner == 4);
    ASSERT(mtx4->owner == 3);

    printf("Test 5.5 finish\n");
    printf("Stop\n");

    //=================================================================================

    while(1) {
        os_sleep(100);
    }
}

void test5_run()
{
    os_process_ctor(0, NULL, 1200, cb_proc0, "test_pr0");
    os_process_ctor(1, NULL, 1200, cb_proc1, "test_pr1");
    os_process_ctor(2, NULL, 1200, cb_proc2, "test_pr2");
    os_process_ctor(3, NULL, 1200, cb_proc3, "test_pr3");
    os_process_ctor(4, NULL, 1200, cb_proc4, "test_pr4");
    os_process_ctor(5, NULL, 1200, cb_proc5, "test_pr5");
    os_process_ctor(6, NULL, 1200, cb_proc6, "test_pr6");
    os_process_ctor(7, NULL, 1200, cb_proc7, "test_pr7");
    os_process_ctor(8, NULL, 1600, cb_proc8, "test_pr8");

    os_queue_ctor(&q0, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q1, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q2, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q3, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q4, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q5, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q6, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q7, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );

    mtx1 = os_mutex_ctor(1);
    mtx2 = os_mutex_ctor(1);
    mtx3 = os_mutex_ctor(1);
    mtx4 = os_mutex_ctor(1);

    //os_kernel.dReadyMap |= os_process_tag(0);
    os_kernel.dReadyMap |= os_process_tag(1);
    os_kernel.dReadyMap |= os_process_tag(2);
    os_kernel.dReadyMap |= os_process_tag(3);
    os_kernel.dReadyMap |= os_process_tag(4);
    os_kernel.dReadyMap |= os_process_tag(5);
    os_kernel.dReadyMap |= os_process_tag(6);
    os_kernel.dReadyMap |= os_process_tag(7);
    os_kernel.dReadyMap |= os_process_tag(8);

    os_scheduler();
}
