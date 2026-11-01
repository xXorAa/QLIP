#ifndef SLIRP_MOCK_H
#define SLIRP_MOCK_H
#include <stdint.h>
#include <stdbool.h>
#include <sys/types.h>
#include <netinet/in.h>
typedef struct Slirp Slirp;
typedef void (*SlirpTimerCb)(void *);
typedef ssize_t (*SlirpWriteCb)(const void *, size_t, void *);
typedef int (*SlirpAddPollCb)(int, int, void *);
typedef int (*SlirpGetREventsCb)(int, void *);
enum {SLIRP_POLL_IN=1, SLIRP_POLL_OUT=2,SLIRP_POLL_PRI=4,SLIRP_POLL_ERR=8};
typedef struct SlirpCb {
    SlirpWriteCb send_packet;
    void (*guest_error)(const char *, void *);
    int64_t (*clock_get_ns)(void *);
    void *(*timer_new)(SlirpTimerCb, void *, void *);
    void (*timer_free)(void *, void *);
    void (*timer_mod)(void *, int64_t, void *);
    void (*register_poll_fd)(int, void *);
    void (*unregister_poll_fd)(int, void *);
    void (*notify)(void *);
} SlirpCb;
Slirp *slirp_init(int, bool, struct in_addr, struct in_addr, struct in_addr,
                  bool, struct in6_addr, uint8_t, struct in6_addr,
                  const char *, const char *, const char *, const char *,
                  struct in_addr, struct in_addr, struct in6_addr,
                  const char **, const char *, const SlirpCb *, void *);
void slirp_cleanup(Slirp *);
int slirp_add_hostfwd(Slirp *, int, struct in_addr, int, struct in_addr, int);
void slirp_pollfds_fill(Slirp *, uint32_t *, SlirpAddPollCb, void *);
void slirp_pollfds_poll(Slirp *, int, SlirpGetREventsCb, void *);
void slirp_input(Slirp *, const uint8_t *, int);
#endif
