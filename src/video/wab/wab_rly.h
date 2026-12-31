
typedef struct {
	UINT8	head[4];
	UINT	nextevent;
	UINT8	curevent;
} _WABRLY, *WABRLY;

#ifdef __cplusplus
extern "C" {
#endif

void wabrly_initialize(void);
void wabrly_switch(void);

#ifdef __cplusplus
}
#endif

