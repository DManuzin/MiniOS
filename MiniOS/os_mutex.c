#include "os_process.h"
#include "os_service.h"

/*
 *      Мутексы алоцированы статически, размер массива до 255
 *      Ограничение связано с тем, что mutex_id имеет тип uint8_t.
 *      Процесс ведет учет захваченных мутексов в своем списке os_kernel_t.proc_serv[proc_id]
 *
 *      Мутекс 0 является заглушкой. Смысл в том, что его список ожидания всегда пустой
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
    mx->owner = OS_INVALID_PROCESS_ID;
    mx->count = 0;
    mx->recursive = recursive;
    mx->mutex_id = mutex_idx;

    return mx;
}

uint_fast8_t os_mutex_lock(os_mutex_t* mx, os_timeout_t timeout)
{
    uint_fast8_t result = 0;
    CritSect_t cs = CritSect_enter();
    os_proc_id_t pr = os_cur_process_id();

    if (mx->owner == OS_INVALID_PROCESS_ID) {
        //resource is free
        goto lb_enter;
    }
    if (mx->owner == pr) {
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
        os_internal_setTimer(pr, timeout);
    }

    //перевод входящего процесса в состояние ожидания
    CLEAR_BIT(os_kernel.dReadyMap, os_dprio_tag(pr));
    os_kernel.uplink[pr] = mx->owner;

    //возможно, приоритет процесса mx->owner нужно поднять
    os_proc_id_t aprio = os_kernel.pr2prio[pr];
    if (os_kernel.pr2prio[mx->owner] > aprio) {
        os_set_dprio(mx->owner, aprio);
    }

    for (;;) {
        int err = os_service_co_await(&mx->ProcessMap);
        OS_ASSERT(mx->owner != pr);
        //Важно! mx->ProcessMap не содержит в списке текущий процесс. Его уже вычеркнул os_service_co_await
        OS_ASSERT(READ_BIT(mx->ProcessMap, os_process_tag(pr)) == 0);

        if (err) {
            //В данной точке мы ждем через os_service_co_await доступности мутекса. Из этого следует:
            //  1) Текущий процесс не является владельцем мутекса, так как он его ждет.
            //  2) Корень дерева зависимостей может лежать выше mx->owner
            {
                os_proc_id_t root = mx->owner;
                while (os_kernel.uplink[root] < OS_LINK_STUB) {
                    root = os_kernel.uplink[root];
                }
                //При расчете нового приоритета производим оценку дерева в широком смысле,
                //т.е. все захваченные ресурсы корневого процесса участвуют в формировании нового приоритета.

                os_proc_list_t path = os_get_resume_path(os_process_tag(root));
                OS_ASSERT(path & os_process_tag(root));
                os_set_dprio(root, os_highest_prio(path));
            }
            //Текущий процесс стал корнем нижнего дерева, выводим процесс из состояния ожидания
            os_kernel.uplink[pr] = OS_LINK_STUB;
            //Важно! os_service_co_await вычеркнул текущий процесс из списка ожидания сервиса,
            //и дерево зависимостей разделилось на два отдельных дерева. Верхнее дерево уже пересчитали (см. код выше)
            //пересчитаем нижнее дерево
            os_proc_list_t path = os_get_resume_path(os_process_tag(pr));
            os_set_dprio(pr, os_highest_prio(path));

            os_service_finaly_err(err, pr);
            goto lb_exit;
        }

        if (mx->owner == OS_INVALID_PROCESS_ID) {
            //процесс вышел из состояния ожидания по естественным причинам
            os_internal_delTimer(pr);
            goto lb_enter;
        }
    }

lb_enter:
    // attach resource
    if (pr != OS_INVALID_PROCESS_ID) {
        OS_ASSERT(mx->count == 0);
        OS_ASSERT(os_kernel.uplink[pr] >= OS_LINK_STUB);

        uint8_t* ids = (uint8_t*) &os_kernel.proc_serv[pr].list[0];
             if (ids[3] == 0) ids[3] = mx->mutex_id;
        else if (ids[2] == 0) ids[2] = mx->mutex_id;
        else if (ids[1] == 0) ids[1] = mx->mutex_id;
        else if (ids[0] == 0) ids[0] = mx->mutex_id;
        else Error_Handler();  //Список мутексов процесса переполнился
    }
    mx->owner = pr;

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
    os_proc_id_t pr = os_cur_process_id();

    OS_ASSERT(mx->owner == pr);
    OS_ASSERT(mx->count > 0);

    if (mx->owner == pr && (--mx->count == 0 && mx->owner != OS_INVALID_PROCESS_ID)) {
        //вычеркнуть мутекс из списка ресурсов процесса
        uint8_t* ids = (uint8_t*) &os_kernel.proc_serv[pr].list[0];
             if (ids[3] == mx->mutex_id) ids[3] = 0;
        else if (ids[2] == mx->mutex_id) ids[2] = 0;
        else if (ids[1] == mx->mutex_id) ids[1] = 0;
        else { OS_ASSERT(ids[0] == mx->mutex_id); ids[0] = 0; }

        mx->owner = OS_INVALID_PROCESS_ID;  //освободить мутекс

        if (os_kernel.uplink[pr] >= OS_LINK_STUB) {
            //если процесс не в состоянии ожидания,
            os_set_dprio(pr, pr); //вернуть процесс на родной приоритет
            os_service_resume_next_ready(&mx->ProcessMap); //активировать процесс из списка ожидания
        }
    }
    CritSect_leave(cs);
}
