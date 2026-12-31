#include	<compiler.h>
#include	<soundmng.h>
#include	<pccore.h>
#include	<video/wab/wab_rly.h>

// ----

	_WABRLY		wabrly;

static void wabrly_event(void) {

	switch(wabrly.curevent) {
		case 100:
			soundmng_pcmstop(SOUND_RELAY1);
			wabrly.curevent = 0;
			break;

		default:
			wabrly.curevent = 0;
			break;
	}
}

void wabrly_initialize(void) {

	soundmng_pcmstop(SOUND_RELAY1);
	ZeroMemory(&wabrly, sizeof(wabrly));
	FillMemory(wabrly.head, sizeof(wabrly.head), 42);
}

void wabrly_callback(UINT nowtime) {

	if ((wabrly.curevent) && (nowtime >= wabrly.nextevent)) {
		wabrly_event();
	}
}

void wabrlyout(NEVENTITEM item) {

	(void)item;
}

void wabrly_switch(void) {

#if defined(SUPPORT_WAB)
	if (np2cfg.wabasw) {
		return;
	}
#endif

	wabrly_event();
	soundmng_pcmplay(SOUND_RELAY1, FALSE);
	wabrly.curevent = 100;
	wabrly.nextevent = GETTICK() + 30;

	nevent_setbyms(NEVENT_FDBIOSBUSY,
									30, wabrlyout, NEVENT_ABSOLUTE);
}

