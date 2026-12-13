#include "MiniOS.h"
#include "stdio.h"
#include "stdlib.h"
#include "applib.h"

/*  Тест на простейшие действия с мутексом.
 *  1. открыть/закрыть мутекс, в том числе рекурсивный
 *  2. захватить мутекс из двух процессов без перестановки приоритетов
 *  3. захватить мутекс из двух процессов с перестановкой приоритетов
 */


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


static void st_lock_mtx1() { os_mutex_lock(mtx1, os_WaitForever); }
static void st_lock_mtx2() { os_mutex_lock(mtx2, os_WaitForever); }
static void st_unlock_mtx1() { os_mutex_unlock(mtx1); }
static void st_unlock_mtx2() { os_mutex_unlock(mtx2); }


static NORETURN void cb_proc6(void* v)
{
  if (1) {
    printf("Test 1.1 start\n" "4:lock mtx1; 3:lock mtx2; unlock 4,5\n");
    cmd(&q4, st_lock_mtx1);
    cmd(&q4, st_lock_mtx1);
    cmd(&q3, st_lock_mtx2);
    ASSERT(mtx1->owner == 4);
    ASSERT(mtx1->count == 2);
    ASSERT(mtx2->owner == 3);
    ASSERT(mtx2->count == 1);
    ASSERT(os_kernel.pr2prio[3] == 3);
    ASSERT(os_kernel.pr2prio[4] == 4);

    cmd(&q4, st_unlock_mtx1);
    cmd(&q3, st_unlock_mtx2);
    cmd(&q4, st_unlock_mtx1);
    ASSERT(mtx1->owner == INVALID_PROCESS_ID);
    ASSERT(mtx2->owner == INVALID_PROCESS_ID);
    ASSERT(os_kernel.pr2prio[3] == 3);
    ASSERT(os_kernel.pr2prio[4] == 4);
    printf("Test 1.1 finish\n");
  }

    printf("Test 1.2 start\n" "4:lock mtx1; 5:lock mtx1; unlock 4; unlock 5\n");
    cmd(&q4, st_lock_mtx1);
    ASSERT(mtx1->owner == 4);
    ASSERT(os_kernel.pr2prio[4] == 4);

    cmd(&q5, st_lock_mtx1);
    ASSERT(mtx1->owner == 4);
    ASSERT(os_kernel.pr2prio[5] == 32);

    cmd(&q4, st_unlock_mtx1);
    ASSERT(mtx1->owner == 5);
    ASSERT(os_kernel.pr2prio[4] == 4);
    ASSERT(os_kernel.pr2prio[5] == 5);

    cmd(&q5, st_unlock_mtx1);
    ASSERT(mtx1->owner == INVALID_PROCESS_ID);
    ASSERT(os_kernel.pr2prio[4] == 4);
    ASSERT(os_kernel.pr2prio[5] == 5);
    printf("Test 1.2 finish\n");

    printf("Test 1.3 start\n" "5:lock mtx1; 3:lock mtx1; unlock 5; unlock 3\n");
    cmd(&q5, st_lock_mtx1);
    ASSERT(mtx1->owner == 5);
    ASSERT(os_kernel.pr2prio[5] == 5);

    cmd(&q3, st_lock_mtx1);   //5 должен перескочить на 3 приоритет
    ASSERT(os_kernel.pr2prio[5] == 3);
    ASSERT(mtx1->owner == 5);
    ASSERT(os_kernel.pr2prio[3] == 32);

    cmd(&q5, st_unlock_mtx1);
    ASSERT(os_kernel.pr2prio[3] == 3);
    ASSERT(os_kernel.pr2prio[5] == 5);
    ASSERT(mtx1->owner == 3);

    cmd(&q3, st_unlock_mtx1);
    ASSERT(mtx1->owner == INVALID_PROCESS_ID);
    ASSERT(os_kernel.pr2prio[3] == 3);
    ASSERT(os_kernel.pr2prio[5] == 5);
    printf("Test 1.3 finish\n");

    printf("Stop\n");
    while(1) os_sleep(10);
}


void test1_run()
{
    os_process_ctor(0, NULL, 1200, cb_proc0, "test_pr0");
    os_process_ctor(1, NULL, 1200, cb_proc1, "test_pr1");
    os_process_ctor(2, NULL, 1200, cb_proc2, "test_pr2");
    os_process_ctor(3, NULL, 1200, cb_proc3, "test_pr3");
    os_process_ctor(4, NULL, 1200, cb_proc4, "test_pr4");
    os_process_ctor(5, NULL, 1200, cb_proc5, "test_pr5");
    os_process_ctor(6, NULL, 2000, cb_proc6, "test_pr6");
    os_process_ctor(7, NULL, 1200, cb_proc7, "test_pr7");

    os_queue_ctor(&q0, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q1, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q2, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q3, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q4, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q5, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );
    os_queue_ctor(&q7, RingBuffer_ctor(NULL, 1, sizeof(struct cmd_t)) );

    mtx1 = os_mutex_ctor(1);
    mtx2 = os_mutex_ctor(1);

    os_kernel.dReadyMap |= os_process_tag(0);
    os_kernel.dReadyMap |= os_process_tag(1);
    os_kernel.dReadyMap |= os_process_tag(2);
    os_kernel.dReadyMap |= os_process_tag(3);
    os_kernel.dReadyMap |= os_process_tag(4);
    os_kernel.dReadyMap |= os_process_tag(5);
    os_kernel.dReadyMap |= os_process_tag(6);
    os_kernel.dReadyMap |= os_process_tag(7);

    os_scheduler();
}
