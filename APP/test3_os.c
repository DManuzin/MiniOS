#include "MiniOS.h"
#include "stdio.h"
#include "stdlib.h"
#include "applib.h"

#pragma GCC diagnostic ignored "-Wunused-const-variable"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-function"


static proc_list_t prio0 = os_process_tag(0);
static proc_list_t prio1 = os_process_tag(1);
static proc_list_t prio2 = os_process_tag(2);
static proc_list_t prio3 = os_process_tag(3);
static proc_list_t prio4 = os_process_tag(4);
static proc_list_t prio5 = os_process_tag(5);
static proc_list_t prio6 = os_process_tag(6);
static proc_list_t prio7 = os_process_tag(7);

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
static NORETURN void cb_proc7(void* v) { struct cmd_t cmd; while (1){ if (os_queue_pop(&q7, &cmd, os_WaitForever)) (*cmd.exec)(); }}


//=================================================================================================================
static void st_lock_mtx1() { os_mutex_lock(mtx1, os_WaitForever); }
static void st_lock_mtx2() { os_mutex_lock(mtx2, os_WaitForever); }
static void st_unlock_mtx1() { os_mutex_unlock(mtx1); }
static void st_unlock_mtx2() { os_mutex_unlock(mtx2); }

static void st_wake_up4() { os_process_force_wake_up( os_get_process(4) ); }
static void st_wake_up3() { os_process_force_wake_up( os_get_process(3) ); }


static NORETURN void cb_proc6(void* arg)
{
    os_sleep(5);

    printf("Test 3.1 start\n");

    cmd(&q7, st_lock_mtx2);
    ASSERT(mtx2->owner == INVALID_PROCESS_ID);
    ASSERT(os_kernel.pr2prio[5] == 5);
    ASSERT(os_kernel.pr2prio[7] == 7);
    printf("  pr7 query lock mtx2 (process7 blocked 5,6)\n");

    cmd(&q5, st_lock_mtx2);
    ASSERT(mtx2->owner == 5);
    ASSERT(os_kernel.pr2prio[5] == 5);
    ASSERT(os_kernel.pr2prio[7] == 7);
    printf("  pr5 query lock mtx2 ok (pr7 wait in dReadyMap)\n");

    os_sleep(1);
    ASSERT(mtx2->owner == 5);
    ASSERT(os_kernel.pr2prio[5] == 5);
    ASSERT(os_kernel.pr2prio[7] == 32);
    ASSERT( mtx2->ProcessMap == os_process_tag(7) );
    printf("  sleep(1) work pr7 add to mtx2->ProcessMap\n");

    cmd(&q5, st_unlock_mtx2);
    ASSERT(mtx2->owner == INVALID_PROCESS_ID);
    ASSERT(os_kernel.pr2prio[5] == 5);
    ASSERT(os_kernel.pr2prio[7] == 7);
    ASSERT(mtx2->ProcessMap == 0);
    ASSERT(os_kernel.dReadyMap & os_process_tag(7));

    printf("  pr5 cancel wait mtx2, pr7 wait in dReadyMap. mtx2 not locked\n");

    os_sleep(1); //from work pr7
    ASSERT(mtx2->owner == 7);
    ASSERT(os_kernel.pr2prio[5] == 5);
    ASSERT(os_kernel.pr2prio[7] == 7);
    printf("  slepp(1) work pr7 and locked mtx2\n");

    cmd(&q5, st_lock_mtx2);
    ASSERT(mtx2->owner == 7);
    ASSERT(os_kernel.pr2prio[5] == 32);
    ASSERT(os_kernel.pr2prio[7] == 5);
    ASSERT( mtx2->ProcessMap == os_process_tag(5) );
    printf("  pr5 query lock mtx2 -> mtx2 locked pr7. change priority\n");

    cmd(&q7, st_unlock_mtx2);  //pr7 исполниться сразу, его приоритет поднят до 5
    //следом без паузы исполнится pr5 на своем приоритете
    ASSERT(mtx2->owner == 5);
    ASSERT(os_kernel.pr2prio[5] == 5);
    ASSERT(os_kernel.pr2prio[7] == 7);
    ASSERT( mtx2->ProcessMap == 0 );
    printf("  pr7 unlock mtx2-> dprio(7)==5 executed immediately, schedule and mtx2 lock pr5\n");

    cmd(&q5, st_unlock_mtx2);
    ASSERT(mtx2->owner == INVALID_PROCESS_ID);
    ASSERT(os_kernel.pr2prio[5] == 5);
    ASSERT(os_kernel.pr2prio[7] == 7);
    printf("  pr5 unlock mtx2\n");

    printf("Test 3.1 finish\n");


    //==========================================================
    printf("Test 3.2 start\n");
    //мутекс открыт на 5 приоритете, на 4 приоритете ставим в очередь
    //wake_up 4 процесса, цепочка наследований развалилась
    //приводим в исходное состяние, закрыть мутекс на 5

    cmd(&q5, st_lock_mtx2);
    printf("  pr5 unlock mtx2\n");

    cmd(&q4, st_lock_mtx2);  //подмена приоритета, 4 переходит в ожидание
    ASSERT(mtx2->owner == 5);
    ASSERT(os_kernel.pr2prio[4] == 32);
    ASSERT(os_kernel.pr2prio[5] == 4);
    ASSERT( mtx2->ProcessMap == prio4 );
    printf("  pr4 wait lock mtx2, revert prio 4 <-> 5\n");

    cmd(&q1, st_wake_up4); //пробудили процесс ожидающий мутекс
    ASSERT(mtx2->owner == 5);
    ASSERT(os_kernel.pr2prio[4] == 4);
    ASSERT(os_kernel.pr2prio[5] == 5);
    ASSERT( mtx2->ProcessMap == 0 );
    ASSERT(q4.ConsumersProcessMap);
    ASSERT(q4.ProducersProcessMap == 0);
    printf("  pr4 wake up, resotre prio 4,5\n");

    cmd(&q5, st_unlock_mtx2);
    ASSERT(mtx2->owner == INVALID_PROCESS_ID);
    ASSERT(os_kernel.pr2prio[4] == 4);
    ASSERT(os_kernel.pr2prio[5] == 5);
    printf("  pr5 unlock mtx2\n");

    printf("Test 3.2 finish\n");

    //==========================================================
    printf("Test 3.3 start\n");
    //мутекс открыт на 5 приоритете, на 4, 3 приоритете ставим в очередь
    //wake_up 3 процесса, цепочка наследований перестроилась
    //приводим в исходное состяние, снять блокировку на 3, затем на 5

    ASSERT(os_kernel.pr2prio[3] == 3);
    ASSERT(os_kernel.pr2prio[4] == 4);
    ASSERT(os_kernel.pr2prio[5] == 5);

    cmd(&q5, st_lock_mtx2);
    printf("  pr5 unlock mtx2\n");

    cmd(&q4, st_lock_mtx2); //подмена приор
    ASSERT(mtx2->owner == 5);
    ASSERT(os_kernel.pr2prio[4] == 32);
    ASSERT(os_kernel.pr2prio[5] == 4);
    printf("  pr4 unlock mtx2\n");

    cmd(&q3, st_lock_mtx2);  //подмена приор
    ASSERT(mtx2->owner == 5);
    ASSERT(os_kernel.pr2prio[3] == 32);
    ASSERT(os_kernel.pr2prio[4] == 32);
    ASSERT(os_kernel.pr2prio[5] == 3);
    ASSERT( mtx2->ProcessMap == (prio4|prio3) );
    printf("  pr4 wait lock mtx2, revert prio\n");

    cmd(&q1, st_wake_up3);
    ASSERT(mtx2->owner == 5);
    ASSERT(os_kernel.pr2prio[3] == 3);
    ASSERT(os_kernel.pr2prio[4] == 32);
    ASSERT(os_kernel.pr2prio[5] == 4);
    ASSERT( mtx2->ProcessMap == prio4 );
    printf("  pr4 wake up, resotre prio\n");

    cmd(&q3, st_lock_mtx2);  //восстановить блокировку на 3
    ASSERT(mtx2->owner == 5);
    ASSERT(os_kernel.pr2prio[3] == 32);
    ASSERT(os_kernel.pr2prio[4] == 32);
    ASSERT(os_kernel.pr2prio[5] == 3);
    ASSERT( mtx2->ProcessMap == (prio4|prio3) );
    printf("  pr4 wait lock mtx2, revert prio 4\n");

    cmd(&q1, st_wake_up4);
    ASSERT(mtx2->owner == 5);
    ASSERT(os_kernel.pr2prio[3] == 32);
    ASSERT(os_kernel.pr2prio[4] == 4);
    ASSERT(os_kernel.pr2prio[5] == 3);
    ASSERT( mtx2->ProcessMap == prio3 );
    printf("  pr4 wake up, resotre prio\n");

    cmd(&q5, st_unlock_mtx2);
    ASSERT(mtx2->owner == 3);
    cmd(&q3, st_unlock_mtx2);
    ASSERT(mtx2->owner == INVALID_PROCESS_ID);
    ASSERT(os_kernel.pr2prio[3] == 3);
    ASSERT(os_kernel.pr2prio[4] == 4);
    ASSERT(os_kernel.pr2prio[5] == 5);
    printf("  pr5 unlock mtx2\n");

    printf("Test 3.3 finish\n");
    printf("Stop\n");

    while(1) {
        os_sleep(100);
    }
}

/*

pr1 пытается захватить mtx1  прерван по wake_up

pr2 процесс готов работать, но его держит низкоприоритетный процесс, который держит mtx1

pr3 процесс ждущий mtx1 Нужен для контроля второй смены приоритета

pr4 процесс готовый работать, но блокированный низкоприоритетным потоком

pr5 процесс ждущий мутекс 2

pr6 процесс удерживает мутекс 1 и управляет тестом

pr7 процесс удерживающий мутекс 2

 */

void test3_run()
{
    os_process_ctor(1, NULL, 800, cb_proc1, "test_pr1");
    os_process_ctor(2, NULL, 800, cb_proc2, "test_pr2");
    os_process_ctor(3, NULL, 800, cb_proc3, "test_pr3");
    os_process_ctor(4, NULL, 800, cb_proc4, "test_pr4");
    os_process_ctor(5, NULL, 800, cb_proc5, "test_pr5");
    os_process_ctor(6, NULL, 800, cb_proc6, "test_pr6");
    os_process_ctor(7, NULL, 800, cb_proc7, "test_pr7");

    os_queue_ctor(&q1, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q2, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q3, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q4, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q5, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q7, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );

    mtx1 = os_mutex_ctor(0);
    mtx2 = os_mutex_ctor(0);

    os_kernel.dReadyMap |= os_process_tag(1);
    os_kernel.dReadyMap |= os_process_tag(2);
    os_kernel.dReadyMap |= os_process_tag(3);
    os_kernel.dReadyMap |= os_process_tag(4);
    os_kernel.dReadyMap |= os_process_tag(5);
    os_kernel.dReadyMap |= os_process_tag(6);
    os_kernel.dReadyMap |= os_process_tag(7);
    os_scheduler();
}
