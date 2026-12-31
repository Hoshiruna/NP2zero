/**
 * @file	soundmng.h
 * @brief	サウンド マネージャ クラスの宣言およびインターフェイスの定義をします
 */

#pragma once

#include <audio/playback.h>

#ifdef __cplusplus
/**
 * サウンド プロシージャ
 */
enum SoundProc
{
	SNDPROC_MASTER		= 0,
	SNDPROC_MAIN,
	SNDPROC_TOOL,
	SNDPROC_SUBWIND,
	SNDPROC_USER
};

class CSoundMng {
  public:
	static CSoundMng *GetInstance();
	static void Initialize();
	static void Deinitialize();
	static void SelectDevice(LPCTSTR name);
	void Enable(SoundProc reason);
	void Disable(SoundProc reason);

  private:
	static CSoundMng sm_instance;
	UINT m_nMute;
};
#endif
