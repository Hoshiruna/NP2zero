#include "videofilter.h"

#if defined(SUPPORT_VIDEOFILTER)

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <common/common.h>
#include <scrnmng.h>
#include <video/vram/palettes.h>
#include <video/vram/scrndraw.h>

h_VideoFilterMng hVFMng1;

static void RGBtoHSV_d(uint16_t* pu16H, uint8_t* pu8S, uint8_t* pu8V, const uint8_t u8R, const uint8_t u8G, const uint8_t u8B) {
	int16_t i16H;
	uint8_t u8D;

//	if(!pu16H || !pu8S || !pu8V) {
//		return;
//	}

	if(u8R == u8G && u8R == u8B) {
		i16H = 0;
		*pu8S = 0;
		*pu8V = u8R;
	} else if(u8R >= u8G && u8R >= u8B) {
		if(u8B >= u8G) {
			u8D = u8R - u8G;
			i16H = 60 * ((int16_t)u8G - u8B) / u8D;
		} else {
			u8D = u8R - u8B;
			i16H = 60 * ((int16_t)u8G - u8B) / u8D;
		}
		*pu8S = (uint8_t)((uint16_t)u8D * 255 / u8R);
		*pu8V = u8R;
	} else if(u8G >= u8R && u8G >= u8B) {
		if(u8R >= u8B) {
			u8D = u8G - u8B;
			i16H = 60 * ((int16_t)u8B - u8R) / u8D + 120;
		} else {
			u8D = u8G - u8R;
			i16H = 60 * ((int16_t)u8B - u8R) / u8D + 120;
		}
		*pu8S = (uint8_t)((uint16_t)u8D * 255 / u8G);
		*pu8V = u8G;
	} else {
		if(u8G >= u8R) {
			u8D = u8B - u8R;
			i16H = 60 * ((int16_t)u8R - u8G) / u8D + 240;
		} else {
			u8D = u8B - u8G;
			i16H = 60 * ((int16_t)u8R - u8G) / u8D + 240;
		}
		*pu8S = (uint8_t)((uint16_t)u8D * 255 / u8B);
		*pu8V = u8B;
	}
	if(i16H < 0) {
		i16H += 360;
	}
	*pu16H = (uint16_t)i16H;
}

static uint32_t RGBtoHSV(const uint32_t u32RGB) {
	uint8_t u8R = GETR(u32RGB);
	uint8_t u8G = GETG(u32RGB);
	uint8_t u8B = GETB(u32RGB);
	int16_t u16H;
	uint8_t u8S;
	uint8_t u8V;

	RGBtoHSV_d(&u16H, &u8S, &u8V, u8R, u8G, u8B);

	return SETHSV(u16H, u8S, u8V);
}

static void HSVtoRGB_d(uint8_t* pu8R, uint8_t* pu8G, uint8_t* pu8B, const uint16_t u16H, const uint8_t u8S, const uint8_t u8V) {
	uint16_t u16UseH = u16H;
	uint8_t u8Min = u8V - (u8S * u8V) / 255;
	uint8_t u8R, u8G, u8B;

	/* normalize hue without an expensive modulo for the common case */
	if(u16UseH >= 360) {
		if(u16UseH < 720) u16UseH -= 360;
		else              u16UseH %= 360;
	}

//	if(!pu8R || !pu8G || !pu8B) {
//		return;
//	}

	if(u16UseH < 60) {
		*pu8R = u8V;
		*pu8G =        u16UseH  * (u8V - u8Min) / 60 + u8Min;
		*pu8B = u8Min;
	} else if(u16UseH >= 60 && u16UseH < 120) {
		*pu8R = (120 - u16UseH) * (u8V - u8Min) / 60 + u8Min;
		*pu8G = u8V;
		*pu8B = u8Min;
	} else if(u16UseH >= 120 && u16UseH < 180) {
		*pu8R = u8Min;
		*pu8G = u8V;
		*pu8B = (u16UseH - 120) * (u8V - u8Min) / 60 + u8Min;
	} else if(u16UseH >= 180 && u16UseH < 240) {
		*pu8R = u8Min;
		*pu8G = (240 - u16UseH) * (u8V - u8Min) / 60 + u8Min;
		*pu8B = u8V;
	} else if(u16UseH >= 240 && u16UseH < 300) {
		*pu8R = (u16UseH - 240) * (u8V - u8Min) / 60 + u8Min;
		*pu8G = u8Min;
		*pu8B = u8V;
	} else if(u16UseH >= 300 && u16UseH < 360) {
		*pu8R = u8V;
		*pu8G = u8Min;
		*pu8B = (360 - u16UseH) * (u8V - u8Min) / 60 + u8Min;
	}
}

static uint32_t HSVtoRGB(const uint32_t u32HSV) {
	uint16_t u16H = GETH(u32HSV);
	uint8_t u8S = GETS(u32HSV);
	uint8_t u8V = GETV(u32HSV);
	uint8_t u8R;
	uint8_t u8G;
	uint8_t u8B;

	HSVtoRGB_d(&u8R, &u8G, &u8B, u16H, u8S, u8V);

	return SETRGB(u8R, u8G, u8B);
}

static void RGBtoXYZ_d(uint8_t* pu8X, uint8_t* pu8Y, uint8_t* pu8Z, const uint8_t u8R, const uint8_t u8G, const uint8_t u8B) {
//	if(!pu8X || !pu8Y || !pu8Z) {
//		return;
//	}

	//  0.4887180  0.3106803  0.2006017
	//  0.1762044  0.8129847  0.0108109
	//  0.0000000  0.0102048  0.9897952
	*pu8X = (488718 * u8R + 310680 * u8G + 200601 * u8B) / 1000000;
	*pu8Y = (176204 * u8R + 812984 * u8G +  10810 * u8B) / 1000000;
	*pu8Z = (     0 * u8R +  10204 * u8G + 989795 * u8B) / 1000000;
}

static uint32_t RGBtoXYZ(const uint32_t u32RGB) {
	uint8_t u8R = GETR(u32RGB);
	uint8_t u8G = GETG(u32RGB);
	uint8_t u8B = GETB(u32RGB);
	int16_t u8X;
	uint8_t u8Y;
	uint8_t u8Z;

	RGBtoHSV_d(&u8X, &u8Y, &u8Z, u8R, u8G, u8B);

	return SETXYZ(u8X, u8Y, u8Z);
}

static uint32_t XYZtoRGB_d(uint8_t* pu8R, uint8_t* pu8G, uint8_t* pu8B, const uint8_t u8X, const uint8_t u8Y, const uint8_t u8Z) {
//	if(!pu8R || !pu8G || !pu8B) {
//		return;
//	}

	//  2.3706743 -0.9000405 -0.4706338
	// -0.5138850  1.4253036  0.0885814
	//  0.0052982 -0.0146949  1.0093968
	*pu8R = (2370674 * u8X -  900040 * u8Y -  470633 * u8Z) / 1000000;
	*pu8G = (1425303 * u8Y -  513885 * u8X +   88581 * u8Z) / 1000000;
	*pu8B = (   5298 * u8X -   14684 * u8Y + 1009396 * u8Z) / 1000000;
}

static uint32_t XYZtoRGB(const uint32_t u32XYZ) {
	uint8_t u8X = GETX(u32XYZ);
	uint8_t u8Y = GETY(u32XYZ);
	uint8_t u8Z = GETZ(u32XYZ);
	uint8_t u8R;
	uint8_t u8G;
	uint8_t u8B;

	XYZtoRGB_d(&u8R, &u8G, &u8B, u8X, u8Y, u8Z);

	return SETRGB(u8R, u8G, u8B);
}

enum {
	VF_COLOR_TRANSPARENT = 1 << 25,
	VF_COLOR_OUTOFRANGE,
};

enum {
	VFE98_TYPE_THRU = 0,
	VFE98_TYPE_TOPALLET,  // pallet x to y
	VFE98_TYPE_SWAP,      // pallet swap x and y
	VFE98_TYPE_TORGB,     // pallet x to RGB
	VFE98_TYPE_TOHSV,     // pallet x to HSV
};

typedef struct VF_Palette_t_ {
	union {
		struct {
			uint8_t u8B;
			uint8_t u8G;
			uint8_t u8R;
			uint8_t u8Z;
		} tRGB;
		uint32_t u32RGB;
	};
	union {
		struct {
			uint8_t  u8V;
			uint8_t  u8S;
			uint16_t u16H;
		} tHSV;
		uint32_t u32HSV;
	};
} VF_Palette_t;

VF_Palette_t m_atPalette[256];

typedef union VF_Dot_t_ {
	struct {
		uint8_t u8B;
		uint8_t u8G;
		uint8_t u8R;
		uint8_t u8Z;
	} tRGB;
	uint32_t u32RGB;
} VF_Dot_t;

typedef union VF_WorkDot_t_ {
	struct {
		uint8_t u8B;
		uint8_t u8G;
		uint8_t u8R;
		uint8_t u8Z;
	} tRGB;
	uint32_t u32RGB;
	struct {
		uint8_t  u8V;
		uint8_t  u8S;
		uint16_t u16H;
	} tHSV;
	uint32_t u32HSV;
} VF_WorkDot_t;

typedef struct VF_CalcSample_t_ {
	uint32_t u32X;
	uint32_t u32Y;
	uint8_t u8Weight;
} VF_CalcSample_t;

enum
{
	VFE_TYPE_THRU = 0,
	VFE_TYPE_NP,
	VFE_TYPE_DDOWN,
	VFE_TYPE_GREY,
	VFE_TYPE_GAMMA,
	VFE_TYPE_ROTATEH,
	VFE_TYPE_HSVSMOOTH,
	VFE_TYPE_RGBSMOOTH,

	VFE_TYPE_END
};

typedef struct VFE_Base_t_ {
	/* Preserve unsupported values when older configurations are saved. */
	uint32_t bEnable;
	uint32_t u32Type;
} VFE_Base_t;

typedef struct VFE_NP_t_ {
	VFE_Base_t tBase;
} VFE_NP_t;

typedef struct VFE_DDown_t_ {
	VFE_Base_t tBase;
	uint32_t u32DDown;  // down depth Dbit (default 0) : 0 <= D <= 7
} VFE_DDown_t;

typedef struct VFE_Grey_t_ {
	VFE_Base_t tBase;
	uint32_t u32Bit; // 1..8 bits; zero selects the default 8
	uint32_t u32H;    // H of white (default 360) : 0 <= H <= 360
	uint32_t u32S;    // S of white (default 100) : 0 <= S <= 255
	uint32_t u32V;    // V of white (default 100) : 0 <= V <= 255
} VFE_Grey_t;

typedef struct VFE_Gamma_t_ {
	VFE_Base_t tBase;
	uint32_t u32Gamma;  // Gamma G/10 (default 10) : 1 <= G <= 255
} VFE_Gamma_t;

typedef struct VFE_RotateH_t_ {
	VFE_Base_t tBase;
	uint32_t u32RotateH;  // 0 <= H <= 360 (default 0)
} VFE_RotateH_t;

typedef struct VFE_Smooth_t_
{
	VFE_Base_t tBase;
	uint32_t u32Radius; // tenths of a pixel, 5..25
	uint32_t u32Sample; // width of the square sample grid, 1..5
	uint32_t u32Diff[3]; // H/S/V or R/G/B thresholds
	uint32_t u32WType; // 0: uniform, 1: linear, 2: cosine
} VFE_Smooth_t;

typedef struct VFE_MaxParam_t_ {
	VFE_Base_t tBase;
	uint32_t au32Param[VF_PARAM_COUNT];
} VFE_MaxParam_t;

typedef union VFE_t_ {
	VFE_Base_t      tBase;
	VFE_NP_t        tNP;
	VFE_DDown_t     tDDown;
	VFE_Grey_t      tGrey;
	VFE_Gamma_t     tGamma;
	VFE_RotateH_t   tRotateH;
	VFE_Smooth_t tSmooth;

	VFE_MaxParam_t  tMaxParam;
} VFE_t;

typedef struct {
	uint8_t u8FilterCount;
	VFE_t   atFilters[VF_FILTER_COUNT];
	uint8_t u8OutputNo;
} VF_Profile_t;

typedef struct VF_Mng_t_ {
	BOOL             bEnable;
	BOOL bNeedsRedraw;
	uint8_t          u8ProfileCount;
	VF_Profile_t     atProfile[VF_PROFILE_COUNT];
	uint8_t          u8ProfileNo;
	uint8_t          u8SetProfileNo;

	uint16_t         u16MaxWidth;
	uint16_t         u16MaxHeight;
	uint16_t         u16Width;
	uint16_t         u16Height;
	uint8_t          u8MaxRadius;
	BOOL             bBufferMain;
	VF_Dot_t*        ptBuffer;
	uint8_t*         pu8VRAM;
	uint8_t*         pu8Dirty;
	uint8_t*         pu8DirtyOrg;
	uint32_t         u32Pallet;
	uint8_t          u8WorkSize;
	VF_WorkDot_t*    ptWork;
	uint32_t         au32WorkFF[256];
	uint16_t         u16WorkX;
	uint16_t         u16WorkY;
	uint16_t         u16WorkSrcX;
	uint16_t         u16WorkSrcY;
	BOOL             bWorkHSV;
	uint8_t          u8MaxSample;
	VF_CalcSample_t* ptCalcSample;

	/* Shared sampling grid for both color spaces. */
	uint8_t          u8CachedRadius;
	uint8_t          u8CachedSample;
	uint8_t          u8CachedWType;
	BOOL             bCalcSampleValid;
} VF_Mng_t;

h_VideoFilterMng VideoFilter_Init(const uint16_t u16MaxWidth, const uint16_t u16MaxHeight, const uint8_t u8MaxRadius, const uint8_t u8MaxSample) {
	VF_Mng_t* ptMng = NULL;

	if(u16MaxWidth < 640 || u16MaxWidth > SURFACE_WIDTH ||
		u16MaxHeight < 480 || u16MaxHeight > SURFACE_HEIGHT ||
		u8MaxRadius < 5 || !u8MaxSample) {
		return NULL;
	}

	ptMng = (VF_Mng_t*)malloc(sizeof(VF_Mng_t));
	if(!ptMng) {
		return NULL;
	}

	memset(ptMng, 0, sizeof(VF_Mng_t));

	ptMng->u16MaxWidth  = u16MaxWidth;
	ptMng->u16MaxHeight = u16MaxHeight;
	ptMng->u8MaxRadius = MIN(u8MaxRadius, 25);
	ptMng->u8WorkSize = ptMng->u8MaxRadius * 2;
	ptMng->u8MaxSample = MIN(u8MaxSample, 5);

	ptMng->ptBuffer = (VF_Dot_t*)malloc(ptMng->u16MaxWidth * ptMng->u16MaxHeight * 2 * sizeof(VF_Dot_t));
	if(!ptMng->ptBuffer) {
		VideoFilter_Deinit(ptMng);
		return NULL;
	}
	ptMng->pu8Dirty = (uint8_t*)malloc(u16MaxHeight);
	if(!ptMng->pu8Dirty) {
		VideoFilter_Deinit(ptMng);
		return NULL;
	}
	ptMng->ptWork = (VF_WorkDot_t*)malloc(ptMng->u8WorkSize * ptMng->u8WorkSize * sizeof(VF_WorkDot_t));
	if(!ptMng->ptWork) {
		VideoFilter_Deinit(ptMng);
		return NULL;
	}
	ptMng->ptCalcSample = (VF_CalcSample_t*)malloc(ptMng->u8MaxSample * ptMng->u8MaxSample * sizeof(VF_CalcSample_t));
	if(!ptMng->ptCalcSample) {
		VideoFilter_Deinit(ptMng);
		return NULL;
	}

	VideoFilter_SetSize(ptMng, u16MaxWidth, u16MaxHeight);

	return ptMng;
}

void VideoFilter_Deinit(h_VideoFilterMng hMng) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;

	if(!hMng) {
		return;
	}

	if(ptMng->ptBuffer) {
		free(ptMng->ptBuffer);
	}
	if(ptMng->pu8Dirty) {
		free(ptMng->pu8Dirty);
	}
	if(ptMng->ptWork) {
		free(ptMng->ptWork);
	}
	if(ptMng->ptCalcSample) {
		free(ptMng->ptCalcSample);
	}
	free(ptMng);
}

void VideoFilterMng_LoadSetting(
	h_VideoFilterMng hMng,
	const BOOL bEnable,
	const uint8_t u8ProfileCount,
	const uint8_t u8ProfileNo
) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	uint8_t u8UseProfileNo = u8ProfileNo;

	if(!hMng || !u8ProfileCount) {
		return;
	}
	ptMng->u8ProfileCount = MIN(u8ProfileCount, VF_PROFILE_COUNT);
	if(u8ProfileNo >= ptMng->u8ProfileCount) {
		u8UseProfileNo = 0;
	}

	ptMng->bEnable = bEnable ? TRUE : FALSE;
	ptMng->u8SetProfileNo = u8UseProfileNo;
	ptMng->u8WorkSize = 0;
	ptMng->bWorkHSV = FALSE;

	ptMng->bCalcSampleValid = FALSE;
	VideoFilter_SetSize(hMng, ptMng->u16MaxWidth, ptMng->u16MaxHeight);
}

void VideoFilter_LoadProfile(h_VideoFilterMng hMng, const uint8_t u8ProfileNo, const uint8_t u8FilterCount, const uint8_t u8OutputNo) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;

	if(!hMng) {
		return;
	}
	if(u8ProfileNo >= ptMng->u8ProfileCount) {
		return;
	}

	ptMng->bNeedsRedraw = TRUE;
	ptMng->atProfile[u8ProfileNo].u8FilterCount = MIN(u8FilterCount, VF_FILTER_COUNT);
	if(u8OutputNo < ptMng->atProfile[u8ProfileNo].u8FilterCount) {
		ptMng->atProfile[u8ProfileNo].u8OutputNo = u8OutputNo;
	} else {
		ptMng->atProfile[u8ProfileNo].u8OutputNo = 0;
	}
}

void VideoFilter_LoadFilter(h_VideoFilterMng hMng, const uint8_t u8ProfileNo, const uint8_t u8FilterNo, const uint32_t au32Param[2 + VF_PARAM_COUNT]) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;

	if(!hMng || !au32Param) {
		return;
	}
	if(u8ProfileNo >= ptMng->u8ProfileCount) {
		return;
	}

	if(u8FilterNo < ptMng->atProfile[u8ProfileNo].u8FilterCount) {
		VFE_t* filter = &ptMng->atProfile[u8ProfileNo].atFilters[u8FilterNo];
		filter->tBase.bEnable = au32Param[0];
		filter->tBase.u32Type = au32Param[1];
		memcpy(filter->tMaxParam.au32Param, &au32Param[2], sizeof(filter->tMaxParam.au32Param));
		ptMng->bNeedsRedraw = TRUE;
	}
}

void VideoFilterMng_SaveSetting(
	h_VideoFilterMng hMng,
	BOOL* pbEnable,
	uint8_t* pu8ProfileCount,
	uint8_t* pu8ProfileNo
) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;

	if(!hMng || !pbEnable || !pu8ProfileCount || !pu8ProfileNo) {
		return;
	}

	*pbEnable = ptMng->bEnable;
	*pu8ProfileCount = ptMng->u8ProfileCount;
	*pu8ProfileNo = ptMng->u8SetProfileNo;
}

void VideoFilter_SaveProfile(h_VideoFilterMng hMng, uint8_t* pu8FilterCount, uint8_t* pu8OutputNo, const uint8_t u8ProfileNo) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;

	if(!hMng || !pu8FilterCount || !pu8OutputNo) {
		return;
	}
	if(u8ProfileNo >= ptMng->u8ProfileCount) {
		return;
	}

	*pu8FilterCount = ptMng->atProfile[u8ProfileNo].u8FilterCount;
	*pu8OutputNo = ptMng->atProfile[u8ProfileNo].u8OutputNo;
}

void VideoFilter_SaveFilter(h_VideoFilterMng hMng, uint32_t au32Param[2 + VF_PARAM_COUNT], const uint8_t u8ProfileNo, const uint8_t u8FilterNo) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;

	if(!hMng || !au32Param) {
		return;
	}
	if(u8ProfileNo >= ptMng->u8ProfileCount) {
		return;
	}
	if(u8FilterNo >= ptMng->atProfile[u8ProfileNo].u8FilterCount) {
		return;
	}

	au32Param[0] = ptMng->atProfile[u8ProfileNo].atFilters[u8FilterNo].tBase.bEnable;
	au32Param[1] = ptMng->atProfile[u8ProfileNo].atFilters[u8FilterNo].tBase.u32Type;
	memcpy(&au32Param[2], ptMng->atProfile[u8ProfileNo].atFilters[u8FilterNo].tMaxParam.au32Param, VF_PARAM_COUNT * sizeof(uint32_t));
}

BOOL VideoFilter_GetEnable(h_VideoFilterMng hMng) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;

	if(!hMng) {
		return FALSE;
	}

	return ptMng->bEnable;
}

void VideoFilter_SetEnable(h_VideoFilterMng hMng, const BOOL bEnable) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;

	if(!hMng) {
		return;
	}

	if(ptMng->bEnable != (bEnable ? TRUE : FALSE)) {
		ptMng->bEnable = bEnable ? TRUE : FALSE;
		ptMng->bNeedsRedraw = TRUE;
	}
}

BOOL VideoFilter_GetProfileNo(h_VideoFilterMng hMng) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;

	if(!hMng) {
		return FALSE;
	}

	return ptMng->u8SetProfileNo;
}

void VideoFilter_SetProfileNo(h_VideoFilterMng hMng, const uint8_t u8ProfileNo) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;

	if(!hMng) {
		return;
	}
	if(u8ProfileNo >= ptMng->u8ProfileCount) {
		return;
	}

	ptMng->u8SetProfileNo = u8ProfileNo;
}

void VideoFilter_SetSize(h_VideoFilterMng hMng, const uint16_t u16Width, const uint16_t u16Height) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;

	if(!hMng) {
		return;
	}
	if(!u16Width || !u16Height || u16Width > ptMng->u16MaxWidth || u16Height > ptMng->u16MaxHeight) {
		return;
	}

	ptMng->u16Width  = u16Width;
	ptMng->u16Height = u16Height;

	ptMng->bBufferMain = FALSE;
	ptMng->bNeedsRedraw = TRUE;
	memset(ptMng->ptBuffer, 0, ptMng->u16MaxWidth * ptMng->u16MaxHeight * 2 * sizeof(VF_Dot_t));
	memset(ptMng->pu8Dirty, 1, ptMng->u16MaxHeight);
}

void VideoFilter_SetSrcRGB_d(h_VideoFilterMng hMng, const uint16_t u16X, const uint16_t u16Y, const uint8_t u8R, const uint8_t u8G, const uint8_t u8B) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	VF_Dot_t* ptSrc;

	if(!hMng) {
		return;
	}

	ptSrc = &ptMng->ptBuffer[ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

	if(u16X < ptMng->u16Width && u16Y < ptMng->u16Height) {
		ptSrc[u16Y * ptMng->u16Width + u16X].tRGB.u8R = u8R;
		ptSrc[u16Y * ptMng->u16Width + u16X].tRGB.u8G = u8G;
		ptSrc[u16Y * ptMng->u16Width + u16X].tRGB.u8B = u8B;
	}
}

void VideoFilter_SetSrcRGB(h_VideoFilterMng hMng, const uint16_t u16X, const uint16_t u16Y, const uint32_t u32RGB) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	VF_Dot_t* ptSrc;

	if(!hMng) {
		return;
	}

	ptSrc = &ptMng->ptBuffer[ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

	if(u16X < ptMng->u16Width && u16Y < ptMng->u16Height) {
		ptSrc[u16Y * ptMng->u16Width + u16X].u32RGB = u32RGB;
	}
}

void VideoFilter_SetSrcHSV_d(h_VideoFilterMng hMng, const uint16_t u16X, const uint16_t u16Y, const uint16_t u16H, const uint8_t u8S, const uint8_t u8V) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	VF_Dot_t* ptSrc;
	VF_Dot_t* ptSrcPos;
	uint16_t u16UseH = u16H % 360;

	if(!hMng) {
		return;
	}

	ptSrc = &ptMng->ptBuffer[ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

	if(u16X < ptMng->u16Width && u16Y < ptMng->u16Height) {
		ptSrcPos = &ptSrc[u16Y * ptMng->u16Width + u16X];
		HSVtoRGB_d(&ptSrcPos->tRGB.u8R, &ptSrcPos->tRGB.u8G, &ptSrcPos->tRGB.u8B, u16UseH, u8S, u8V);
	}
}
void VideoFilter_SetSrcHSV(h_VideoFilterMng hMng, const uint16_t u16X, const uint16_t u16Y, const uint32_t u32HSV) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	VF_Dot_t* ptSrc;
	VF_Dot_t* ptSrcPos;

	if(!hMng) {
		return;
	}

	ptSrc = &ptMng->ptBuffer[ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

	if(u16X < ptMng->u16Width && u16Y < ptMng->u16Height) {
		ptSrcPos = &ptSrc[u16Y * ptMng->u16Width + u16X];
		HSVtoRGB_d(&ptSrcPos->tRGB.u8R, &ptSrcPos->tRGB.u8G, &ptSrcPos->tRGB.u8B, GETH(u32HSV), GETS(u32HSV), GETV(u32HSV));
	}
}

static void VideoFilter_SetPalette(BOOL bPalletEx) {
	uint16_t u16Color;
	uint16_t colorCount = NP2PALS_GRPH;
	uint32_t u32Pallet;

	memset(m_atPalette, 0, sizeof(VF_Palette_t) * 256);

#if defined(SUPPORT_PC9821)
	if(bPalletEx) {
		u32Pallet = NP2PAL_GRPHEX;
		colorCount = 256;
	} else {
		u32Pallet = NP2PAL_GRPH;
	}
#else
	u32Pallet = NP2PAL_GRPH;
#endif

	for(u16Color = 0; u16Color < colorCount; u16Color++) {
		m_atPalette[u16Color].u32RGB = np2_pal32[u16Color + u32Pallet].d;
		RGBtoHSV_d(
			&m_atPalette[u16Color].tHSV.u16H,
			&m_atPalette[u16Color].tHSV.u8S,
			&m_atPalette[u16Color].tHSV.u8V,
			np2_pal32[u16Color + u32Pallet].p.r,
			np2_pal32[u16Color + u32Pallet].p.g,
			np2_pal32[u16Color + u32Pallet].p.b
		);
	}
}

void VideoFilter_Import98(h_VideoFilterMng hMng, uint8_t* pu8VRAM, uint8_t* pu8Dirty, BOOL bPalletEx) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;

	if(!hMng || !pu8VRAM || !pu8Dirty) {
		return;
	}

	/* Keep the previous frame's clean lines in the same destination buffer. */
	ptMng->bBufferMain = FALSE;
	ptMng->pu8VRAM = pu8VRAM;

#if defined(SUPPORT_PC9821)
	if(bPalletEx) {
		ptMng->u32Pallet = NP2PAL_GRPHEX;
	} else {
		ptMng->u32Pallet = NP2PAL_GRPH;
	}
#else
	ptMng->u32Pallet = NP2PAL_GRPH;
#endif
	VideoFilter_SetPalette(bPalletEx);

	memcpy(ptMng->pu8Dirty, pu8Dirty, ptMng->u16Height);
	ptMng->pu8DirtyOrg = pu8Dirty;
}

static void VideoFilter_Thru98(h_VideoFilterMng hMng) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	uint16_t u16X, u16Y;
	VF_Dot_t* ptSrc;
	VF_Dot_t* ptYSrc;
	uint8_t*  pu8YVRAMSrc;

	if(!hMng) {
		return;
	}

	ptSrc = &ptMng->ptBuffer[ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

	for(u16Y = 0; u16Y < ptMng->u16Height; u16Y++) {
		if(ptMng->pu8Dirty[u16Y]) {
			ptYSrc = &ptSrc[u16Y * ptMng->u16Width];
			pu8YVRAMSrc = &ptMng->pu8VRAM[u16Y * SURFACE_WIDTH];
			for(u16X = 0; u16X < ptMng->u16Width; u16X++) {
				ptYSrc->tRGB.u8R = m_atPalette[*pu8YVRAMSrc].tRGB.u8R;
				ptYSrc->tRGB.u8G = m_atPalette[*pu8YVRAMSrc].tRGB.u8G;
				ptYSrc->tRGB.u8B = m_atPalette[*pu8YVRAMSrc].tRGB.u8B;
				ptYSrc++;
				pu8YVRAMSrc++;
			}
		}
	}
}

void VideoFilter_Import(h_VideoFilterMng hMng, void* pInputBuf, const uint8_t u8InputBPP, const uint16_t u16YAlign) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	uint16_t u16X, u16Y;
	uint8_t* pu8YInput;
	VF_Dot_t* ptSrc;
	VF_Dot_t* ptSrcPos;

	if(!hMng || !pInputBuf || !u8InputBPP || !u16YAlign) {
		return;
	}

	ptSrc = &ptMng->ptBuffer[!ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

	for(u16Y = 0; u16Y < ptMng->u16Height; u16Y++) {
		pu8YInput = &((uint8_t*)pInputBuf)[u16Y * u16YAlign];
		ptSrcPos = &ptSrc[u16Y * ptMng->u16Width];
		for(u16X = 0; u16X < ptMng->u16Width; u16X++) {
			switch(u8InputBPP) {
			case 16:
				ptSrcPos->tRGB.u8R = (*(uint16_t*)pu8YInput >> 11) & 0x1F;
				ptSrcPos->tRGB.u8G = (*(uint16_t*)pu8YInput >>  5) & 0x3F;
				ptSrcPos->tRGB.u8B =  *(uint16_t*)pu8YInput        & 0x1F;
				break;
			case 24:
				ptSrcPos->tRGB.u8R = pu8YInput[RGB24_R];
				ptSrcPos->tRGB.u8G = pu8YInput[RGB24_G];
				ptSrcPos->tRGB.u8B = pu8YInput[RGB24_B];
				break;
			case 32:
				ptSrcPos->u32RGB = *(uint32_t*)pu8YInput;
				break;
			}
			pu8YInput += u8InputBPP;
		}
	}
}

uint16_t VideoFilter_GetWidth(h_VideoFilterMng hMng) {
	VF_Mng_t *ptMng = (VF_Mng_t *) hMng;
	return hMng ? ptMng->u16Width : 0;
}

uint16_t VideoFilter_GetHeight(h_VideoFilterMng hMng) {
	VF_Mng_t *ptMng = (VF_Mng_t *) hMng;
	return hMng ? ptMng->u16Height : 0;
}

uint32_t* VideoFilter_GetDest(h_VideoFilterMng hMng) {
	VF_Mng_t *ptMng = (VF_Mng_t *) hMng;

	if (hMng) {
		return &ptMng->ptBuffer[!ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height].u32RGB;
	} else {
		return NULL;
	}
}

void VideoFilter_NP(h_VideoFilterMng hMng) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	uint16_t u16X, u16Y;
	VF_Dot_t* ptSrc;
	VF_Dot_t* ptDest;
	uint8_t*  pu8YVRAMSrc;
	VF_Dot_t* ptYSrc;
	VF_Dot_t* ptYDest;

	if(!hMng) {
		return;
	}

	ptDest = &ptMng->ptBuffer[!ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

	if(ptMng->pu8VRAM) {
		for(u16Y = 0; u16Y < ptMng->u16Height; u16Y++) {
			if(ptMng->pu8Dirty[u16Y]) {
				pu8YVRAMSrc = &ptMng->pu8VRAM[SURFACE_WIDTH * u16Y];
				ptYDest     = &ptDest[ptMng->u16Width * u16Y];
				for(u16X = 0; u16X < ptMng->u16Width; u16X++) {
					ptYDest->u32RGB = ~(m_atPalette[*pu8YVRAMSrc].u32RGB) & 0x00FFFFFF;
					pu8YVRAMSrc++;
					ptYDest++;
				}
			}
		}
	} else {
		ptSrc = &ptMng->ptBuffer[ ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

		for(u16Y = 0; u16Y < ptMng->u16Height; u16Y++) {
			ptYSrc  = &ptSrc[ptMng->u16Width * u16Y];
			ptYDest = &ptDest[ptMng->u16Width * u16Y];
			for(u16X = 0; u16X < ptMng->u16Width; u16X++) {
				ptYDest->u32RGB = ~(ptYSrc->u32RGB) & 0x00FFFFFF;
				ptYSrc++;
				ptYDest++;
			}
		}
	}
}

void VideoFilter_DDown(h_VideoFilterMng hMng, const uint32_t depth)
{
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	uint16_t u16X, u16Y;
	VF_Dot_t* ptSrc;
	VF_Dot_t* ptDest;
	uint8_t*  pu8YVRAMSrc;
	VF_Dot_t* ptYSrc;
	VF_Dot_t* ptYDest;
	const uint8_t u8DDown = (uint8_t)MIN(depth, 7);
	uint8_t u8Div;

	if(!hMng) {
		return;
	}

	u8Div = (1 << (8 - u8DDown)) - 1;

	ptDest = &ptMng->ptBuffer[!ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

	if(ptMng->pu8VRAM) {
		for(u16Y = 0; u16Y < ptMng->u16Height; u16Y++) {
			if(ptMng->pu8Dirty[u16Y]) {
				pu8YVRAMSrc = &ptMng->pu8VRAM[SURFACE_WIDTH * u16Y];
				ptYDest     = &ptDest[ptMng->u16Width * u16Y];
				for(u16X = 0; u16X < ptMng->u16Width; u16X++) {
					ptYDest->tRGB.u8R = (m_atPalette[*pu8YVRAMSrc].tRGB.u8R >> u8DDown) * 255 / u8Div;
					ptYDest->tRGB.u8G = (m_atPalette[*pu8YVRAMSrc].tRGB.u8G >> u8DDown) * 255 / u8Div;
					ptYDest->tRGB.u8B = (m_atPalette[*pu8YVRAMSrc].tRGB.u8B >> u8DDown) * 255 / u8Div;
					pu8YVRAMSrc++;
					ptYDest++;
				}
			}
		}
	} else {
		ptSrc  = &ptMng->ptBuffer[ ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

		for(u16Y = 0; u16Y < ptMng->u16Height; u16Y++) {
			ptYSrc  = &ptSrc[ptMng->u16Width * u16Y];
			ptYDest = &ptDest[ptMng->u16Width * u16Y];
			for(u16X = 0; u16X < ptMng->u16Width; u16X++) {
				ptYDest->tRGB.u8R = (ptYSrc->tRGB.u8R >> u8DDown) * 255 / u8Div;
				ptYDest->tRGB.u8G = (ptYSrc->tRGB.u8G >> u8DDown) * 255 / u8Div;
				ptYDest->tRGB.u8B = (ptYSrc->tRGB.u8B >> u8DDown) * 255 / u8Div;
				ptYSrc++;
				ptYDest++;
			}
		}
	}
}

static void VideoFilter_Grey(VF_Mng_t* ptMng, const VFE_Grey_t* grey)
{
	const unsigned bits = grey->u32Bit && grey->u32Bit <= 8 ? grey->u32Bit : 8;
	const unsigned maxLevel = (1U << bits) - 1;
	const unsigned pixels = ptMng->u16Width * ptMng->u16Height;
	const VF_Dot_t* src = &ptMng->ptBuffer[ptMng->bBufferMain * pixels];
	VF_Dot_t* dest = &ptMng->ptBuffer[!ptMng->bBufferMain * pixels];
	uint8_t red, green, blue;
	uint16_t x, y;

	HSVtoRGB_d(&red, &green, &blue, (uint16_t)(grey->u32H % 360), (uint8_t)MIN(grey->u32S, 255), (uint8_t)MIN(grey->u32V, 255));
	for(y = 0; y < ptMng->u16Height; y++) {
		const unsigned row = y * ptMng->u16Width;
		if(ptMng->pu8VRAM && !ptMng->pu8Dirty[y]) {
			continue;
		}
		for(x = 0; x < ptMng->u16Width; x++) {
			const uint32_t rgb = ptMng->pu8VRAM ? m_atPalette[ptMng->pu8VRAM[y * SURFACE_WIDTH + x]].u32RGB : src[row + x].u32RGB;
			const unsigned level = ((GETR(rgb) + GETG(rgb) + GETB(rgb)) / 3) >> (8 - bits);
			dest[row + x].u32RGB = SETRGB(level * red / maxLevel, level * green / maxLevel, level * blue / maxLevel);
		}
	}
}

void VideoFilter_Gamma(h_VideoFilterMng hMng, const uint8_t u8Gamma) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	uint16_t u16X, u16Y;
	VF_Dot_t* ptSrc;
	VF_Dot_t* ptDest;
	uint8_t*  pu8YVRAMSrc;
	VF_Dot_t* ptYSrc;
	VF_Dot_t* ptYDest;
	uint8_t u8UseGamma = u8Gamma;
	uint16_t u16H;
	uint8_t u8S, u8V;

	if(!hMng) {
		return;
	}

	if(u8Gamma == 0) {
		u8UseGamma = 1;
	}

	for(u16X = 0; u16X < 256; u16X++) {
		ptMng->au32WorkFF[u16X] = (uint8_t)(255 * pow(1.0 * u16X / 255, 1.0 / (u8UseGamma / 10.0)));
	}

	ptDest = &ptMng->ptBuffer[!ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

	if(ptMng->pu8VRAM) {
		for(u16Y = 0; u16Y < ptMng->u16Height; u16Y++) {
			if(ptMng->pu8Dirty[u16Y]) {
				pu8YVRAMSrc = &ptMng->pu8VRAM[SURFACE_WIDTH * u16Y];
				ptYDest     = &ptDest[ptMng->u16Width * u16Y];
				for(u16X = 0; u16X < ptMng->u16Width; u16X++) {
					ptYDest->u32RGB = HSVtoRGB(SETHSV(
						m_atPalette[*pu8YVRAMSrc].tHSV.u16H,
						m_atPalette[*pu8YVRAMSrc].tHSV.u8S,
						ptMng->au32WorkFF[m_atPalette[*pu8YVRAMSrc].tHSV.u8V]
					));
					pu8YVRAMSrc++;
					ptYDest++;
				}
			}
		}
	} else {
		ptSrc = &ptMng->ptBuffer[ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

		for(u16Y = 0; u16Y < ptMng->u16Height; u16Y++) {
			ptYSrc  = &ptSrc[ptMng->u16Width * u16Y];
			ptYDest = &ptDest[ptMng->u16Width * u16Y];
			for(u16X = 0; u16X < ptMng->u16Width; u16X++) {
				RGBtoHSV_d(&u16H, &u8S, &u8V, ptYSrc->tRGB.u8R, ptYSrc->tRGB.u8G, ptYSrc->tRGB.u8B);
				ptYDest->u32RGB = HSVtoRGB(SETHSV(u16H, u8S, ptMng->au32WorkFF[u8V]));
				ptYSrc++;
				ptYDest++;
			}
		}
	}
}

void VideoFilter_RotateH(h_VideoFilterMng hMng, const uint16_t u16RotateH) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	uint16_t u16X, u16Y;
	VF_Dot_t* ptSrc;
	VF_Dot_t* ptDest;
	uint8_t*  pu8YVRAMSrc;
	VF_Dot_t* ptYSrc;
	VF_Dot_t* ptYDest;
	uint16_t u16UseRotateH = u16RotateH % 360;
	uint16_t u16H;
	uint8_t u8S, u8V;

	if(!hMng) {
		return;
	}

	ptDest = &ptMng->ptBuffer[!ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

	if(ptMng->pu8VRAM) {
		for(u16Y = 0; u16Y < ptMng->u16Height; u16Y++) {
			if(ptMng->pu8Dirty[u16Y]) {
				pu8YVRAMSrc = &ptMng->pu8VRAM[SURFACE_WIDTH * u16Y];
				ptYDest     = &ptDest[ptMng->u16Width * u16Y];
				for(u16X = 0; u16X < ptMng->u16Width; u16X++) {
					ptYDest->u32RGB = HSVtoRGB(SETHSV(
						(m_atPalette[*pu8YVRAMSrc].tHSV.u16H + u16UseRotateH) % 360,
						m_atPalette[*pu8YVRAMSrc].tHSV.u8S,
						m_atPalette[*pu8YVRAMSrc].tHSV.u8V
					));
					pu8YVRAMSrc++;
					ptYDest++;
				}
			}
		}
	} else {
		ptSrc = &ptMng->ptBuffer[ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

		for(u16Y = 0; u16Y < ptMng->u16Height; u16Y++) {
			ptYSrc  = &ptSrc[ptMng->u16Width * u16Y];
			ptYDest = &ptDest[ptMng->u16Width * u16Y];
			for(u16X = 0; u16X < ptMng->u16Width; u16X++) {
				RGBtoHSV_d(&u16H, &u8S, &u8V, ptYSrc->tRGB.u8R, ptYSrc->tRGB.u8G, ptYSrc->tRGB.u8B);
				ptYDest->u32RGB = HSVtoRGB(SETHSV((u16H + u16UseRotateH) % 360, u8S, u8V));
				ptYSrc++;
				ptYDest++;
			}
		}
	}
}

static void FetchWork(h_VideoFilterMng hMng) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	int16_t i16SelectX, i16SelectY;
	VF_Dot_t* ptSrc;
	uint8_t*  pu8YVRAMSrc;
	VF_Dot_t* ptSrcPos;
	VF_WorkDot_t *ptWorkPos;

	if(!hMng) {
		return;
	}

	ptSrc = &ptMng->ptBuffer[ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

	i16SelectY = (int16_t)ptMng->u16WorkSrcY - ptMng->u8WorkSize / 2;
	for(ptMng->u16WorkY = 0; ptMng->u16WorkY < ptMng->u8WorkSize; ptMng->u16WorkY++) {
		ptWorkPos = &ptMng->ptWork[ptMng->u16WorkY * ptMng->u8WorkSize];
		if(i16SelectY >= 0 && i16SelectY < ptMng->u16Height) {
			i16SelectX = (int16_t)ptMng->u16WorkSrcX - ptMng->u8WorkSize / 2;
			for(ptMng->u16WorkX = 0; ptMng->u16WorkX < ptMng->u8WorkSize; ptMng->u16WorkX++) {
				if(i16SelectX >= 0 && i16SelectX < ptMng->u16Width) {
					if(ptMng->pu8VRAM) {
						pu8YVRAMSrc = &ptMng->pu8VRAM[i16SelectY * SURFACE_WIDTH + i16SelectX];
						if(ptMng->bWorkHSV) {
							ptWorkPos->u32HSV = m_atPalette[*pu8YVRAMSrc].u32HSV;
						} else {
							ptWorkPos->u32RGB = m_atPalette[*pu8YVRAMSrc].u32RGB;
						}
					} else {
						ptSrcPos = &ptSrc[i16SelectY * ptMng->u16Width + i16SelectX];
						if(ptMng->bWorkHSV) {
							RGBtoHSV_d(
								&ptWorkPos->tHSV.u16H,
								&ptWorkPos->tHSV.u8S,
								&ptWorkPos->tHSV.u8V,
								ptSrcPos->tRGB.u8R,
								ptSrcPos->tRGB.u8G,
								ptSrcPos->tRGB.u8B
							);
						} else {
							ptWorkPos->u32RGB = ptSrcPos->u32RGB;
						}
					}
				} else {
					ptWorkPos->u32RGB = VF_COLOR_OUTOFRANGE;
				}
				ptWorkPos++;
				i16SelectX++;
			}
		} else {
			for(ptMng->u16WorkX = 0; ptMng->u16WorkX < ptMng->u8WorkSize; ptMng->u16WorkX++) {
				ptWorkPos->u32RGB = VF_COLOR_OUTOFRANGE;
				ptWorkPos++;
			}
		}
		i16SelectY++;
	}
}

static void WorkRight(h_VideoFilterMng hMng) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	int16_t i16SelectX, i16SelectY;
	VF_Dot_t *ptSrc;
	uint8_t*  pu8YVRAMSrc;
	VF_Dot_t *ptSrcPos;
	VF_WorkDot_t *ptWorkPos;

	if(!hMng) {
		return;
	}

	ptSrc  = &ptMng->ptBuffer[ ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

	for(ptMng->u16WorkY = 0; ptMng->u16WorkY < ptMng->u8WorkSize; ptMng->u16WorkY++) {
		ptWorkPos = &ptMng->ptWork[ptMng->u16WorkY * ptMng->u8WorkSize];
		for(ptMng->u16WorkX = 0; ptMng->u16WorkX < ptMng->u8WorkSize - 1; ptMng->u16WorkX++) {
			ptWorkPos->u32RGB = (ptWorkPos + 1)->u32RGB;
			ptWorkPos++;
		}
	}

	i16SelectX = (int16_t)ptMng->u16WorkSrcX + ptMng->u8WorkSize / 2 + 1;
	i16SelectY = (int16_t)ptMng->u16WorkSrcY - ptMng->u8WorkSize / 2;
	for(ptMng->u16WorkY = 0; ptMng->u16WorkY < ptMng->u8WorkSize; ptMng->u16WorkY++) {
		ptWorkPos = &ptMng->ptWork[ptMng->u16WorkY * ptMng->u8WorkSize + ptMng->u8WorkSize - 1];
		if(i16SelectX < ptMng->u16Width) {
			if(i16SelectY >= 0 && i16SelectY < ptMng->u16Height) {
				if(ptMng->pu8VRAM) {
					pu8YVRAMSrc = &ptMng->pu8VRAM[i16SelectY * SURFACE_WIDTH + i16SelectX];
					if(ptMng->bWorkHSV) {
						ptWorkPos->u32HSV = m_atPalette[*pu8YVRAMSrc].u32HSV;
					} else {
						ptWorkPos->u32RGB = m_atPalette[*pu8YVRAMSrc].u32RGB;
					}
				} else {
					ptSrcPos = &ptSrc[i16SelectY * ptMng->u16Width + i16SelectX];
					if(ptMng->bWorkHSV) {
						RGBtoHSV_d(
							&ptWorkPos->tHSV.u16H,
							&ptWorkPos->tHSV.u8S,
							&ptWorkPos->tHSV.u8V,
							ptSrcPos->tRGB.u8R,
							ptSrcPos->tRGB.u8G,
							ptSrcPos->tRGB.u8B
						);
					} else {
						ptWorkPos->u32RGB = ptSrcPos->u32RGB;
					}
				}
			} else {
				ptWorkPos->u32RGB = VF_COLOR_OUTOFRANGE;
			}
		} else {
			ptWorkPos->u32RGB = VF_COLOR_OUTOFRANGE;
		}
		i16SelectY++;
	}
}

static void PrepareSamples(VF_Mng_t* ptMng, const VFE_Smooth_t* smooth)
{
	const uint8_t radius = (uint8_t)MIN(MAX(smooth->u32Radius, 5), ptMng->u8MaxRadius);
	const uint8_t samples = (uint8_t)MIN(MAX(smooth->u32Sample, 1), ptMng->u8MaxSample);
	const uint8_t weightType = smooth->u32WType <= 2 ? (uint8_t)smooth->u32WType : 0;
	double half, step;
	int center, x, y;

	if(ptMng->bCalcSampleValid && ptMng->u8CachedRadius == radius &&
		ptMng->u8CachedSample == samples && ptMng->u8CachedWType == weightType) {
		return;
	}

	/* Center an inscribed square on the pixel, including for even sample counts. */
	half = radius / (10.0 * sqrt(2.0));
	step = samples > 1 ? half / (samples - 1) : 0.0;
	center = (int)(half + 0.5);
	ptMng->u8WorkSize = (uint8_t)(2 * center + 1);
	for(y = 0; y < samples; y++) {
		const double dy = (2 * y - (samples - 1)) * step;
		for(x = 0; x < samples; x++) {
			VF_CalcSample_t* sample = &ptMng->ptCalcSample[y * samples + x];
			const double dx = (2 * x - (samples - 1)) * step;
			const double distance = sqrt(dx * dx + dy * dy) * 10.0 / radius;
			double weight = 1.0;

			sample->u32X = (uint32_t)(center + dx + 0.5);
			sample->u32Y = (uint32_t)(center + dy + 0.5);
			if(weightType == 1) {
				weight = 1.0 - distance;
			} else if(weightType == 2) {
				weight = cos(distance * 1.5707963267948966);
			}
			sample->u8Weight = (uint8_t)(255 * MAX(0.0, weight));
		}
	}
	ptMng->u8CachedRadius = radius;
	ptMng->u8CachedSample = samples;
	ptMng->u8CachedWType = weightType;
	ptMng->bCalcSampleValid = TRUE;
}

static BOOL NeedsSmoothing(VF_Mng_t* ptMng, int y)
{
	const int reach = ptMng->u8WorkSize / 2;
	const int end = MIN(y + reach + 1, ptMng->u16Height);
	int row;

	if(!ptMng->pu8VRAM) {
		return TRUE;
	}
	for(row = MAX(0, y - reach); row < end; row++) {
		if(ptMng->pu8Dirty[row]) {
			ptMng->pu8DirtyOrg[y] = 1;
			return TRUE;
		}
	}
	return FALSE;
}

static uint32_t SmoothPixel(const VF_Mng_t* ptMng, const int limits[3], uint32_t original)
{
	const int size = ptMng->u8WorkSize;
	const VF_WorkDot_t* center = &ptMng->ptWork[size * size / 2];
	const int samples = ptMng->u8CachedSample * ptMng->u8CachedSample;
	int first = 0, second = 0, third = 0, count = 0;
	int i;

	for(i = 0; i < samples; i++) {
		const VF_CalcSample_t* sample = &ptMng->ptCalcSample[i];
		const VF_WorkDot_t* pixel = &ptMng->ptWork[sample->u32Y * size + sample->u32X];
		int d1, d2, d3;

		if(pixel->u32RGB == VF_COLOR_OUTOFRANGE) {
			continue;
		}
		if(ptMng->bWorkHSV) {
			d1 = pixel->tHSV.u8S ? (int)pixel->tHSV.u16H - center->tHSV.u16H : 0;
			if(d1 > 180) {
				d1 -= 360;
			} else if(d1 < -180) {
				d1 += 360;
			}
			d2 = pixel->tHSV.u8S - center->tHSV.u8S;
			d3 = pixel->tHSV.u8V - center->tHSV.u8V;
			if((pixel->tHSV.u8V && (abs(d1) > limits[0] || abs(d2) > limits[1])) || abs(d3) > limits[2]) {
				continue;
			}
		} else {
			d1 = pixel->tRGB.u8R - center->tRGB.u8R;
			d2 = pixel->tRGB.u8G - center->tRGB.u8G;
			d3 = pixel->tRGB.u8B - center->tRGB.u8B;
			if(abs(d1) > limits[0] || abs(d2) > limits[1] || abs(d3) > limits[2]) {
				continue;
			}
		}
		first += d1 * sample->u8Weight / 255;
		second += d2 * sample->u8Weight / 255;
		third += d3 * sample->u8Weight / 255;
		count++;
	}

	/* An even grid can miss the center and have no in-range neighbors. */
	if(!count || (!first && !second && !third)) {
		return original;
	}
	if(ptMng->bWorkHSV) {
		const int hue = (center->tHSV.u16H * count + first) / count;
		const int saturation = (center->tHSV.u8S * count + second) / count;
		const int value = (center->tHSV.u8V * count + third) / count;
		return HSVtoRGB(SETHSV((hue + 360) % 360, saturation, value));
	}
	return SETRGB((center->tRGB.u8R * count + first) / count,
		(center->tRGB.u8G * count + second) / count,
		(center->tRGB.u8B * count + third) / count);
}

static void VideoFilter_Smooth(VF_Mng_t* ptMng, const VFE_Smooth_t* smooth)
{
	const BOOL hsv = smooth->tBase.u32Type == VFE_TYPE_HSVSMOOTH;
	const int limits[] = {
		(int)MIN(smooth->u32Diff[0], hsv ? 180u : 128u),
		(int)MIN(smooth->u32Diff[1], 128),
		(int)MIN(smooth->u32Diff[2], 128)
	};
	const unsigned pixels = ptMng->u16Width * ptMng->u16Height;
	const VF_Dot_t* src = &ptMng->ptBuffer[ptMng->bBufferMain * pixels];
	VF_Dot_t* dest = &ptMng->ptBuffer[!ptMng->bBufferMain * pixels];
	uint16_t x, y;

	PrepareSamples(ptMng, smooth);
	ptMng->bWorkHSV = hsv;
	for(y = 0; y < ptMng->u16Height; y++) {
		const unsigned row = y * ptMng->u16Width;
		if(!NeedsSmoothing(ptMng, y)) {
			continue;
		}
		ptMng->u16WorkSrcY = y;
		ptMng->u16WorkSrcX = 0;
		FetchWork(ptMng);
		for(x = 0; x < ptMng->u16Width; x++) {
			const uint32_t original = ptMng->pu8VRAM ? m_atPalette[ptMng->pu8VRAM[y * SURFACE_WIDTH + x]].u32RGB : src[row + x].u32RGB;
			dest[row + x].u32RGB = SmoothPixel(ptMng, limits, original);
			ptMng->u16WorkSrcX = x;
			WorkRight(ptMng);
		}
	}
}

void VideoFilter_Calc(h_VideoFilterMng hMng) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	const VF_Profile_t* profile;
	const VFE_t* active[VF_FILTER_COUNT];
	unsigned count = 0;
	unsigned i;

	if(!hMng) {
		return;
	}

	profile = &ptMng->atProfile[ptMng->u8SetProfileNo];
	if(ptMng->bEnable) {
		for(i = 0; i <= profile->u8OutputNo && i < profile->u8FilterCount; i++) {
			const VFE_t* filter = &profile->atFilters[i];
			const uint32_t type = filter->tBase.u32Type;
			if(!filter->tBase.bEnable || type == VFE_TYPE_THRU || type >= VFE_TYPE_END) {
				continue;
			}
			if((type == VFE_TYPE_HSVSMOOTH || type == VFE_TYPE_RGBSMOOTH) &&
				(filter->tSmooth.u32Sample <= 1 || ptMng->u8MaxSample <= 1)) {
				continue;
			}
			active[count++] = filter;
		}
	}

	/* Chained filters reuse both buffers, so intermediate rows cannot be cached. */
	if(ptMng->bNeedsRedraw || ptMng->u8ProfileNo != ptMng->u8SetProfileNo || count > 1) {
		memset(ptMng->pu8Dirty, 1, ptMng->u16Height);
		if(ptMng->pu8VRAM) {
			memset(ptMng->pu8DirtyOrg, 1, ptMng->u16Height);
		}
		ptMng->u8ProfileNo = ptMng->u8SetProfileNo;
		ptMng->bNeedsRedraw = FALSE;
	}

	if(!count) {
		if(ptMng->pu8VRAM) {
			VideoFilter_Thru98(hMng);
		}
		ptMng->bBufferMain ^= 1;
		ptMng->pu8VRAM = NULL;
		return;
	}

	for(i = 0; i < count; i++) {
		const VFE_t* filter = active[i];
		if(i) {
			ptMng->bBufferMain ^= 1;
		}
		switch(filter->tBase.u32Type) {
			case VFE_TYPE_NP:
				VideoFilter_NP(hMng);
				break;
			case VFE_TYPE_DDOWN:
				VideoFilter_DDown(hMng, filter->tDDown.u32DDown);
				break;
			case VFE_TYPE_GREY:
				VideoFilter_Grey(ptMng, &filter->tGrey);
				break;
			case VFE_TYPE_GAMMA:
				VideoFilter_Gamma(hMng, (uint8_t)MIN(filter->tGamma.u32Gamma, 255));
				break;
			case VFE_TYPE_ROTATEH:
				VideoFilter_RotateH(hMng, (uint16_t)(filter->tRotateH.u32RotateH % 360));
				break;
			case VFE_TYPE_HSVSMOOTH:
			case VFE_TYPE_RGBSMOOTH:
				VideoFilter_Smooth(ptMng, &filter->tSmooth);
				break;
			default:
				break;
		}
		ptMng->pu8VRAM = NULL;
	}
}

void VideoFilter_PutSrc(h_VideoFilterMng hMng, void* pOutput, const uint16_t u16X, const uint16_t u16Y, const uint8_t u8OutputBPP) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	VF_Dot_t* ptSrc;
	VF_Dot_t* ptSrcPos;

	if(!hMng  || !u8OutputBPP) {
		return;
	}
	if(u16X >= ptMng->u16Width || u16Y >= ptMng->u16Height) {
		return;
	}

	ptSrc = &ptMng->ptBuffer[ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

	ptSrcPos = &ptSrc[u16Y * ptMng->u16Width + u16X];
	switch(u8OutputBPP) {
	case 2:
//		*(uint16_t*)pOutput = (ptSrcPos->tRGB.u8B >> 3) | ((ptSrcPos->tRGB.u8G >> 3) << 5) | ((ptSrcPos->tRGB.u8R >> 3) << 11);  // RGB555
		*(uint16_t*)pOutput = (ptSrcPos->tRGB.u8B >> 3) | ((ptSrcPos->tRGB.u8G >> 2) << 5) | ((ptSrcPos->tRGB.u8R >> 3) << 11);  // RGB565
		break;
	case 3:
		((uint8_t*)pOutput)[RGB24_R] = ptSrcPos->tRGB.u8R;
		((uint8_t*)pOutput)[RGB24_G] = ptSrcPos->tRGB.u8G;
		((uint8_t*)pOutput)[RGB24_B] = ptSrcPos->tRGB.u8B;
		break;
	case 4:
		*(uint32_t*)pOutput = ptSrcPos->u32RGB;
		break;
	}
}

void VideoFilter_PutDest(h_VideoFilterMng hMng, void* pOutput, const uint16_t u16X, const uint16_t u16Y, const uint8_t u8OutputBPP) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	VF_Dot_t* ptDest;
	VF_Dot_t* ptDestPos;

	if(!hMng  || !u8OutputBPP) {
		return;
	}
	if(u16X >= ptMng->u16Width || u16Y >= ptMng->u16Height) {
		return;
	}

	ptDest = &ptMng->ptBuffer[!ptMng->bBufferMain * ptMng->u16Width * ptMng->u16Height];

	ptDestPos = &ptDest[u16Y * ptMng->u16Width + u16X];
	switch(u8OutputBPP) {
	case 2:
//		*(uint16_t*)pOutput = (ptDestPos->tRGB.u8B >> 3) | ((ptDestPos->tRGB.u8G >> 3) << 5) | ((ptDestPos->tRGB.u8R >> 3) << 11);  // RGB555
		*(uint16_t*)pOutput = (ptDestPos->tRGB.u8B >> 3) | ((ptDestPos->tRGB.u8G >> 2) << 5) | ((ptDestPos->tRGB.u8R >> 3) << 11);  // RGB565
		break;
	case 3:
		((uint8_t*)pOutput)[RGB24_R] = ptDestPos->tRGB.u8R;
		((uint8_t*)pOutput)[RGB24_G] = ptDestPos->tRGB.u8G;
		((uint8_t*)pOutput)[RGB24_B] = ptDestPos->tRGB.u8B;
		break;
	case 4:
		*(uint32_t*)pOutput = ptDestPos->u32RGB;
		break;
	}
}

void VideoFilter_ExportDest(h_VideoFilterMng hMng, void* pOutputBuf, const uint8_t u8OutputBPP, const uint16_t u16YAlign) {
	VF_Mng_t* ptMng = (VF_Mng_t*)hMng;
	uint16_t u16X, u16Y;
	uint8_t* pu8YOutput;

	if(!hMng || !pOutputBuf || !u8OutputBPP || !u16YAlign) {
		return;
	}

	for(u16Y = 0; u16Y < ptMng->u16Height; u16Y++) {
		pu8YOutput = &((uint8_t*)pOutputBuf)[u16Y * u16YAlign];
		for(u16X = 0; u16X < ptMng->u16Width; u16X++) {
			VideoFilter_PutDest(hMng, pu8YOutput, u16X, u16Y, u8OutputBPP);
			pu8YOutput += u8OutputBPP;
		}
	}
}

#endif  // SUPPORT_VIDEOFILTER

