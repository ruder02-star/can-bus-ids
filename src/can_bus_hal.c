#define _POSIX_C_SOURCE 200809L
#include "can_bus_hal.h"
#include <string.h>

#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <windows.h>
    typedef int socklen_t;
#else
    #include <unistd.h>
    #include <time.h>
    #include <sys/types.h>
    #include <sys/socket.h>
    #include <sys/select.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
#endif

#define WIRE_FRAME_SIZE 13 /* 4 bytes ID + 1 byte DLC + 8 bytes payload */

int can_hal_init(bool is_listener, uint16_t port) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        return -1;
    }
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) {
        WSACleanup();
        return -1;
    }
#else
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) {
        return -1;
    }
#endif

    if (is_listener) {
        int opt = 1;
#ifdef _WIN32
        setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));
#else
        setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif
        struct sockaddr_in addr;
        memset(&addr, 0, sizeof(addr));
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(port);

        if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
            can_hal_close((int)s);
            return -1;
        }
    }

    return (int)s;
}

int can_hal_send(int handle, uint16_t port, const can_frame_t *frame) {
    if (frame == NULL || frame->can_dlc > CAN_MAX_DLEN) {
        return -1;
    }

    uint8_t wire[WIRE_FRAME_SIZE];
    uint32_t net_id = htonl(frame->can_id);
    memcpy(wire, &net_id, sizeof(uint32_t));
    wire[4] = frame->can_dlc;
    memset(&wire[5], 0, CAN_MAX_DLEN);
    memcpy(&wire[5], frame->data, frame->can_dlc);

    struct sockaddr_in dest;
    memset(&dest, 0, sizeof(dest));
    dest.sin_family = AF_INET;
    dest.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    dest.sin_port = htons(port);

#ifdef _WIN32
    int sent = sendto((SOCKET)handle, (const char *)wire, WIRE_FRAME_SIZE, 0,
                      (struct sockaddr *)&dest, sizeof(dest));
#else
    ssize_t sent = sendto(handle, wire, WIRE_FRAME_SIZE, 0,
                          (struct sockaddr *)&dest, sizeof(dest));
#endif
    return (sent == WIRE_FRAME_SIZE) ? 0 : -1;
}

int can_hal_recv(int handle, can_frame_t *frame, int timeout_ms) {
    if (frame == NULL) {
        return -1;
    }

    fd_set readfds;
    FD_ZERO(&readfds);
#ifdef _WIN32
    FD_SET((SOCKET)handle, &readfds);
#else
    FD_SET(handle, &readfds);
#endif

    struct timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;

    int ready = select(handle + 1, &readfds, NULL, NULL, &tv);
    if (ready == 0) {
        return 0; /* Timeout, no frame arrived */
    }
    if (ready < 0) {
        return -1;
    }

    uint8_t wire[WIRE_FRAME_SIZE];
    struct sockaddr_in src;
    socklen_t srclen = sizeof(src);

#ifdef _WIN32
    int n = recvfrom((SOCKET)handle, (char *)wire, WIRE_FRAME_SIZE, 0,
                     (struct sockaddr *)&src, &srclen);
#else
    ssize_t n = recvfrom(handle, wire, WIRE_FRAME_SIZE, 0,
                         (struct sockaddr *)&src, &srclen);
#endif
    if (n != WIRE_FRAME_SIZE) {
        return -1;
    }

    uint32_t net_id = 0;
    memcpy(&net_id, wire, sizeof(uint32_t));
    frame->can_id = ntohl(net_id);
    frame->can_dlc = wire[4];
    memcpy(frame->data, &wire[5], CAN_MAX_DLEN);

    return 1;
}

void can_hal_close(int handle) {
#ifdef _WIN32
    closesocket((SOCKET)handle);
    WSACleanup();
#else
    close(handle);
#endif
}

double can_hal_now_ms(void) {
#ifdef _WIN32
    static LARGE_INTEGER freq = {0};
    LARGE_INTEGER counter;
    if (freq.QuadPart == 0) {
        QueryPerformanceFrequency(&freq);
    }
    QueryPerformanceCounter(&counter);
    return ((double)counter.QuadPart * 1000.0) / (double)freq.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
#endif
}

void can_hal_sleep_ms(uint32_t ms) {
#ifdef _WIN32
    Sleep(ms);
#else
    struct timespec req;
    req.tv_sec = ms / 1000;
    req.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&req, NULL);
#endif
}
