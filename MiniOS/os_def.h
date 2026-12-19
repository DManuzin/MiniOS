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

//--------------------------- os types ----------------------------------
typedef uint32_t        os_proc_list_t;
typedef uint32_t        os_proc_tag_t;
typedef uint_fast8_t    os_proc_id_t;
typedef uint8_t         os_proc_prio_t;
typedef uint16_t        os_stack_size_t;
typedef uint32_t        os_stack_item_t;
typedef uint32_t        CritSect_t;
typedef uint32_t        os_timeout_t;


#ifndef OS_ALIGN_SIZE
#define OS_STACK_ALIGN_SIZE(size) (((size) + sizeof(os_stack_item_t) - 1U) & ~(sizeof(os_stack_item_t)-1U))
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


typedef void (*os_cb_process_t) (void*);
typedef void (*os_cb_system_timer_t) ();

#define OS_INVALID_PROCESS_ID       (0xff)
#define os_WaitForever              ((((os_timeout_t)0xFFFFFFFFu) >> 1) + 1)
#define OS_STACK_DEFAULT_PATTERN    ((os_stack_item_t)0xABBABAABul)
#define OS_LINK_STUB                (0x80)

//------------------------------------------------------------------------------
//
//    Core struct
//
//

typedef struct os_mutex_t
{
    volatile os_proc_list_t ProcessMap;
    volatile uint8_t        owner;         // proc_id_t replaced with a compatible compact type
    volatile uint8_t        count;
    uint8_t                 recursive;
    uint8_t                 mutex_id;
} os_mutex_t;


typedef struct os_process_t
{
    //размер структуры фиксирован (4 * 4 байт), это важно для оптимизации.
    //поля process_exec, process_leak вынесены в os_kernel_t для сохранения нужного размера

    uint8_t                  proc_id;      // proc_id_t replaced with a compatible compact type
    os_stack_size_t          StackSize;    // as number of stack_item_t items
    os_stack_item_t        * StackPointer;
    os_stack_item_t        * StackPool;
    const char*              name;
} os_process_t;

//список ресурсов захваченных процессом
typedef union os_service_list_t
{
    volatile uint32_t    all;       //можно расширить до uint64_t
    volatile uint8_t     list[4];
} os_service_list_t;

typedef struct os_kernel_t
{
    volatile os_proc_prio_t   pr2prio[OS_PROCESS_COUNT + 1];
    volatile os_proc_id_t     prio2pr[OS_PROCESS_COUNT + 1];
    volatile os_proc_id_t     uplink[OS_PROCESS_COUNT + 1];
    volatile uint8_t          active[OS_PROCESS_COUNT + 1];
    volatile os_proc_list_t   SVisorMap;
    volatile os_proc_list_t   dReadyMap;
    volatile os_proc_list_t   timerMap;
    volatile uint32_t         tickCount;
    os_cb_system_timer_t      cb_system_timer;
    volatile os_proc_id_t     CurProcessID;
    volatile os_proc_id_t     SchedProcessID;
    volatile uint_fast8_t     ISR_NestCount;
    volatile os_timeout_t     waitTick;
    volatile os_timeout_t     proc_timer[OS_PROCESS_COUNT];
    os_service_list_t         proc_serv[OS_PROCESS_COUNT];
    os_cb_process_t           proc_exec[OS_PROCESS_COUNT + 1];
#if (OS_PROCESS_LEAK > 0)
    volatile uint16_t         process_leak[OS_PROCESS_COUNT + 1];
#endif
} os_kernel_t;


#ifdef __cplusplus
	}
#endif
#endif //_OS_DEF_H_
