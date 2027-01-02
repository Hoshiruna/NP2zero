/**
 * @file	oemtext.h
 * @brief	Convert between UTF-8 and Shift JIS.
 */

#pragma once

#include <common/codecnv/codecnv.h>

#define	oemtext_oemtosjis(a, b, c, d)	codecnv_utf8tosjis(a, b, c, d)
#define	oemtext_sjistooem(a, b, c, d)	codecnv_sjistoutf8(a, b, c, d)
