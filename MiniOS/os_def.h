#ifndef _OS_DEF_H_
#define _OS_DEF_H_

#include <stdint.h>


#ifndef INLINE
#define INLINE      __attribute__((__always_inline__)) inline
#endif

#ifndef NOINLINE
#define NOINLINE    __attribute__((__noinline__))
#endif

#ifndef NORETURN
#define NORETURN    __attribute__((__noreturn__))
#endif

#ifndef OS_ALIGN_SIZE
#define OS_ALIGN_SIZE(size) (((size) + sizeof(stack_item_t) - 1U) & ~(sizeof(stack_item_t)-1U))
#endif

#include <MiniOS_user_config.h>

#ifdef __cplusplus
    extern "C" {
#endif

extern NORETURN void Error_Handler(void);

//--------------------  ASSERT ------------------------
//
#ifndef OS_ASSERT
    #if (OS_DEBUG_ENABLE == 1)
    #define OS_ASSERT(ex)  if (!(ex)) Error_Handler()
    #else
    #define OS_ASSERT(ex)  if(0) Error_Handler()
    #endif
#endif


//--------------------------- os types ----------------------------------

typedef uint32_t        proc_list_t;
typedef proc_list_t     proc_tag_t;
typedef uint_fast8_t    proc_id_t;
typedef uint8_t         proc_prio_t;
typedef uint16_t        stack_size_t;
typedef uint32_t        stack_item_t;
typedef uint32_t        processor_reg_t;
typedef processor_reg_t CritSect_t;
typedef uint32_t        os_timeout_t;

typedef void (*cb_process_t) (void*);
typedef void (*cb_system_timer_t) ();

#define INVALID_PROCESS_ID          (0xff)
#define os_WaitForever              ((((os_timeout_t)0xFFFFFFFFu) >> 1) + 1)
#define os_STACK_DEFAULT_PATTERN    ((stack_item_t)0xABBABAABUL)

//ѕроцесс запущен
#define OS_FLAG_ACTIVE  (0x80)

#define OS_DPRIO_STUB   (0x20)    //заглушка дл€ dprio

//------------------------------------------------------------------------------
//
//    Core struct
//
//

typedef struct os_mutex_t
{
    volatile proc_list_t ProcessMap;
    volatile uint8_t     owner;         // proc_id_t replaced with a compatible compact type
    volatile uint8_t     count;
    uint8_t              recursive;
    uint8_t              mutex_id;
} os_mutex_t;


typedef struct os_process_t
{
    //размер структуры фиксирован (4 * 4 байт), это важно дл€ оптимизации.
    //пол€ process_exec, process_leak вынесены в os_kernel_t дл€ сохранени€ нужного размера

    uint8_t                  proc_id;      // proc_id_t replaced with a compatible compact type
    volatile uint8_t         flag;
    stack_size_t             StackSize;    // as number of stack_item_t items
    stack_item_t           * StackPointer;
    stack_item_t           * StackPool;
    const char*              name;
} os_process_t;

//список ресурсов процесса
typedef union os_service_list_t
{
    volatile uint32_t    all;       //можно расширить до uint64_t
    volatile uint8_t     list[4];
} os_service_list_t;

typedef struct os_kernel_t
{
    volatile proc_prio_t   pr2prio[OS_PROCESS_COUNT + 1];
    volatile proc_prio_t   prio2pr[OS_PROCESS_COUNT + 1];
    volatile proc_list_t   SVisorMap;
    volatile proc_list_t   dReadyMap;
    volatile proc_list_t   timerMap;
    volatile uint32_t      tickCount;
    cb_system_timer_t      cb_system_timer;
    volatile os_timeout_t  waitTick;
    volatile proc_id_t     CurProcessID;
    volatile proc_id_t     SchedProcessID;
    volatile uint_fast8_t  ISR_NestCount;
    volatile os_timeout_t  timer[OS_PROCESS_COUNT];
    os_service_list_t      serv[OS_PROCESS_COUNT];
    cb_process_t           process_exec[OS_PROCESS_COUNT + 1];
#if (OS_PROCESS_LEAK > 0)
    volatile uint16_t      process_leak[OS_PROCESS_COUNT + 1];
#endif
} os_kernel_t;


#ifdef __cplusplus
	}
#endif
#endif //_OS_DEF_H_
