#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* One machine per process. Serialize these calls with the emulation thread.
   Open returns nonzero on success. Attach display devices before the first reset. */
int np2_session_open(void);
void np2_session_reset(void);
void np2_session_frame(int draw);

/* Finish captures configuration before the frontend saves its resume file.
   Close also handles an interrupted startup, without writing configuration. */
void np2_session_finish(void);
void np2_session_close(void);

#ifdef __cplusplus
}
#endif
