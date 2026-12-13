    .syntax unified
    .text
    .align 2

    .extern os_context_switch_hook
    .global PendSV_Handler


/*
* PendSV используется для выполнения переключения контекста. Это рекомендуемый метод для архитектуры Cortex-M.
* Причина заключается в том, что процессор Cortex-M автоматически сохраняет часть контекста
* при возникновении любого исключения и восстанавливает его при выходе из исключения. Таким образом, требуется лишь сохранить регистры R4–R11
* и скорректировать указатели стека. Использование исключения PendSV таким образом гарантирует,
* что процесс сохранения и восстановления контекста будет идентичным независимо от того, инициировано ли переключение потоком
* или же оно произошло вследствие прерывания либо исключения.
*
* Поскольку прерывание PendSV имеет самый низкий приоритет в системе (устанавливается функцией os_start(), приведенной ниже),
* можно быть уверенным, что оно выполнится только тогда, когда никакие другие исключения или прерывания не активны.
* Следовательно, можно с уверенностью считать, что контекст, который вытесняется, использовал стек процесса (PSP).
*
*/

.thumb_func
PendSV_Handler:

#if (defined __ARM_ARCH_6M__)
    // Cortex-M0(+)/Cortex-M1
    CPSID   I
    MRS     R0, PSP
    SUBS    R0, #32
    MOV     R1, R0
    STMIA   R1!, {R4-R7}
    MOV     R4, R8
    MOV     R5, R9
    MOV     R6, R10
    MOV     R7, R11
    STMIA   R1!, {R4-R7}

    PUSH    {LR}
    LDR     R1, =os_context_switch_hook
    BLX     R1

    // R0 is new process SP
    ADDS    R0, #16
    LDMIA   R0!, {R4-R7}
    MOV     R8, R4
    MOV     R9, R5
    MOV     R10, R6
    MOV     R11, R7
    MSR     PSP, R0
    SUBS    R0, #32
    LDMIA   R0!, {R4-R7}
    CPSIE   I
    POP     {PC}               // Return

#elif (defined __SOFTFP__)
    // M3/M4 cores without FPU
    CPSID   I
    MRS     R0, PSP
    STMDB   R0!, {R4-R11}

    PUSH    {LR}
    LDR     R1, =os_context_switch_hook
    BLX     R1

    // R0 is new process SP
    LDMIA   R0!, {R4-R11}
    MSR     PSP, R0
    CPSIE   I
    POP     {PC}               // Return

#else
    // Core with FPU (cortex-M4F)
    CPSID     I
    MRS       R0, PSP
    TST       LR, #0x10
    IT        EQ
    VSTMDBEQ  R0!, {S16-S31}
    STMDB     R0!, {R4-R11, LR}

    LDR     R1, =os_context_switch_hook
    BLX     R1

    // R0 is new process SP
    LDMIA     R0!, {R4-R11, LR}
    TST       LR, #0x10
    IT        EQ
    VLDMIAEQ  R0!, {S16-S31}
    MSR       PSP, R0
    CPSIE     I
    BX        LR                 // Return to saved exc_return.
#endif

.end

