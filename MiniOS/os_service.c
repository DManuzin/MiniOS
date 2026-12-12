#include <os_process.h>
#include <os_service.h>


//--------------------------------------------------------------------------
int os_service_co_await(volatile proc_list_t* waiters_map)
{
    proc_list_t prTag = os_process_tag( os_kernel.CurProcessID );
    CLEAR_BIT(os_kernel.dReadyMap, os_dprio_tag( os_kernel.CurProcessID ));     // remove process from dReadyMap
    SET_BIT(*waiters_map, prTag);                                               // put current process to wait map

    os_scheduler();

    if (READ_BIT(os_kernel.SVisorMap, prTag)) {
        // режим супервизора (time out, wake up, terminate)
        CLEAR_BIT(os_kernel.SVisorMap, prTag);
        CLEAR_BIT(os_kernel.timerMap, prTag);
    #if OS_PROCESS_RESTART_ENABLE == 1
        if (READ_BIT(os_cur_process()->flag, OS_FLAG_ACTIVE) == 0) {
            CLEAR_BIT(*waiters_map, prTag);

            os_service_list_t* ids = &os_kernel.serv[os_kernel.CurProcessID];
            if (ids->all != 0) {
                os_kernel.ISR_NestCount++;
                for (int n = 0; n < sizeof(ids->list); n++)
                {
                    if (ids->list[n] == 0)
                        continue;
                    os_mutex_t* mx = os_get_mutex(ids->list[n]);
                    OS_ASSERT(mx->owner == os_cur_process_id());
                    mx->count = 1;
                    os_mutex_unlock(mx);
                }
                os_kernel.ISR_NestCount--;
                OS_ASSERT(os_kernel.serv[os_kernel.CurProcessID].all == 0);
            }

            return OS_ERR_ABORT;
        }
    #endif
    }

    proc_list_t wait = *waiters_map;
    if (wait & prTag) {
        CLEAR_BIT(wait, prTag);
        *waiters_map = wait;
        return OS_ERR_TMO;  //time out or wake up
    }

    return OS_ERR_OK;       //normal service resume
}

static proc_list_t os_get_best_path(proc_id_t node, proc_list_t cur_path)
{
    proc_list_t best_path = cur_path;
    proc_list_t node_link;

    if (os_kernel.serv[node].all) {
        node_link  = os_get_mutex(os_kernel.serv[node].list[0])->ProcessMap;
        node_link |= os_get_mutex(os_kernel.serv[node].list[1])->ProcessMap;
        node_link |= os_get_mutex(os_kernel.serv[node].list[2])->ProcessMap;
        node_link |= os_get_mutex(os_kernel.serv[node].list[3])->ProcessMap;

        while (node_link) {
            node = os_highest_prio(node_link);
            proc_tag_t tag = os_process_tag(node);
            SET_BIT(cur_path, tag);
            CLEAR_BIT(node_link, tag);
            proc_list_t rv = os_get_best_path(node, cur_path); //рекурсия
            if (best_path < rv) {
                best_path = rv;
            }
        }
    }
    return best_path;
}

//найти "лучший" путь по дереву ожидания
//лучший путь это цепочка узлов от корня до одного из конечных узлов, содержащий процесс с максимальным приоритетом
//выполняем обход по дереву (LRN), при достижении конечного узла фиксируем лучший путь
proc_list_t os_get_resume_path(proc_list_t wait)
{
    proc_list_t best_path = 0;
    proc_tag_t tag;
    proc_id_t pr;

    for (; wait; CLEAR_BIT(wait, tag)) {
        pr = os_highest_prio(wait);
        tag = os_process_tag(pr);
        proc_list_t rv = os_get_best_path(pr, tag);
        if (best_path < rv) {
            best_path = rv;
        }
    }
    return best_path;
}

void os_service_resume_all(proc_list_t volatile * waiters_map)
{
    //Процесс мог отскочить по таймауту, тогда он присутствует и в dReadyMap и в waiters_map
    //os_service_co_await сбросит лишний бит, но сейчас он нужен для формирования результата os_service_co_await

    int do_sched = 0;
    proc_id_t pr;
    proc_tag_t tag;

    for (proc_list_t waiters = *waiters_map; waiters; CLEAR_BIT(waiters, os_process_tag(pr))) {
        pr = os_highest_prio(waiters);
        OS_ASSERT(os_kernel.pr2prio[pr] != OS_DPRIO_STUB);
        tag = os_dprio_tag(pr);
        if ((os_kernel.dReadyMap & tag) == 0) {
            SET_BIT(os_kernel.dReadyMap, tag);
            CLEAR_BIT(*waiters_map, os_process_tag(pr));
            do_sched = 1;
        }
    }

    if (do_sched) {
        os_scheduler();
    }
}

//--------------------------------------------------------------------------
//  активировать процесс из списка ожидания
//
void os_service_resume_next_ready (volatile proc_list_t* waiters_map)
{
    proc_list_t wait = *waiters_map;
    if (wait) {
        //вычислить лучший путь в дереве ожидания
        proc_list_t path = os_get_resume_path(wait);
        OS_ASSERT(wait & path);

        //следующий к запуску процесс лежит на пересечении лучшего пути и списка ожидания
        proc_id_t next_pr = os_highest_prio(wait & path);
        CLEAR_BIT(*waiters_map, os_process_tag(next_pr)); //удалим из списка ожидания

        //перевод процесса next_pr в активное состояние (изъять из области ожидания)
        //Внимание! приоритет процесса определяется по старшему биту "лучшего пути"
        proc_id_t hi_prio = os_highest_prio(path);
        os_set_dprio(next_pr, hi_prio);
        SET_BIT(os_kernel.dReadyMap, os_process_tag(hi_prio));
    }
}

//--------------------------------------------------------------------------
//
//   os_event_t
//
//
uint_fast8_t os_event_wait(os_event_t* ev, uint32_t timeout)
{
    uint_fast8_t result = 0;
    CritSect_t cs = CritSect_enter();

    if (ev->value != 0) {
        //resource is free
        goto lb_enter;
    }
    if (timeout == 0) {
        //resource busy, exit no wait
        goto lb_exit;
    }

    // wait resource
    os_process_t* p = os_cur_process();
    if (timeout < os_WaitForever) {
        os_internal_setTimer(p->proc_id, timeout);
    }
    for (;;) {
        int err = os_service_co_await (&ev->ProcessMap);
        if (err) {
            os_service_finaly_err(err);
            goto lb_exit;
        }
        if (ev->value != 0) {
            os_internal_delTimer(p->proc_id);
            goto lb_enter;
        }
    }

lb_enter:
    // attach resource
    ev->value = 0;
    result = 1;

lb_exit:
    CritSect_leave(cs);
    return result;
}

//--------------------------------------------------------------------------
//
//   os_semaphore_t
//
//
uint_fast8_t os_semaphore_wait(os_semaphore_t* sm, uint32_t timeout)
{
    uint_fast8_t result = 0;
    CritSect_t cs = CritSect_enter();

    if (sm->value > 0) {
        //resource is free
        goto lb_enter;
    }
    if (timeout == 0) {
        //resource busy, exit no wait
        goto lb_exit;
    }

    // wait resource
    os_process_t* p = os_cur_process();
    if (timeout < os_WaitForever) {
        os_internal_setTimer(p->proc_id, timeout);
    }
    for (;;) {
        int err = os_service_co_await (&sm->ProcessMap);
        if (err) {
            os_service_finaly_err(err);
            goto lb_exit;
        }

        if (sm->value > 0) {
            os_internal_delTimer(p->proc_id);
            goto lb_enter;
        }
    }

lb_enter:
    // attach resource
    sm->value--;
    result = 1;

lb_exit:
    CritSect_leave(cs);
    return result;
}

//--------------------------------------------------------------------------
//
//      os_queue_t
//
//
uint_fast8_t os_queue_push(os_queue_t* qu, const void* item, os_timeout_t timeout)
{
    uint_fast8_t result = 0;
    CritSect_t cs = CritSect_enter();

    if (!RingBuffer_is_full(qu->m_buf)) {
        //resource is free
        goto lb_enter;
    }
    if (timeout == 0) {
        //resource busy, exit no wait
        goto lb_exit;
    }

    // wait resource
    os_process_t* p = os_cur_process();
    if (timeout < os_WaitForever) {
        os_internal_setTimer(p->proc_id, timeout);
    }
    for (;;) {
        int err = os_service_co_await (&qu->ProducersProcessMap);
        if (err) {
            os_service_finaly_err(err);
            goto lb_exit;
        }

        if (!RingBuffer_is_full(qu->m_buf)) {
            os_internal_delTimer(p->proc_id);
            goto lb_enter;
        }
    }

lb_enter:
    // attach resource
    RingBuffer_write(qu->m_buf, item);
    os_service_resume_all(&qu->ConsumersProcessMap);
    result = 1;

lb_exit:
    CritSect_leave(cs);
    return result;
}

uint_fast8_t os_queue_push_front(os_queue_t* qu, const void* item, os_timeout_t timeout)
{
    uint_fast8_t result = 0;
    CritSect_t cs = CritSect_enter();

    if (!RingBuffer_is_full(qu->m_buf)) {
        //resource is free
        goto lb_enter;
    }
    if (timeout == 0) {
        //resource busy, exit no wait
        goto lb_exit;
    }

    // wait resource
    os_process_t* p = os_cur_process();
    if (timeout < os_WaitForever) {
        os_internal_setTimer(p->proc_id, timeout);
    }
    for (;;) {
        int err = os_service_co_await (&qu->ProducersProcessMap);
        if (err) {
            os_service_finaly_err(err);
            goto lb_exit;
        }

        if (!RingBuffer_is_full(qu->m_buf)) {
            os_internal_delTimer(p->proc_id);
            goto lb_enter;
        }
    }

lb_enter:
    // attach resource
    RingBuffer_write_front(qu->m_buf, item);
    os_service_resume_all(&qu->ConsumersProcessMap);
    result = 1;

lb_exit:
    CritSect_leave(cs);
    return result;
}

uint_fast8_t os_queue_pop(os_queue_t* qu, void* item, os_timeout_t timeout)
{
    uint_fast8_t result = 0;
    CritSect_t cs = CritSect_enter();

    if (!RingBuffer_is_empty(qu->m_buf)) {
        //resource is free
        goto lb_enter;
    }
    if (timeout == 0) {
        //resource busy, exit no wait
        goto lb_exit;
    }

    // wait resource
    if (timeout < os_WaitForever) {
        os_internal_setTimer(os_cur_process_id(), timeout);
    }
    for (;;) {
        int err = os_service_co_await (&qu->ConsumersProcessMap);
        if (err) {
            os_service_finaly_err(err);
            goto lb_exit;
        }

        if (!RingBuffer_is_empty(qu->m_buf)) {
            os_internal_delTimer(os_cur_process_id());
            goto lb_enter;
        }
    }

lb_enter:
    // attach resource
    RingBuffer_read(qu->m_buf, item);
    os_service_resume_all(&qu->ProducersProcessMap);
    result = 1;

lb_exit:
    CritSect_leave(cs);
    return result;
}


