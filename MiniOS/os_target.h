#ifndef _OS_TARGET_H_
#define _OS_TARGET_H_


//-----------------------------------------------------------------------------
//
//     Interrupt and Interrupt Service Routines support
//
#define enable_interrupts() __asm__ __volatile__ ("cpsie i")
#define disable_interrupts() __asm__ __volatile__ ("cpsid i")
#define DUMMY_INSTR() __asm__ __volatile__ ("nop")

INLINE void set_interrupt_state(processor_reg_t status)
{
    __asm__ __volatile__ (
        "MSR PRIMASK, %0\n"
        : : "r"(status)
        :"memory"
    );
}

INLINE processor_reg_t get_interrupt_state()
{
    processor_reg_t sr;
    __asm__ __volatile__ ("MRS %0, PRIMASK" : "=r"(sr) );
    return sr;
}

INLINE void os_process_set_exec(os_process_t* p, cb_process_t exe)
{
    os_kernel.process_exec[p->proc_id] = exe;
}

INLINE void os_process_set_arg1(os_process_t* p, void* arg)
{
	#if (defined __SOFTFP__)    // core without FPU
		p->StackPointer[8] = (stack_item_t) (arg);
	#else                       // core with FPU
		p->StackPointer[9] = (stack_item_t) (arg);
	#endif
}

INLINE void raise_context_switch() { *((volatile uint32_t*)0xE000ED04) = 0x10000000; }


#endif //_OS_TARGET_H_
