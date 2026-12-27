// Sockets on POSIX and on Windows (Winsock), for hostapi_impl.c and online.c.
//
// The game has socket functions of its own with the same names (its Wi-Fi library's), linked into the same image in
// the 32-bit builds: the system's are taken at run time (dlsym, GetProcAddress) through these pointer types. On
// Windows they are __stdcall (NETAPI), and errors come from WSAGetLastError, not errno.
#pragma once

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <sys/types.h>
#define NETAPI __stdcall
typedef int net_socklen_t;
typedef int net_ssize_t; // Winsock's send / recv return int
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
#ifndef EINPROGRESS
#define EINPROGRESS 115
#endif
static inline void *net_dlopen(void) { return (void *) LoadLibraryA("ws2_32.dll"); }
static inline void *net_dlsym(void *lib, const char *name) { return (void *) GetProcAddress((HMODULE) lib, name); }
static inline int net_error_would_block(void) {
    int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS || e == WSAEALREADY;
}
static inline const char *net_error_text(void) {
    static char buf[32];
    __builtin_snprintf(buf, sizeof(buf), "winsock error %d", WSAGetLastError());
    return buf;
}
#else
#include <arpa/inet.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#define NETAPI
typedef socklen_t net_socklen_t;
typedef ssize_t net_ssize_t;
static inline void *net_dlopen(void) {
#ifdef __ANDROID__
    return dlopen("libc.so", RTLD_NOW);
#else
    return dlopen("libc.so.6", RTLD_NOW);
#endif
}
static inline void *net_dlsym(void *lib, const char *name) { return dlsym(lib, name); }
static inline int net_error_would_block(void) { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS; }
static inline const char *net_error_text(void) { return strerror(errno); }
#endif
