/* GTAVI-60-FPS-Patch: on-screen notifications through libkernel's sceKernelSendNotificationRequest, the call
 * VI-Patch, the GTA VI FPS Unlocker and PS5 KBM Bridge use. gk-lzp-lsfg used libSceNotification's
 * sceNotificationSend; a payload that lists libSceNotification.sprx does not start at all on a console where the
 * SDK's start-up code cannot load that library (it stops before main, with only a kernel-log line). */
#pragma once
#include <stddef.h>
#include <stdio.h>
#include <string.h>

typedef struct { char unused[45]; char message[3075]; } gk_notify_request_t;
int sceKernelSendNotificationRequest(int device, gk_notify_request_t *req, size_t size, int blocking);

static void notify(const char *msg) {
  gk_notify_request_t req;
  memset(&req, 0, sizeof req);
  snprintf(req.message, sizeof req.message, "%s", msg);
  sceKernelSendNotificationRequest(0, &req, sizeof req, 0);
}
