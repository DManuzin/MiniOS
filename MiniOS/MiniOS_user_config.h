#ifndef _MINIOS_USER_CONFIG_H_
#define _MINIOS_USER_CONFIG_H_


//-----------------------------------------------------
//
//             mutex pool size
//
//
#define OS_MUTEX_COUNT              20

//-----------------------------------------------------
//
//             user process
//
//
#define OS_PROCESS_COUNT            10

//--------------------  IDLE process  -----------------
#define OS_PROCESS_IDLE_ID             OS_PROCESS_COUNT
#define OS_PROCESS_IDLE_STACK          OS_ALIGN_SIZE(200)

//-----------------------------------------------------
//
//             os config
//

#define OS_DEBUG_ENABLE               0U
#define OS_PROCESS_RESTART_ENABLE     1U

//контроль утечки процессов.
//Срабатывает если процесс не получает/теряет управление длительное время
//Время указывается в милисекундах поделенных на 256
#define OS_PROCESS_LEAK               (20000/256)
#define OS_PROCESS_LEAK_STOP          0U

//-----------------------------------------------------
//
//             SysTick_Handler()
//             implemented in OS
//
//
#define OS_SYSTICK_HANDLER    1U


#endif //_MINIOS_USER_CONFIG_H_
