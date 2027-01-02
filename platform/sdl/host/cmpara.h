#ifndef NP2_SDL_CMPARA_H__
#define NP2_SDL_CMPARA_H__

UINT cmpara_write(COMMNG self, UINT8 data);
int32_t cmpara_job(const uint8_t** data, int32_t* overflow);
void cmpara_clear(void);

#endif /* NP2_SDL_CMPARA_H__ */
