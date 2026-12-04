/* 裸机 GCC 用的 cc.h（SOES 要求）。
 * 原版 soes/include/sys/gcc/cc.h 依赖 <sys/param.h> / <machine/endian.h>，
 * arm-none-eabi 没有这些头，所以这里自己定义最小集合。 */
#ifndef CC_H
#define CC_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define LITTLE_ENDIAN   1234
#define BIG_ENDIAN      4321
#define BYTE_ORDER      LITTLE_ENDIAN

#ifndef MIN
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#endif
#ifndef MAX
#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#endif

#define CC_PACKED_BEGIN
#define CC_PACKED_END
#define CC_PACKED       __attribute__((packed))
#define CC_ALIGNED(n)   __attribute__((aligned(n)))

#define CC_ASSERT(exp)          ((void)0)
#define CC_STATIC_ASSERT(exp, msg) _Static_assert(exp, msg)

#define CC_SWAP32(x)    __builtin_bswap32(x)
#define CC_SWAP16(x)    __builtin_bswap16(x)

#define CC_ATOMIC_SET(var, val)  ((var) = (val))
#define CC_ATOMIC_GET(var)       (var)
#define CC_ATOMIC_ADD(var, val)  ((var) += (val))
#define CC_ATOMIC_SUB(var, val)  ((var) -= (val))
#define CC_ATOMIC_AND(var, val)  ((var) &= (val))
#define CC_ATOMIC_OR(var, val)   ((var) |= (val))

#define htoes(x)        ((uint16_t)(x))
#define htoel(x)        ((uint32_t)(x))
#define etohs(x)        htoes(x)
#define etohl(x)        htoel(x)

#define EC_LITTLE_ENDIAN

#define DPRINT(...)

#endif /* CC_H */
