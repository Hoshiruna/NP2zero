/*
 * Copyright (c) 2004 NONAKA Kimihiro
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
 * NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */


#include "compiler.h"

#include "pccore.h"
#include "np2.h"
#include "commng.h"
#include <devices/cbus/pc9861k.h>
#include <runtime/np2_tickcount.h>
#include <string.h>

#if defined(_WINDOWS)
#include <windows.h>
	#include <stdio.h>
#else
	#include <fcntl.h>
	#include <sys/ioctl.h>
	#include <termios.h>
	#include <unistd.h>
#endif


typedef struct {
#if defined(_WINDOWS)
	HANDLE	hdl;
#else
	int		hdl;
	struct termios	tio;
#endif
} _CMSER, *CMSER;

static UINT serialread(COMMNG self, UINT8* data)
{
	CMSER serial = (CMSER)(self + 1);
#if defined(_WINDOWS)
	DWORD size = 0;
	return ReadFile(serial->hdl, data, 1, &size, NULL) && size == 1;
#else
	return read(serial->hdl, data, 1) == 1;
#endif
}

static UINT serialwriteretry(COMMNG self)
{
	CMSER serial = (CMSER)(self + 1);
	if(!self->lastdatafail) {
		return 1;
	}
#if defined(_WINDOWS)
	DWORD size = 0;
	if(!WriteFile(serial->hdl, &self->lastdata, 1, &size, NULL) || size != 1) {
#else
	if(write(serial->hdl, &self->lastdata, 1) != 1) {
#endif
		return 0;
	}
	self->lastdatafail = 0;
	return 1;
}

static UINT serialwrite(COMMNG self, UINT8 data)
{
	self->lastdata = data;
	self->lastdatatime = (UINT)NP2_TickCount_GetCount();
	self->lastdatafail = 1;
	return serialwriteretry(self);
}

static void serialblock(COMMNG self)
{
	(void)self;
}

static UINT seriallastwritesuccess(COMMNG self)
{
	return !self->lastdatafail;
}

static UINT8 serialgetstat(COMMNG self)
{
	CMSER serial = (CMSER)(self + 1);
#if defined(_WINDOWS)
	DWORD status;
	if(!GetCommModemStatus(serial->hdl, &status)) {
		return 0x01;
	}
	return ((status & MS_DSR_ON) ? 0 : 0x01) | ((status & MS_RLSD_ON) ? 0 : 0x20) |
		((status & MS_CTS_ON) ? 0 : 0x40) | ((status & MS_RING_ON) ? 0 : 0x80);
#else
	int status;
	if(ioctl(serial->hdl, TIOCMGET, &status) < 0) {
		return 0x01;
	}
	return ((status & TIOCM_DSR) ? 0 : 0x01) | ((status & TIOCM_CAR) ? 0 : 0x20) |
		((status & TIOCM_CTS) ? 0 : 0x40) | ((status & TIOCM_RNG) ? 0 : 0x80);
#endif
}

static INTPTR
serialmsg(COMMNG self, UINT msg, INTPTR param)
{

	(void)self;
	(void)msg;
	(void)param;

	return 0;
}

static void
serialrelease(COMMNG self)
{
	CMSER serial = (CMSER)(self + 1);

#if defined(_WINDOWS)
	CloseHandle(serial->hdl);
#else
	tcsetattr(serial->hdl, TCSANOW, &serial->tio);
	close(serial->hdl);
#endif
	_MFREE(self);
}


/* ---- interface */
#if defined(SERIAL_DEBUG) && !defined(_WINDOWS)
static void
print_status(const struct termios *tio)
{
	char *csstr;
	int cs;
	speed_t ispeed = cfgetispeed(tio);
	speed_t ospeed = cfgetospeed(tio);

	g_printerr(" ispeed %d", ispeed);
	g_printerr(" ospeed %d", ospeed);
	g_printerr("%s", "\r\n");
	g_printerr(" %cIGNBRK", (tio->c_iflag & IGNBRK) ? '+' : '-');
	g_printerr(" %cBRKINT", (tio->c_iflag & BRKINT) ? '+' : '-');
	g_printerr(" %cIGNPAR", (tio->c_iflag & IGNPAR) ? '+' : '-');
	g_printerr(" %cPARMRK", (tio->c_iflag & PARMRK) ? '+' : '-');
	g_printerr(" %cINPCK", (tio->c_iflag & INPCK) ? '+' : '-');
	g_printerr(" %cISTRIP", (tio->c_iflag & ISTRIP) ? '+' : '-');
	g_printerr(" %cINLCR", (tio->c_iflag & INLCR) ? '+' : '-');
	g_printerr(" %cIGNCR", (tio->c_iflag & IGNCR) ? '+' : '-');
	g_printerr(" %cICRNL", (tio->c_iflag & ICRNL) ? '+' : '-');
	g_printerr(" %cIXON", (tio->c_iflag & IXON) ? '+' : '-');
	g_printerr(" %cIXOFF", (tio->c_iflag & IXOFF) ? '+' : '-');
	g_printerr(" %cIXANY", (tio->c_iflag & IXANY) ? '+' : '-');
	g_printerr(" %cIMAXBEL", (tio->c_iflag & IMAXBEL) ? '+' : '-');
	g_printerr("%s", "\r\n");
	g_printerr(" %cOPOST", (tio->c_oflag & OPOST) ? '+' : '-');
	g_printerr(" %cONLCR", (tio->c_oflag & ONLCR) ? '+' : '-');
	#ifdef OXTABS
	g_printerr(" %cOXTABS", (tio->c_oflag & OXTABS) ? '+' : '-');
	#endif
	#ifdef TABDLY
	g_printerr(" %cTABDLY", (tio->c_oflag & TABDLY) == XTABS ? '+' : '-');
	#endif
	#ifdef ONOEOT
	g_printerr(" %cONOEOT", (tio->c_oflag & ONOEOT) ? '+' : '-');
	#endif
	g_printerr("%s", "\r\n");

	cs = tio->c_cflag & CSIZE;
	switch (cs) {
	case CS5:
		csstr = "5";
		break;

	case CS6:
		csstr = "6";
		break;

	case CS7:
		csstr = "7";
		break;

	case CS8:
		csstr = "8";
		break;

	default:
		csstr = "?";
		break;
	}
	g_printerr(" cs%s", csstr);
	g_printerr(" %cCSTOPB", (tio->c_cflag & CSTOPB) ? '+' : '-');
	g_printerr(" %cCREAD", (tio->c_cflag & CREAD) ? '+' : '-');
	g_printerr(" %cPARENB", (tio->c_cflag & PARENB) ? '+' : '-');
	g_printerr(" %cPARODD", (tio->c_cflag & PARODD) ? '+' : '-');
	g_printerr(" %cHUPCL", (tio->c_cflag & HUPCL) ? '+' : '-');
	g_printerr(" %cCLOCAL", (tio->c_cflag & CLOCAL) ? '+' : '-');
	#ifdef CCTS_OFLOW
	g_printerr(" %cCCTS_OFLOW", (tio->c_cflag & CCTS_OFLOW) ? '+' : '-');
	#endif
	g_printerr(" %cCRTSCTS", (tio->c_cflag & CRTSCTS) ? '+' : '-');
	#ifdef CRTS_IFLOW
	g_printerr(" %cCRTS_IFLOW", (tio->c_cflag & CRTS_IFLOW) ? '+' : '-');
	#endif
	#ifdef MDMBUF
	g_printerr(" %cMDMBUF", (tio->c_cflag & MDMBUF) ? '+' : '-');
	#endif
	g_printerr(" %cECHOKE", (tio->c_lflag & ECHOKE) ? '+' : '-');
	g_printerr(" %cECHOE", (tio->c_lflag & ECHOE) ? '+' : '-');
	g_printerr(" %cECHO", (tio->c_lflag & ECHO) ? '+' : '-');
	g_printerr(" %cECHONL", (tio->c_lflag & ECHONL) ? '+' : '-');
	g_printerr(" %cECHOPRT", (tio->c_lflag & ECHOPRT) ? '+' : '-');
	g_printerr(" %cECHOCTL", (tio->c_lflag & ECHOCTL) ? '+' : '-');
	g_printerr(" %cISIG", (tio->c_lflag & ISIG) ? '+' : '-');
	g_printerr(" %cICANON", (tio->c_lflag & ICANON) ? '+' : '-');
	#ifdef ALTWERASE
	g_printerr(" %cALTWERASE", (tio->c_lflag & ALTWERASE) ? '+' : '-');
	#endif
	g_printerr(" %cIEXTEN", (tio->c_lflag & IEXTEN) ? '+' : '-');
	g_printerr("%s", "\r\n");
	#ifdef EXTPROC
	g_printerr(" %cEXTPROC", (tio->c_lflag & EXTPROC) ? '+' : '-');
	#endif
	g_printerr(" %cTOSTOP", (tio->c_lflag & TOSTOP) ? '+' : '-');
	g_printerr(" %cFLUSHO", (tio->c_lflag & FLUSHO) ? '+' : '-');
	#ifdef NOKERNINFO
	g_printerr(" %cNOKERNINFO", (tio->c_lflag & NOKERNINFO) ? '+' : '-');
	#endif
	g_printerr(" %cPENDIN", (tio->c_lflag & PENDIN) ? '+' : '-');
	g_printerr(" %cNOFLSH", (tio->c_lflag & NOFLSH) ? '+' : '-');
	g_printerr("%s", "\r\n");
}
#endif

static void serialdefaults(UINT device, UINT8* param, UINT32* speed)
{
	static const UINT32 rates[] = { 0, 75, 150, 300, 600, 1200, 2400, 4800, 9600 };
	if(device == COMCREATE_SERIAL) {
		UINT index = np2cfg.memsw[1] & 0x0f;
		if(index > 0 && index < NELEMENTS(rates)) {
			*speed = rates[index];
		}
		*param = np2cfg.memsw[0] & 0xfc;
	}
#if defined(SUPPORT_PC9861K)
	else if(device == COMCREATE_PC9861K1 || device == COMCREATE_PC9861K2) {
		*speed = pc9861k_getspeed(np2cfg.pc9861sw[device == COMCREATE_PC9861K1 ? 0 : 2]);
		*param = 0x0c; // 8N1
	}
#endif
}

#if defined(_WINDOWS)
static BOOL serialopen(CMSER serial, const char* name, UINT8 param, UINT32 speed)
{
	char path[32];
	DCB dcb = {0};
	COMMTIMEOUTS timeouts = { 0 };
	if(strncmp(name, "\\\\.\\", 4) == 0) {
		name += 4;
	}
	if(_strnicmp(name, "COM", 3) != 0 || !name[3] || name[3] == '0' ||
		strspn(name + 3, "0123456789") != strlen(name + 3) || strlen(name) + 4 >= sizeof(path)) {
		return FALSE;
	}
	snprintf(path, sizeof(path), "\\\\.\\%s", name);
	serial->hdl = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
	if(serial->hdl == INVALID_HANDLE_VALUE) {
		return FALSE;
	}

	dcb.DCBlength = sizeof(dcb);
	dcb.fBinary = TRUE;
	dcb.BaudRate = speed;
	dcb.ByteSize = ((param >> 2) & 3) + 5;
	dcb.fParity = (param & 0x10) != 0;
	if(dcb.fParity) {
		dcb.Parity = (param & 0x20) ? EVENPARITY : ODDPARITY;
	}
	if(param & 0x80) {
		dcb.StopBits = (param & 0x40) ? TWOSTOPBITS : ONE5STOPBITS;
	}
	dcb.fDtrControl = DTR_CONTROL_ENABLE;
	dcb.fRtsControl = RTS_CONTROL_ENABLE;
	// Poll one byte per emulator tick without waiting for a new byte.
	timeouts.ReadIntervalTimeout = MAXDWORD;
	timeouts.WriteTotalTimeoutConstant = 10;
	if(!SetCommState(serial->hdl, &dcb) || !SetCommTimeouts(serial->hdl, &timeouts)) {
		CloseHandle(serial->hdl);
		return FALSE;
	}
	return TRUE;
}
#else
static BOOL serialopen(CMSER serial, const char* name, UINT8 param, UINT32 speed)
{
	static const struct
	{
		UINT32 baud;
		speed_t value;
	} rates[] = {
		{ 75, B75 },
		{ 110, B110 },
		{ 150, B150 },
		{ 300, B300 },
		{ 600, B600 },
		{ 1200, B1200 },
		{ 2400, B2400 },
		{ 4800, B4800 },
		{ 9600, B9600 },
		{ 19200, B19200 },
		{ 38400, B38400 },
		{ 57600, B57600 },
		{ 115200, B115200 },
	#ifdef B76800
		{ 76800, B76800 },
	#endif
	};
	static const tcflag_t sizes[] = { CS5, CS6, CS7, CS8 };
	struct termios options;
	UINT i;
	for(i = 0; i < NELEMENTS(rates); ++i) {
		if(rates[i].baud == speed) {
			break;
		}
	}
	if(i == NELEMENTS(rates)) {
		return FALSE;
	}
	serial->hdl = open(name, O_RDWR | O_NOCTTY | O_NONBLOCK);
	if(serial->hdl < 0) {
		return FALSE;
	}
	if(tcgetattr(serial->hdl, &serial->tio) != 0) {
		close(serial->hdl);
		return FALSE;
	}
	options = serial->tio;
	cfmakeraw(&options);
	options.c_cflag &= ~(CSIZE | PARENB | PARODD | CSTOPB);
	options.c_cflag |= CLOCAL | CREAD | sizes[(param >> 2) & 3];
	options.c_iflag &= ~INPCK;
	if(param & 0x10) {
		options.c_cflag |= PARENB;
		if(!(param & 0x20)) {
			options.c_cflag |= PARODD;
		}
		options.c_iflag |= INPCK;
	}
	if((param & 0xc0) == 0xc0) {
		options.c_cflag |= CSTOPB;
	}
	if(cfsetispeed(&options, rates[i].value) != 0 || cfsetospeed(&options, rates[i].value) != 0 ||
		tcsetattr(serial->hdl, TCSANOW, &options) != 0) {
		close(serial->hdl);
		return FALSE;
	}
	#if defined(SERIAL_DEBUG)
	print_status(&options);
	#endif
	return TRUE;
}
#endif

COMMNG cmserial_create(UINT device, UINT port, BOOL direct, UINT8 param, UINT32 speed)
{
	COMMNG ret;
	const char* name;
	if(port < COMPORT_COM1 || port - COMPORT_COM1 >= MAX_SERIAL_PORT_NUM) {
		return NULL;
	}
	// The route selects the host device, not the emulated channel's switches.
	name = np2oscfg.com[port - COMPORT_COM1].mout;
	if(direct) {
		serialdefaults(device, &param, &speed);
	}
	if(!*name || !speed) {
		return NULL;
	}

	ret = (COMMNG)_MALLOC(sizeof(_COMMNG) + sizeof(_CMSER), "SERIAL");
	if(!ret) {
		return NULL;
	}
	memset(ret, 0, sizeof(*ret));
	if(!serialopen((CMSER)(ret + 1), name, param, speed)) {
		_MFREE(ret);
		return NULL;
	}
	ret->connect = COMCONNECT_SERIAL;
	ret->read = serialread;
	ret->write = serialwrite;
	ret->writeretry = serialwriteretry;
	ret->beginblocktranster = serialblock;
	ret->endblocktranster = serialblock;
	ret->lastwritesuccess = seriallastwritesuccess;
	ret->getstat = serialgetstat;
	ret->msg = serialmsg;
	ret->release = serialrelease;
	return ret;
}
