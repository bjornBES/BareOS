/*
 * File: compiler_attributes.h
 * File Created: 10 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 10 Dec 2026
 * Modified By: BjornBEs
 * -----
 *
 */

#pragma once

#define CDECL        __attribute__((cdecl))
#define ASMCALL32    __attribute__((cdecl))
#define MS_ASMCALL   __attribute__((ms_abi))
#define SYSV_ASMCALL __attribute__((sysv_abi))
#ifdef __x86_64__
#define ASMCALL
#else
#define ASMCALL __attribute__((cdecl))
#endif

#define ALIAS(symbol)         __attribute__((alias))
#define ALIGN(bytes)          __attribute__((aligned(bytes)))
#define ALWAYS_INLINE         inline __attribute__((always_inline))
#define CLEANUP(func)         __attribute__((__cleanup(func)))
#define ATTRIBUTE_CONST       __attribute__((__const__))
#define FALLTHROUGH           __attribute__((__fallthrough__))
#define NOINLINE              __attribute__((__noinline__))
#define NORETURN              __attribute__((noreturn))
#define PACKED                __attribute__((packed))
#define SECTION(name)         __attribute__((section(name)))
#define USED                  __attribute__((used))
#define MUST_CHECK            __attribute__((__warn_unused_result__))
#define WEAK                  __attribute__((weak))

#define UNUSED                __attribute__((unused))
#define FORCE                 __attribute__((force))
#define BITWISE               __attribute__((bitwise))

#define BTF_TYPE_TAG(value)   __attribute__((btf_type_tag(#value)))

