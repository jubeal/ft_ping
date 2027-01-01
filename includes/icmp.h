#ifndef ICMP_H
#define ICMP_H

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <netdb.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/ip.h>
#include <netinet/ip_icmp.h>
#include <arpa/inet.h>

#include "global.h"

#define ICMP_DATA_SIZE 56 /* same default payload as ping */

/* What goes on the wire: 8-byte ICMP header + 56 data bytes = 64 bytes. */
struct echo_packet
{
	struct icmphdr hdr;
	unsigned char data[ICMP_DATA_SIZE];
};

int send_echo(int sfd, const struct sockaddr *dest, socklen_t destlen,
							uint16_t seq);
uint16_t echo_id(void);
int receive_echo(int sfd, double *rtt_out, const int flags[FLAG_COUNT]);

#endif
