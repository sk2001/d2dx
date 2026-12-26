/*
	This file is part of D2DX.

	D2DX is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	D2DX is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.
*/
#pragma once

/*
	The part of the Glide 3 programming interface that Diablo II uses, declared for D2DX: the names, sizes
	and values that the game and this library must agree on. Nothing else of the 3dfx SDK is needed.
*/

#define FX_ENTRY __declspec(dllexport)
#define FX_CALL __stdcall

typedef unsigned char FxU8;
typedef unsigned long FxU32;
typedef long FxI32;
typedef int FxBool;
typedef float FxFloat;

#define FXFALSE 0
#define FXTRUE 1

typedef FxI32 GrAlphaBlendFnc_t;
typedef FxI32 GrAspectRatio_t;
typedef FxI32 GrBuffer_t;
typedef FxI32 GrChipID_t;
typedef FxI32 GrChromakeyMode_t;
typedef FxI32 GrCmpFnc_t;
typedef FxI32 GrColorFormat_t;
typedef FxI32 GrCombineFactor_t;
typedef FxI32 GrCombineFunction_t;
typedef FxI32 GrCombineLocal_t;
typedef FxI32 GrCombineOther_t;
typedef FxI32 GrCullMode_t;
typedef FxI32 GrDepthBufferMode_t;
typedef FxI32 GrDitherMode_t;
typedef FxI32 GrFogMode_t;
typedef FxI32 GrLfbWriteMode_t;
typedef FxI32 GrLOD_t;
typedef FxI32 GrMipMapMode_t;
typedef FxI32 GrOriginLocation_t;
typedef FxI32 GrScreenRefresh_t;
typedef FxI32 GrScreenResolution_t;
typedef FxI32 GrTextureClampMode_t;
typedef FxI32 GrTextureFilterMode_t;
typedef FxI32 GrTextureFormat_t;
typedef FxU32 GrColor_t;
typedef FxU32 GrContext_t;
typedef FxU32 GrCoordinateSpaceMode_t;
typedef FxU32 GrEnableMode_t;
typedef FxU32 GrLfbSrcFmt_t;
typedef FxU32 GrLock_t;
typedef FxU32 GrNCCTable_t;
typedef FxU32 GrTexBaseRange_t;
typedef FxU32 GrTexTable_t;
typedef FxU8 GrAlpha_t;
typedef FxU8 GrFog_t;

/* Only passed around by pointer by functions D2DX does not implement. */
typedef struct Gu3dfInfo Gu3dfInfo;

typedef int(FX_CALL* GrProc)();
typedef void (*GrErrorCallbackFnc_t)(const char* message, FxBool fatal);

typedef struct
{
	GrLOD_t smallLodLog2;
	GrLOD_t largeLodLog2;
	GrAspectRatio_t aspectRatioLog2;
	GrTextureFormat_t format;
	void* data;
} GrTexInfo;

typedef struct
{
	int size;
	void* lfbPtr;
	FxU32 strideInBytes;
	GrLfbWriteMode_t writeMode;
	GrOriginLocation_t origin;
} GrLfbInfo_t;

typedef struct
{
	GrScreenResolution_t resolution;
	GrScreenRefresh_t refresh;
	int numColorBuffers;
	int numAuxBuffers;
} GrResolution;

#define GR_ASPECT_LOG2_1x1 0
#define GR_ASPECT_LOG2_1x2 -1
#define GR_ASPECT_LOG2_1x4 -2
#define GR_ASPECT_LOG2_1x8 -3
#define GR_ASPECT_LOG2_2x1 1
#define GR_ASPECT_LOG2_4x1 2
#define GR_ASPECT_LOG2_8x1 3
#define GR_BITS_GAMMA 0x2a
#define GR_BLEND_ONE 0x4
#define GR_BLEND_ONE_MINUS_SRC_ALPHA 0x5
#define GR_BLEND_SRC_ALPHA 0x1
#define GR_BLEND_SRC_COLOR 0x2
#define GR_BLEND_ZERO 0x0
#define GR_BUFFER_FRONTBUFFER 0x0
#define GR_CHROMAKEY_ENABLE 0x1
#define GR_COLORFORMAT_RGBA 0x2
#define GR_COMBINE_FACTOR_LOCAL 0x1
#define GR_COMBINE_FACTOR_ZERO 0x0
#define GR_COMBINE_FUNCTION_LOCAL 0x1
#define GR_COMBINE_FUNCTION_SCALE_MINUS_LOCAL_ADD_LOCAL_ALPHA 0x10
#define GR_COMBINE_FUNCTION_SCALE_OTHER 0x3
#define GR_COMBINE_FUNCTION_ZERO 0x0
#define GR_COMBINE_LOCAL_CONSTANT 0x1
#define GR_COMBINE_LOCAL_ITERATED 0x0
#define GR_COMBINE_OTHER_CONSTANT 0x2
#define GR_COMBINE_OTHER_TEXTURE 0x1
#define GR_EXTENSION 0xa0
#define GR_GAMMA_TABLE_ENTRIES 0x05
#define GR_HARDWARE 0xa1
#define GR_LFBWRITEMODE_8888 0x5
#define GR_LFB_WRITE_ONLY 0x01
#define GR_MAX_TEXTURE_ASPECT_RATIO 0x0b
#define GR_MAX_TEXTURE_SIZE 0x0a
#define GR_MEMORY_UMA 0x0e
#define GR_NUM_BOARDS 0x0f
#define GR_NUM_FB 0x11
#define GR_NUM_TMU 0x13
#define GR_ORIGIN_UPPER_LEFT 0x0
#define GR_PARAM_PARGB 0x30
#define GR_PARAM_ST0 0x40
#define GR_PARAM_XY 0x01
#define GR_RENDERER 0xa2
#define GR_RESOLUTION_1024x768 0xC
#define GR_RESOLUTION_640x480 0x7
#define GR_RESOLUTION_800x600 0x8
#define GR_TEXTABLE_PALETTE 0x2
#define GR_TEXTURE_ALIGN 0x24
#define GR_TRIANGLE_FAN 5
#define GR_TRIANGLE_STRIP 4
#define GR_VENDOR 0xa3
#define GR_VERSION 0xa4
