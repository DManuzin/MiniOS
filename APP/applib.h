#ifndef APPLIB_H_
#define APPLIB_H_

#include "stdint.h"


#ifndef INLINE
#define INLINE      __attribute__((__always_inline__)) inline
#endif

#ifndef NOINLINE
#define NOINLINE    __attribute__((__noinline__))
#endif

#ifndef NORETURN
#define NORETURN    __attribute__((__noreturn__))
#endif

#ifndef NULL
#define NULL (0u)
#endif

#ifndef SET_BIT
#define SET_BIT(REG, BIT)     ((REG) |= (BIT))
#endif

#ifndef CLEAR_BIT
#define CLEAR_BIT(REG, BIT)   ((REG) &= ~(BIT))
#endif

#ifndef READ_BIT
#define READ_BIT(REG, BIT)    ((REG) & (BIT))
#endif

#ifndef ALIGN_SIZE
#define ALIGN_SIZE(size, N) (((size) + N - 1U) & ~(N-1U))
#endif


#ifdef __cplusplus
	extern "C" {
#endif

extern NORETURN void Error_Handler(void);

#ifndef ASSERT
	#ifdef USE_ASSERT
		#define ASSERT(expr) if (!(expr)) Error_Handler()
	#else
		#define ASSERT(expr) if (0) Error_Handler()
	#endif
#endif

#ifndef ASSERTL
    #ifdef USE_ASSERT
        #define ASSERTL(l,expr) if (l <= 10) if (!(expr)) Error_Handler()
    #else
        #define ASSERTL(l,expr) if (0) Error_Handler()
    #endif
#endif

#ifndef ARRAY_SIZE
	#define ARRAY_SIZE(ar) (sizeof(ar) / sizeof(ar[0]))
#endif

#ifndef ARRAY_END
	#define ARRAY_END(ar) (ar + (sizeof(ar) / sizeof(ar[0])))
#endif

#ifdef __cplusplus
	}
#endif

#endif /* APPLIB_H_ */
