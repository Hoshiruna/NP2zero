#include	<compiler.h>
#include	<commng.h>
#include	<cpucore.h>
#include	<audio/sound.h>
#include	<common/generic/cmjasts.h>


#define	JSEVENTS	512

typedef struct {
	UINT32 sample;
	SINT32	pcm;
} JSEVT;

typedef struct {
	SINT32	pcm;
#if defined(JSEVENTS)
	SINT32	lastpcm;
	UINT	events;
	JSEVT	event[JSEVENTS];
#endif
} _CMJAST, *CMJAST;


static UINT jsread(COMMNG self, UINT8 *data) {

	(void)self;
	(void)data;
	return(0);
}

static UINT jswrite(COMMNG self, UINT8 data) {

	CMJAST	js;
	SINT32	pcm;

	js = (CMJAST)(self + 1);
	pcm = data << 5;
	js->pcm = pcm;
#if defined(JSEVENTS)
	if(js->events < JSEVENTS && soundcfg.clockbase) {
		JSEVT* e = js->event + js->events;
		const UINT32 elapsed = CPU_CLOCK + CPU_BASECLOCK - CPU_REMCLOCK - soundcfg.lastclock;
		const UINT64 scaled = (UINT64)elapsed * soundcfg.rate + soundcfg.fraction;
		e->sample = (UINT32)(scaled / soundcfg.clockbase);
		e->pcm = pcm;
		js->events++;
		if (js->events == JSEVENTS) {
			sound_sync();
		}
	}
#else
	sound_sync();
#endif
	return(1);
}

static UINT8 jsgetstat(COMMNG self) {

	(void)self;
	return(0);
}

static INTPTR jsmsg(COMMNG self, UINT msg, INTPTR param) {

	(void)self;
	(void)msg;
	(void)param;
	return(0);
}

static void jsrelease(COMMNG self) {

	_MFREE(self);
}

static void SOUNDCALL js_getpcm(CMJAST hdl, SINT32 *pcm, UINT count) {

	SINT32	pcmdata;

#if defined(JSEVENTS)
	UINT pos = 0;
	JSEVT* e = hdl->event;
	const JSEVT* end = e + hdl->events;
	pcmdata = hdl->lastpcm;
	while(e < end && e->sample <= count) {
		while(pos < e->sample) {
			pos++;
			pcm[0] += pcmdata;
			pcm[1] += pcmdata;
			pcm += 2;
		}
		pcmdata = e->pcm;
		e++;
	}
	/* One sync can span several mixer blocks. Keep later writes for the next block. */
	hdl->events = (UINT)(end - e);
	for(UINT i = 0; i < hdl->events; ++i) {
		hdl->event[i] = e[i];
		hdl->event[i].sample -= count;
	}
	if(!hdl->events) {
		pcmdata = hdl->pcm;
	}
	hdl->lastpcm = pcmdata;
	count -= pos;
#else
	pcmdata = hdl->pcm;
#endif
	if (pcmdata) {
		while(count) {
			count--;
			pcm[0] += pcmdata;
			pcm[1] += pcmdata;
			pcm += 2;
		}
	}
}


COMMNG cmjasts_create(void) {

	COMMNG		ret;
	CMJAST		js;

	ret = (COMMNG)_MALLOC(sizeof(_COMMNG) + sizeof(_CMJAST), "JAST");
	if (ret == NULL) {
		goto cmjscre_err;
	}
	ret->connect = COMCONNECT_PARALLEL;
	ret->read = jsread;
	ret->write = jswrite;
	ret->getstat = jsgetstat;
	ret->msg = jsmsg;
	ret->release = jsrelease;
	js = (CMJAST)(ret + 1);
	ZeroMemory(js, sizeof(_CMJAST));
	sound_streamregist((void *)js, (SOUNDCB)js_getpcm);
	return(ret);

cmjscre_err:
	return(NULL);
}

