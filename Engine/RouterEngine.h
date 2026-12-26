#pragma once
#include <stdint.h>
#include <stddef.h>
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
void RME_SetHiddenChannels(const int32_t* playback, size_t playbackCount,
                           const int32_t* recording, size_t recordingCount);
void RME_Free(char* string);
#ifdef __cplusplus
}
#endif
