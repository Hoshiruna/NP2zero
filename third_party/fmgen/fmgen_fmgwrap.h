#pragma once

#if defined(SUPPORT_FMGEN)

	#include <compiler.h>
	#ifndef __cplusplus
		#include <stdbool.h>
	#endif

	#ifdef __cplusplus
extern "C"
{
	#endif

	void* OPNA_Construct(void);
	void OPNA_Destruct(void* chip);
	bool OPNA_Init(void* chip, UINT clock, UINT rate, bool interpolate, const char* path);
	bool OPNA_LoadRhythmSample(void* chip, const char* path);
	void OPNA_Reset(void* chip);
	void OPNA_SetReg(void* chip, UINT address, UINT data);

	void OPNA_SetVolumeFM(void* chip, int db);
	void OPNA_SetVolumePSG(void* chip, int db);
	void OPNA_SetVolumeADPCM(void* chip, int db);
	void OPNA_SetVolumeRhythmTotal(void* chip, int db);
	void SOUNDCALL OPNA_Mix(void* chip, SINT32* pcm, UINT frames);

	// The caller owns the buffer. Its size follows the NP2kai OPNAData layout.
	extern const int fmgen_opnadata_size;
	void OPNA_DataSave(void* chip, void* state);
	bool OPNA_DataLoad(void* chip, void* state);

	#ifdef __cplusplus
}
	#endif

#endif
