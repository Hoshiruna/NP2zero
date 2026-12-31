#include <compiler.h>
#include "np2_session.h"
#include <pccore.h>
#include <audio/s98.h>

static enum { SESSION_CLOSED, SESSION_READY, SESSION_RUNNING, SESSION_FINISHED } state;

int np2_session_open(void) {
	if (state != SESSION_CLOSED || pccore_init() != SUCCESS)
		return 0;
	S98_init();
	state = SESSION_READY;
	return 1;
}

void np2_session_reset(void) {
	if (state == SESSION_READY) {
		pccore_reset();
		state = SESSION_RUNNING;
	} else if (state == SESSION_RUNNING) {
		pccore_restart();
	}
}

void np2_session_frame(int draw) {
	if (state == SESSION_RUNNING)
		pccore_exec(draw != 0);
}

void np2_session_finish(void) {
	if (state != SESSION_RUNNING)
		return;
	pccore_cfgupdate();
	S98_trash();
	state = SESSION_FINISHED;
}

void np2_session_close(void) {
	if (state == SESSION_CLOSED)
		return;
	if (state != SESSION_FINISHED)
		S98_trash();
	pccore_term();
	state = SESSION_CLOSED;
}
