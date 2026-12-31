/**
 * @file	compiler.h
 * @brief	include file for standard system include files,
 *			or project specific include files that are used frequently,
 *			but are changed infrequently
 */

#ifndef COMPILER_H
#define COMPILER_H

#include "common/compiler_base.h"
#include <runtime/np2_tickcount.h>

#define	msgbox(title, msg)

#define __ASSERT(s)

#define	SUPPORT_SJIS
#define RESOURCE_US

#define NP2_SIZE_VGA

#define GETTICK() ((UINT32)NP2_TickCount_Milliseconds())

//#define	CPUSTRUC_MEMWAIT

#include <common/milstr.h>
#include <trace.h>

#endif  // COMPILER_H

