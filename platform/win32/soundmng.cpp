/**
 * @file	soundmng.cpp
 * @brief	サウンド マネージャ クラスの動作の定義を行います
 */

#include "compiler.h"
#include "soundmng.h"
#include "np2.h"
#if defined(SUPPORT_ROMEO)
#include "ext\externalchipmanager.h"
#endif
#if defined(MT32SOUND_DLL)
#include "ext\mt32snd.h"
#endif
#if defined(VERMOUTH_LIB)
#include "audio/vermouth/vermouth.h"
#endif

#if defined(_MSC_VER) && !defined(NP2_WIN)
#pragma comment(lib, "SDL3.lib")
#endif

#if defined(VERMOUTH_LIB)
MIDIMOD vermouth_module = NULL;
#endif

CSoundMng CSoundMng::sm_instance;

CSoundMng *CSoundMng::GetInstance() { return &sm_instance; }

void CSoundMng::Initialize() {
	np2_audio_init();
	sm_instance.m_nMute = 0;
#if defined(SUPPORT_ROMEO)
	CExternalChipManager::GetInstance()->Initialize();
#endif
#if defined(MT32SOUND_DLL)
	MT32Sound::GetInstance()->Initialize();
#endif
}

void CSoundMng::Deinitialize() {
	np2_audio_quit();
#if defined(MT32SOUND_DLL)
	MT32Sound::GetInstance()->Deinitialize();
#endif
#if defined(SUPPORT_ROMEO)
	CExternalChipManager::GetInstance()->Deinitialize();
#endif
}

void CSoundMng::SelectDevice(LPCTSTR name) {
	char utf8[MAX_PATH * 4] = {};
#ifndef UNICODE
	WCHAR wide[MAX_PATH] = {};
	MultiByteToWideChar(CP_ACP, 0, name, -1, wide, _countof(wide));
	LPCWSTR device = wide;
#else
	LPCWSTR device = name;
#endif
	WideCharToMultiByte(CP_UTF8, 0, device, -1, utf8, sizeof(utf8), NULL, NULL);
	np2_audio_select(utf8);
}

void CSoundMng::Enable(SoundProc reason) {
	m_nMute &= ~(1u << reason);
	np2_audio_mute(1u << reason, FALSE);
#if defined(SUPPORT_ROMEO)
	if (!m_nMute)
		CExternalChipManager::GetInstance()->Mute(false);
#endif
}

void CSoundMng::Disable(SoundProc reason) {
	m_nMute |= 1u << reason;
	np2_audio_mute(1u << reason, TRUE);
#if defined(SUPPORT_ROMEO)
	CExternalChipManager::GetInstance()->Mute(true);
#endif
}

UINT soundmng_create(UINT rate, UINT ms) {
	UINT frames = np2_audio_open(rate, ms);
	if (!frames)
		return 0;
#if defined(VERMOUTH_LIB)
	vermouth_module = midimod_create(rate);
	if (vermouth_module)
		midimod_loadall(vermouth_module);
#endif
#if defined(MT32SOUND_DLL)
	MT32Sound::GetInstance()->SetRate(rate);
#endif
	return frames;
}

void soundmng_destroy(void) {
	np2_audio_close();
#if defined(VERMOUTH_LIB)
	if (vermouth_module)
		midimod_destroy(vermouth_module);
	vermouth_module = NULL;
#endif
#if defined(MT32SOUND_DLL)
	MT32Sound::GetInstance()->SetRate(0);
#endif
}
