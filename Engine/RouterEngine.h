#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
// All calls must run on a single serial control queue; callbacks are independent.
char* RME_CopySnapshot(void);
char* RME_Start(const char* deviceUID);
void RME_Stop(void);
char* RME_SetRoute(const char* bundleID,int pair,const char* outputName,float gain);
void RME_Tick(void);
void RME_SetRecordingLabels(int useOutputLabels);
void RME_Free(char* string);
#ifdef __cplusplus
}
#endif
