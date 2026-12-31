#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef enum { NET_OK, NET_NO_WIFI, NET_DNS, NET_CONNECT, NET_CERT, NET_TLS, NET_TIMEOUT, NET_HTTP, NET_WRITE, NET_SPACE, NET_CORRUPT, NET_CANCELLED, NET_CLOCK } NetError;

typedef bool (*NetSink)(const void *data, size_t length, void *context);
typedef bool (*NetTick)(void);
typedef bool (*NetResponse)(int status, void *context);

extern volatile unsigned frameCount;

NetError netStart(NetTick tick);
NetError netGet(const char *url, NetSink sink, void *context, NetTick tick);
NetError netGetFrom(const char *url, size_t offset, NetSink sink, NetResponse response, void *context, NetTick tick);
int netStatus(void);
bool netWait(unsigned frames, NetTick tick);
void netClose(void);
bool netOnline(void);
void netShutdown(void);
