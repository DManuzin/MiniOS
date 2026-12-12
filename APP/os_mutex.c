#include "os_process.h"
#include "os_service.h"

/*
 *      Мутексы алоцированы статически, размер массива до 255
 *      Ограничение связано с тем, что mutex_id имеет тип uint8_t.
 *      Процесс ведет учет захваченных мутексов в своем локальном списке os_process_t::mtx_list
 *
 *      Мутекс 0 является заглушкой. Смысл в том, что его список ожидания всегда пустой=
 */

os_mutex_t  os_mutex_arr[OS_MUTEX_COUNT];


os_mutex_t* os_mutex_ctor(uint_fast8_t recursive)
{
    static uint_fast8_t    mutex_idx = 0;

    if (mutex_idx >= OS_MUTEX_COUNT) {
        Error_Handler();        //переполнение таблицы мутексов
        return NULL;
    }

    mutex_idx++;
    os_mutex_t* mx = os_get_mutex(mutex_idx);
    mx->ProcessMap = 0;
    mx->owner = INVALID_PROCESS_ID;
    mx->count = 0;
    mx->recursive = recursive;
    mx->mutex_id = mutex_idx;

    return mx;
}

uint_fast8_t os_mutex_lock(os_mutex_t* mx, os_timeout_t timeout)
{
    uint_fast8_t result = 0;
    CritSect_t cs = CritSect_enter();

    if (mx->owner == INVALID_PROCESS_ID) {
        //resource is free
        goto lb_enter;
    }
    if (mx->owner == os_cur_process_id()) {
        // mutex is already acquired
        if ( !mx->recursive ) {
            Error_Handler();
        }
        goto lb_recursive;
    }
    if (timeout == 0) {
        //resource busy, exit no wait
        goto lb_exit;
    }

    // wait resource
    if (timeout < os_WaitForever) {
        os_internal_setTimer(os_cur_process_id(), timeout);
    }

    OS_ASSERT(os_kernel.pr2prio[os_cur_process_id()] != OS_DPRIO_STUB);
    OS_ASSERT(os_kernel.pr2prio[mx->owner] != OS_DPRIO_STUB);

    //перевод входящего процесса в состояние ожидания
    CLEAR_BIT(os_kernel.dReadyMap, os_dprio_tag(os_kernel.CurProcessID));

    proc_id_t aprio = os_kernel.pr2prio[os_cur_process_id()];
    OS_ASSERT(aprio != OS_DPRIO_STUB);
    os_kernel.pr2prio[aprio] = OS_DPRIO_STUB;
    os_kernel.pr2prio[os_cur_process_id()] = OS_DPRIO_STUB;
    os_kernel.prio2pr[os_cur_process_id()] = OS_DPRIO_STUB;
    os_kernel.prio2pr[aprio] = OS_DPRIO_STUB;

    //возможно, приоритет процесса mx->owner нужно поднять
    if (os_kernel.pr2prio[mx->owner] > aprio) {
        os_set_dprio(mx->owner, aprio);
    }

    for (;;) {
        int err = os_service_co_await(&mx->ProcessMap);
        OS_ASSERT(mx->owner != os_cur_process_id());
        //Важно! mx->ProcessMap не содержит в списке текущий процесс. Его уже вычеркнул os_service_co_await
        OS_ASSERT(READ_BIT(mx->ProcessMap, os_process_tag(os_cur_process_id())) == 0);

        if (err) {
            //В данной точке мы ждем через os_service_co_await доступности мутекса. Из этого следует:
            //  1) Текущий процесс не является владельцем мутекса, так как он его ждет.
            //  2) Если была подмена приоритета на наш процесс, то os_kernel.pr2prio[mx->owner] == os_cur_process_id()
            if (os_kernel.pr2prio[mx->owner] == os_cur_process_id()) {
                //При расчете нового приоритета производим оценку дерева в широком смысле,
                //т.е. все захваченные ресурсы корневого процесса участвуют в формировании нового приоритета.
                //Важно! mx->ProcessMap не содержит в списке текущий процесс. Его уже вычеркнул os_service_co_await
                // смотри выше. OS_ASSERT(READ_BIT(mx->ProcessMap, os_process_tag(os_cur_process_id())) == 0);

                proc_list_t path = os_get_resume_path(os_process_tag(mx->owner));
                OS_ASSERT(path & os_process_tag(mx->owner));
                os_set_dprio(mx->owner, os_highest_prio(path));
            }
            //Важно! os_service_co_await вычеркнул текущий процесс из списка ожидания сервиса,
            //и дерево зависимостей разделилось на два отдельных дерева. Верхнее дерево уже пересчитали (см. код выше)
            //Текущий процесс стал корнем нижнего дерева, выводим процесс из состояния ожидания и рассчитываем его приоритет.
            proc_list_t path = os_get_resume_path(os_process_tag(os_cur_process_id()));
            os_set_dprio(os_cur_process_id(), os_highest_prio(path));
            os_service_finaly_err(err);
            goto lb_exit;
        }

        if (mx->owner == INVALID_PROCESS_ID) {
            //процесс вышел из состояния ожидания по естественным причинам
            os_internal_delTimer(os_cur_process_id());
            goto lb_enter;
        }
    }

lb_enter:
    // attach resource
    if (os_cur_process_id() != INVALID_PROCESS_ID) {
        OS_ASSERT(mx->count == 0);
        OS_ASSERT(os_kernel.pr2prio[os_kernel.CurProcessID] != OS_DPRIO_STUB);
        uint8_t* ids = (uint8_t*) &os_kernel.serv[os_cur_process_id()].list[0];
             if (ids[3] == 0) ids[3] = mx->mutex_id;
        else if (ids[2] == 0) ids[2] = mx->mutex_id;
        else if (ids[1] == 0) ids[1] = mx->mutex_id;
        else if (ids[0] == 0) ids[0] = mx->mutex_id;
        else Error_Handler();  //Список мутексов процесса переполнился
    }
    mx->owner = os_cur_process_id();

lb_recursive:
    mx->count++;
    result = 1;

lb_exit:
    CritSect_leave(cs);
    return result;
}

void os_mutex_unlock(os_mutex_t* mx)
{
    CritSect_t cs = CritSect_enter();

    OS_ASSERT(mx->owner == os_cur_process_id());
    OS_ASSERT(mx->count > 0);

    if (mx->owner == os_cur_process_id()) {
        if (--mx->count == 0 && mx->owner != INVALID_PROCESS_ID) {
            //вычеркнуть мутекс из списка ресурсов процесса
            uint8_t* ids = (uint8_t*) &os_kernel.serv[os_cur_process_id()].list[0];
                 if (ids[3] == mx->mutex_id) ids[3] = 0;
            else if (ids[2] == mx->mutex_id) ids[2] = 0;
            else if (ids[1] == mx->mutex_id) ids[1] = 0;
            else { OS_ASSERT(ids[0] == mx->mutex_id); ids[0] = 0; }

            if (os_kernel.pr2prio[os_kernel.CurProcessID] != OS_DPRIO_STUB) {
                os_set_dprio(os_cur_process_id(), os_cur_process_id()); //вернуть процесс на родной приоритет
            }
            mx->owner = INVALID_PROCESS_ID;  //освободить мутекс
            os_service_resume_next_ready(&mx->ProcessMap); //активировать процесс из списка ожидания
        }
    }
    CritSect_leave(cs);
}

