
#ifdef __cplusplus
extern "C" {
#endif

extern	BOOL	task_avail;

void taskmng_initialize(void);
void taskmng_exit(void);
#if defined(NP2_HOST_SHARED)
void taskmng_request_exit(void);
#endif
void taskmng_rol(void);
#define	taskmng_isavail()		(task_avail)
BOOL taskmng_sleep(UINT32 tick);

#ifdef __cplusplus
}
#endif

