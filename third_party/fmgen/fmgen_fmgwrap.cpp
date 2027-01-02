// NP2kai's FMGEN wrapper, reduced to the YM2608 calls used by NP2zero.
#if defined(SUPPORT_FMGEN)

	#include "fmgen_fmgwrap.h"
	#include "fmgen_opna.h"

const int fmgen_opnadata_size = static_cast<int>(sizeof(FM::OPNAData));

void* OPNA_Construct(void)
{
	try {
		return new FM::OPNA;
	} catch(...) {
		return nullptr;
	}
}

void OPNA_Destruct(void* chip)
{
	delete static_cast<FM::OPNA*>(chip);
}

bool OPNA_Init(void* chip, UINT clock, UINT rate, bool interpolate, const char* path)
{
	try {
		return static_cast<FM::OPNA*>(chip)->Init(clock, rate, interpolate, path);
	} catch(...) {
		return false;
	}
}

bool OPNA_LoadRhythmSample(void* chip, const char* path)
{
	try {
		return static_cast<FM::OPNA*>(chip)->LoadRhythmSample(path);
	} catch(...) {
		return false;
	}
}

void OPNA_Reset(void* chip)
{
	static_cast<FM::OPNA*>(chip)->Reset();
}

void OPNA_SetReg(void* chip, UINT address, UINT data)
{
	static_cast<FM::OPNA*>(chip)->SetReg(address, data);
}

void OPNA_SetVolumeFM(void* chip, int db)
{
	static_cast<FM::OPNA*>(chip)->SetVolumeFM(db);
}

void OPNA_SetVolumePSG(void* chip, int db)
{
	static_cast<FM::OPNA*>(chip)->SetVolumePSG(db);
}

void OPNA_SetVolumeADPCM(void* chip, int db)
{
	static_cast<FM::OPNA*>(chip)->SetVolumeADPCM(db);
}

void OPNA_SetVolumeRhythmTotal(void* chip, int db)
{
	static_cast<FM::OPNA*>(chip)->SetVolumeRhythmTotal(db);
}

void SOUNDCALL OPNA_Mix(void* chip, SINT32* pcm, UINT frames)
{
	static_cast<FM::OPNA*>(chip)->Mix(pcm, static_cast<int>(frames));
}

void OPNA_DataSave(void* chip, void* state)
{
	static_cast<FM::OPNA*>(chip)->DataSave(static_cast<FM::OPNAData*>(state));
}

bool OPNA_DataLoad(void* chip, void* state)
{
	try {
		static_cast<FM::OPNA*>(chip)->DataLoad(static_cast<FM::OPNAData*>(state));
		return true;
	} catch(...) {
		return false;
	}
}

#endif
