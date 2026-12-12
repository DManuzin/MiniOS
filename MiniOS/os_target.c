#include <os_process.h>


#if OS_DEBUG_ENABLE == 1

struct TDebugSupportInfo
{
    uint8_t PROCESS_COUNT;
    uint8_t TIMEOUT_SIZE;
    uint8_t NAME_OFFSET;
};


__attribute__((used, aligned(2)))
const struct TDebugSupportInfo DebugInfo =
{
    OS_PROCESS_COUNT + 1,
    sizeof(os_timeout_t),
    offsetof(os_process_t, name)
};

#endif //OS_DEBUG_ENABLE

// os_process
extern void os_internal_execute(void*);

void os_init_stack_frame(stack_item_t** Stack, stack_item_t* const StackBegin)
{
	stack_item_t* StackPointer;
	StackPointer = *Stack;

    // ARM Architecture Procedure Call Standard [AAPCS] requires 8-byte stack alignment:
    StackPointer = (stack_item_t*)((uintptr_t)(StackPointer) & 0xFFFFFFF8ul);

    *(--StackPointer)  = 0x01000000ul;         // xPSR
    *(--StackPointer)  = (stack_item_t)os_internal_execute; // Entry Point
#if (defined __SOFTFP__)                       // core without FPU
    StackPointer -= 14;                        // emulate "push LR,R12,R3,R2,R1,R0,R11-R4"
    StackPointer[8] = 0;
    StackPointer[9] = 0;
    StackPointer[10] = 0;
#else                                    // core with FPU
    StackPointer -= 15;                  // emulate "push LR,R12,R3,R2,R1,R0"
    StackPointer[8] = 0xFFFFFFFDUL;      // exc_return: Return to Thread mode, floating-point context inactive, execution uses PSP after return.
    StackPointer[9] = 0;
    StackPointer[10] = 0;
    StackPointer[11] = 0;
#endif

    *Stack = StackPointer; // saved final stack pointer

#if OS_DEBUG_ENABLE == 1
    *(StackPointer)  = (stack_item_t)(&DebugInfo); // dummy load to keep 'DebugInfo' in output binary

    for (stack_item_t* pDst = StackBegin; pDst < StackPointer; pDst++)
        *pDst = os_STACK_DEFAULT_PATTERN;
#endif
}


// PendSV and SysTick priority registers

#if (defined __ARM_ARCH_6M__)
	// Cortex-M0 system control registers are only accessible using word transfers.
	static uint32_t* SHPR3 = (uint32_t*) 0xE000ED20UL;
	#define SHP3_WORD_ACCESS
#else
	// Cortex-M3/M4 system control registers allows byte transfers.
	static uint8_t* PendSvPriority = (uint8_t*) 0xE000ED22UL;
#endif

// SysTick stuff
typedef struct
{
    uint32_t       CTRL;
    uint32_t       LOAD;
    uint32_t       VAL;
    uint32_t const CALIB;
} systick_t;

enum
{
    NVIC_ST_CTRL_CLK_SRC = 0x00000004,       // Clock Source.
    NVIC_ST_CTRL_INTEN   = 0x00000002,       // Interrupt enable.
    NVIC_ST_CTRL_ENABLE  = 0x00000001        // Counter mode.
};

static systick_t* SysTickRegisters = (systick_t*) 0xE000E010UL;


#if (!defined __SOFTFP__)
// Floating point context control register stuff
static uint32_t* FPCCR = (uint32_t*) 0xE000EF34UL;
enum
{
    ASPEN =   (0x1UL << 31),  // always save enable
    LSPEN =   (0x1UL << 30)   // lazy save enable
};
#endif


/*
 * Default system timer lock/unlock functions.
 *
 */
void LOCK_SYSTEM_TIMER()   { SysTickRegisters->CTRL &= ~NVIC_ST_CTRL_INTEN; }
void UNLOCK_SYSTEM_TIMER() { SysTickRegisters->CTRL |= NVIC_ST_CTRL_INTEN; }

/*
 *   START MULTITASKING
 *
 * Note(s) : 1) os_start() MUST:
 *              a) Setup PendSV and SysTick exception priority to lowest;
 *              //b) Call System timer initialization function;  --SRT not initialization/control SysTick use HAL_*
 *              c) Enable interrupts (tasks will run with interrupts enabled);
 *              d) Jump to entry point of the highest priority process.
 */
NORETURN void os_internal_start(stack_item_t *sp)
{
    // Set PendSV lowest priority value
#if (defined SHP3_WORD_ACCESS)
    *SHPR3 |= (0xFF << 16);
#else
    *PendSvPriority = 0xFF;
#endif

#if (!defined __SOFTFP__)
    *FPCCR |= ASPEN | LSPEN;
#endif

    asm volatile (
#if (defined __SOFTFP__)  // code without FPU
        "    LDR     R4, [%[stack], #(4 * 14)] \n" // Load process entry point into R4
        "    LDR     R1, [%[stack], #(4 * 9)]  \n" // Load arg2 into R1
        "    LDR     R0, [%[stack], #(4 * 8)]  \n" // Load arg1 into R0
        "    ADD     %[stack], #(4 * 16)       \n" // emulate context restore
#else
        "    LDR     R4, [%[stack], #(4 * 15)] \n" // Load process entry point into R4
        "    LDR     R1, [%[stack], #(4 * 10)] \n" // Load arg2 into R1
        "    LDR     R0, [%[stack], #(4 * 9)]  \n" // Load arg1 into R0
        "    ADD     %[stack], #(4 * 17)       \n" // emulate context restore
#endif
        "    MSR     PSP, %[stack]             \n" // store process SP to PSP
        "    MOV     R5, #2                    \n" // set up the current (thread) mode: use PSP as stack pointer, privileged level
        "    MSR     CONTROL, R5               \n"
        "    ISB                               \n" // Insert a barrier
        "    CPSIE   I                         \n" // Enable interrupts at processor level
        "    BX      R4                        \n" // Jump to process exec() function
        : [stack]"+r" (sp)  // output
        :                   // no input
        : "r0", "r1", "r2", "r4", "r5"  // clobbers
    );

    __builtin_unreachable(); // suppress compiler warning "'noreturn' func does return"
}

void os_internal_sched()
{
    proc_id_t next;
    next = (os_kernel.SVisorMap) ? os_highest_prio(os_kernel.SVisorMap)
                                 : os_kernel.prio2pr[os_highest_prio(os_kernel.dReadyMap)];
    OS_ASSERT(next <= OS_PROCESS_COUNT);
    if (next != os_cur_process_id()) {
        os_kernel.SchedProcessID = next;
        raise_context_switch();

        do {
            enable_interrupts();
            DUMMY_INSTR();
            disable_interrupts();
        } while (os_kernel.SchedProcessID != os_cur_process_id()); // until context switch done
    }
}
