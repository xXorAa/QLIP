/* Native QLIP uIP 1.0 configuration: no Ethernet, big-endian 68000. */
#ifndef QLIP_UIP_CONF_H
#define QLIP_UIP_CONF_H
#include <stdint.h>
typedef uint8_t u8_t;
typedef uint16_t u16_t;
typedef unsigned short uip_stats_t;
#define UIP_CONF_MAX_CONNECTIONS 4
#define UIP_CONF_MAX_LISTENPORTS 4
#ifdef QLIP_CP2200
#define UIP_CONF_BUFFER_SIZE 614
#define UIP_CONF_LLH_LEN 14
#else
#define UIP_CONF_BUFFER_SIZE 600
#define UIP_CONF_LLH_LEN 0
#endif
#ifndef UIP_CONF_BYTE_ORDER
#define UIP_CONF_BYTE_ORDER 1234
#endif
#define UIP_CONF_LOGGING 0
#define UIP_CONF_UDP 1
#define UIP_CONF_UDP_CONNS 4
#define UIP_CONF_UDP_CHECKSUMS 1
#define UIP_CONF_STATISTICS 0
#define UIP_CONF_RECEIVE_WINDOW 550
#define UIP_CONF_ACTIVE_OPEN 1
#define UIP_CONF_ICMP_DEST_UNREACH 0
#define UIP_CONF_PINGADDRCONF 0
struct qlip_socket;
/* Each uIP connection maintains a mapping to a QDOS-side socket. */
typedef struct qlip_socket *uip_tcp_appstate_t;
typedef struct qlip_socket *uip_udp_appstate_t;
void qlip_tcp_appcall(void);
void qlip_udp_appcall(void);
#define UIP_APPCALL qlip_tcp_appcall
#define UIP_UDP_APPCALL qlip_udp_appcall
#endif
