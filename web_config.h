#ifndef WEB_CONFIG_H
#define WEB_CONFIG_H

#include "config.h"

#if WEB_CONFIG_ENABLED
#include <WebServer.h>

void initializeWebServer();
void handleWebServerClient();
WebServer &webServerInstance();
#endif

#endif
