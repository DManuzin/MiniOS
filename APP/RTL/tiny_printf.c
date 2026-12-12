/**********************************************************************************************************************/
/** Minimal printf implementation
***********************************************************************************************************************/

#include <stdarg.h>

__attribute__ ((alias("TinyPrintf")))   int printf(const char *fmt, ...);
__attribute__ ((alias("TinyPuts")))     int puts(const char *s);
__attribute__ ((alias("TinySnprintf"))) int snprintf(char*, int, const char *fmt, ...);

/***********************************************************************************************************************
 * Formatting options
 **********************************************************************************************************************/
/// Pad to the right
#define FORMAT_PAD_RIGHT    (1 << 10)
/// Pad with zeros
#define FORMAT_PAD_ZERO     (1 << 11)
/// Format as long long
#define FORMAT_LONG_LONG    (1 << 12)
// argument unsigned short
#define FORMAT_SHORT        (1 << 13)
// argument unsigned char
#define FORMAT_SHORT_SHORT  (1 << 14)

// base output stream
typedef struct _stream_t {
    void (*outc)(struct _stream_t*, char);
} stream_t;

/// printchar function type
typedef void (*printchar_t)(struct _stream_t*, char);

/**********************************************************************************************************************/
/** Print String
 ***********************************************************************************************************************
 *
 * @returns number of bytes printed
 *
 **********************************************************************************************************************/
static int TinyPrintString(
  /// [in] stream
  stream_t* stream,
  /// [in] String to print
  const char *string,
  /// [in] Desired Width
  int width,
  /// [in] Formatting options
  int options)
{
  int pc = 0, padchar = ' ';

  if(width > 0) {
    const char* ptr = string;
    while(*ptr)
        ptr++;
    int len = ptr - string;

    if(len >= width) {
      width = 0;
    }
    else {
      if(options & FORMAT_PAD_ZERO) {
        padchar = '0';
      }
      width -= len;
      pc += width;
    }
  }

  if(!(options & FORMAT_PAD_RIGHT)) {
    for(; width > 0; --width) {
      (*stream->outc)(stream, padchar);
    }
  }

  for(; *string; ++string) {
    (*stream->outc)(stream, *string);
    pc++;
  }

  for(; width > 0; --width) {
    (*stream->outc)(stream, padchar);
  }

  return pc;
}

/**********************************************************************************************************************/
/** Print Integer Value Template
 ***********************************************************************************************************************
 *
 * @param FUNC_NAME       - Name of the function
 * @param INT_TYPE        - Type of the integer
 * @param PRINT_BUF_SIZE  - Size of the print buffer
 *
 * @returns number of bytes printed
 *
 **********************************************************************************************************************/
#define TINY_PRINT_INTEGER(FUNC_NAME, INT_TYPE, PRINT_BUF_SIZE)                                                        \
static int FUNC_NAME(                                                                                                  \
  /** [in] stream */                                                                                                   \
  stream_t* stream,                                                                                                    \
  /** [in] Integer to print */                                                                                         \
  INT_TYPE i,                                                                                                          \
  /** [in] target format */                                                                                    \
  char fmt,                                                                                                            \
  /** [in] Desired Width */                                                                                            \
  int width,                                                                                                           \
  /** [in] Formatting options */                                                                                       \
  int options)                                                                                                         \
{                                                                                                                      \
  char print_buf[PRINT_BUF_SIZE];                                                                                      \
  char *s;                                                                                                             \
  int t, neg = 0, pc = 0;                                                                                              \
  unsigned INT_TYPE u = i;                                                                                             \
  int b = 16;                                                                                                          \
  int sg = 0;                                                                                                          \
  int letbase  = 'A' - '0' - 10;                                                                                       \
                                                                                                                       \
  if(i == 0) {                                                                                                         \
    print_buf[0] = '0';                                                                                                \
    print_buf[1] = '\0';                                                                                               \
    return TinyPrintString(stream, print_buf, width, options);                                                         \
  }                                                                                                                    \
                                                                                                                       \
  switch(fmt) {                                                                                                        \
  case 'x': letbase = 'a' - '0' - 10; break;                                                                           \
  case 'd': sg = 1; /*nobreak*/                                                                                        \
  case 'u': b = 10; break;                                                                                             \
  }                                                                                                                    \
                                                                                                                       \
  if (options & FORMAT_SHORT) {                                                                                        \
     u = (options & FORMAT_SHORT_SHORT) ? (unsigned char) i : (unsigned short) i;                                      \
  }                                                                                                                    \
  else if(sg && b == 10 && i < 0) {                                                                                    \
    neg = 1;                                                                                                           \
    u = -i;                                                                                                            \
  }                                                                                                                    \
                                                                                                                       \
  s = print_buf + sizeof(print_buf) - 1;                                                                               \
  *s = '\0';                                                                                                           \
                                                                                                                       \
  while(u) {                                                                                                           \
    t = u % b;                                                                                                         \
    if(t >= 10) {                                                                                                      \
      t += letbase;                                                                                                    \
    }                                                                                                                  \
    *--s = t + '0';                                                                                                    \
    u /= b;                                                                                                            \
  }                                                                                                                    \
                                                                                                                       \
  if(neg) {                                                                                                            \
    if(width && (options & FORMAT_PAD_ZERO)) {                                                                         \
      (*stream->outc)(stream, '-');                                                                                    \
      ++pc;                                                                                                            \
      --width;                                                                                                         \
    }                                                                                                                  \
    else {                                                                                                             \
      *--s = '-';                                                                                                      \
    }                                                                                                                  \
  }                                                                                                                    \
                                                                                                                       \
  return pc + TinyPrintString(stream, s, width, options);                                                              \
}

/// Integer print function 32 bit version (Most digits at -2^31 = -2147483648)
TINY_PRINT_INTEGER(TinyPrintInteger, int, sizeof("-2147483648"))

#ifdef TINY_PRINTF_LONG_LONG
/// Integer print function 64 bit version (Most digits at -2^63 = -9223372036854775808)
TINY_PRINT_INTEGER(TinyPrintIntegerLongLong, long long int, sizeof("-9223372036854775808"))
#endif

/**********************************************************************************************************************/
/** Print Floating Point Value Template
 ***********************************************************************************************************************
 *
 * @param FUNC_NAME       - Name of the function
 * @param FLOAT_TYPE      - Type of the floating point
 *
 * @returns number of bytes printed
 *
 *
 **********************************************************************************************************************/
#define TINY_PRINT_FLOAT(FUNC_NAME, FLOAT_TYPE)                                                                        \
static unsigned int FUNC_NAME(                                                                                         \
  /** [in] printchar function pointer */                                                                               \
  printchar_t printchar,                                                                                               \
  /** [in] context for printchar function */                                                                           \
  void* ctx,                                                                                                           \
  /** [in] Number to print */                                                                                          \
  FLOAT_TYPE number,                                                                                                   \
  /** [in] Precision (number of fractional digits to print, can be zero) */                                            \
  unsigned int precision)                                                                                              \
{                                                                                                                      \
  unsigned int pc = 0, intPart, multiplier, i;                                                                         \
                                                                                                                       \
  /* If number is negative */                                                                                          \
  if(number < 0) {                                                                                                     \
    /* make it positive */                                                                                             \
    number = -number;                                                                                                  \
    /* and print sign */                                                                                               \
    printchar(ctx, '-');                                                                                               \
    pc++;                                                                                                              \
  }                                                                                                                    \
                                                                                                                       \
  /* calculate multiplier */                                                                                           \
  for(i = 0, multiplier = 1; i < precision; i++) {                                                                     \
    multiplier *= 10;                                                                                                  \
  }                                                                                                                    \
                                                                                                                       \
  /* Round number */                                                                                                   \
  number += (FLOAT_TYPE)0.5 / (FLOAT_TYPE)multiplier;                                                                  \
                                                                                                                       \
  /* convert integer part to integer and print it */                                                                   \
  intPart = (unsigned int)number;                                                                                      \
  pc += TinyPrintInteger(stream, intPart, 10, 0, 0, 0, 'a');                                                           \
                                                                                                                       \
  /* If we have to print fractional digits */                                                                          \
  if(precision != 0) {                                                                                                 \
    /* calculate fractional part as integer */                                                                         \
    unsigned int fracPart = (unsigned int)((number - (FLOAT_TYPE)intPart) * (FLOAT_TYPE)multiplier);                   \
    /* and print it along the period sign */                                                                           \
    printchar(ctx, '.');                                                                                               \
    pc++;                                                                                                              \
    pc += TinyPrintInteger(printchar, ctx, fracPart, 10, 0, precision, FORMAT_PAD_ZERO, 'a');                          \
  }                                                                                                                    \
                                                                                                                       \
  return pc;                                                                                                           \
}

#ifdef TINY_PRINTF_FLOAT
// Floating point print function with requested type
TINY_PRINT_FLOAT(TinyPrintFloat, TINY_PRINTF_FLOAT)
#endif

/**********************************************************************************************************************/
/** The printf function
 ***********************************************************************************************************************
 *
 * A format specifier follows this prototype:
 * %[flags][width][.precision][length]specifier
 *
 * @returns number of bytes printed
 *
 **********************************************************************************************************************/
__attribute__((__noinline__))
static int BasePrintf(
  /// [in] stream output
  stream_t* stream,
  /// [in] Format string
  const char *format,
  /// [in] Format arguments
  va_list args)
{
  int width, options, precision;
  int pc = 0;

  for(; *format != 0; ++format) {
    if(*format == '%') {
      ++format;
      width = options = 0;
      // Default precision (at the moment only for floating point)
      precision = 6;
      if(*format == '\0') {
        break;
      }
      if(*format == '%') {
        goto out;
      }
      if(*format == '-') {
        ++format;
        options = FORMAT_PAD_RIGHT;
      }
      while(*format == '0') {
        ++format;
        options |= FORMAT_PAD_ZERO;
      }
      for(; *format >= '0' && *format <= '9'; ++format) {
        width *= 10;
        width += *format - '0';
      }
      if(*format == '.') {
        ++format;
        precision = 0;
        for(; *format >= '0' && *format <= '9'; ++format) {
          precision *= 10;
          precision += *format - '0';
        }
      }
      if(*format == 'h') {
        ++format;
        options |= FORMAT_SHORT;
        while(*format == 'h') {
          ++format;
          options |= FORMAT_SHORT_SHORT;
        }
      }
      if(*format == 'l') {
        ++format;
        while(*format == 'l') {
          ++format;
          options |= FORMAT_LONG_LONG;
        }
      }
      if(*format == 's') {
        char *s = va_arg(args, char *);
        pc += TinyPrintString(stream, s ? s : "(null)", width, options);
        continue;
      }
      if(*format == 'd' || *format == 'x' || *format == 'X' || *format == 'p' || *format == 'u') {
          if (*format == 'p') {
              if (sizeof(void*) == 8) width = 16;
              if (sizeof(void*) == 4) width = 8;
              if (sizeof(void*) == 2) width = 4;
              options |= FORMAT_PAD_ZERO;
          }
        pc +=
#ifdef TINY_PRINTF_LONG_LONG
        (options & FORMAT_LONG_LONG) ?
          TinyPrintIntegerLongLong(stream, va_arg(args, long long int), *format, width, options) :
#endif
          TinyPrintInteger(stream, va_arg(args, int), *format, width, options);
        continue;
      }
#ifdef TINY_PRINTF_FLOAT
      if(*format == 'f') {
        pc += TinyPrintFloat(printchar, ctx, va_arg(args, double), precision);
        continue;
      }
#endif
      if(*format == 'c') {
        // This works with any byte, even with zero
        if(width <= 1) {
          (*stream->outc)(stream, (char)va_arg(args, int));
          ++pc;
        }
        // This works with width, but not with zero byte
        else {
          // chars are converted to int then pushed on the stack
          char scr[2];
          scr[0] = (char)va_arg(args, int);
          scr[1] = '\0';
          pc += TinyPrintString(stream, scr, width, options);
        }
        continue;
      }
    }
    else {
      out:
      (*stream->outc)(stream, *format);
      ++pc;
    }
  }

  return pc;
}

/**********************************************************************************************************************/
/** Write formatted output to sized buffer
 ***********************************************************************************************************************
 *
 * printf a string into the buffer pointed by string (taking length as the maximum buffer capacity to fill).
 *
 * If the resulting string would be longer than n-1 characters, the remaining characters are discarded and not stored,
 * but counted for the value returned by the function.
 *
 * A terminating null character is automatically appended after the content written.
 *
 * @returns
 * The number of characters that would have been written if n had been sufficiently large, not counting the terminating
 * null character.
 *
 **********************************************************************************************************************/
typedef struct _stream_buf {
    void (*outc)(struct _stream_t*, char);
    char* buf;
    int count;
    int capacity;
} stream_buf_t;

static void stream_buf_outc(stream_t* sbase, char ch)
{
    stream_buf_t* s = (stream_buf_t*) sbase;
    if (s->count++ < s->capacity) {
        *(s->buf++) = ch;
    }
}

int TinySnprintf(
  /// [in] String to print into
  char *string,
  /// [in] Maximum number of bytes to be used in the buffer. (The generated string has a length of at most n-1, leaving
  /// space for the additional terminating null character.)
  int length,
  /// [in] Format string
  const char *fmt,
  /// [in] Format arguments
  ...)
{
  stream_buf_t stream;
  va_list va;

  stream.outc = stream_buf_outc;
  stream.buf = string;
  stream.count = 0;
  stream.capacity = length;

  // Do the formatted printing
  va_start(va, fmt);
  BasePrintf((stream_t*)&stream, fmt, va);
  va_end(va);

  if (stream.count < stream.capacity) {
      stream.buf[0] = '\0';
  } else {
      *(stream.buf - 1) = '\0';
  }

  return stream.count;
}

//------------------------------------------------------------------------
//          stdout:    printf, puts, putchar
//
static void stream_outc(stream_t* sbase, char ch)
{
    extern int _write(int fd, char *str, int len);
    _write(0, &ch, 1);
}

int TinyPrintf(const char *fmt, ...)
{
    stream_t stream;
    stream.outc = stream_outc;
    va_list va;
    int pc;

    va_start(va, fmt);
    pc = BasePrintf(&stream, fmt, va);
    va_end(va);

    return pc;
}

int TinyPuts(const char* s)
{
    stream_t stream;
    stream.outc = stream_outc;

    TinyPrintString(&stream, s, 0, 0);
    stream_outc(&stream, '\n');
    return '\n';
}
