#ifndef	NP2_SDL_CMSERIAL_H__
#define	NP2_SDL_CMSERIAL_H__

COMMNG cmserial_create(UINT device, UINT port, BOOL direct, UINT8 param, UINT32 speed);

#if defined(SUPPORT_PC9861K)
#define	MAX_SERIAL_PORT_NUM	3
#else
#define	MAX_SERIAL_PORT_NUM	1
#endif

#endif	/* NP2_SDL_CMSERIAL_H__ */
